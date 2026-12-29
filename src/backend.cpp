#include "backend.h"
#include <QFile>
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

void Backend::update(const QString &action, const QByteArray &json) {
    auto doc = QJsonDocument::fromJson(json);
    if (!doc.isObject()) {
        errors[action] = tr("Invalid worker response");
    } else if (action=="queue") {
        data["transfer"] = doc.toVariant();
    } else {
        const auto values = doc.toVariant().toMap();
        data.insert(values);
    }
    emit changed();
}

void Backend::run(QString action, QStringList args) {
    if (qEnvironmentVariableIsSet("OMARCHY_LOOK_SCREENSHOT") &&
        (qEnvironmentVariableIsSet("DISCPORT_PREVIEW") || (action!="status" && action!="queue"))) return;
    if (busy.contains(action) || qEnvironmentVariableIsSet("DISCPORT_TEST")) return;
    busy.insert(action);
    auto *p = new QProcess(this);
    QFile bridge(":/bridge.py");
    if (!bridge.open(QIODevice::ReadOnly)) { errors[action]=bridge.errorString(); emit changed(); return; }
    auto lock = std::make_shared<QEventLoopLocker>();
    auto finish = [this,p,action,lock](int code) {
        busy.remove(action);
        errors.remove(action);
        if (code) {
            const auto msg = QString::fromUtf8(p->readAllStandardError()).trimmed().section('\n',-1);
            errors[action] = msg.isEmpty() ? p->errorString() : msg;
        } else if (action=="status" || action=="queue") {
            update(action,p->readAllStandardOutput());
        } else {
            run("status");
            run("queue");
        }
        emit changed();
        p->deleteLater();
    };
    connect(p,&QProcess::finished,this,finish);
    connect(p,&QProcess::errorOccurred,this,[finish](auto err) {
        if (err==QProcess::FailedToStart) finish(1);
    });
    QTimer::singleShot(15000,p,[p]{p->kill();});
    p->start("/usr/bin/python",QStringList{"-I","-c",QString::fromUtf8(bridge.readAll()),action}+args);
}
