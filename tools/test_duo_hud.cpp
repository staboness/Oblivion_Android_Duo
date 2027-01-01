// Standalone guest-memory fixtures. No APK, device, save or game assets required.
// clang++ -std=c++17 -D__ANDROID__ -DGAME_OBLIVION -Iruntime tools/test_duo_hud.cpp runtime/oblivion_{hud_effects,menu_input,loot,journal_map}.cpp -o /tmp/test-duo-hud && /tmp/test-duo-hud
#include "oblivion_hud_effects.h"
#include "oblivion_hud_snapshot.h"
#include "oblivion_frame_stats.h"
#include "oblivion_hud_target.h"
#include "oblivion_journal_policy.h"
#include "oblivion_hud_compass.h"
#include "oblivion_travel.h"
#include "oblivion_stock_map.h"
#include "oblivion_map_motion.h"
#include "oblivion_local_motion.h"
#include "oblivion_journal_map.h"
#include "oblivion_loot.h"
#include "oblivion_menu_input.h"
#include "oblivion_prompt_layout.h"
#include "oblivion_service_menus.h"
#include "oblivion_pad.h"
#include "oblivion_pad_profile.h"
#include <cassert>
#include <cstdio>
#include <unistd.h>

using namespace oblivion_ui;
static uint8_t memory[0xC00000];
uint8_t *MEM = memory;
char g_save_dir[1024] = "/tmp/oblivion-duo-menu-XXXXXX";
static constexpr uint32_t manager = 0x20000, menus = 0x21000;
static uint32_t cursor = 0x30000, clicked, clicks, navigation;
static unsigned click_slot, flicks, hover_events;
extern "C" void input_mouse_add(float dx, float dy) {
    assert(dx == 0 && dy < -3);
    ++flicks;
}
static bool connected = true, lower_owns_pad = false;
static uint32_t section_call, tab_keys;
static oblivion_journal::MenuState native_page;
void oblivion_close_native_journal() { ++tab_keys; }
static std::vector<uint32_t> responses;
static CPU cpu{};
static journal_policy::Mode mode_now = journal_policy::Mode::Paused;

namespace journal_policy {
Mode mode() { return mode_now; }
}
extern "C" int input_oblivion_pad_connected() { return connected; }
extern "C" int oblivion_pad_native_enabled() { return 1; }
extern "C" int oblivion_journal_owns_pad() { return lower_owns_pad; }
extern "C" uint32_t rt_invoke(CPU *c, uint32_t function, int count, const uint32_t *args) {
    for (auto section : oblivion_journal::show_section) {
        if (function == section) { section_call = function; return 0; }
    }
    if (function == 0x58CEB0) {
        assert(count == 2);
        auto v = value(c->r[1], args[0]);
        assert(v);
        M32(v+4) = args[1];
        return 0;
    }
    assert(c->r[1] == manager);
    if (function == 0x57F9F0) {
        assert(count == 3);
        if (args[1] == 0xFE1) {
            clicked = args[0];
            ++clicks;
            return 0;
        }
        assert(args[1] == 0xFDD);
        ++hover_events;
        M32(manager + 0x88) = args[0];
        return 0;
    }
    assert(function == 0x580BA0 && count == 1);
    navigation = args[0];
    return 0;
}
WeaponCharge oblivion_weapon_charge(uint32_t, bool) { return {}; }
namespace oblivion_journal {
MenuState current_menu(bool) { return native_page; }
std::string item_kind(uint32_t) { return {}; }
int tile_id(uint32_t t) { return int(number(t, id, -1)); }
std::vector<uint32_t> dialog_buttons(const MenuState &) { return responses; }
void call_tile(CPU *, uint32_t, uint32_t tile, unsigned slot, int) {
    assert(slot == 3 || (slot == 2 && M32(manager+0xE0) == oblivion_menu::lockpick));
    click_slot = slot;
    clicked = tile;
    ++clicks;
}
}

static uint32_t alloc() { cursor += 0x200; return cursor; }
static void str(uint32_t address, const char *s) {
    uint32_t data = M32(address) = alloc();
    M16(address+4) = std::strlen(s);
    std::strcpy(GSTR(data), s);
}
static void trait(uint32_t tile, uint16_t key, float n) {
    uint32_t v = value(tile, key);
    if (!v) {
        uint32_t node = alloc();
        M32(node) = M32(tile+0x18);
        M32(tile+0x18) = node;
        v = M32(node+8) = alloc();
        M16(v+0x18) = key;
        M8(v+0x1A) = 1;
    }
    MF32(v+4) = n;
}
static uint32_t root(uint32_t menu_id) {
    auto tile = M32(menus + 4*(menu_id-first_menu)) = alloc();
    M32(tile+0x44) = alloc();
    trait(tile, visible, 2);
    return tile;
}
static uint32_t child(uint32_t parent, const char *name, int index, float left, float top) {
    auto tile = alloc(), link = alloc();
    M32(tile+0x10) = parent;
    M32(link) = M32(parent+0x34);
    M32(parent+0x34) = link;
    M32(link+8) = tile;
    str(tile+8, name);
    trait(tile, id, index);
    trait(tile, x, left);
    trait(tile, y, top);
    trait(tile, width, 124);
    trait(tile, height, 44);
    return tile;
}
static uint16_t input(uint16_t buttons, uint32_t now = 100, int ly = 0) {
    OblivionPad pad{};
    pad.buttons = buttons;
    pad.ly = ly;
    oblivion_filter_menu_input(&pad, now);
    return pad.buttons;
}

