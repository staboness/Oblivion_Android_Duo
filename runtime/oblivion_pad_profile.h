#pragma once
#include "oblivion_pad_bindings.h"
#include <cmath>
#include <cstdio>
#include <string>

namespace oblivion_pad {
// The PC Controls slider maps 0..100 to fMouseSensitivity in [Controls].
// Keep the original float until the player actually changes the slider.
constexpr uint32_t mouse_gain = 0xB14EE8;
inline int sensitivity_percent(float gain) {
    if (!std::isfinite(gain)) gain = .002f;
    return int(std::lround((std::clamp(gain, .0005f, .01f) - .0005f) * 100.f / .0095f));
}
inline float sensitivity_gain(int percent) {
    return .0005f + std::clamp(percent, 0, 100) * .0095f / 100.f;
}

enum Setting { Sensitivity, Vertical, DeadZone, Invert, Run, Count };
struct Profile {
    // Sensitivity is sampled from the game on open. The file only owns
    // stick-specific settings and the world action bindings.
    std::array<int, Count> values{0, 100, 15, 0, 65};
    static constexpr int minimum[Count] = {0, 10, 0, 0, 40};
    static constexpr int maximum[Count] = {100, 300, 40, 1, 100};
    Bindings bindings;

    void adjust(unsigned i, int direction) {
        if (i == Invert) values[i] ^= 1;
        else if (i < Count) values[i] = std::clamp(
                values[i] + direction * (i == DeadZone || i == Sensitivity ? 1 : 5),
                minimum[i], maximum[i]);
    }

    bool read(FILE *file) {
        int first = std::fgetc(file);
        if (first == EOF) return false;
        std::ungetc(first, file);
        bool legacy = first != 'v';
        int horizontal = 0;
        if (legacy) {
            if (std::fscanf(file, "%4d", &horizontal) != 1 || horizontal < 10 || horizontal > 300)
                return false;
        } else {
            int version = 0;
            if (std::fscanf(file, "v%3d", &version) != 1 || version != 2) return false;
        }
        for (int i = Vertical; i < Count; ++i) {
            if (std::fscanf(file, "%4d", &values[i]) != 1 ||
                    values[i] < minimum[i] || values[i] > maximum[i]) return false;
        }
        if (legacy) {
            // Preserve the vertical/horizontal ratio of old five-value profiles.
            values[Vertical] = std::clamp((values[Vertical]*100 + horizontal/2) / horizontal,
                                          minimum[Vertical], maximum[Vertical]);
            return true;
        }
        unsigned used = 0;
        for (auto &button : bindings.buttons) {
            unsigned slot;
            if (std::fscanf(file, "%4u", &slot) != 1 || slot >= ButtonCount ||
                    (used & (1u << slot))) return false;
            used |= 1u << slot;
            button = uint8_t(slot);
        }
        return true;
    }

    static Profile load(const std::string &path) {
        Profile result;
        FILE *file = std::fopen(path.c_str(), "r");
        if (!file) return result;
        bool valid = result.read(file);
        std::fclose(file);
        return valid ? result : Profile{};
    }

    bool write(const std::string &temp) const {
        FILE *file = std::fopen(temp.c_str(), "w");
        if (!file) return false;
        bool ok = std::fprintf(file, "v2 %d %d %d %d\n", values[Vertical], values[DeadZone],
                               values[Invert], values[Run]) > 0;
        for (auto button : bindings.buttons)
            ok = ok && std::fprintf(file, "%u ", unsigned(button)) > 0;
        ok = ok && std::fputc('\n', file) != EOF;
        if (std::fclose(file) == 0 && ok) return true;
        std::remove(temp.c_str());
        return false;
    }
};

inline std::string profile_path() { return std::string(g_save_dir) + "/gamepad.cfg"; }
inline Profile &profile() {
    static Profile active = Profile::load(profile_path());
    return active;
}

// The game applies fMouseSensitivity to relative counts on both axes.
// At the original 0.002 default, full deflection still gives 1.8 rad/s.
struct Look {
    float remainder[2]{};
    int delta[2]{};

    void update(const Profile &cfg, float x, float y, float dt, bool inverted) {
        float magnitude = std::hypot(x, y), dead = cfg.values[DeadZone] * .01f;
        if (magnitude <= dead) {
            *this = {};
            return;
        }
        float value = std::min(1.f, (magnitude - dead) / (1.f - dead));
        float scale = value * value * 900.f * dt / magnitude;
        if (inverted != bool(cfg.values[Invert])) y = -y;
        remainder[0] += x * scale;
        remainder[1] += y * scale * cfg.values[Vertical] * .01f;
        for (int i = 0; i < 2; ++i) {
            delta[i] = int(remainder[i]);
            remainder[i] -= delta[i];
        }
    }
};
}
