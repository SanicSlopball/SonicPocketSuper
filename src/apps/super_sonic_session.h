#pragma once
#include <cstdint>

// Frontend-side session controller. It deliberately does not write player flags,
// animation IDs, or palette state; those require verified game-side hooks.
struct SuperSonicSession {
    bool unlocked = false;
    bool active = false;
    unsigned transform_frames = 0;
    unsigned drain_frames = 0;
    uint8_t previous_buttons = 0;

    static constexpr uint8_t JumpMask = 0x30; // NGPC A/B
    static constexpr unsigned TransformFrames = 30; // brief 30-frame transformation hold
    static constexpr unsigned RingDrainFrames = 60;

    // True for exactly TransformFrames emulated frames: the activation frame (counter
    // set by begin_frame) and the next TransformFrames-1 frames. Evaluate it between
    // begin_frame and the emulated frame; end_frame consumes one tick per frame.
    // The renderer and game hooks share this predicate so a deactivated session
    // can never leave transformation visuals active through a stale timer.
    bool transforming() const { return active && transform_frames > 0; }

    void deactivate() {
        active = false;
        transform_frames = 0;
        drain_frames = 0;
    }

    // Called before the emulated frame. airborne and rings are current work-RAM values.
    bool begin_frame(uint8_t buttons, bool airborne, unsigned rings) {
        const bool new_jump = (buttons & JumpMask) && !(previous_buttons & JumpMask);
        previous_buttons = buttons;
        if (!active && unlocked && airborne && rings >= 50 && new_jump) {
            active = true;
            transform_frames = TransformFrames;
            drain_frames = 0;
            return true;
        }
        return false;
    }

    // Called after the emulated frame. Returns true when a ring should be removed.
    bool end_frame(unsigned rings) {
        if (!active) return false;
        if (rings == 0) {
            deactivate();
            return false;
        }
        if (transform_frames) {
            --transform_frames;
            return false;
        }
        if (++drain_frames >= RingDrainFrames) {
            drain_frames = 0;
            return true;
        }
        return false;
    }
};
