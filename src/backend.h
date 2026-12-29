#pragma once
#include <QObject>
#include <QFileSystemWatcher>
#include <QVariantMap>
#include <QSet>

class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap state READ state NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
public:
    explicit Backend(QObject *parent = nullptr);
    QVariantMap state() const { return data; }
    QString error() const { return errors.values().join("\n"); }
    Q_INVOKABLE void run(QString action, QStringList args = {});
    void update(const QString &action, const QByteArray &json);
signals:
    void changed();
private:
    QFileSystemWatcher watcher;
    QVariantMap data;
    QMap<QString,QString> errors;
    QSet<QString> busy;
};
