#pragma once
#include <QStringListModel>
#include <QObject>
#include <QFileSystemWatcher>
#include <QVariantMap>
#include <QSet>

class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QStringListModel* activity READ activity CONSTANT)
    Q_PROPERTY(QVariantMap state READ state NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
public:
    QStringListModel *activity() { return &log; }
    explicit Backend(QObject *parent = nullptr);
    QVariantMap state() const { return data; }
    QString error() const { return errors.values().join("\n"); }
    Q_INVOKABLE bool claimStarPrompt();
    Q_INVOKABLE void run(QString action, QStringList args = {});
    void update(const QString &action, const QByteArray &json);
signals:
    void starFinished(bool success);
    void changed();
private:
    QStringListModel log;
    void appendActivity(const QString &message);
    void recordChanges(const QVariantMap &next);
    QFileSystemWatcher watcher;
    QVariantMap data;
    QMap<QString,QString> errors;
    QSet<QString> busy;
};
