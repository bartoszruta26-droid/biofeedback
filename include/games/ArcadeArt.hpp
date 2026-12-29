#pragma once
#include <QImage>
#include <QPainter>
#include <QPixmap>
#include <QPixmapCache>

namespace games::art {
// Small, immutable textures shared by the GL and raster paint engines.
// Only pass fixed palette colours here, never animated values.
template<class Build>
inline bool paintTexture(QPainter& p, const QRectF& dest, const QString& key,
                         QSize size, Build build)
{
    if (dest.isEmpty()) return false;
    QPixmap texture;
    if (!QPixmapCache::find(key, &texture)) {
        QImage image(size, QImage::Format_ARGB32_Premultiplied);
        if (image.isNull()) return false;
        build(image);
        texture = QPixmap::fromImage(image);
        if (texture.isNull()) return false;
        QPixmapCache::insert(key, texture);
    }
    p.save();
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    p.drawPixmap(dest, texture, QRectF(texture.rect()));
    p.restore();
    return true;
}

inline void sky(QPainter& p, const QRectF& box, QColor top, QColor bottom, int reduction)
{
    if (reduction < 2 && paintTexture(p, box,
            QStringLiteral("biofeedback.sky2.%1.%2").arg(top.rgb()).arg(bottom.rgb()),
            QSize(2, 256), [&](QImage& image) {
        for (int y = 0; y < 256; ++y) {
            const auto mix = [y](int a, int b) { return (a*(255-y) + b*y + 127)/255; };
            const QRgb rgb = qRgb(mix(top.red(), bottom.red()), mix(top.green(), bottom.green()),
                                  mix(top.blue(), bottom.blue()));
            image.setPixel(0, y, rgb);
            image.setPixel(1, y, rgb);
        }
    })) return;
    p.fillRect(box, top);
}

inline void glow(QPainter& p, QPointF center, qreal radius, QColor light)
{
    paintTexture(p, QRectF(center.x()-radius, center.y()-radius, radius*2, radius*2),
                 QStringLiteral("biofeedback.light1.%1").arg(light.rgba()), QSize(64, 64),
                 [&](QImage& image) {
        for (int y = 0; y < 64; ++y) {
            for (int x = 0; x < 64; ++x) {
                const double dx = (x - 31.5)/31.5, dy = (y - 31.5)/31.5;
                const double f = qMax(0.0, 1.0 - dx*dx - dy*dy);
                image.setPixel(x, y, qPremultiply(qRgba(light.red(), light.green(), light.blue(),
                                                       qRound(light.alpha()*f*f*f))));
            }
        }
    });
}

inline void orbit(QPainter& p, const QRectF& box, int reduction)
{
    sky(p, box, QColor(5, 9, 29), QColor(32, 29, 72), reduction);
    if (reduction != 0) return;
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    p.translate(box.left()+box.width()*0.77, box.top()+box.height()*0.27);
    p.rotate(-22);
    const qreal r = qMin(box.width(), box.height()) * 0.095;
    glow(p, QPointF(), r*2.9, QColor(95, 92, 226, 105));
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(68, 87, 145));
    p.drawEllipse(QPointF(), r, r);
    p.setBrush(QColor(29, 35, 83));
    p.drawEllipse(QPointF(r*.09, r*.08), r*.94, r*.94);
    p.setPen(QPen(QColor(145, 161, 218, 110), r*.06));
    p.setBrush(Qt::NoBrush);
    p.drawArc(QRectF(-1.65*r, -.32*r, 3.3*r, .64*r), 55*16, -290*16);
    p.restore();
}
}
