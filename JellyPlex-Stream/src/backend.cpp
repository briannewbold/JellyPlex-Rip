#include "backend.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QTemporaryFile>
#include <QTimer>
#include <QUuid>
#include <QtConcurrentRun>
#include <utility>

namespace {
constexpr auto archiveRoot = "/mnt/1TB";
constexpr qsizetype frameBytes = 640 * 360 * 3;

QString copyPending(const QString &spool, const QString &root, bool requireMount) {
    const QDir local(spool);
    const auto pending = local.entryList({"*.mkv.pending"}, QDir::Files);
    if (pending.isEmpty())
        return Backend::tr("Archive up to date");

    QLockFile lock(local.filePath(".archive.lock"));
    if (!lock.tryLock())
        return Backend::tr("Another instance is copying recordings. Retry when it finishes.");

    const QStorageInfo volume(root);
    const QDir destination(QDir(root).filePath("Streams"));
    if ((requireMount && (!volume.isReady() || volume.rootPath() != root || volume.isReadOnly()))
        || !QDir().mkpath(destination.absolutePath()))
        return Backend::tr("1 TB drive unavailable or read-only. Local recordings are ready to retry.");

    int copied = 0;
    for (const QString &marker : pending) {
        const QString name = marker.chopped(8);
        QFile source(local.filePath(name));
        if (!source.open(QIODevice::ReadOnly))
            return Backend::tr("Cannot read the local recording %1.").arg(name);

        const QString target = destination.filePath(name);
        QFile existing(target);
        if (existing.exists()) {
            if (!existing.open(QIODevice::ReadOnly) || existing.size() != source.size())
                return Backend::tr("An archive file already uses the name %1.").arg(name);
            while (!source.atEnd()) {
                const auto bytes = source.read(1024 * 1024);
                if (bytes.isEmpty() || bytes != existing.read(bytes.size()))
                    return Backend::tr("An archive file already uses the name %1.").arg(name);
            }
        } else {
            QTemporaryFile output(destination.filePath(".stream-XXXXXX"));
            if (!output.open())
                return Backend::tr("Cannot write to the Streams folder. Local recordings are safe.");
            while (!source.atEnd()) {
                const auto bytes = source.read(1024 * 1024);
                if (bytes.isEmpty() || output.write(bytes) != bytes.size())
                    return Backend::tr("Copy interrupted. Local recordings are ready to retry.");
            }
            if (!output.flush() || !output.rename(target))
                return Backend::tr("Could not finish the archive copy. Local recordings are ready to retry.");
            output.setAutoRemove(false);
        }
        if (!QFile::remove(local.filePath(marker)))
            return Backend::tr("Copied %1, but could not clear its pending marker.").arg(name);
        ++copied;
    }
    return Backend::tr("Copied %1 recording(s) to %2.").arg(copied).arg(destination.absolutePath());
}
}