uint32_t oblivion_journal_local_map(uint32_t, uint32_t, bool) { return 0; }
uint32_t oblivion_journal_cached_map(uint32_t) { return 0; }

static void test_objectives() {
    using namespace oblivion_journal;
    MenuState state{};
    state.section = Map;
    state.page = 2;
    state.menu = alloc();
    state.root = alloc();
    auto image = M32(state.menu + 0x58) = alloc();
    trait(image, width, 2048);
    trait(image, height, 1024);
    // Children are prepended. Place two nameless objectives *after* the
    // normal location cap, alongside a custom waypoint and the player.
    auto pin = [&](int type, bool waypoint = false) {
        auto tile = child(image, "map_world_icon", 43, 0, 0);
        trait(tile, user + 1, 512);
        trait(tile, user + 2, 768);
        trait(tile, user + 5, type);
        trait(tile, user + 6, 2);
        trait(tile, user + 11, type == 99 && !waypoint ? 2 : 1);
        trait(tile, user + 12, waypoint ? 2 : 1);
        return tile;
    };
    auto goal = pin(99);
    auto other = pin(99);
    auto waypoint = pin(99, true);
    auto player = pin(98);
    for (int i = 0; i < 260; ++i) {
        auto tile = pin(4, true);
        trait(tile, user + 4, 0);
        auto v = value(tile, user + 4);
        M8(v+0x1A) = 0;
        str(v+8, "Location");
    }
    for (auto mode : {journal_policy::Mode::Paused, journal_policy::Mode::Live}) {
        mode_now = mode;
        std::vector<Row> rows;
        map_rows(state, rows);
        assert(rows.size() == 256 && rows[252].tile == player && rows[252].player);
        assert(rows[253].tile == waypoint && !rows[253].objective);
        assert(rows[254].tile == other && rows[254].objective);
        const auto &last = rows.back();
        assert(last.tile == goal && last.objective && !last.action && !last.atlas);
        assert(last.x == .25f && last.y == .75f && !last.icon.empty() && !last.name.empty());
    }
    trait(goal, user, 1);
    trait(other, user, 1);
    std::vector<Row> rows;
    map_rows(state, rows);
    for (const auto &row : rows) assert(!row.objective);
    mode_now = journal_policy::Mode::Paused;
}

static void test_target() {
    using namespace oblivion_hud;
    auto info = menu_object(root(hud_info));
    auto ref = M32(info+0x54) = alloc();
    auto base = M32(ref+0x1C) = alloc();
    auto reticle = M32(0xB3B350) = alloc();
    M32(info) = 0xA6BDF4;
    M8(ref+4) = 0x33;
    M8(base+4) = 0x24;
    trait(reticle, user+5, 4);
    assert(action_text().empty());
    M32(ref+0xB0) = 2;
    assert(action_text() == "Loot");
    trait(reticle, user+5, 2);
    assert(action_text() == "Loot");
    M8(ref+4) = 0x32;
    M8(base+4) = 0x23;
    // The same hand/Take action is used on a live actor while sneaking.
    // The crime flag changes independently of the object type and caption.
    auto takeSetting = M32(0xB39A64) = alloc();
    str(takeSetting, "Take");
    M32(ref+0xB0) = 0;
    trait(reticle, user+5, 1);
    trait(reticle, user+1, 2);
    assert(action_text() == "Steal");
    trait(reticle, user+5, 7);
    assert(action_text() == "Talk");
    trait(reticle, user+5, 1);
    M32(ref+0xB0) = 1;
    assert(action_text() == "Loot");
    trait(reticle, user+5, 0);
    assert(action_text().empty());
    M8(ref+4) = 0x31;
    M8(base+4) = 0x17;
    trait(reticle, user+5, 2);
    assert(action_text() == "Search");
    trait(reticle, user+1, 1);
    M8(base+4) = 0x21;
    trait(reticle, user+5, 1);
    assert(action_text() == "Take");
    trait(reticle, user+1, 2);
    assert(action_text() == "Steal");
    trait(reticle, user+1, 1);
    assert(action_text() == "Take");
    trait(reticle, user+1, 2);
    // A red hand should not depend on the language of the original verb.
    str(takeSetting, "Prendre");
    assert(action_text() == "Steal");
    trait(reticle, user+1, 1);
    assert(action_text() == "Prendre");
    trait(reticle, user+1, 2);
    M8(base+4) = 0x18;
    trait(reticle, user+5, 8);
    assert(action_text() == "Open");
    auto setting = M32(0xB39A64 + 7*4) = alloc();
    str(setting, "Ouvrir");
    assert(action_text() == "Ouvrir");
    M8(0xB33415) = 1;
    assert(action_text().empty());
    M8(0xB33415) = 0;
}

static bool ini_writable = true;
static float saved_gain;
extern "C" int oblivion_save_mouse_sensitivity(float gain) {
    if (!ini_writable) return 0;
    saved_gain = gain;
    return 1;
}

