#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <string>

namespace oblivion_pad {
enum Setting { Horizontal, Vertical, DeadZone, Invert, Run, Count };

struct Profile {
    std::array<int, Count> values{100, 100, 15, 0, 65};
    static constexpr int minimum[Count] = {10, 10, 0, 0, 40};
    static constexpr int maximum[Count] = {300, 300, 40, 1, 100};

    void adjust(unsigned i, int direction) {
        if (i == Invert) values[i] ^= 1;
        else values[i] = std::clamp(values[i] + direction * (i == DeadZone ? 1 : 5),
                                    minimum[i], maximum[i]);
    }

    static Profile load(const std::string &path) {
        Profile result;
        FILE *file = std::fopen(path.c_str(), "r");
        if (!file) return result;
        bool valid = true;
        for (int i = 0; i < Count; ++i) {
            int &v = result.values[i];
            if (std::fscanf(file, "%4d", &v) != 1 || v < minimum[i] || v > maximum[i]) {
                valid = false;
                break;
            }
        }
        std::fclose(file);
        return valid ? result : Profile{};
    }

    bool save(const std::string &path) const {
        std::string temp = path + ".tmp";
        FILE *file = std::fopen(temp.c_str(), "w");
        if (!file) return false;
        bool ok = std::fprintf(file, "%d %d %d %d %d\n", values[Horizontal], values[Vertical],
                               values[DeadZone], values[Invert], values[Run]) > 0;
        if (std::fclose(file) == 0 && ok && std::rename(temp.c_str(), path.c_str()) == 0) return true;
        std::remove(temp.c_str());
        return false;
    }
};

inline std::string profile_path() { return std::string(g_save_dir) + "/gamepad.cfg"; }
inline Profile &profile() {
    static Profile active = Profile::load(profile_path());
    return active;
}

// Fractional motion stays in angular units. Only the stick contribution is
// converted to the counts the PC camera expects at its current mouse gain.
struct Look {
    float remainder[2]{};
    int delta[2]{};

    void update(const Profile &cfg, float x, float y, float dt, float mouse, bool inverted) {
        float magnitude = std::hypot(x, y), dead = cfg.values[DeadZone] * .01f;
        if (magnitude <= dead || !std::isfinite(mouse) || mouse <= 0.f) {
            *this = {};
            return;
        }
        float value = std::min(1.f, (magnitude - dead) / (1.f - dead));
        float scale = value * value * 1.8f * dt / magnitude;
        if (inverted != bool(cfg.values[Invert])) y = -y;
        float gain = std::max(mouse, .00001f);
        for (int i = 0; i < 2; ++i) {
            remainder[i] += (i == 0 ? x : y) * scale * cfg.values[i] * .01f;
            delta[i] = int(remainder[i] / gain);
            remainder[i] -= delta[i] * gain;
        }
    }
};
}
