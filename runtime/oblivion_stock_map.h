#pragma once
#include "oblivion_journal_data.h"
#include "oblivion_prompt_layout.h"

namespace oblivion_journal {
// Only for the original journal on the primary display. SDL samples a
// gesture, then the guest thread applies it once, after checking ownership.
struct StockMapTouch {
    enum Phase { Down, Move, Up };
    uint32_t root = 0, surface = 0;
    int page = 0;
    int64_t finger = 0;
    float start_x = 0, start_y = 0, last_x = 0, last_y = 0;
    float origin_x = 0, origin_y = 0;
    bool dragged = false, released = false, changed = false;

    struct Geometry {
        uint32_t surface = 0, pins = 0;
        oblivion_prompt::Box clip{};
        bool contains(float x, float y) const {
            return x >= clip.left && x < clip.left + clip.w &&
                   y >= clip.top && y < clip.top + clip.h;
        }
    };

    static Geometry geometry(const MenuState &state) {
        using namespace oblivion_ui;
        if (state.section != Map || state.modal || M8(0xB33415) ||
                (state.page != 1 && state.page != 2) || !guest_range(state.menu, 0x6C)) return {};
        bool world = state.page == 2;
        auto map = M32(state.menu + (world ? 0x58 : 0x64));
        if (!guest_range(map, 0x40)) return {};
        // World pans its image. Local pans the parent containing both the
        // terrain tiles and the door markers. Each has a native clipping rect.
        auto pan = world ? map : M32(map + 0x10);
        if (!guest_range(pan, 0x40) || tile_id(pan) != (world ? 41 : 46)) return {};
        auto window = M32(pan + 0x10);
        if (!guest_range(window, 0x40) || number(pan, visible, 2) != 2) return {};
        return {pan, world ? map : M32(state.menu + 0x68),
                oblivion_prompt::bounds(window, state.root)};
    }

    bool sample(Phase phase, int64_t id, float u, float v, const MenuState &state) {
        using namespace oblivion_ui;
        auto canvas = oblivion_prompt::Canvas::current();
        if (!(canvas.w > 0 && canvas.h > 0 && std::isfinite(u) && std::isfinite(v))) {
            *this = {};
            return false;
        }
        float px = u * canvas.w, py = v * canvas.h;
        if (phase == Down) {
            if (root && !released && id != finger) return true;
            *this = {};
            auto g = geometry(state);
            if (!g.surface || !g.contains(px, py)) return false;
            finger = id;
            root = state.root;
            page = state.page;
            surface = g.surface;
            start_x = last_x = px;
            start_y = last_y = py;
            origin_x = number(surface, user + 12, number(surface, user + 10));
            origin_y = number(surface, user + 13, number(surface, user + 11));
            return true;
        }
        if (!root || released || id != finger) return false;
        if (state.root != root || state.modal || page != state.page) { *this = {}; return true; }
        last_x = px;
        last_y = py;
        dragged |= std::hypot(px - start_x, py - start_y) > canvas.h * .012f;
        released = phase == Up;
        changed = true;
        return true;
    }

    static void center(CPU *cpu, uint32_t tile, unsigned axis, float pos, float extent, float window) {
        using namespace oblivion_ui;
        if (window <= 0 || extent <= window || !std::isfinite(pos) || !value(tile, user + axis)) return;
        float next = std::clamp(pos, window * .5f, extent - window * .5f);
        if (number(tile, user + axis) == next) return;
        uint32_t args[] = {user + axis, 0};
        std::memcpy(&args[1], &next, sizeof(next));
        call(cpu, 0x58CEB0, tile, 2, args); // Tile::UpdateFloat propagates XML dependencies.
    }

    void apply(CPU *cpu, const MenuState &state) {
        using namespace oblivion_ui;
        if (!root) return;
        auto g = geometry(state);
        if (state.root != root || page != state.page || surface != g.surface) { *this = {}; return; }
        if (!changed) return;
        changed = false;
        if (dragged) {
            // The local layout's XML adds the center. The world image subtracts it.
            float sign = page == 1 ? 1.f : -1.f;
            center(cpu, surface, 10, origin_x + sign * (last_x - start_x), number(surface, width), g.clip.w);
            center(cpu, surface, 11, origin_y + sign * (last_y - start_y), number(surface, height), g.clip.h);
        } else if (released && g.contains(last_x, last_y)) {
            constexpr uint16_t clickable = 0xFC9;
            uint32_t best = 0;
            float radius = oblivion_prompt::Canvas::current().h * .029f;
            children(g.pins, [&](uint32_t pin) {
                if (tile_id(pin) != (page == 2 ? 43 : 49) || number(pin, clickable) != 2 ||
                        number(pin, visible, 2) != 2 || number(pin, user, 2) == 1 ||
                        number(pin, user + 5) >= 90) return false;
                auto b = oblivion_prompt::bounds(pin, root);
                if (b.w <= 0 || b.h <= 0) return false;
                float px = b.left + b.w * .5f, py = b.top + b.h * .5f;
                float distance = std::hypot(last_x - px, last_y - py);
                if (g.contains(px, py) && distance < radius) { radius = distance; best = pin; }
                return false;
            });
            // A normal native click retains all of Oblivion's travel checks.
            if (best) call_tile(cpu, state.menu, best, 3);
        }
        if (released) *this = {};
    }
};
}