static void test_look() {
    using namespace oblivion_pad;
    Profile cfg;
    Look look;
    look.update(cfg, .1f, 0, .05f, false);
    assert(look.delta[0] == 0);
    for (int i = 0; i <= 100; ++i) assert(sensitivity_percent(sensitivity_gain(i)) == i);
    assert(sensitivity_percent(.002f) == 16);
    for (float gain : {.0005f, .002f, .006f}) {
        look = {};
        int motion = 0;
        for (int i = 0; i < 60; ++i) {
            look.update(cfg, 1, 0, 1.f / 60, false);
            motion += look.delta[0];
        }
        assert(std::abs(motion * gain - 900.f * gain) < .007f);
    }
    cfg.values[Vertical] = 50;
    look.update(cfg, 0, 1, .1f, true);
    assert(look.delta[1] < -43 && look.delta[1] > -47);
    cfg.values[Invert] = 1;
    look.update(cfg, 0, 1, .1f, true);
    assert(look.delta[1] > 43);

    auto path = profile_path();
    auto write = [&](const char *s) {
        auto f = std::fopen(path.c_str(), "w");
        assert(f && std::fputs(s, f) >= 0);
        std::fclose(f);
        return Profile::load(path);
    };
    auto legacy = write("150 75 12 1 77");
    assert(legacy.values[Vertical] == 50 && legacy.values[Run] == 77);
    assert(write("v2 170 12 1 77 1 1").values == Profile{}.values);
    assert(write("v2 170 12 1 77 99").values == Profile{}.values);
    std::remove(path.c_str());
    for (unsigned slot = 0; slot < ButtonCount; ++slot) {
        Bindings map;
        map.assign(Activate, slot);
        OblivionPad pad{};
        if (slot == LT) pad.lt = 255;
        else if (slot == RT) pad.rt = 255;
        else pad.buttons = bits[slot];
        assert(map.actions(pad) == (1u << 5));
        assert(map.buttons[Activate] == slot);
        assert(map.json().find("\"activate\":" + std::to_string(slot) + ",") != std::string::npos);
        const auto expected = Bindings{}.actions(pad);
        pad = {};
        pad.buttons = bits[A];
        assert(map.actions(pad) == expected);
    }
}

static void test_frame_stats() {
    oblivion_perf::Window window;
    oblivion_perf::Report report;
    uint64_t now = 100;
    assert(!window.add(now, 0, 0, report));
    for (int i = 1; i <= 500; ++i) {
        now += 20000;
        assert(window.add(now, 1200, 140, report) == (i == 500));
    }
    assert(report.frames == 500 && report.fps == 50 && report.p95 == 20);
    assert(report.present == 1.2 && report.duo == 0.14);
    assert(!window.add(now += 5000000, 0, 0, report));
    for (int i = 1; i <= 100; ++i) {
        now += i <= 94 ? 90000 : i <= 98 ? 200000 : 370000;
        assert(window.add(now, 1, 1, report) == (i == 100));
    }
    assert(report.median == 90 && report.p95 == 200 && report.p99 == 370);
}

static void test_hud_changes() {
    using namespace oblivion_hud;
    Changes changes;
    Snapshot old, current, ui;
    current.fields[0] = "Sword";
    changes.record(1, old, current, true);
    assert(changes.copy_since(0, current, ui) == 127 && ui.fields[0] == "Sword");
    old = current;
    current.fields[5] = "Take";
    current.values[10] = 2;
    current.reticle[0] = 0.6f;
    changes.record(2, old, current, false);
    assert(changes.web == 1 && changes.copy_since(1, current, ui) == 32);
    old = current;
    current.values[0] = 70;
    changes.record(3, old, current, false);
    assert(changes.web == 3 && !changes.copy_since(2, current, ui));
    old = current;
    current.fields[4] = "[]";
    current.fields[5].clear();
    changes.record(4, old, current, false);
    assert(changes.web == 4 && changes.copy_since(1, current, ui) == 48);
    assert(ui.fields[5].empty() && ui.fields[0] == "Sword");
    changes.record(5, current, current, true);
    assert(changes.copy_since(4, current, ui) == 127);
}

static void test_buffs() {
    using oblivion_hud::positive_effects;
    auto player = alloc(), target = player+0x68;
    M32(target) = 0xA73988;
    M32(0xA73988+8) = 0x66B0B0;
    auto node = M32(target+0x17C) = alloc();
    auto active = M32(node) = alloc();
    auto effect = M32(active+0x0C) = alloc();
    auto setting = M32(effect+0x1C) = alloc();
    M32(active+0x20) = target;
    M8(active+0x10) = 1;
    MF32(active+0x18) = 5;
    M32(setting+0x58) = 1<<20;
    str(setting+0x3C, "Fortify Attribute");
    auto slot = M32(0xB12758) = alloc();
    str(slot, "Strength");
    assert(positive_effects(player) == "[]"); // passive
    MF32(active+0x1C) = 60;
    MF32(active+4) = 3.5f;
    auto json = positive_effects(player);
    assert(json.find("Strength") != std::string::npos);
    assert(json.find("\"remaining\":57") != std::string::npos);
    assert(json.find("\"magnitude\":5") != std::string::npos);
    for (auto flag : {1u, 4u}) {
        M32(setting+0x58) = flag;
        assert(positive_effects(player) == "[]");
    }
    M32(setting+0x58) = 0;
    MF32(active+4) = 60;
    assert(positive_effects(player) == "[]");
    MF32(active+4) = 0;
    M8(active+0x11) = 1;
    assert(positive_effects(player) == "[]");
}

