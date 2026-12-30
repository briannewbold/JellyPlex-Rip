#include "backend.h"
#include <QFile>
#include <QDir>
#include <QTime>
#include <QJsonDocument>
#include <QProcess>
#include <QTimer>
#include <QEventLoopLocker>

Backend::Backend(QObject *parent) : QObject(parent) {
    if (qEnvironmentVariableIsSet("DISCPORT_TEST")) return;
    if (qEnvironmentVariableIsSet("OMARCHY_LOOK_SCREENSHOT") && qEnvironmentVariableIsSet("DISCPORT_PREVIEW")) {
        QFile example(qEnvironmentVariable("DISCPORT_PREVIEW"));
        if (example.open(QIODevice::ReadOnly)) update("status",example.readAll());
        return;
    }
    if (!watcher.addPath("/run/jellyplex"))
        errors["monitor"] = tr("JellyPlex monitor unavailable");
    connect(&watcher,&QFileSystemWatcher::directoryChanged,this,[this] {
        run("status");
        run("queue");
    });
    run("status");
    run("queue");
}

void Backend::appendActivity(const QString &message) {
    if (log.rowCount() >= 1000) log.removeRow(0);
    const int row = log.rowCount();
    log.insertRow(row);
    log.setData(log.index(row), QTime::currentTime().toString("HH:mm:ss  ") + message);
}

void Backend::recordChanges(const QVariantMap &next) {
    for (QString key : {"running", "mode", "rerip", "recovery"}) {
        if (next.contains(key) && next.value(key) != data.value(key))
            appendActivity(key + " = " + next.value(key).toString());
    }
    QMap<QString,QVariantMap> previous;
    for (const auto &entry : data.value("drives").toList()) {
        auto drive = entry.toMap();
        previous.insert(drive.value("drive").toString(), drive);
    }
    for (const auto &entry : next.value("drives").toList()) {
        auto drive = entry.toMap();
        QString name = drive.value("drive").toString();
        auto old = previous.take(name);
        QStringList fields;
        bool changed = old.isEmpty();
        for (QString key : {"stage", "name", "message"}) {
            changed |= drive.value(key) != old.value(key);
            QString field = drive.value(key).toString();
            if (!field.isEmpty() && !fields.contains(field)) fields << field;
        }
        if (changed) appendActivity(name + "  " + fields.join("  "));
    }
    if (next.contains("drives"))
        for (const auto &name : previous.keys()) appendActivity(name + " disconnected");
    const auto history = next.value("history").toList();
    const auto prior = data.value("history").toList();
    for (auto it = history.crbegin(); it != history.crend(); ++it) {
        if (!prior.contains(*it)) {
            auto result = it->toMap();
            appendActivity("Result  " + result.value("result").toString() + "  " + result.value("title").toString());
        }
    }
    if (!next.contains("transfer")) return;
    auto transfer = next.value("transfer").toMap();
    auto old = data.value("transfer").toMap();
    if (transfer.value("title") != old.value("title") || transfer.value("online") != old.value("online"))
        appendActivity("Destination  " + transfer.value("title").toString() +
                       (transfer.value("online").toBool() ? " online" : " offline"));
    if (transfer.value("active") != old.value("active") || transfer.value("stage") != old.value("stage"))
        appendActivity("Transfer  " + (transfer.value("active").toString().isEmpty() ?
                       "idle" : transfer.value("stage").toString() + "  " + transfer.value("active").toString()));
    if (transfer.value("verified") != old.value("verified"))
        appendActivity("Verified this boot  " + transfer.value("verified").toString());
    auto names = [](const QVariantMap &snapshot) {
        QStringList files;
        for (auto entry : snapshot.value("queue").toList())
            files << entry.toMap().value("name").toString();
        return files;
    };
    const auto before = names(old), after = names(transfer);
    for (const auto &file : before) if (!after.contains(file)) appendActivity("Left queue  " + file);
    for (const auto &file : after) if (!before.contains(file)) appendActivity("Queued  " + file);
}

void Backend::update(const QString &action, const QByteArray &json) {
    auto doc = QJsonDocument::fromJson(json);
    if (!doc.isObject()) {
        errors[action] = tr("Invalid worker response");

    } else {
        const auto values = action == "queue" ? QVariantMap{{"transfer", doc.toVariant()}} : doc.toVariant().toMap();
        recordChanges(values);
        errors.remove(action);
        data.insert(values);
    }
    emit changed();
}

bool Backend::claimStarPrompt() {
    if (qEnvironmentVariableIsSet("OMARCHY_LOOK_SCREENSHOT") || qEnvironmentVariableIsSet("DISCPORT_TEST"))
        return false;
    const auto root = qEnvironmentVariable("XDG_STATE_HOME", QDir::homePath() + "/.local/state");
    QDir state(root + "/jellyplex");
    return !root.isEmpty() && state.mkpath(".") && state.mkdir("star-offered");
}

void Backend::run(QString action, QStringList args) {
    if (qEnvironmentVariableIsSet("OMARCHY_LOOK_SCREENSHOT") &&
        (qEnvironmentVariableIsSet("DISCPORT_PREVIEW") || (action!="status" && action!="queue"))) return;
    if (busy.contains(action) || qEnvironmentVariableIsSet("DISCPORT_TEST")) return;
    if (action != "status" && action != "queue") appendActivity("> " + action + " " + args.join(" "));
    busy.insert(action);
    auto *p = new QProcess(this);
    QFile bridge(":/bridge.py");
    if (!bridge.open(QIODevice::ReadOnly)) { errors[action]=bridge.errorString(); emit changed(); return; }
    auto lock = std::make_shared<QEventLoopLocker>();
    auto finish = [this,p,action,lock](int code) {
        busy.remove(action);
        if (action == "star") {
            emit starFinished(code == 0 && p->exitStatus() == QProcess::NormalExit);
            p->deleteLater();
            return;
        }
        const auto priorError = errors.value(action);
        if (code) {
            const auto msg = QString::fromUtf8(p->readAllStandardError()).trimmed().section('\n',-1);
            errors[action] = msg.isEmpty() ? p->errorString() : msg;
        } else if (action=="status" || action=="queue") {
            update(action,p->readAllStandardOutput());
        } else {
            errors.remove(action);
            run("status");
            run("queue");
        }
        emit changed();
        if (errors.contains(action) && errors.value(action) != priorError)
            appendActivity(action + " failed  " + errors.value(action));
        p->deleteLater();
    };
    connect(p,&QProcess::finished,this,finish);
    connect(p,&QProcess::errorOccurred,this,[finish](auto err) {
        if (err==QProcess::FailedToStart) finish(1);
    });
    QTimer::singleShot(15000,p,[p]{p->kill();});
    if (action == "star") {
        p->start("gh", {"api", "--hostname", "github.com", "--method", "PUT", "user/starred/briannewbold/JellyPlex"});
        return;
    }
    p->start("/usr/bin/python",QStringList{"-I","-c",QString::fromUtf8(bridge.readAll()),action}+args);
}
