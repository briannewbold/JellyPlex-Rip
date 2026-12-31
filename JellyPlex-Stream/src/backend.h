#pragma once

#include <QFutureWatcher>
#include <QImage>
#include <QProcess>
#include <QStringList>

class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QStringList devices READ devices NOTIFY sourcesChanged)
    Q_PROPERTY(QStringList modes READ modes NOTIFY modesChanged)
    Q_PROPERTY(QStringList audio READ audio NOTIFY audioChanged)
    Q_PROPERTY(int defaultAudio READ defaultAudio NOTIFY audioChanged)
    Q_PROPERTY(QString saved READ saved NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QString archiveStatus READ archiveStatus NOTIFY changed)
    Q_PROPERTY(QString localFolder READ localFolder CONSTANT)
    Q_PROPERTY(bool recording READ recording NOTIFY changed)
    Q_PROPERTY(bool stopping READ stopping NOTIFY changed)
    Q_PROPERTY(bool copying READ copying NOTIFY changed)
    Q_PROPERTY(bool hasFrame READ hasFrame NOTIFY frameChanged)

public:
    explicit Backend(QString localDirectory = {}, bool withTestSignal = false, QString testArchive = {});
    ~Backend() override;
    QStringList devices() const { return deviceLabels; }
    QStringList modes() const { return modeLabels; }
    QStringList audio() const { return audioLabels; }
    int defaultAudio() const { return audioDefault; }
    QString saved() const { return savedMessage; }
    QString status() const { return message; }
    QString archiveStatus() const { return archiveMessage; }
    QString localFolder() const { return spool; }
    bool recording() const { return !temporaryPath.isEmpty(); }
    bool stopping() const { return stopRequested || probe.state() != QProcess::NotRunning; }
    bool copying() const { return archive.isRunning(); }
    bool hasFrame() const { return !frame.isNull(); }
    QImage frame;
    void discover();

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void selectDevice(int index);
    Q_INVOKABLE void selectMode(int index);
    Q_INVOKABLE void start(const QString &name, int audioIndex);
    Q_INVOKABLE void stop();
    Q_INVOKABLE void retryArchive();

signals:
    void sourcesChanged();
    void modesChanged();
    void audioChanged();
    void changed();
    void frameChanged();

private:
    enum class Action { Preview, Record, Refresh };
    struct Mode {
        QString format;
        QString size;
        QString fps;
    };
    void launch(Action action);
    void switchTo(Action action);
    void ended(bool success);
    void readFrames();
    void setStatus(const QString &status);
    QProcess capture;
    QProcess probe;
    QProcess soundProbe;
    QFutureWatcher<QString> archive;
    QString spool, testArchiveRoot;
    QStringList deviceLabels, devicePaths, modeLabels, audioLabels, audioPaths;
    QList<Mode> formats;
    QString message, savedMessage, archiveMessage, temporaryPath, finalPath;
    QByteArray pixels, errors;
    int device = -1;
    int mode = -1;
    int audioInput = 0;
    int audioDefault = 0;
    bool stopRequested = false;
    bool archivingAgain = false;
    bool testSignal = false;
    Action next = Action::Preview;
};
