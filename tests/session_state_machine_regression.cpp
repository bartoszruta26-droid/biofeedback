#include "training/SessionStateMachine.hpp"
#ifdef NDEBUG
#undef NDEBUG // Keep regression assertions active in Release.
#endif
#include <cassert>
#include <initializer_list>
using biofeedback::training::SessionState;
using biofeedback::training::SessionStateMachine;
using biofeedback::training::RestTarget;
int main() {
    SessionStateMachine machine;
    assert(machine.state() == SessionState::Idle && machine.canStart());
    assert(!machine.pause() && !machine.resume() && !machine.beginRest());
    assert(machine.start() && machine.state() == SessionState::Active);
    assert(!machine.start());
    assert(machine.pause() && machine.state() == SessionState::Paused);
    assert(!machine.pause() && machine.resume() && machine.state() == SessionState::Active);

    // Invalid rest targets must leave all observable session state unchanged.
    for (const int invalid : {-1, 2, 99}) {
        const auto state = machine.state();
        const auto resume = machine.resumeState();
        const auto target = machine.restTarget();
        assert(!machine.beginRest(static_cast<RestTarget>(invalid)));
        assert(machine.state() == state);
        assert(machine.resumeState() == resume);
        assert(machine.restTarget() == target);
    }

    // Rest between sets preserves its target while paused and after recovery.
    assert(machine.beginRest(RestTarget::NextSeries));
    assert(machine.resting() && machine.restTarget() == RestTarget::NextSeries);
    assert(machine.pause() && machine.paused() && machine.resting());
    assert(machine.resume() && machine.state() == SessionState::Resting);
    assert(machine.endRest() && machine.state() == SessionState::Active);
    assert(machine.restTarget() == RestTarget::NextSeries);

    // Rest between exercises has a different continuation target.
    assert(machine.beginRest(RestTarget::NextExercise));
    assert(machine.restTarget() == RestTarget::NextExercise);
    SessionStateMachine recovered;
    assert(recovered.restore(SessionState::Paused, SessionState::Resting, RestTarget::NextExercise));
    assert(recovered.running() && recovered.paused() && recovered.resting());
    assert(recovered.restTarget() == RestTarget::NextExercise);
    assert(recovered.resume() && recovered.state() == SessionState::Resting);
    assert(recovered.endRest() && recovered.state() == SessionState::Active);
    assert(recovered.restTarget() == RestTarget::NextSeries);

    // Persist the actual getters after resuming rest, then restore and repeat.
    assert(machine.pause() && machine.resume());
    SessionStateMachine roundTrip;
    assert(roundTrip.restore(machine.state(), machine.resumeState(), machine.restTarget()));
    assert(roundTrip.state() == SessionState::Resting);
    assert(roundTrip.restTarget() == RestTarget::NextExercise);
    assert(roundTrip.endRest() && roundTrip.state() == SessionState::Active);
    assert(roundTrip.beginRest(RestTarget::NextSeries));
    assert(roundTrip.pause() && roundTrip.resume());
    assert(recovered.restore(roundTrip.state(), roundTrip.resumeState(), roundTrip.restTarget()));
    assert(recovered.state() == SessionState::Resting);
    assert(recovered.restTarget() == RestTarget::NextSeries);
    assert(recovered.endRest());

    // Ending a recovered paused break must clear both continuation fields.
    for (const bool completed : {false, true}) {
        SessionStateMachine terminal;
        assert(terminal.restore(SessionState::Paused, SessionState::Resting, RestTarget::NextExercise));
        assert(completed ? terminal.complete() : terminal.interrupt());
        assert(terminal.state() == (completed ? SessionState::Completed : SessionState::Interrupted));
        assert(!terminal.running() && !terminal.paused() && !terminal.resting());
        assert(terminal.resumeState() == SessionState::Active);
        assert(terminal.restTarget() == RestTarget::NextSeries);
        assert(!terminal.resume());
        assert(terminal.start());
        assert(terminal.state() == SessionState::Active && !terminal.resting());
    }

    assert(machine.interrupt() && machine.state() == SessionState::Interrupted && machine.canStart());
    assert(!machine.interrupt() && !machine.complete());
    assert(machine.start() && machine.complete());
    assert(machine.state() == SessionState::Completed && machine.canStart());

    // Invalid enum values and incompatible restoration are rejected.
    assert(!recovered.restore(SessionState::Paused, SessionState::Completed));
    assert(!recovered.restore(static_cast<SessionState>(99), SessionState::Active));
    assert(!recovered.restore(SessionState::Paused, SessionState::Active,
                              static_cast<RestTarget>(99)));
    // A rejected checkpoint must not disturb a previously restored paused rest.
    SessionStateMachine checkpoint;
    assert(checkpoint.restore(SessionState::Paused, SessionState::Resting, RestTarget::NextExercise));
    const auto assertPausedRestUnchanged = [&checkpoint] {
        assert(checkpoint.state() == SessionState::Paused);
        assert(checkpoint.resumeState() == SessionState::Resting);
        assert(checkpoint.restTarget() == RestTarget::NextExercise);
    };
    assert(!checkpoint.restore(SessionState::Resting, SessionState::Resting, RestTarget::NextSeries));
    assertPausedRestUnchanged();
    assert(!checkpoint.restore(SessionState::Active, SessionState::Active, static_cast<RestTarget>(99)));
    assertPausedRestUnchanged();

    // Stale controls must not consume or replace a restored, paused rest.
    assert(!checkpoint.endRest());
    assertPausedRestUnchanged();
    assert(!checkpoint.beginRest(RestTarget::NextSeries));
    assertPausedRestUnchanged();
    assert(!checkpoint.start());
    assertPausedRestUnchanged();
    assert(checkpoint.resume() && checkpoint.state() == SessionState::Resting);
    assert(checkpoint.restTarget() == RestTarget::NextExercise);

    // Older terminal checkpoints can still carry pause/rest continuation fields.
    // They must not be inherited by a new synthetic session after recovery.
    for (const auto former : {SessionState::Completed, SessionState::Interrupted}) {
        SessionStateMachine archived;
        assert(archived.restore(former, SessionState::Resting, RestTarget::NextExercise));
        assert(archived.state() == former);
        assert(!archived.resume() && !archived.endRest());
        assert(archived.canStart() && archived.start());
        assert(archived.state() == SessionState::Active);
        assert(archived.resumeState() == SessionState::Active);
        assert(archived.restTarget() == RestTarget::NextSeries);
        assert(!archived.resting() && !archived.paused());
        assert(archived.pause() && archived.resume());
        assert(archived.state() == SessionState::Active);
    }
    return 0;
}