static void test_prompt_layout() {
    using namespace oblivion_prompt;
    for (auto size : {std::pair{720,540}, {1440,1080}, {1280,720}, {1920,1080}, {2520,1080}}) {
        M32(0xB06C4C) = size.first;
        M32(0xB06C50) = size.second;
        auto [w, h] = Canvas::current();
        assert(std::abs(w / h - float(size.first)/size.second) < .001f);
        auto reticle = root(oblivion_hud::hud_reticle);
        trait(reticle, locus, 2);
        trait(reticle, x, w * .45f);
        trait(reticle, y, h * .5f);
        auto eye = child(reticle, "hudreticle_sneak", 0, -30, -25);
        trait(eye, height, 64);
        float cx, edge;
        reticle_anchor(reticle, cx, edge);
        assert(std::abs(cx - .45f) < .001f && std::abs(edge * h - h*.5f - 39) < .01f);
        trait(eye, visible, 1);
        reticle_anchor(reticle, cx, edge);
        assert(std::abs(edge * h - h*.5f - 19) < .01f);
    }
    M32(0xB06C4C) = 1920;
    M32(0xB06C50) = 1080;
}

static void test_map_motion() {
    using namespace oblivion_journal;
    LocalMotion local;
    uint32_t cell = alloc();
    local.capture(1, 123, cell, 1024, 1024);
    assert(local.pending && local.matches(123, cell) && !local.matches(123, cell + 4));
    local.anchor(.5f, .5f, 1024, 512);
    auto point = local.project(local.rotate(2048, 1536));
    assert(point.x == .625f && point.y == .375f);
    assert(local.crossed(local.rotate(4097, 1000)));
    uint32_t player = alloc();
    M32(player + 0x40) = cell;
    MF32(player + 0x2C) = 2048;
    MF32(player + 0x30) = 1536;
    assert(local.player_position(player, point) && point.x == .625f && point.y == .375f);
    MF32(player + 0x2C) = 4100;
    assert(!local.player_position(player, point));
    MF32(player + 0x2C) = 2048;
    M32(player + 0x40) = 0;
    assert(!local.player_position(player, point));
    for (unsigned frame = 1; frame <= 180; ++frame)
        assert(!local.refresh(frame * 80, local.rotate(1024 + frame, 1024)));
    assert(local.refresh(15000, local.last));
    M8(cell + 0x24) = 1;
    auto north = alloc();
    M32(cell + 0x2C) = north;
    M8(north + 4) = 0x4C;
    MF32(north + 12) = 1.57079633f;
    local.capture(10, 124, cell, 0, 0);
    local.anchor(.5f, .5f, 512, 512);
    point = local.project(local.rotate(512, 0));
    assert(std::abs(point.x - .5f) < 1e-5f && point.y == .625f);
    assert(!local.crossed(local.rotate(-2000, 0)) && local.crossed(local.rotate(-2100, 0)));

    MapMotion live;
    std::string snapshot = R"({"rows":[{"x":0,"y":0,"angle":0}],"modal":0})";
    live.start = snapshot.find("\"x\"");
    live.xy_end = snapshot.find(",\"angle\"");
    live.end = snapshot.find("}");
    live.base = 9;
    assert(live.move(snapshot, .25f, .5f));
    assert(live.usable(9) && !live.usable(8));
    assert(!live.move(snapshot, .25f, .5f));
    assert(live.move(snapshot, .75f, .125f));
    assert(live.delta == R"({"movePlayer":0,"x":0.750000,"y":0.125000,"angle":0})");
    assert(snapshot == R"({"rows":[{"x":0.750000,"y":0.125000,"angle":0}],"modal":0})");
    MapSampler sampler;
    assert(sampler.due(10, 0, 0, true));
    assert(!sampler.due(700, 0, 0, false));
    assert(sampler.due(1400, 1, 0, false));
    assert(sampler.due(4500, 1, 0, false));
    MapMotion old;
    old.start = 2; old.end = 7; old.index = 3; old.base = 4;
    MapMotion next = old;
    next.end = 8;
    next.compare(old, "aa\"x\":1}", "aa\"x\":22}", 5);
    assert(next.usable(4) && !next.usable(3) && next.delta == "{\"movePlayer\":3,\"x\":22}");
    MapMotion full = next;
    full.compare(next, "aa\"x\":22}", "bb\"x\":33}", 6);
    assert(!full.usable(5) && full.base == 6);
}

