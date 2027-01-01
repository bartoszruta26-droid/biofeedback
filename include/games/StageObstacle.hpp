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
    const char* warning;
};

inline const Course* courseFor(const char* id)
{
    using T = Trial;
    static constexpr Course courses[] = {
        {"pong","Falochron",47,{T::Lock,T::Slalom,T::Drift},"Prąd pionowy"},
        {"arkanoid","Kryształowa ściana",50,{T::Slalom,T::Mine,T::Drift},"Boczny dryf piłki"},
        {"flappy","Ciernie",19,{T::Pulse,T::Slalom,T::Mine},"Poryw wiatru"},
        {"mario","Zapadnia",36,{T::Pulse,T::Lock,T::Slalom},"Skaczący przeciwnicy"},
        {"sin","Zakłócenia",50,{T::Drift,T::Lock,T::Slalom},"Przyspieszenie fali"},
        {"tan","Urwisko",56,{T::Lock,T::Drift,T::Mine},"Hamowanie fali"},
        {"cotangent","Szczelina",35,{T::Slalom,T::Drift,T::Lock},"Nagły spadek tempa"},
        {"trapezoid","Śluza",49,{T::Lock,T::Slalom,T::Mine},"Szybsze rampy"},
        {"mixed_functions","Zakłócenia radiowe",44,{T::Drift,T::Mine,T::Slalom},"Zmienny rytm toru"},
        {"galaga","Pole asteroid",46,{T::Slalom,T::Drift,T::Mine},"Zakrzywione strzały"},
        {"archer","Podmuch wiatru",59,{T::Lock,T::Mine,T::Drift},"Sprint celu"},
        {"scorched_earth","Ruchomy pancerz",43,{T::Drift,T::Slalom,T::Mine},"Zmienny wiatr"},
        {"car_race","Zwężenie jezdni",50,{T::Slalom,T::Lock,T::Drift},"Zmiana toru aut"},
        {"precision_crane","Kołysanie ładunku",39,{T::Lock,T::Drift,T::Slalom},"Podmuch na ładunek"},
        {"rhythm_force","Echo",30,{T::Pulse,T::Slalom,T::Drift},"Krótsze okno trafienia"},
        {"force_maze","Labirynt laserów",37,{T::Mine,T::Slalom,T::Drift},"Szybszy labirynt"},
        {"balance_tower","Przechył",42,{T::Lock,T::Mine,T::Slalom},"Ruch podstawy celu"},
        {"reaction_force","Fałszywy alarm",33,{T::Pulse,T::Mine,T::Slalom},"Dłuższe oczekiwanie"},
        {"space_docking","Wirujący pierścień",34,{T::Drift,T::Lock,T::Mine},"Dryf orbitalny"},
        {"submarine_pilot","Sieć podwodna",45,{T::Mine,T::Drift,T::Slalom},"Prąd głębinowy"},
        {"memory_force","Zamek kodowy",52,{T::Pulse,T::Lock,T::Slalom},"Szybszy pokaz"}
    };
    for (const auto& course : courses)
        if (id && !std::strcmp(id,course.id)) return &course;
    return nullptr;
}

struct LiveHazard {
    const Course* course = nullptr;
    int level = 0;
    double time = 0.0;

    bool timingGame() const {
        return course && (!std::strcmp(course->id,"reaction_force") ||
                          !std::strcmp(course->id,"rhythm_force"));
    }
    bool visible() const { return course && time >= 3 && time < 7; }
    int tenthsLeft() const {
        if (!visible()) return 0;
        const double end = time < 4.0 ? 4.0 : 7.0;
        return std::max(1, int(std::ceil((end-time)*10 - 1e-9)));
    }
    bool tick(double dt) {
        if (!course) return false;
        const double period = 10.0 - level;
        const bool cue = time < 3 && time + dt >= 3;
        time += dt;
        if (time >= period) time = std::fmod(time,period);
        return cue;
    }
    double power() const {
        if (!visible() || time < 4) return 0;
        const double x = (time-4)/3;
        const double ramp = std::min({1.0, x*6, (1-x)*6});
        const double peak = ramp * (0.8 + level*0.1);
        switch (course->stages[level]) {
        case Trial::Lock: return peak;
        case Trial::Slalom: return peak * std::abs(std::sin(6.28318530718*x));
        case Trial::Pulse: return peak * std::abs(std::sin(9.42477796077*x));
        case Trial::Drift: return peak * x;
        case Trial::Mine: return peak * (1-x);
        }
        return 0;
    }
    double previewPower(double fraction) const {
        auto sample = *this;
        sample.time = 4.0 + 3.0 * fraction;
        return sample.power();
    }
    double current() const {
        const double strength = power();
        return strength ? strength * std::sin((time-4)*2.09439510239) : 0;
    }
};

struct StageObstacle {
    const Course* course;
    int level;
    int passed = 0;
    std::uint64_t last = 0, held = 0, origin = 0, lastInside = 0;
    double force = 0;
    std::uint64_t signalResetAt = 0;
    bool signalResetVisible() const {
        return signalResetAt && !awaitingResume && last >= signalResetAt &&
               last-signalResetAt < 1000000000ULL && !passed && !held;
    }
    bool awaitingResume = false;
    void pause() {
        held = lastInside = 0;
        signalResetAt = 0;
        awaitingResume = true;
    }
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
    int lowerPercent() const { return std::max(0, int(std::ceil(target(last)-radius()))); }
    int upperPercent() const { return std::min(100, int(std::floor(target(last)+radius()))); }
    bool inTarget() const { return last && std::abs(force-target(last)) <= radius(); }
    static constexpr std::uint64_t graceNs = 120000000ULL;
    int recoveryMs() const {
        if (!held || !lastInside || awaitingResume || last == lastInside ||
            last-lastInside >= graceNs) return 0;
        return int((graceNs-(last-lastInside)+999999ULL)/1000000ULL);
    }
    double progress() const { return double(held)/(holdMs()*1e6); }
    bool feed(double value, std::uint64_t ns) {
        if (done() || ns<=last || !std::isfinite(value) || value<0 || value>100) return false;
        const auto previous = last;
        if (awaitingResume && last) {
            // Freeze the moving target during an explicit pause only.
            origin += ns-last;
        } else if (!last || ns-last>=250000000ULL) {
            signalResetAt = (passed || held) ? ns : 0;
            passed=0;
            held=lastInside=0;
            origin=ns;
        }
        awaitingResume=false;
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
        signalResetAt = 0;
        ++passed;
        return done();
    }
};
}