Backend::Backend(QString localDirectory, bool withTestSignal, QString testArchive)
    : spool(std::move(localDirectory)), testArchiveRoot(std::move(testArchive)), testSignal(withTestSignal) {
    if (spool.isEmpty()) {
        spool = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation)
            + (testSignal ? "/JellyPlex Stream Test" : "/JellyPlex Stream");
    }
    connect(&capture, &QProcess::readyReadStandardOutput, this, &Backend::readFrames);
    connect(&capture, &QProcess::readyReadStandardError, this, [this] {
        errors = (errors + capture.readAllStandardError()).right(4096);
    });
    connect(&capture, &QProcess::finished, this, [this](int code, QProcess::ExitStatus exit) {
        ended(code == 0 && exit == QProcess::NormalExit);
    });
    connect(&capture, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            errors = capture.errorString().toUtf8();
            ended(false);
        }
    });
    connect(&capture, &QProcess::started, this, [this] {
        if (stopRequested)
            capture.write("q\n");
    });
    connect(&probe, &QProcess::stateChanged, this, &Backend::changed);
    connect(&probe, &QProcess::finished, this, [this](int code) {
        const QString output = QString::fromUtf8(probe.readAllStandardOutput());
        const QRegularExpression pixelFormat("\\[\\d+\\]: '([^']+)'");
        const QRegularExpression resolution("Size: Discrete (\\d+x\\d+)");
        const QRegularExpression rate("\\(([0-9.]+) fps\\)");
        const QHash<QString, QString> supported{{"MJPG", "mjpeg"}, {"YUYV", "yuyv422"},
                                                {"NV12", "nv12"}, {"H264", "h264"}};
        QString pixel, size;
        for (const QString &line : output.split('\n')) {
            if (const auto match = pixelFormat.match(line); match.hasMatch()) {
                pixel = supported.value(match.captured(1));
                size.clear();
            }
            if (const auto match = resolution.match(line); match.hasMatch())
                size = match.captured(1);
            if (const auto match = rate.match(line); match.hasMatch() && !pixel.isEmpty() && !size.isEmpty()) {
                const QString fps = match.captured(1);
                formats.append({pixel, size, fps});
                modeLabels.append(QString("%1 · %2 fps · %3").arg(size, QString::number(fps.toDouble()), pixel));
            }
        }
        if (code != 0) {
            setStatus(tr("Cannot open the capture device. %1").arg(QString::fromUtf8(probe.readAllStandardError()).trimmed()));
        } else if (formats.isEmpty()) {
            formats.append(Mode{});
            modeLabels.append(tr("Device default"));
        } else {
            const auto preferred = modeLabels.indexOf("1920x1080 · 60 fps · mjpeg");
            if (preferred > 0) {
                modeLabels.move(preferred, 0);
                formats.move(preferred, 0);
            }
        }
        mode = formats.isEmpty() ? -1 : 0;
        emit modesChanged();
        launch(Action::Preview);
    });
    connect(&probe, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            setStatus(tr("Install v4l2-ctl from v4l-utils to list capture modes."));
    });
    connect(&soundProbe, &QProcess::finished, this, [this](int code) {
        if (code == 0) {
            const auto sources = QJsonDocument::fromJson(soundProbe.readAllStandardOutput()).array();
            for (const auto &entry : sources) {
                const auto source = entry.toObject();
                const auto name = source.value("name").toString();
                if (name.isEmpty() || name.endsWith(".monitor"))
                    continue;
                const auto description = source.value("description").toString(name);
                audioPaths.append(name);
                audioLabels.append(description);
                if (name.contains("C3A", Qt::CaseInsensitive) || description.contains("C3A", Qt::CaseInsensitive))
                    audioDefault = audioPaths.size() - 1;
            }
            emit audioChanged();
        }
    });
    connect(&archive, &QFutureWatcher<QString>::finished, this, [this] {
        archiveMessage = archive.result();
        emit changed();
        if (archivingAgain) {
            archivingAgain = false;
            retryArchive();
        }
    });
}

Backend::~Backend() {
    capture.disconnect(this);
    if (capture.state() != QProcess::NotRunning) {
        capture.kill();
        capture.waitForFinished(1000);
    }
}

void Backend::discover() {
    if (capture.state() != QProcess::NotRunning) {
        switchTo(Action::Refresh);
        return;
    }
    if (probe.state() != QProcess::NotRunning)
        return;
    deviceLabels.clear();
    devicePaths.clear();
    audioLabels = {tr("Video only")};
    audioPaths = {QString()};
    audioDefault = 0;
    const QDir nodes("/dev");
    for (const auto &node : nodes.entryList({"video[0-9]*"}, QDir::System, QDir::Name)) {
        QFile name("/sys/class/video4linux/" + node + "/name");
        QString label = name.open(QIODevice::ReadOnly) ? QString::fromUtf8(name.readAll()).trimmed() : node;
        const auto parts = label.split(": ");
        if (parts.size() == 2 && parts.first() == parts.last())
            label = parts.first();
        const bool preferred = label.contains("C3A", Qt::CaseInsensitive);
        const int index = preferred && !deviceLabels.value(0).contains("C3A", Qt::CaseInsensitive)
            ? 0 : deviceLabels.size();
        devicePaths.insert(index, nodes.filePath(node));
        deviceLabels.insert(index, QString("%1 (%2)").arg(label, node));
    }
    if (testSignal) {
        deviceLabels = {tr("Test pattern")};
        devicePaths = {QString()};
        audioLabels.append(tr("Test tone"));
        audioPaths.append("sine");
    } else if (soundProbe.state() == QProcess::NotRunning) {
        soundProbe.start("pactl", {"--format=json", "list", "sources"});
    }
    emit sourcesChanged();
    emit audioChanged();
    selectDevice(devicePaths.isEmpty() ? -1 : 0);
}

