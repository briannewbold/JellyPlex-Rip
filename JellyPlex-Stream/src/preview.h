#pragma once

#include "backend.h"

#include <QPainter>
#include <QQuickPaintedItem>

class Preview : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(Backend *source READ source WRITE setSource NOTIFY sourceChanged)

public:
    using QQuickPaintedItem::QQuickPaintedItem;
    Backend *source() const { return backend; }
    void setSource(Backend *value) {
        if (backend == value)
            return;
        if (backend)
            disconnect(backend, nullptr, this, nullptr);
        backend = value;
        if (backend)
            connect(backend, &Backend::frameChanged, this, [this] { update(); });
        emit sourceChanged();
        update();
    }
    void paint(QPainter *painter) override {
        if (!backend || backend->frame.isNull())
            return;
        const QImage image = backend->frame;
        const QSizeF size = QSizeF(image.size()).scaled(QSizeF(width(), height()), Qt::KeepAspectRatio);
        painter->drawImage(QRectF((width() - size.width()) / 2, (height() - size.height()) / 2,
                                  size.width(), size.height()), image);
    }

signals:
    void sourceChanged();

private:
    Backend *backend = nullptr;
};
