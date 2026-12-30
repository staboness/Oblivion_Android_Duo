// Standalone guest-memory fixtures. No APK, device, save or game assets required.
// clang++ -std=c++17 -D__ANDROID__ -DGAME_OBLIVION -Iruntime tools/test_duo_hud.cpp runtime/oblivion_{hud_effects,menu_input,loot}.cpp -o /tmp/test-duo-hud && /tmp/test-duo-hud
#include "oblivion_hud_effects.h"
#include "oblivion_hud_target.h"
#include "oblivion_journal_policy.h"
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
static unsigned click_slot, flicks;
extern "C" void input_mouse_add(float dx, float dy) {
    assert(dx == 0 && dy < -3);
    ++flicks;
}
static bool connected = true;
static std::vector<uint32_t> responses;
static CPU cpu{};
static journal_policy::Mode mode_now = journal_policy::Mode::Paused;

namespace journal_policy {
Mode mode() { return mode_now; }
}
extern "C" int input_oblivion_pad_connected() { return connected; }
extern "C" int oblivion_pad_native_enabled() { return 1; }
extern "C" int oblivion_journal_owns_pad() { return 0; }
extern "C" uint32_t rt_invoke(CPU *c, uint32_t function, int count, const uint32_t *args) {
    assert(c->r[1] == manager);
    if (function == 0x57F9F0) {
        assert(count == 3);
        if (args[1] == 0xFE1) {
            clicked = args[0];
            ++clicks;
            return 0;
        }
        assert(args[1] == 0xFDD);
        M32(manager + 0x88) = args[0];
        return 0;
    }
    assert(function == 0x580BA0 && count == 1);
    navigation = args[0];
    return 0;
}
WeaponCharge oblivion_weapon_charge(uint32_t, bool) { return {}; }
namespace oblivion_journal {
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

static void test_look() {
    using namespace oblivion_pad;
    Profile cfg;
    Look look;
    look.update(cfg, .1f, 0, .05f, .002f, false);
    assert(look.delta[0] == 0);
    for (float gain : {.0005f, .002f, .006f}) {
        look = {};
        int motion = 0;
        for (int i = 0; i < 60; ++i) {
            look.update(cfg, 1, 0, 1.f / 60, gain, false);
            motion += look.delta[0];
        }
        assert(std::abs(motion * gain - 1.8f) < .007f);
    }
    cfg.values[Vertical] = 50;
    look.update(cfg, 0, 1, .1f, .002f, true);
    assert(look.delta[1] < -43 && look.delta[1] > -47);
    cfg.values[Invert] = 1;
    look.update(cfg, 0, 1, .1f, .002f, true);
    assert(look.delta[1] > 43);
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
    input(0);
    trait(optional, visible, 2);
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
    assert(press(0x1000)[6] == 1);
    assert(press(8)[7] == 105);
    assert(press(0x2000)[6] == 0);
    assert(oblivion_pad::profile().values[0] == 100);
    assert(press(0x1000)[6] == 1);
    press(8);
    assert(press(0x1000)[6] == 0);
    assert(oblivion_pad::Profile::load(oblivion_pad::profile_path()).values[0] == 105);
    assert(press(0x1000)[7] == 105);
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
    press(0x1000);
    assert(navigation == 9);
    connected = false;
    assert(frame(&cpu) == Hints{} && !hide_cursor());
    connected = true;
    for (auto mode : {journal_policy::Mode::Off, journal_policy::Mode::Live, journal_policy::Mode::LiveNoNative}) {
        mode_now = mode;
        assert(frame(&cpu) == Hints{} && input(0x2000) == 0x2000);
    }
}

#include "test_duo_services.h"

int main() {
    assert(mkdtemp(g_save_dir));
    M32(interface_manager) = manager;
    M32(tile_menu_array+4) = menus;
    M16(tile_menu_array+8) = 60;
    M32(0xB06C4C) = 1920;
    M32(0xB06C50) = 1080;
    MF32(0xA68D78) = 960;
    test_target();
    test_look();
    test_buffs();
    test_menu();
    test_services();
    std::remove(oblivion_pad::profile_path().c_str());
    rmdir(g_save_dir);
    puts("Duo HUD, timed benefits and native menu controls passed");
}
