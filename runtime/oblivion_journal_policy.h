#pragma once

// A session has exactly one effective mode. Off means the original game
// owns all input and rendering (including when the second display is lost).
namespace journal_policy {
enum class Mode { Off, Live, LiveNoNative, Paused };

constexpr Mode resolve(bool active, bool pause, bool disable_native) {
    return !active ? Mode::Off : pause ? Mode::Paused
        : disable_native ? Mode::LiveNoNative : Mode::Live;
}

void configure(bool active, bool pause, bool disable_native);
Mode mode();
inline bool active() { return mode() != Mode::Off; }
inline bool paused() { return mode() == Mode::Paused; }
}