static void test_stock_map() {
    using namespace oblivion_journal;
    auto old_w = M32(0xB06C4C);
    for (auto resolution : {1440u, 1920u}) for (int page : {1, 2}) {
        M32(0xB06C4C) = resolution;
        auto map = root(menu_ids[Map]);
        auto menu = menu_object(map);
        MenuState state{manager, 0, map, menu, Map, page};
        auto win = child(map, "clip", 63, 70, 180);
        trait(win, oblivion_prompt::locus, 2);
        trait(win, width, 640); trait(win, height, 540);
        auto surface = child(win, "pan", page == 1 ? 46 : 41, -430, -360);
        trait(surface, oblivion_prompt::locus, 2);
        trait(surface, width, 2048); trait(surface, height, 2048);
        trait(surface, user+10, 750); trait(surface, user+11, 630);
        auto pins = surface;
        if (page == 1) {
            M32(menu+0x64) = child(surface, "terrain", 47, 0, 0);
            pins = M32(menu+0x68) = child(surface, "local_icons", 48, 0, 0);
            trait(pins, oblivion_prompt::locus, 2);
        } else M32(menu+0x58) = surface;
        auto pin = child(pins, "poi", page == 1 ? 49 : 43, 644, 564);
        trait(pin, width, 32); trait(pin, height, 32); trait(pin, 0xFC9, 2);
        auto goal = child(pins, "quest", 43, 644, 564);
        trait(goal, user+5, 99); trait(goal, 0xFC9, 2);
        StockMapTouch gesture;
        auto canvas = oblivion_prompt::Canvas::current();
        auto send = [&](StockMapTouch::Phase phase, float x, float y, int id = 7) {
            return gesture.sample(phase, id, x / canvas.w, y / canvas.h, state);
        };
        auto before = clicks;
        assert(!send(gesture.Down, 20, 400)); // outside viewport
        assert(send(gesture.Down, 300, 400));
        assert(!send(gesture.Up, 300, 400, 8));
        assert(send(gesture.Up, 302, 401));
        gesture.apply(&cpu, state);
        gesture.apply(&cpu, state);
        assert(clicks == before+1 && clicked == pin);
        assert(send(gesture.Down, 300, 400));
        assert(send(gesture.Move, 390, 350));
        gesture.apply(&cpu, state);
        int sign = page == 1 ? 1 : -1;
        assert(std::abs(number(surface, user+10) - (750 + 90*sign)) < .01f);
        assert(std::abs(number(surface, user+11) - (630 - 50*sign)) < .01f);
        assert(send(gesture.Up, 300, 400));
        gesture.apply(&cpu, state); // dragging back to the pin never clicks
        assert(send(gesture.Down, 300, 400) && send(gesture.Up, 300, 400));
        state.modal = message_menu;
        gesture.apply(&cpu, state);
        assert(!gesture.root && clicks == before+1);
        assert(!send(gesture.Down, 300, 400));
        state.modal = 0;
        assert(send(gesture.Down, 300, 400) && send(gesture.Up, 300, 400));
        state.page = 3;
        gesture.apply(&cpu, state);
        assert(!gesture.root && clicks == before+1);
    }
    clicks = clicked = 0;
    M32(0xB06C4C) = old_w;
}

static void test_travel() {
    using namespace oblivion_journal;
    std::string page = R"({"section":3,"page":2,"rows":[{"name":"Kvatch"}],"modal":1001,"travel":true,"prompt":"Travel to Kvatch?","answers":["Yes","No"]})";
    assert(suspend_snapshot(page));
    assert(page == R"({"section":3,"page":2,"rows":[{"name":"Kvatch"}],"modal":1,"prompt":"","answers":[]})");
    std::string closed = "{}";
    assert(!suspend_snapshot(closed) && closed == "{}");
    TravelPrompt prompt;
    oblivion_menu::Stack dialog{message_menu, 0, false};
    for (bool paused : {false, true}) {
        dialog.journal = paused;
        assert(!prompt.observe(0, dialog, 123));
        prompt.begin(1);
        assert(prompt.covers(1, {}, 0) && !prompt.dialog);
        assert(prompt.covers(2, dialog, 123) && !prompt.dialog);
        assert(!prompt.covers(2, {oblivion_menu::dialogue, 0, false}, 123));
        assert(!prompt.observe(2, {}, 0));
        assert(prompt.observe(3, dialog, 123));
        assert(prompt.observe(9000, dialog, 123));
        assert(!prompt.covers(9000, dialog, 456));
        assert(prompt.covers(9000, dialog, 123));
        assert(prompt.accept() && !prompt.accept());
        assert(!prompt.observe(9010, {}, 0));
    }
    prompt.begin(11);
    assert(!prompt.observe(900, dialog, 123));
    prompt.begin(20);
    dialog.parent_service = oblivion_menu::container;
    assert(!prompt.observe(21, dialog, 123));
}

static void test_compass() {
    auto compass = alloc();
    assert(oblivion_hud::quest_bearings(compass).empty());
    auto heading = child(compass, "hudmain_compass_heading", 14, 0, 0);
    auto marker = child(heading, "hudmain_compass_icon", 0, 0, 0);
    trait(marker, user, 359);
    assert(oblivion_hud::quest_bearings(compass).empty());
    trait(marker, user + 11, 2);
    assert(oblivion_hud::quest_bearings(compass) == "[[359,false]]");
    auto door = child(heading, "hudmain_compass_icon", 0, 0, 0);
    trait(door, user + 11, 2);
    trait(door, user, 360);
    trait(door, user + 10, 2);
    assert(oblivion_hud::quest_bearings(compass) == "[[0,true],[359,false]]");
    trait(marker, user + 2, 2);
    trait(door, user + 12, 2);
    assert(oblivion_hud::quest_bearings(compass).empty());
    trait(marker, visible, 2);
    assert(oblivion_hud::quest_bearings(compass) == "[[359,false]]");
    trait(marker, visible, 1);
    assert(oblivion_hud::quest_bearings(compass).empty());
}

