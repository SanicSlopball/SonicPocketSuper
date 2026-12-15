#include "super_sonic_session.h"
#include <cassert>
#include <cstdint>

int main() {
    SuperSonicSession s;
    // Locked session cannot activate.
    assert(!s.begin_frame(0x10, true, 80));
    assert(!s.active);

    // Unlock + grounded press is not enough.
    s.unlocked = true;
    assert(!s.begin_frame(0x10, false, 80));
    assert(!s.begin_frame(0x00, true, 80));
    // A new press with 49 rings is insufficient; exactly 50 is sufficient.
    assert(!s.begin_frame(0x00, true, 49));
    assert(!s.begin_frame(0x10, true, 49));
    assert(!s.begin_frame(0x00, true, 49));
    assert(!s.begin_frame(0x10, true, 49));
    // Release after the rejected 49-ring press, then test the 50-ring boundary.
    assert(!s.begin_frame(0x00, true, 50));
    // A new press while airborne with >=50 rings activates exactly once.
    assert(s.begin_frame(0x10, true, 50));
    assert(!s.begin_frame(0x10, true, 50)); // held key is not a second press
    assert(s.active && s.transform_frames == 30);
    assert(s.transforming());
    // The hang is exactly 30 emulated frames: the activation frame (already
    // counted by begin_frame) plus 29 more. transforming() is sampled between
    // begin_frame and the emulated frame, so count the true samples.
    int hang_frames = 0;
    for (int frame = 0; frame < 40; ++frame) {
        if (frame > 0) s.begin_frame(0x00, true, 50);
        if (s.transforming()) ++hang_frames;
        assert(!s.end_frame(50)); // no ring drain during the hang
    }
    assert(hang_frames == 30);
    assert(s.transform_frames == 0 && s.active);
    assert(!s.transforming());
    // Ring drain only counts frames after the hang; 40 frames were stepped above
    // (30 hang + 10 post-hang), so 50 more complete the first 60-frame interval.
    for (int i = 0; i < 49; ++i) assert(!s.end_frame(50));
    assert(s.end_frame(50));
    // The next ring interval is independent and must also be exactly 60 frames.
    for (int i = 0; i < 59; ++i) assert(!s.end_frame(50));
    assert(s.end_frame(50));
    assert(s.active && s.drain_frames == 0);
    // At zero rings the form terminates immediately.
    assert(!s.end_frame(0));
    assert(!s.active);
    assert(s.unlocked); // Ending Super must not revoke the session-only unlock.
    // Zero rings also cancels a transformation in progress.
    s.active = true;
    s.transform_frames = 30;
    assert(!s.end_frame(0));
    assert(!s.active && s.transform_frames == 0);
    // Rendering must use this authoritative state: a mid-transform deactivation
    // must never leave the transformation sprite visible after death/reversion.
    assert(!s.transforming());
    s.active = true; s.transform_frames = 30; s.drain_frames = 23;
    s.deactivate();
    assert(!s.active && s.transform_frames == 0 && s.drain_frames == 0);
    return 0;
}
