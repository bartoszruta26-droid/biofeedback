#pragma once
#include "games/ArcadeArt.hpp"
#include "games/ArcadeJourney.hpp"
#include <QProcess>
#include <QStandardPaths>
#include <QtEndian>

namespace games {
// Short non-musical cues. Never block the simulation waiting for a sound card.
class ArcadeCues {
    QProcess output;
    QString player;
    bool enabled = false;
public:
    void enable(bool on) {
        enabled = on;
        if (on) player = QStandardPaths::findExecutable(QStringLiteral("aplay"));
    }
    bool available() const { return !player.isEmpty(); }
    void play(int hz, int sweep = 0) {
        if (!enabled || !available() || output.state() != QProcess::NotRunning) return;
        const int count = sweep ? 3200 : 800;
        QByteArray data(count*2, 0);
        for (int i=0; i<count; ++i) {
            const double level = qMin(1.0, i/32.0) * (1.0-double(i)/count);
            qToLittleEndian<qint16>(qint16(3600*level*std::sin(i*(hz+.5*sweep*i/count)*6.283185307/16000)),
                                    data.data()+2*i);
        }
        output.setStandardOutputFile(QProcess::nullDevice());
        output.setStandardErrorFile(QProcess::nullDevice());
        output.start(player, QStringList{"-q","-t","raw","-f","S16_LE","-r","16000","-c","1"});
        output.write(data);
        output.closeWriteChannel();
    }
};

inline void paintLesson(QPainter& p, const QRectF& r, const Rehearsal& lesson, int reduction)
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing, reduction < 2);
    art::sky(p, r, QColor(9,22,44), QColor(20,62,81), reduction);
    const double w=r.width(), h=r.height();
    const auto text = [&](double y, int size, QColor color, const QString& line) {
        p.setPen(color);
        p.setFont(QFont(QStringLiteral("Sans Serif"), size, QFont::DemiBold));
        p.drawText(QRectF(w*.03,h*y,w*.94,h*.15), Qt::AlignCenter|Qt::TextWordWrap, line);
    };
    const QColor mint(94,235,191);
    const int font = qBound(10, int(qMin(w/46, h/30)), 22);
    text(.04,font,mint,QStringLiteral("%1   ·   %2 / 3").arg(QString::fromUtf8(lesson.mission->title)).arg(lesson.step+1));
    text(.20,font+2,Qt::white,lesson.step == 1 ? QString::fromUtf8(lesson.mission->action)
        : lesson.low() ? QStringLiteral("Wróć do strefy neutralnej") : QStringLiteral("Zwolnij nacisk"));
    const QRectF track(w*.1,h*.49,w*.8,h*.06);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(48,80,111));
    p.drawRoundedRect(track,8,8);
    const double unit = track.width()/100;
    p.fillRect(QRectF(track.left()+lesson.low()*unit,track.top()-4,
                      (lesson.high()-lesson.low())*unit,track.height()+8),mint);
    const QPointF point(track.left()+unit*lesson.force,track.center().y());
    if (!reduction) art::glow(p,point,40,QColor(100,222,255,190));
    p.setBrush(Qt::white);
    p.setPen(QPen(QColor(8,41,71),3));
    p.drawEllipse(point,12,12);
    text(.60,font,Qt::white,QStringLiteral("Cel %1–%2%   ·   %3 ms").arg(lesson.low()).arg(lesson.high()).arg(lesson.duration()));
    p.fillRect(QRectF(w*.25,h*.79,w*.5,6),QColor(48,80,111));
    p.fillRect(QRectF(w*.25,h*.79,w*.5*lesson.fraction,6),mint);
    text(.84,font,mint,!lesson.last ? QStringLiteral("Czekam na sygnał") :
        lesson.force < lesson.low() ? QStringLiteral("Zwiększ nacisk") :
        lesson.force > lesson.high() ? QStringLiteral("Zmniejsz nacisk") : QStringLiteral("Utrzymaj"));
    p.restore();
}

inline void paintReward(QPainter& p, const QRectF& bounds, double t, int reduction, bool medal)
{
    if (t < 0 || t >= 1 || reduction >= 2) return;
    p.save();
    p.setOpacity(1-t);
    p.setPen(Qt::NoPen);
    const QColor color = medal ? QColor(255,209,94) : QColor(89,239,206);
    p.setBrush(color);
    for (double side : {.055, .945}) {
        QPointF center(bounds.width()*side, bounds.height()*.48);
        if (!reduction) art::glow(p,center,44,color);
        const int count = reduction ? 5 : (medal ? 18 : 10);
        for (int i=0; i<count; ++i) {
            const double a = 6.283185307*i/count;
            const double d = (6+48*t)*(1+.2*(i%3));
            p.drawEllipse(center+QPointF(d*std::cos(a),d*std::sin(a)+22*t*t),3.0,3.0);
        }
    }
    p.restore();
}
}