static void test_menu() {
    using namespace oblivion_menu;
    test_prompt_layout();
    auto &top = M32(manager+0xE0);
    top = 0x3F0;
    auto loot = root(top), menu = menu_object(loot);
    M32(menu) = 0xA6B574;
    M32(menu+0x44) = alloc();
    trait(loot, user+7, 2);
    trait(loot, user+8, 2);
    auto panel = child(loot, "panel", 0, 40, 50);
    trait(panel, 0xFA6, 2);
    auto exit = child(panel, "cont_button_exit", 33, 590, 810);
    auto take = child(panel, "cont_button_take_all", 32, 54, 810);
    input(0);
    auto h = frame(&cpu);
    assert(hide_cursor() && h[0] == 0 && h[2] > h[4] && h[4] > 0);
    assert(std::abs(h[5]*960.f-882.f) < .01f);
    M32(0xB06C4C) = 1440;
    assert(frame(&cpu)[2] > h[2]); // same UI offset, narrower screen
    oblivion_menu_pointer_event();
    frame(&cpu);
    assert(!hide_cursor());
    input(0, 120, 26000);
    frame(&cpu);
    assert(hide_cursor() && navigation == 2);
    input(0);
    assert(input(0x4000) == 0);
    frame(&cpu);
    assert(clicked == take && clicks == 1);
    input(0);
    trait(loot, user+7, 1);
    assert(input(0x4000) == 0 && frame(&cpu)[4] == 0 && clicks == 1);
    input(0);
    assert(input(0x2000) == 0);
    frame(&cpu);
    assert(clicked == exit && clicks == 2);
    top = 0;
    assert(input(0x2000) == 0); // B held after closing must not open Tab
    assert(frame(&cpu) == Hints{} && !hide_cursor());
    input(0);
    assert(input(0x2000) == 0x2000);
    input(0);
    top = 0x3F0;
    M8(menu+0x61) = 1;
    assert(!oblivion_journal::loot_menu()); // trade must stay off the lower inventory
    assert(frame(&cpu)[2] && !frame(&cpu)[4]);
    input(0);
    top = 0x3F3;
    auto quest = root(top);
    auto next = child(quest, "qadd_button", 1, 500, 300);
    auto optional = child(quest, "qadd_button_2", 2, 500, 360);
    trait(optional, visible, 1);
    h = frame(&cpu);
    assert(h[0] && !h[4]);
    assert(input(0x1000) == 0);
    frame(&cpu);
    assert(clicked == next && clicks == 3);
    assert(input(0x1000) == 0);
    frame(&cpu);
    assert(clicks == 3); // held confirmation
    input(0);
    trait(optional, visible, 2);
    assert(frame(&cpu)[4]);
    assert(input(0x4000) == 0);
    top = 0x3F1;
    auto dialogue = root(top);
    auto bye = child(dialogue, "dialog_goodbye", 3, 500, 300);
    frame(&cpu);
    assert(clicks == 3); // a stale queued click cannot reach a new menu
    input(0);
    assert(input(0x2000) == 0);
    frame(&cpu);
    assert(clicked == bye && clicks == 4);
    input(0);
    top = 0x414;
    auto mainMenu = root(top);
    auto cont = child(mainMenu, "main_continue", 2, 200, 725);
    trait(cont, oblivion_prompt::locus, 2);
    auto label = child(cont, "button_text", 0, 10, 13);
    trait(label, width, 84);
    auto start = child(mainMenu, "main_new", 3, 380, 725);
    auto load = child(mainMenu, "main_load", 4, 540, 725);
    trait(start, visible, 1);
    input(0);
    auto first = frame(&cpu);
    assert(std::abs(first[0]*1280 - 252) < .01f && first[1]*960 < 725 && hide_cursor());
    assert(input(8) == 0);
    assert(frame(&cpu)[0] > first[0]);
    input(0);
    assert(input(0x1000) == 0);
    frame(&cpu);
    assert(clicked == load);
    input(0);
    input(2);
    frame(&cpu);
    input(0);
    input(0x1000);
    frame(&cpu);
    assert(clicked == cont);
    input(0);
    top = 0x3F5;
    auto paused = root(top);
    auto resume = child(paused, "pause_return_button", 3, 620, 280);
    trait(resume, oblivion_prompt::locus, 2);
    auto caption = child(resume, "button_text", 0, 62, 0);
    trait(caption, oblivion_prompt::justify, 2);
    trait(caption, width, 60);
    child(paused, "pause_load_button", 5, 620, 400);
    input(0);
    auto pauseHints = frame(&cpu);
    assert(pauseHints[0] && pauseHints[2] && hide_cursor());
    assert(std::abs(pauseHints[0]*1280 - (652 - 28.8f)) < .01f);
    assert(std::abs(pauseHints[2]*1280 - (712 + 28.8f)) < .01f);
    assert(input(0x2000) == 0);
    frame(&cpu);
    assert(clicked == resume);
    input(0);
    top = 0x3F7;
    auto settings = root(top);
    auto ret = child(settings, "options_return_button", 2, 650, 200);
    auto controls = child(settings, "options_controls_button", 8, 650, 500);
    input(0);
    assert(frame(&cpu)[6] == 0);
    assert(input(0x4000) == 0x4000 && frame(&cpu)[6] == 0);
    input(0);
    auto press = [](uint16_t button) {
        assert(input(button) == 0);
        auto result = frame(&cpu);
        input(0);
        return result;
    };
    press(2);
    auto &gain = MF32(oblivion_pad::mouse_gain);
    gain = .002f;
    assert(press(0x1000)[7] == 16);
    assert(press(8)[7] == 17);
    assert(press(0x2000)[6] == 0);
    assert(gain == .002f && !saved_gain);
    assert(press(0x1000)[6] == 1);
    press(4);
    ini_writable = false;
    assert(press(0x1000)[12] == 1);
    assert(gain == .002f && !saved_gain);
    ini_writable = true;
    assert(press(0x1000)[6] == 0);
    assert(gain == saved_gain && gain == oblivion_pad::sensitivity_gain(15));
    assert(press(0x1000)[7] == 15);
    press(8);
    press(1);
    assert(press(0x1000)[editor_page] == 1); // button list
    assert(press(0x1000)[editor_page] == 2);
    auto swapped = press(0x4000);
    assert(swapped[editor_page] == 1 && swapped[editor_page+1] == oblivion_pad::X);
    assert(press(0x8000)[6] == 0);
    assert(gain == oblivion_pad::sensitivity_gain(16));
    auto reloaded = oblivion_pad::Profile::load(oblivion_pad::profile_path());
    assert(reloaded.bindings.buttons[oblivion_pad::Activate] == oblivion_pad::X);
    assert(reloaded.bindings.buttons[oblivion_pad::ReadyWeapon] == oblivion_pad::A);
    gain = .0043f; // PC controls changed while the editor was closed
    assert(press(0x1000)[7] == 40);
    press(1);
    press(0x1000);
    press(0x1000);
    input(0, 5200);
    assert(frame(&cpu)[editor_page] == 1); // capture timeout
    press(0x1000);
    OblivionPad trigger{};
    trigger.rt = 255;
    oblivion_filter_menu_input(&trigger, 101);
    assert(trigger.rt == 0 && frame(&cpu)[editor_page+1] == oblivion_pad::RT);
    input(0);
    assert(press(0x4000)[editor_page+1] == oblivion_pad::A);
    assert(press(0x2000)[editor_page] == 0);
    assert(press(0x2000)[6] == 0);
    assert(oblivion_pad::profile().bindings.buttons == reloaded.bindings.buttons);
    assert(press(0x1000)[7] == 40);
    press(0x4000);
    assert(clicked == controls);
    press(0x2000);
    assert(clicked == ret);
    top = 0x3F4;
    auto wait = root(top);
    auto waitNow = child(wait, "sleep_button_sleep_wait", 5, 400, 440);
    auto cancel = child(wait, "sleep_button_cancel", 6, 640, 440);
    auto marker = child(wait, "sleep_scroll_marker", 11, 560, 390);
    auto shield = child(wait, "sleep_scroll_disable", 10, 560, 390);
    input(0);
    h = frame(&cpu);
    assert(hide_cursor() && h[0] && h[2] && M32(manager+0x88) == marker);
    press(8);
    assert(navigation == 3);
    press(0x1000);
    assert(clicked == waitNow);
    trait(shield, 0xFC9, 2);
    assert(!frame(&cpu)[0]);
    auto waitingClicks = clicks;
    press(0x1000);
    assert(clicks == waitingClicks);
    press(0x2000);
    assert(clicked == cancel);
    top = 0x40E;
    auto loadMenu = root(top);
    child(loadMenu, "load_return_button", 1, 510, 750);
    auto pane = child(loadMenu, "load_list_pane", 9, 530, 330);
    auto slot = child(pane, "LOADS", 12, 150, 100);
    trait(slot, list_index, 0);
    input(0);
    assert(frame(&cpu)[0] && M32(manager+0x88) == slot);
    auto hovered = hover_events;
    for (int i = 0; i < 180; ++i) {
        M32(manager+0x88) = 0;
        assert(frame(&cpu)[0] && hover_events == hovered);
    }
    press(0x1000);
    assert(navigation == 9);
    top = 0x40F;
    auto saveMenu = root(top);
    child(saveMenu, "save_button_return", 1, 510, 750);
    auto saves = child(saveMenu, "save_list_pane", 9, 530, 330);
    input(2, 200);
    frame(&cpu);
    auto firstSave = child(saves, "SAVES", 12, 150, 100);
    trait(firstSave, list_index, 0);
    auto second = child(saves, "SAVES", 12, 150, 160);
    trait(second, list_index, 1);
    assert(frame(&cpu)[0] && M32(manager+0x88) == firstSave);
    hovered = hover_events;
    navigation = 0;
    M32(manager+0x88) = second;
    frame(&cpu);
    for (int i = 0; i < 180; ++i) {
        M32(manager+0x88) = 0;
        input(2, 700 + 16 * i);
        assert(frame(&cpu)[0] && hover_events == hovered && !navigation);
    }
    input(0);
    press(1);
    assert(navigation == 1 && M32(manager+0x88) == second);
    connected = false;
    assert(frame(&cpu) == Hints{} && !hide_cursor());
    connected = true;
    for (auto mode : {journal_policy::Mode::Off, journal_policy::Mode::Live, journal_policy::Mode::LiveNoNative}) {
        mode_now = mode;
        input(0);
        assert(frame(&cpu)[0]);
        auto before = clicks;
        for (int i = 0; i < 10; ++i) {
            assert(input(0x2000) == 0);
            frame(&cpu);
        }
        assert(clicks == before + 1);
        input(0);
        lower_owns_pad = true;
        assert(input(0x1000) == 0);
        lower_owns_pad = false;
        assert(input(0x1000) == 0);
        frame(&cpu);
        assert(clicks == before + 1);
        input(0);
    }
    using namespace oblivion_journal;
    top = 1;
    auto inv = root(menu_ids[Inventory]);
    native_page = {manager, 0, inv, menu_object(inv), Inventory, 1};
    auto category = child(inv, "inv_tabs_p2", 2, 240, 450);
    auto page = child(inv, "inv_background", 0, 40, 125);
    trait(page, width, 745); trait(page, height, 792);
    auto hud = root(0x3EC);
    auto bar = child(hud, "hudmain_frame", 8, 24, 850);
    trait(bar, width, 761); trait(bar, height, 90);
    for (auto mode : {journal_policy::Mode::Off, journal_policy::Mode::Live}) {
        mode_now = mode;
        input(0);
        auto labels = frame(&cpu);
        auto [w, h] = oblivion_prompt::Canvas::current();
        assert(labels[hint_index(LeftShoulder)] * w > 40);
        assert(labels[hint_index(RightShoulder)] * w < 785);
        for (auto slot : {LeftShoulder, RightShoulder, Cancel})
            assert(std::abs(labels[hint_index(slot)+1] * h - 895) < .01f);
        assert((labels[hint_index(Cancel)] - labels[hint_index(RightShoulder)]) * w > .06f * h);
        assert(labels[hint_index(Cancel)] * w > 785 && labels[hint_index(Cancel)] * w < 835);
        auto saved = native_page;
        native_page = {};
        auto gap = frame(&cpu);
        assert(gap[hint_index(Cancel)] == labels[hint_index(Cancel)] && !gap[0]);
        native_page = saved;
        press(0x100);
        assert(section_call == show_section[Stats]);
        press(0x200);
        assert(section_call == show_section[Magic]);
        press(8);
        assert(clicked == category);
        auto keys_before = tab_keys;
        press(0x2000);
        assert(tab_keys == keys_before + 1);
    }
    auto item = child(inv, "item", 90, 110, 255);
    M32(manager + 0x88) = item;
    float previous_x = 0;
    for (auto width_px : {1440u, 1920u}) {
        M32(0xB06C4C) = width_px;
        auto labels = frame(&cpu);
        auto canvas = oblivion_prompt::Canvas::current();
        auto right = labels[hint_index(RightShoulder)] * canvas.w;
        assert(right > 650 && right < 785 && labels[0] > 0);
        if (previous_x) assert(std::abs(previous_x - right) < .01f);
        previous_x = right;
        float old_a = labels[0];
        trait(bar, x, 78);
        auto moved = frame(&cpu);
        assert(std::abs(moved[hint_index(RightShoulder)] * canvas.w - right - 54) < .01f);
        assert(moved[0] == old_a);
        trait(bar, x, 24);
    }
    M32(manager + 0x88) = 0;
    M32(0xB06C4C) = 1440;
    auto magic = child(hud, "hudmain_magic_cover", 11, 330, 850);
    trait(magic, target, 2);
    auto before_switch = clicks;
    assert(!input(0x200));
    frame(&cpu);
    assert(!input(0x200));
    frame(&cpu);
    input(0);
    assert(clicked == magic && clicks == before_switch + 1);
    trait(menu_tile(0x414), visible, 1);
    top = 0;
    assert(frame(&cpu) == Hints{});
}