void Backend::refresh() {
    if (!recording() && !stopping())
        discover();
}

void Backend::selectDevice(int index) {
    if (recording() || stopping() || probe.state() != QProcess::NotRunning)
        return;
    device = index;
    mode = -1;
    modeLabels.clear();
    formats.clear();
    emit modesChanged();
    if (index < 0 || index >= devicePaths.size()) {
        setStatus(tr("No capture device found. Connect the USB card and refresh."));
        return;
    }
    if (capture.state() != QProcess::NotRunning)
        switchTo(Action::Preview);
    else
        launch(Action::Preview);
}

void Backend::selectMode(int index) {
    if (recording() || stopping() || index < 0 || index >= formats.size() || mode == index)
        return;
    mode = index;
    switchTo(Action::Preview);
}

void Backend::setStatus(const QString &status) {
    message = status;
    emit changed();
}

void Backend::switchTo(Action action) {
    if (capture.state() == QProcess::NotRunning) {
        launch(action);
        return;
    }
    next = action;
    stopRequested = true;
    setStatus(recording() ? tr("Finishing recording…") : tr("Switching capture…"));
    if (capture.state() == QProcess::Running)
        capture.write("q\n");
    // A disconnected input can leave FFmpeg waiting inside its device driver.
    QTimer::singleShot(3500, &capture, [this, pid = capture.processId()] {
        if (stopRequested && capture.processId() == pid && pid != 0)
            capture.terminate();
    });
    QTimer::singleShot(6500, &capture, [this, pid = capture.processId()] {
        if (stopRequested && capture.processId() == pid && pid != 0)
            capture.kill();
    });
}

void Backend::launch(Action action) {
    if (action == Action::Refresh) {
        discover();
        return;
    }
    if (device < 0 || device >= devicePaths.size())
        return;
    if (formats.isEmpty()) {
        if (!testSignal) {
            setStatus(tr("Reading capture modes…"));
            probe.start("v4l2-ctl", {"-d", devicePaths[device], "--list-formats-ext"});
            return;
        }
        formats.append({"", "1280x720", "60"});
        modeLabels.append("1280x720 · 60 fps");
        mode = 0;
        emit modesChanged();
    }

    QStringList args{"-hide_banner", "-loglevel", "warning", "-nostats", "-filter_complex_threads", "1"};
    const auto input = formats.value(mode);
    if (testSignal) {
        args << "-re" << "-f" << "lavfi" << "-i" << "testsrc2=size=1280x720:rate=60";
    } else {
        args << "-f" << "v4l2";
        if (!input.format.isEmpty())
            args << "-input_format" << input.format << "-video_size" << input.size << "-framerate" << input.fps;
        args << "-i" << devicePaths[device];
    }

    if (action == Action::Record) {
        if (audioInput > 0) {
            if (testSignal)
                args << "-re" << "-f" << "lavfi" << "-i" << "sine=frequency=440";
            else
                args << "-f" << "pulse" << "-i" << audioPaths.value(audioInput);
        }
        args << "-map" << "0:v:0";
        if (audioInput > 0)
            args << "-map" << "1:a:0" << "-af" << "aresample=async=1" << "-c:a" << "aac" << "-b:a" << "192k";
        args << "-c:v" << "libx264" << "-preset" << "veryfast" << "-crf" << "18"
             << "-pix_fmt" << "yuv420p" << "-f" << "matroska" << "-y" << temporaryPath;
    }

    args << "-map" << "0:v:0" << "-an" << "-vf"
         << "fps=30,scale=640:360:force_original_aspect_ratio=decrease:force_divisible_by=2,pad=640:360:(ow-iw)/2:(oh-ih)/2,setsar=1"
         << "-c:v" << "rawvideo" << "-threads" << "1" << "-pix_fmt" << "rgb24" << "-f" << "rawvideo" << "pipe:1";
    pixels.clear();
    errors.clear();
    capture.start("ffmpeg", args);
    setStatus(action == Action::Record ? tr("Starting recording…") : tr("Starting preview…"));
}

