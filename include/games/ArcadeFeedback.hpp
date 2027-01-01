#pragma once
#include "games/ArcadeArt.hpp"
#include "games/Crystal3D.hpp"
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

inline void paintReward(QPainter& p, const QRectF& bounds, double t, int reduction, bool medal, bool gpuCrystal = false)
{
    if (t < 0 || t >= 1 || reduction >= 2) return;
    p.save();
    p.setOpacity(1-t);
    p.setPen(Qt::NoPen);
    const QColor color = medal ? QColor(255,209,94) : QColor(89,239,206);
    p.setBrush(color);
    for (double side : {.055, .945}) {
        QPointF center(bounds.width()*side, bounds.height()*.48);
        if (!reduction) {
            art::glow(p,center,44,color);
            const double size = qMin(18.0,bounds.width()*0.045);
            if (!gpuCrystal) art::crystal(p,center,size*(0.6+0.4*std::sin(3.14159265*t)),
                         (side<0.5 ? 1 : -1)*270*t,color);
        }
        if (gpuCrystal) continue; // GPU already drew the burst.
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

#include "games/StageObstacle.hpp"
namespace games {
inline void paintObstacle(QPainter& p, QRectF box, const StageObstacle& g, int quality)
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing, quality < 2);
    art::sky(p,box,QColor(11,20,45),QColor(21,62,81),quality);
    const double w=box.width(), h=box.height();
    const QColor mint(89,239,197), amber(255,199,97);
    const auto caption = [&](double y, const QString& text, QColor color, int size) {
        p.setPen(color);
        p.setFont(QFont(QStringLiteral("Sans Serif"),size,QFont::DemiBold));
        p.drawText(QRectF(w*.025,h*y,w*.95,h*.13),Qt::AlignCenter|Qt::TextWordWrap,text);
    };
    const int font = qBound(10,int(qMin(w/48,h/30)),23);
    caption(.025,QStringLiteral("%1   •   %2 / %3").arg(QString::fromUtf8(g.course->obstacle))
        .arg(g.passed+1).arg(g.count()),mint,font+2);
    QString instruction;
    switch (g.trial()) {
    case Trial::Lock: instruction=QStringLiteral("Utrzymaj pozycję w zamku"); break;
    case Trial::Pulse: instruction=QStringLiteral("Zmieniaj nacisk zgodnie z sygnałem"); break;
    case Trial::Slalom: instruction=QStringLiteral("Przejedź kolejno przez bramki"); break;
    case Trial::Mine: instruction=QStringLiteral("Omijaj czerwoną strefę • wejście cofa próbę"); break;
    case Trial::Drift: instruction=QStringLiteral("Podążaj za ruchomym oknem"); break;
    }
    if (g.returning()) instruction=QStringLiteral("Wróć do pozycji początkowej");
    if (g.signalResetVisible()) instruction=QStringLiteral("Przerwa sygnału • powtórz od początku");
    caption(.17,instruction,Qt::white,font);
    const double unit=w*.008, x=w*.1, y=h*.5;
    const double center=g.target(g.last), radius=g.radius();
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(48,72,109));
    p.drawRoundedRect(QRectF(x,y-16,100*unit,32),8,8);
    if (g.trial()==Trial::Mine)
        p.fillRect(QRectF(x+g.hazard()*unit,y-16,(100-g.hazard())*unit,32),QColor(226,74,89));
    const double left = qMax(0.0,center-radius);
    const double right = qMin(100.0,center+radius);
    p.fillRect(QRectF(x+left*unit,y-23,(right-left)*unit,46),mint);
    // Show the next window on the same scale, below the active goal.
    if (!g.returning()) {
        auto next = g;
        ++next.passed;
        const double low = qMax(0.0,next.target(g.last)-next.radius());
        const double high = qMin(100.0,next.target(g.last)+next.radius());
        p.fillRect(QRectF(x+low*unit,y+25,(high-low)*unit,4),Qt::white);
    }
    const QPointF marker(x+g.force*unit,y);
    if (g.last && !g.awaitingResume) {
        if (!quality) art::glow(p,marker,38,QColor(150,205,255,190));
        p.setBrush(Qt::white);
        p.setPen(QPen(QColor(10,27,51),3));
        p.drawEllipse(marker,12,12);
    }
    caption(.30,QStringLiteral("Cel %1–%2%   •   %3 ms").arg(g.lowerPercent())
        .arg(g.upperPercent()).arg(g.holdMs()-int(g.held/1000000ULL)),mint,font);
    // Keep completed steps visible alongside the current hold timer.
    const double segment = w*.6/g.count();
    for (int step=0; step<g.count(); ++step) {
        const QColor color = step < g.passed ? mint : step == g.passed ? amber : QColor(89,112,140);
        p.fillRect(QRectF(w*.2+step*segment,h*.92+font+3,qMax(1.0,segment-3),4),color);
    }
    const double progress=g.progress();
    p.fillRect(QRectF(w*.2,h*.67,w*.6,7),QColor(48,72,109));
    p.fillRect(QRectF(w*.2,h*.67,w*.6*progress,7),amber);
    if (g.recoveryMs() > 0)
        p.fillRect(QRectF(w*.2,h*.67-5,w*.6*g.recoveryMs()/120.0,3),Qt::white);
    const QString reading = !g.last || g.awaitingResume ? QString() :
        QStringLiteral("%1%  •  ").arg(qRound(g.force));
    caption(.70,reading + (!g.last || g.awaitingResume ? QStringLiteral("Czekam na sygnał") :
        g.trial()==Trial::Mine && g.force>=g.hazard() ? QStringLiteral("Czerwona strefa! Zmniejsz nacisk") :
        g.recoveryMs() > 0 ? (g.force < center ? QStringLiteral("Wróć ↑ %1 ms") :
            QStringLiteral("Wróć ↓ %1 ms")).arg(g.recoveryMs()) :
        g.inTarget() ? QStringLiteral("Utrzymaj nacisk") :
        g.force < center ? QStringLiteral("Zwiększ nacisk") : QStringLiteral("Zmniejsz nacisk")),amber,font);
    if (!g.returning()) {
        auto next = g;
        ++next.passed;
        caption(.85,QStringLiteral("Następnie: %1–%2%")
            .arg(next.lowerPercent()).arg(next.upperPercent()),Qt::white,font);
    } else {
        caption(.85,QStringLiteral("Ostatni krok przed grą"),Qt::white,font);
    }
    p.restore();
}
}