#include "test_duo_services.h"

static void test_journal_modes() {
    using namespace journal_policy;
    for (bool disable : {false, true}) {
        for (bool pause : {false, true}) {
            mode_now = resolve(true, pause, disable);
            assert(active() && paused() == pause);
            assert(mode_now == (pause ? Mode::Paused : disable ? Mode::LiveNoNative : Mode::Live));
            // A lost or disabled second screen must win over both preferences.
            mode_now = resolve(false, pause, disable);
            assert(mode_now == Mode::Off && !active() && !paused());
        }
    }
    mode_now = resolve(true, true, false);
}

int main() {
    assert(mkdtemp(g_save_dir));
    M32(interface_manager) = manager;
    M32(tile_menu_array+4) = menus;
    M16(tile_menu_array+8) = 60;
    M32(0xB06C4C) = 1920;
    M32(0xB06C50) = 1080;
    MF32(0xA68D78) = 960;
    test_journal_modes();
    test_target();
    test_look();
    test_hud_changes();
    test_compass();
    test_travel();
    test_stock_map();
    test_map_motion();
    test_frame_stats();
    test_buffs();
    test_menu();
    test_services();
    test_objectives();
    std::remove(oblivion_pad::profile_path().c_str());
    rmdir(g_save_dir);
    puts("Duo HUD, timed benefits and native menu controls passed");
}
