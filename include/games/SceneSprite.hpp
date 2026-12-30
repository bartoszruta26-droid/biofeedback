#pragma once
#include <QPainter>
#include <QPaintEngine>
#include <QPixmapCache>
#include <QPixmap>

namespace games::visual {
// Reuse a transparent native-scale sprite. Position and size remain continuous.
// Only immutable artwork belongs here. Never cache game state or hit boxes.
template<class Draw>
bool sprite(QPainter& painter, const QString& id, const QSize& pixels,
            const QRectF& target, Draw draw)
{
    static const bool enabled = qgetenv("BIOFEEDBACK_CACHE_SPRITES") == "1";
    if (!enabled || !painter.paintEngine() ||
        painter.paintEngine()->type() != QPaintEngine::OpenGL2 ||
        target.isEmpty())
        return false;
    QPixmap texture;
    if (!QPixmapCache::find(id, &texture)) {
        texture = QPixmap(pixels);
        if (texture.isNull()) return false;
        texture.fill(Qt::transparent);
        QPainter build(&texture);
        if (!build.isActive()) return false;
        build.setRenderHint(QPainter::Antialiasing, true);
        build.setPen(Qt::NoPen);
        draw(build);
        build.end();
        QPixmapCache::insert(id, texture);
    }
    painter.save();
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    painter.drawPixmap(target, texture, QRectF(texture.rect()));
    painter.restore();
    return true;
}
}
