#pragma once
#include <QMatrix4x4>
#include <QPainter>
#include <QVector3D>

namespace games::art {
// Convex geometry needs no depth buffer. Project on CPU and submit only
// front-facing triangles to the active Qt paint engine (OpenGL or raster).
inline void crystal(QPainter& painter, QPointF center, double radius,
                    double degrees, QColor tint)
{
    if (radius <= 0) return;
    static const QVector3D vertices[] = {
        {1,0,0},{0,0,-1},{-1,0,0},{0,0,1},{0,1,0},{0,-1,0}
    };
    QMatrix4x4 rotation;
    rotation.rotate(18,1,0,0);
    rotation.rotate(float(degrees),0,1,0);
    QVector3D points[6];
    QPointF screen[6];
    for (int i=0; i<6; ++i) {
        const auto v = points[i] = rotation.mapVector(vertices[i]);
        const double scale = radius * 4 / (4-v.z());
        screen[i] = center + QPointF(v.x()*scale,-v.y()*scale);
    }
    painter.save();
    painter.setPen(Qt::NoPen);
    for (int i=0; i<4; ++i) {
        const int j = (i+1)%4;
        for (int pole : {4,5}) {
            const auto normal = (points[i]+points[j]+points[pole])*0.57735027f;
            if (QVector3D::dotProduct(normal,QVector3D(0,0,4)-points[i]) <= 0) continue;
            const float light = QVector3D::dotProduct(normal,QVector3D(-0.48f,0.64f,0.60f));
            const QPointF face[] = {screen[i],screen[j],screen[pole]};
            painter.setBrush(light > 0 ? tint.lighter(100+qRound(65*light))
                                       : tint.darker(110-qRound(95*light)));
            painter.drawConvexPolygon(face,3);
        }
    }
    painter.restore();
}
}
