#pragma once
#include "oblivion_ui.h"
#include <algorithm>
#include <cmath>

namespace oblivion_journal {
// Anchor to the native marker after terrain capture. The game uses 512 map
// units per 4096 world units, rotates interiors by -north and flips screen Y.
// Never extrapolate across a boundary where the native grid recenters.
struct LocalMotion {
    struct Point { float x, y; };
    uint32_t root = 0, cell = 0, captured = 0, moved = 0, sent = 0;
    float cosine = 1, sine = 0, offset = 0;
    Point origin{}, last{}, pin{}, extent{};
    bool pending = false, ready = false;

    Point rotate(float x, float y) const {
        return {x * cosine + y * sine, y * cosine - x * sine};
    }

    void capture(uint32_t now, uint32_t menu_root, uint32_t player_cell, float x, float y) {
        using namespace oblivion_ui;
        *this = {};
        if (!menu_root || !guest_range(player_cell, 0x30) || !std::isfinite(x) || !std::isfinite(y)) return;
        if (M8(player_cell + 0x24) & 1) {
            offset = 2048;
            // ExtraNorthRotation in the same cell extra list used by the game.
            uint32_t node = M32(player_cell + 0x2C);
            for (int i = 0; i < 256 && guest_range(node, 16); ++i, node = M32(node + 8)) {
                if (M8(node + 4) != 0x4C) continue;
                float north = MF32(node + 12);
                if (!std::isfinite(north)) return;
                cosine = std::cos(north);
                sine = std::sin(north);
                break;
            }
        }
        root = menu_root;
        cell = player_cell;
        captured = moved = sent = now;
        origin = last = rotate(x, y);
        pending = true;
    }

    void anchor(float x, float y, float width, float height) {
        pin = {x, y};
        extent = {width * 8, height * 8};
        ready = width > 1 && height > 1;
    }

    bool matches(uint32_t menu_root, uint32_t player_cell) const {
        return root && root == menu_root && cell == player_cell;
    }

    bool crossed(Point point) const {
        auto tile = [&](float v) { return std::floor((std::nearbyint(v) - offset) / 4096); };
        return tile(point.x) != tile(origin.x) || tile(point.y) != tile(origin.y);
    }

    bool refresh(uint32_t now, Point point) {
        if (crossed(point)) return true;
        if (point.x != last.x || point.y != last.y) {
            last = point;
            moved = now;
        }
        // Coalesce fog and objective updates at rest instead of forcing
        // repeated native menu construction and GPU readback while running.
        return now - moved >= 450 && now - captured >= 5000;
    }

    bool player_position(uint32_t player, Point &result) const {
        if (!ready || !oblivion_ui::guest_range(player, 0x44) || M32(player + 0x40) != cell) return false;
        Point current = rotate(MF32(player + 0x2C), MF32(player + 0x30));
        if (!std::isfinite(current.x) || !std::isfinite(current.y) || crossed(current)) return false;
        result = project(current);
        return true;
    }

    Point project(Point point) const {
        return {std::clamp(pin.x + (point.x - origin.x) / extent.x, 0.f, 1.f),
                std::clamp(pin.y - (point.y - origin.y) / extent.y, 0.f, 1.f)};
    }
};
}
