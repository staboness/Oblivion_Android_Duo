#pragma once
#include "oblivion_ui.h"

// Coordinates in the game's XML canvas. The renderer places this canvas
// inside the Android window, which can include bars on either axis.
namespace oblivion_prompt {
using namespace oblivion_ui;
constexpr uint16_t locus = 0xFA6, justify = 0xFD1;
struct Canvas {
    float w, h;
    static Canvas current() {
        float w = M32(0xB06C4C), h = M32(0xB06C50);
        if (!w || !h) return {};
        float scale = w > h ? MF32(0xA68D78) / h : MF32(0xA688A8) / w;
        if (!(scale > 0) || !std::isfinite(scale)) return {};
        return {w * scale, h * scale};
    }
};

struct Box { float left, top, w, h; };

// Use the measured text, not the often much wider clickable background.
// Only inspect direct children: a focused list must not resolve to another row.
inline Box bounds(uint32_t tile, uint32_t root) {
    uint32_t label = 0;
    children(tile, [&](uint32_t child) {
        if (number(child, visible, 2) == 1 || number(child, width) <= 0 ||
                number(child, height) <= 0) return false;
        auto name = read_bs_string(child + 8, 64);
        if (name != "button_text" && name != "button_short_text" &&
                name != "button_xtralong_text" && name != "cont_button_exit_text" && name != "button_no_background_text" &&
                name != "save_game_name") return false;
        label = child;
        return true;
    }, 32);
    if (label) tile = label;
    Box b{number(tile, x), number(tile, y), number(tile, width), number(tile, height)};
    if (label || value(tile, justify)) {
        auto alignment = number(tile, justify);
        if (alignment == 2) b.left -= b.w * .5f;
        if (alignment == 4) b.left -= b.w;
    }
    for (int i = 0; i < 24 && tile != root; ++i) {
        tile = M32(tile + 0x10);
        if (!guest_range(tile, 0x40)) return {};
        if (number(tile, locus) == 2) {
            b.left += number(tile, x);
            b.top += number(tile, y);
        }
    }
    return tile == root ? b : Box{};
}

// Anchor just below the active glyph. The sneak eye can extend lower than
// the hand. Both are children of the reticle, not of the Android window.
inline void reticle_anchor(uint32_t root, float &cx, float &bottom) {
    Canvas canvas = Canvas::current();
    cx = .5f;
    bottom = .52f;
    if (!root || !canvas.w || !canvas.h) return;
    float x0 = number(root, x, canvas.w * .5f), y0 = number(root, y, canvas.h * .5f);
    float edge = y0 + 19;
    for (auto name : {"hudreticle_reticle_activate", "hudreticle_sneak"}) {
        auto tile = find_tile(root, name, 3);
        if (!tile || number(tile, visible, 2) == 1 || number(tile, alpha, 255) <= 0) continue;
        auto box = bounds(tile, root);
        if (box.h > 0) edge = std::max(edge, box.top + box.h);
    }
    if (x0 > 0 && x0 < canvas.w && y0 > 0 && edge < canvas.h) {
        cx = x0 / canvas.w;
        bottom = edge / canvas.h;
    }
}
}
