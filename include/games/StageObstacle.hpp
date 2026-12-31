#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace games {
enum class Trial { Lock, Slalom, Pulse, Drift, Mine };
struct Course {
    const char* id;
    const char* obstacle;
    int center;
    Trial stages[3];
};

inline const Course* courseFor(const char* id)
{
    using T = Trial;
    static constexpr Course courses[] = {
        {"pong","Falochron",47,{T::Lock,T::Slalom,T::Drift}},
        {"arkanoid","Kryształowa ściana",50,{T::Slalom,T::Mine,T::Drift}},
        {"flappy","Ciernie",19,{T::Pulse,T::Slalom,T::Mine}},
        {"mario","Zapadnia",36,{T::Pulse,T::Lock,T::Slalom}},
        {"sin","Zakłócenia",50,{T::Drift,T::Lock,T::Slalom}},
        {"tan","Urwisko",56,{T::Lock,T::Drift,T::Mine}},
        {"cotangent","Szczelina",35,{T::Slalom,T::Drift,T::Lock}},
        {"trapezoid","Śluza",49,{T::Lock,T::Slalom,T::Mine}},
        {"mixed_functions","Zakłócenia radiowe",44,{T::Drift,T::Mine,T::Slalom}},
        {"galaga","Pole asteroid",46,{T::Slalom,T::Drift,T::Mine}},
        {"archer","Podmuch wiatru",59,{T::Lock,T::Mine,T::Drift}},
        {"scorched_earth","Ruchomy pancerz",43,{T::Drift,T::Slalom,T::Mine}},
        {"car_race","Zwężenie jezdni",50,{T::Slalom,T::Lock,T::Drift}},
        {"precision_crane","Kołysanie ładunku",39,{T::Lock,T::Drift,T::Slalom}},
        {"rhythm_force","Echo",30,{T::Pulse,T::Slalom,T::Drift}},
        {"force_maze","Labirynt laserów",37,{T::Mine,T::Slalom,T::Drift}},
        {"balance_tower","Przechył",42,{T::Lock,T::Mine,T::Slalom}},
        {"reaction_force","Fałszywy alarm",33,{T::Pulse,T::Mine,T::Slalom}},
        {"space_docking","Wirujący pierścień",34,{T::Drift,T::Lock,T::Mine}},
        {"submarine_pilot","Sieć podwodna",45,{T::Mine,T::Drift,T::Slalom}}
    };
    for (const auto& course : courses)
        if (id && !std::strcmp(id,course.id)) return &course;
    return nullptr;
}

struct StageObstacle {
    const Course* course;
    int level;
    int passed = 0;
    std::uint64_t last = 0, held = 0, origin = 0, lastInside = 0;
    double force = 0;
    Trial trial() const { return course->stages[level]; }
    int steps() const {
        if (trial()==Trial::Pulse) return 2*(level+1)+1;
        if (trial()==Trial::Slalom) return 2+level;
        return trial()==Trial::Mine ? 2 : 1;
    }
    bool returning() const { return passed == steps(); }
    int count() const { return steps()+1; }
    bool done() const { return passed >= count(); }
    int holdMs() const {
        if (returning()) return 160;
        switch(trial()) {
        case Trial::Pulse: return 60;
        case Trial::Slalom: return 80;
        case Trial::Mine: return 120;
        case Trial::Lock: return 240+level*80;
        case Trial::Drift: return 180+level*50;
        }
        return 0;
    }
    double target(std::uint64_t now) const {
        if (returning()) return (!std::strcmp(course->id,"force_maze") ||
            !std::strcmp(course->id,"balance_tower")) ? 20 : 5;
        double base = course->center;
        if (trial()==Trial::Slalom) return base+(passed%2 ? 14 : -14);
        if (trial()==Trial::Pulse && passed%2==0) return 5;
        if (trial()==Trial::Mine) return base + (passed ? -9 : 9);
        if (trial()==Trial::Drift && origin && now>=origin)
            return base+12*std::sin((now-origin)*1e-9*(1.1+level*.3));
        return base;
    }
    double radius() const { return returning() || (trial()==Trial::Pulse && passed%2==0) ? 5 : 8-level; }
    double hazard() const { return course->center+21; }
    bool inTarget() const { return last && std::abs(force-target(last)) <= radius(); }
    double progress() const { return double(held)/(holdMs()*1e6); }
    bool feed(double value, std::uint64_t ns) {
        if (done() || ns<=last || !std::isfinite(value) || value<0 || value>100) return false;
        constexpr std::uint64_t graceNs = 120000000ULL;
        const auto previous = last;
        if (!last || ns-last>=250000000ULL) {
            passed=0;
            held=lastInside=0;
            origin=ns;
        }
        last=ns;
        force=value;
        if (trial()==Trial::Mine && force>=hazard()) {
            passed=0;
            held=lastInside=0;
            return false;
        }
        // Freeze the timer across a small excursion. Never credit the gap.
        if (!inTarget()) {
            if (std::abs(force-target(ns)) > radius()+2 || ns-lastInside > graceNs)
                held=lastInside=0;
            return false;
        }
        if (lastInside && lastInside==previous) held+=ns-previous;
        else if (ns-lastInside > graceNs) held=0;
        lastInside=ns;
        if (held < std::uint64_t(holdMs())*1000000ULL) return false;
        held=lastInside=0;
        ++passed;
        return done();
    }
};
}