void Backend::readFrames() {
    pixels += capture.readAllStandardOutput();
    const auto complete = pixels.size() / frameBytes;
    if (!complete)
        return;
    const bool first = frame.isNull();
    const auto *data = reinterpret_cast<const uchar *>(pixels.constData() + (complete - 1) * frameBytes);
    frame = QImage(data, 640, 360, 640 * 3, QImage::Format_RGB888).copy();
    pixels.remove(0, complete * frameBytes);
    emit frameChanged();
    if (first && !stopRequested)
        setStatus(recording() ? tr("Recording") : tr("Live preview"));
}

void Backend::start(const QString &name, int audioIndex) {
    if (recording() || stopping() || !hasFrame() || audioIndex < 0 || audioIndex >= audioPaths.size())
        return;
    QString stem = name.trimmed();
    if (stem.endsWith(".mkv", Qt::CaseInsensitive))
        stem.chop(4);
    if (stem.isEmpty())
        stem = QDateTime::currentDateTime().toString("yyyy-MM-dd_HH-mm-ss-zzz");
    static const QRegularExpression invalid("[/\\\\\\x00-\\x1f]");
    if (stem == "." || stem == ".." || stem.startsWith('.') || stem.toUtf8().size() > 200 || stem.contains(invalid)) {
        setStatus(tr("Enter a filename without slashes or control characters."));
        return;
    }
    finalPath = QDir(spool).filePath(stem + ".mkv");
    if (QFile::exists(finalPath) || QFile::exists(finalPath + ".pending")) {
        setStatus(tr("That filename is already in use."));
        return;
    }
    if (!QDir().mkpath(spool)) {
        setStatus(tr("Cannot create the local recording folder."));
        return;
    }
    QTemporaryFile temporary(QDir(spool).filePath(stem + "-XXXXXX.partial.mkv"));
    if (!temporary.open()) {
        setStatus(tr("Cannot open a local file for recording."));
        return;
    }
    temporary.setAutoRemove(false);
    temporaryPath = temporary.fileName();
    savedMessage.clear();
    audioInput = audioIndex;
    switchTo(Action::Record);
}

void Backend::stop() {
    if (recording() && !stopping())
        switchTo(Action::Preview);
}

void Backend::ended(bool success) {
    const bool requested = stopRequested;
    const auto action = next;
    stopRequested = false;
    next = Action::Preview;
    frame = QImage();
    emit frameChanged();
    if (requested && action == Action::Record) {
        launch(action);
        return;
    }

    if (recording()) {
        const QString partial = std::exchange(temporaryPath, {});
        QFile marker(finalPath + ".pending");
        if (requested && success && QFileInfo(partial).size() > 0 && marker.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
            marker.close();
            if (QFile::rename(partial, finalPath)) {
                savedMessage = tr("Saved %1").arg(QFileInfo(finalPath).fileName());
                retryArchive();
                launch(Action::Preview);
                return;
            }
            marker.remove();
        }
        if (QFileInfo(partial).size() == 0)
            QFile::remove(partial);
        setStatus(tr("Recording interrupted. Any captured data is at %1. %2")
                      .arg(partial, QString::fromUtf8(errors).trimmed()));
        return;
    }

    if (requested)
        launch(action);
    else
        setStatus(tr("Capture stopped. %1").arg(QString::fromUtf8(errors).trimmed()));
}

void Backend::retryArchive() {
    if (testSignal && testArchiveRoot.isEmpty()) {
        archiveMessage = tr("Test recordings stay local.");
        emit changed();
        return;
    }
    if (archive.isRunning()) {
        archivingAgain = true;
        return;
    }
    archiveMessage = tr("Checking pending archive copies…");
    archive.setFuture(QtConcurrent::run(copyPending, spool,
                                     testSignal ? testArchiveRoot : QString(archiveRoot), !testSignal));
    emit changed();
}
