#pragma once
#include "games/GameCatalog.hpp"
#include <QPainter>
#include <cmath>

namespace games {
struct Mission {
    const char* id;
    const char* title;
    const char* action;
    int low, high, holdMs, points;
    int restLow = 0, restHigh = 15;
    int rank(int best) const {
        return best >= 6*points ? 3 : best >= 3*points ? 2 : best >= points ? 1 : 0;
    }
    int goal(int best) const {
        return points * (best < points ? 1 : best < 3*points ? 3 : 6);
    }
};

inline const Mission* missionFor(const QString& name)
{
    static const Mission missions[] = {
        {"pong","Linia obrony","Ustaw paletkę w połowie wysokości",43,57,450,10},
        {"arkanoid","Przełamanie","Przesuń paletkę pod środek planszy",44,56,400,30},
        {"flappy","Lot między koronami","Wykonaj krótki impuls skrzydłami",13,38,70,10,0,8},
        {"mario","Skok nad doliną","Naładuj skok",32,58,420,50},
        {"sin","Łagodna fala","Utrzymaj kursor w środkowym pasie",42,58,500,15},
        {"tan","Strome podejście","Ustaw kursor powyżej środka",58,72,320,12},
        {"cotangent","Zmiana kierunku","Ustaw kursor poniżej środka",27,40,340,12},
        {"trapezoid","Płaskowyż","Utrzymaj stały poziom na półce",48,60,700,15},
        {"mixed_functions","Sztafeta fal","Utrzymaj wąskie pasmo",45,55,550,15},
        {"galaga","Patrol orbitalny","Ustaw statek na środku",42,58,400,40},
        {"archer","Celne oko","Przećwicz stabilne celowanie",52,68,600,20},
        {"scorched_earth","Bateria na wzgórzu","Ustabilizuj kąt działa",35,50,650,25},
        {"car_race","Trzy pasy","Wróć na środkowy pas",44,56,380,20},
        {"precision_crane","Port przeładunkowy","Przesuń wózek bez chwytania",32,52,450,100},
        {"rhythm_force","Puls","Wykonaj krótki impuls",22,50,100,100},
        {"force_maze","Kryształowy tunel","Wychyl kulę poza strefę neutralną",35,47,300,100,10,30},
        {"balance_tower","Fundament","Przećwicz przesunięcie klocka",38,55,350,100,10,30},
        {"reaction_force","Szybki start","Po sygnale wykonaj impuls",24,48,100,100},
        {"space_docking","Ostatnie metry","Przećwicz korektę położenia",25,42,350,100},
        {"submarine_pilot","Podwodny szlak","Ustaw głębokość w połowie toru",43,57,500,100},
        {"memory_force","Kod sygnału","Utrzymaj średni nacisk przez 0,7 s",45,60,700,200}
    };
    const auto id = canonicalGameId(name);
    for (const auto& mission : missions)
        if (id == QLatin1String(mission.id)) return &mission;
    return nullptr;
}

// Three separate, continuously sampled gestures. No game physics during rehearsal.
struct Rehearsal {
    const Mission* mission = nullptr;
    int step = 0;
    quint64 since = 0, last = 0, lastInside = 0;
    double force = 0, fraction = 0;
    int low() const { return step == 1 ? mission->low : mission->restLow; }
    int high() const { return step == 1 ? mission->high : mission->restHigh; }
    int duration() const { return step == 1 ? mission->holdMs : 180; }
    bool feed(double value, quint64 ns) {
        if (!mission || step >= 3 || !ns || ns <= last || !std::isfinite(value)) return false;
        if (last && ns-last >= 250000000ULL) since = 0;
        const auto previous = last;
        last = ns;
        force = qBound(0.0, value, 100.0);
        if (force < low() || force > high()) {
            // Brief sensor jitter freezes progress. Never count time outside the band.
            if (!since || force < low()-2 || force > high()+2 || ns-lastInside > 120000000ULL) {
                since = 0;
                fraction = 0;
            }
            return false;
        }
        if (!since) since = ns;
        else if (previous != lastInside) {
            if (ns-lastInside > 120000000ULL) since = ns;
            else since += ns-lastInside;
        }
        lastInside = ns;
        fraction = qMin(1.0, double(ns-since)/(duration()*1e6));
        if (fraction < 1) return false;
        ++step;
        since = 0;
        fraction = 0;
        return true;
    }
};
}
