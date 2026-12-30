#pragma once
#include "oblivion_service_menus.h"

namespace oblivion_menu {
// Positions are fractions of the fitted viewport, including for non-16:9
// canvases. Use a negative X for a dimmed current-side shoulder label.
inline Hints anchors(const Controls &ui) {
    Hints hints{};
    auto [w, h] = oblivion_prompt::Canvas::current();
    if (!w || !h) return hints;
    float radius = h * .022f, gap = h * .008f;
    for (unsigned i = 0; i < SlotCount; ++i) {
        auto tile = ui.labels[i] ? ui.labels[i] : ui.buttons[i];
        bool shoulder = i == LeftShoulder || i == RightShoulder;
        bool current = !ui.buttons[i];
        if (!tile || (current && (!shoulder || ui.scroll))) continue;
        auto at = hint_index(i);
        if (i == Accept && ui.lock.panel) {
            hints[at] = ui.lock.pin_x / w;
            hints[at+1] = ui.lock.pin_y / h;
            continue;
        }
        if (i == Accept && ui.wheel.tile) {
            hints[at] = ui.wheel.x / w;
            hints[at+1] = ui.wheel.y / h;
            continue;
        }
        auto [px, py, tw, th] = oblivion_prompt::bounds(tile, ui.root);
        if (tw <= 0 || th <= 0) continue;
        float half = shoulder ? radius * 1.65f : radius;
        float before = px - half - gap, after = px + tw + half + gap;
        float cx = before, cy = py + th * .5f;
        bool right = i == Cancel || i == RightShoulder || i == Other;
        if (ui.scroll && shoulder) {
            cy = py + (i == LeftShoulder ? radius : th - radius);
            if (after <= w - half) cx = after;
        } else if (ui.horizontal || (i == Accept && (tile == ui.buttons[Extra] ||
                   (ui.root == oblivion_ui::menu_tile(dialogue) && !ui.labels[Accept] && tw <= 65)))) {
            cx = px + tw * .5f;
            cy = py - radius - gap;
        } else if ((right && after <= w - half) || before < half) {
            cx = after;
        }
        // Wide list entries can touch both sides of the safe area.
        if (cx < half || cx > w - half) {
            if (px >= w || px + tw <= 0) continue;
            cx = right ? w - half - gap : half + gap;
        }
        if (cy < radius || cy > h - radius) continue;
        hints[at] = (current ? -cx : cx) / w;
        hints[at+1] = cy / h;
    }
    return hints;
}
}
