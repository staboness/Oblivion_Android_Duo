#pragma once
// Guest fixtures shared with test_duo_hud.cpp. Only fake tiles and button
// events are used: no game actions or saves on a connected device.
static ShimFn lock_update;
extern "C" uint32_t rt_thunk(ShimFn fn, const char *) {
    assert(!lock_update);
    lock_update = fn;
    return 0xF1000000;
}

// Sample during the native update, after the PC cursor has been refreshed.
// The game may only advance one band per update when the pick is down.
extern "C" void rt_call(CPU *c, uint32_t fn) {
    assert(fn == oblivion_menu::Lockpick::native_update);
    auto menu = c->r[1], panel = M32(menu+0x28);
    auto canvas = oblivion_prompt::Canvas::current();
    float local = MF32(manager+0x20) + canvas.w*.5f - number(panel,x);
    int band = std::clamp(int(5*local/number(panel,width)),0,4);
    int pin = M32(menu+0x160);
    if (!MF32(menu+0x14C) && !MF32(menu+0x158))
        M32(menu+0x160) = pin + (band > pin) - (band < pin);
}

namespace {
using namespace oblivion_menu;
constexpr uint16_t aKey=0x1000, bKey=0x2000, xKey=0x4000, yKey=0x8000, lb=0x100, rb=0x200;

static uint32_t enter(uint32_t menu) {
    auto tile = root(menu);
    M32(manager + 0xE0) = menu;
    M32(manager + 0xE4) = 0;
    input(0);
    return tile;
}

static Hints push(uint16_t button) {
    input(0);
    assert(input(button) == 0);
    auto h = frame(&cpu);
    input(0);
    return h;
}

static void expect_click(uint16_t key, uint32_t target) {
    auto n = clicks;
    push(key);
    assert(clicks == n + 1 && clicked == target);
}

static uint32_t item(uint32_t root, const char *name) {
    auto pane = child(root, name, 13, 410, 200);
    trait(pane, 0xFF6, 0x6C);
    auto clipped = child(pane, "old", 1001, 200, 200);
    trait(clipped, list_index, 0);
    trait(clipped, list_clip, 2);
    auto visible_row = child(pane, "row", 1002, 200, 260);
    trait(visible_row, list_index, 1);
    return visible_row;
}

static void test_reading() {
    auto r = enter(book);
    trait(r, user, 2);
    auto prev = child(r, "book_prev", -1, 380, 760);
    auto next = child(r, "book_next", -1, 640, 760);
    auto exit = child(r, "book_exit", 31, 940, 760);
    auto take = child(r, "book_take", 32, 90, 760);
    trait(prev, visible, 1);
    auto h = frame(&cpu);
    assert(h[2] && !h[4] && !h[13] && h[15] && h[16]);
    auto n = clicks;
    push(lb);
    assert(clicks == n);
    assert(!input(rb));
    frame(&cpu);
    assert(!input(rb));
    frame(&cpu);
    assert(clicked == next && clicks == n+1);
    input(0);
    trait(prev, visible, 2);
    trait(r, user+3, 2);
    M32(0xB06C4C) = 1920;
    auto wide = frame(&cpu);
    M32(0xB06C4C) = 1440;
    auto narrow = frame(&cpu);
    assert(narrow[13] > wide[13] && narrow[15] > wide[15] && narrow[14] == wide[14]);
    M32(0xB06C4C) = 1920;
    expect_click(lb, prev);
    expect_click(xKey, take);
    n = clicks;
    input(rb);
    trait(next, visible, 1);
    assert(!frame(&cpu)[15] && clicks == n); // last page changed before dispatch
    expect_click(bKey, exit);

    trait(r, user, 1);
    trait(r, user+3, 1);
    auto scroll_exit = child(r, "book_scroll_exit", 31, 890, 780);
    auto up = child(r, "book_scroll_up", -1, 60, 60);
    auto down = child(r, "book_scroll_down", -1, 60, 60);
    auto bar = child(r, "book_scroll_bar", 11, 900, 200);
    trait(bar, height, 440);
    h = frame(&cpu);
    assert(!h[13] && !h[15] && h[2]);
    trait(bar, user+2, 100);
    expect_click(rb, down);
    trait(bar, user+7, 45);
    h = frame(&cpu);
    assert(h[13] && h[15] && h[14] < h[16]);
    expect_click(1, up);
    expect_click(bKey, scroll_exit);
}

static void test_barter() {
    auto r = enter(container), menu = menu_object(r);
    M32(menu) = 0xA6B574;
    M32(menu+0x44) = alloc();
    M8(menu+0x61) = 1;
    trait(r, user+7, 2);
    trait(r, user+8, 2);
    trait(r, user+9, 2);
    auto take = child(r, "cont_button_take_all", 32, 120, 810);
    auto haggle = child(r, "cont_button_haggle", 34, 120, 810);
    auto exit = child(r, "cont_button_exit", 33, 640, 810);
    auto own = child(r, "cont_icon_inv_off", 42, 300, 720);
    auto seller = child(r, "cont_icon_cont_off", 43, 430, 720);
    child(r, "cont_icon_cont_on", -1, 430, 720);
    child(r, "cont_icon_inv_on", -1, 300, 720);
    auto row = item(r, "cont_list_contents");
    auto h = frame(&cpu);
    assert(h[0] && h[2] && h[4] && h[13] > 0 && h[15] < 0);
    assert(M32(manager+0x88) == row && !oblivion_journal::loot_menu());
    expect_click(lb, own);
    trait(r, user+7, 1);
    h = frame(&cpu);
    assert(h[13] < 0 && h[15] > 0);
    expect_click(rb, seller);
    expect_click(xKey, haggle);
    trait(r, user+9, 1);
    auto n = clicks;
    push(xKey);
    assert(clicks == n);
    input(aKey);
    trait(row, visible, 1);
    frame(&cpu);
    assert(clicks == n);
    trait(row, visible, 2);
    input(0);
    frame(&cpu);
    input(aKey);
    frame(&cpu);
    assert(clicks == n+1 && clicked == row);

    M32(manager+0xE4) = oblivion_journal::message_menu;
    auto prompt = root(oblivion_journal::message_menu);
    auto yes = child(prompt, "button", 4, 540, 300);
    auto no = child(prompt, "button", 5, 540, 350);
    responses = {yes, no};
    trait(no, text, 0);
    auto v = value(no, text);
    M8(v+0x1A) = 0;
    str(v+8, "Nein");
    M32(0xB38D00) = M32(v+8);
    assert(!input(aKey) && frame(&cpu)[2] && clicks == n+1); // held A
    auto first = frame(&cpu);
    auto second = push(2);
    assert(second[1] > first[1]);
    expect_click(aKey, no);
    push(1);
    expect_click(aKey, yes);
    expect_click(aKey | bKey, no); // Cancel takes precedence, consume both buttons
    expect_click(bKey, no);
    M32(0xB38D00) = 0;
    assert(!frame(&cpu)[2]); // never infer 'cancel' from button position
    auto before = clicks;
    push(bKey);
    assert(clicks == before);
    responses.clear();
    M32(manager+0xE4) = 0;
    input(0);
    expect_click(bKey, exit);
    M8(menu+0x61) = 0;
    trait(r, user+7, 2);
    assert(oblivion_journal::loot_menu());
    expect_click(xKey, take);
    expect_click(lb, own);
    trait(r, user+7, 1);
    expect_click(rb, seller);
    for (bool price : {false,true}) {
        auto pane = enter(price ? negotiate : oblivion_journal::quantity_menu);
        auto ok = child(pane, price ? "negotiate_button_okay" : "quantity_button_okay", 6, 350, 540);
        auto cancel = child(pane, price ? "negotiate_button_cancel" : "quantity_button_cancel", 7, 650, 540);
        auto marker = child(pane, price ? "negotiate_scroll_marker" : "quantity_scroll_marker", -1, 500, 300);
        frame(&cpu);
        assert(M32(manager+0x88) == marker);
        push(1);
        assert(navigation == 3);
        push(2);
        assert(navigation == 4);
        expect_click(aKey, ok);
        expect_click(bKey, cancel);
    }
}

static void test_workshops() {
    auto dialog = enter(dialogue);
    auto bye = child(dialog, "dialog_goodbye", 3, 840, 620);
    auto topic = item(dialog, "dialog_topics_scroll_pane");
    auto line = child(dialog, "dialog_text_layout", 4, 100, 650);
    trait(bye, visible, 1);
    assert(!frame(&cpu)[2]);
    expect_click(aKey, line);
    trait(line, visible, 1);
    trait(bye, visible, 2);
    frame(&cpu);
    expect_click(aKey, topic);
    expect_click(bKey, bye);

    auto shop = enter(repair);
    auto row = item(shop, "rep_list_pane");
    auto exit = child(shop, "rep_button_exit", 2, 840, 700);
    auto all = child(shop, "rep_button_repair_all", 16, 300, 700);
    auto remove = child(shop, "rep_button_remove", 15, 400, 700);
    for (int kind = 1; kind <= 6; ++kind) {
        trait(shop, user, kind);
        assert(frame(&cpu)[0]);
        expect_click(aKey, row);
    }
    expect_click(yKey, all);
    expect_click(xKey, remove);
    expect_click(bKey, exit);
    auto ench = enter(enchant);
    auto gear = child(ench, "ench_item_rect", 20, 320, 300);
    auto gem = child(ench, "ench_soulgem_rect", 22, 800, 300);
    auto create = child(ench, "ench_button_create", 14, 420, 765);
    auto leave = child(ench, "ench_button_exit", 15, 640, 765);
    trait(create, target, 1);
    assert(!frame(&cpu)[4]);
    expect_click(aKey, gear);
    push(8);
    assert(navigation == 3);
    M32(manager + 0x88) = gem; // simulate game focus after Right
    expect_click(aKey, gem);
    trait(create, target, 2);
    expect_click(xKey, create);
    expect_click(bKey, leave);

    auto settings = enter(effect);
    auto range = child(settings, "effset_range_layout", 33, 490, 260);
    auto done = child(settings, "effset_button_ok", 21, 390, 750);
    auto del = child(settings, "effset_button_delete", 22, 560, 750);
    auto cancel = child(settings, "effset_button_cancel", 23, 740, 750);
    assert(frame(&cpu)[0] && M32(manager + 0x88) == range);
    expect_click(aKey, range);
    expect_click(xKey, done);
    expect_click(yKey, del);
    auto amount = child(settings, "effset_magnitude_layout", 34, 400, 400);
    auto less = child(amount, "horizontal_scroll_leftside", -1, 200, 320);
    auto more = child(amount, "horizontal_scroll_rightside", -1, 510, 320);
    M32(manager + 0x88) = amount;
    expect_click(lb, less);
    expect_click(rb, more);
    expect_click(aKey, done);
    expect_click(bKey, cancel);

    auto spells = enter(spell_purchase);
    auto spell = item(spells, "spell_buy_list");
    auto deal = child(spells, "spell_button_haggle", 6, 300, 760);
    auto leaveShop = child(spells, "spell_button_exit", 2, 500, 760);
    assert(frame(&cpu)[0]);
    expect_click(aKey, spell);
    expect_click(xKey, deal);
    expect_click(bKey, leaveShop);
    auto trainer = enter(training);
    auto learn = child(trainer, "train_button_train", 6, 400, 700);
    auto leaveTrainer = child(trainer, "train_button_exit", 7, 620, 700);
    expect_click(aKey, learn);
    expect_click(bKey, leaveTrainer);
    auto charge = enter(recharge);
    auto weapon = item(charge, "recharge_list_pane");
    auto leaveCharge = child(charge, "recharge_button_exit", 3, 760, 700);
    assert(frame(&cpu)[0]);
    expect_click(aKey, weapon);
    expect_click(bKey, leaveCharge);
}

static void test_secondary_services() {
    struct Page {
        uint32_t type;
        const char *initial, *create, *back;
        int id;
    };
    constexpr Page pages[] = {
        {sigil, "sigil_item_enchant_rect", "sigil_button_create", "sigil_button_exit", 20},
        {alchemy, "ingredient_one", "alchemy_button_create", "alchemy_button_exit", 8},
        {spellmaking, "spell_known_effects_pane", "spell_button_create", "spell_button_exit", 0}
    };
    for (auto page : pages) {
        auto r = enter(page.type);
        auto select = page.id ? child(r, page.initial, page.id, 370, 280) : item(r, page.initial);
        auto create = child(r, page.create, 14, 510, 750);
        auto leave = child(r, page.back, 15, 850, 750);
        auto h = frame(&cpu);
        assert(h[0] && h[2] && h[4]);
        expect_click(aKey, select);
        expect_click(xKey, create);
        expect_click(bKey, leave);
    }
    auto r = enter(text_edit);
    auto ok = child(r, "textedit_button_ok", 2, 650, 400);
    auto back = child(r, "textedit_button_back", 3, 400, 400);
    expect_click(aKey, ok);
    expect_click(bKey, back);
    // Opposing inputs on a single poll must not issue both actions.
    expect_click(bKey | aKey, back);
    auto skill = enter(skills);
    auto entry = item(skill, "skills_list_pane");
    auto finish = child(skill, "skills_button_done", 4, 730, 780);
    auto cancel = child(skill, "skills_button_back", 5, 400, 780);
    frame(&cpu);
    expect_click(aKey, entry);
    expect_click(xKey, finish);
    expect_click(bKey, cancel);
}

static void test_wheel() {
    for (auto width : {1440,1920}) {
        M32(0xB06C4C) = width;
        auto r = enter(persuasion), m = menu_object(r);
        M32(m) = 0xA6D0CC;
        auto start = child(r, "persuasion_start_button", 26, 500, 620);
        auto done = child(r, "persuasion_exit_button", 9, 760, 620);
        auto rotate = child(r, "persuasion_rotate_button", 24, 760, 700);
        auto bribe = child(r, "persuasion_bribe_button", 8, 500, 700);
        auto wheel = child(r, "Gradient_image", 1, 200, 200);
        MF32(manager+0x20) = 20;
        MF32(manager+0x28) = -12;
        M32(m+0xDC) = 160;
        M32(m+0xE0) = 400;
        M32(m+0xE4) = 360;
        M32(m+0xE8) = 60;
        auto h = frame(&cpu);
        assert(h[0] && h[2] && !h[4] && h[17]);
        expect_click(yKey, bribe);
        expect_click(aKey, start);
        M32(m+0x28) = 2;
        h = frame(&cpu);
        assert(h[0] && !h[2] && h[4] && !h[17]);
        auto n = clicks;
        push(bKey);
        push(yKey);
        assert(clicks == n);
        expect_click(xKey, rotate);
        trait(rotate, target, 1);
        assert(!frame(&cpu)[4]);
        const auto canvas = oblivion_prompt::Canvas::current();
        const float w = canvas.w, height = canvas.h;
        auto check = [&](float x, float y) {
            auto h = frame(&cpu);
            assert(std::abs(w*h[0]-x) < .01f && std::abs(height*h[1]-y) < .01f);
            assert(MF32(manager+0x20) == x-w*.5f && MF32(manager+0x28) == height*.5f-y);
        };
        push(8);
        check(510,360);
        expect_click(aKey, wheel);
        M8(m + 0x38 + 0x14) = 1; // already played
        n = clicks;
        assert(!push(aKey)[0] && clicks == n);
        push(4);
        check(290,360);
        push(1);
        check(400,250);
        input(0, 100, 23000);
        check(400,470);
        input(0);
        M32(m+0x28) = 0;
        frame(&cpu);
        assert(MF32(manager+0x20) == 20 && MF32(manager+0x28) == -12);
        expect_click(bKey, done);
    }
}

static void test_dialogue_transition() {
    trait(menu_tile(title), visible, 1);
    M32(manager+0xE0) = 0;
    input(0);
    frame(&cpu);
    auto r = root(dialogue);
    auto first = item(r, "dialog_topics_scroll_pane");
    M32(manager+0xE0) = dialogue;
    auto before = hover_events;
    navigation = 0;
    for (unsigned t = 0; t < 1200; t += 50) {
        M32(manager+0x88) = 0; // the greeting clears keyboard focus
        input(0, t, 27000);    // still walking when the dialogue opened
        assert(frame(&cpu)[0] && hide_cursor());
    }
    assert(hover_events == before && !navigation);
    expect_click(aKey, first);
    push(2);
    assert(navigation == 2 && hover_events == before+1);
    oblivion_menu_pointer_event();
    assert(frame(&cpu) == Hints{} && !hide_cursor());
    M32(manager+0xE0) = 0;
    input(0);
    for (int i=0; i<10; ++i) assert(frame(&cpu) == Hints{} && hide_cursor());
    oblivion_menu_pointer_event();
    assert(!hide_cursor());
}

static void test_lockpick() {
    trait(menu_tile(title), visible, 1); // clear the earlier title-screen fixture
    install_lockpick_input();
    assert(!lock_update); // unknown layout
    M32(Lockpick::update_slot) = Lockpick::native_update;
    install_lockpick_input();
    install_lockpick_input();
    assert(lock_update);
    for (auto menu : {dialogue, container, lockpick}) {
        M32(manager+0xE0) = 0;
        input(0);
        frame(&cpu);
        assert(!hide_cursor());
        enter(menu);
        assert(hide_cursor()); // cull before first Present
        oblivion_menu_pointer_event();
        assert(!hide_cursor());
    }
    for (auto pixels : {1440, 1920}) {
        M32(0xB06C4C) = pixels;
        auto canvas = oblivion_prompt::Canvas::current();
        float left = (canvas.w - 853) / 2;
        auto r = enter(lockpick), m = menu_object(r);
        M32(m) = 0xA6C73C;
        M32(0xA6C73C+8) = 0x5B0A00;
        M32(m+0x160) = 2;
        int centers[] = {313,365,416,467,518};
        for (int i=0; i<5; ++i) M32(m+0x98+i*0x28) = centers[i];
        auto panel = M32(m+0x28) = child(r, "lockpick_background", 1, left, 70);
        trait(panel, width, 853);
        trait(panel, height, 821);
        auto exit = child(r, "lockpick_exit", 2, left+680, 740);
        auto attempt = child(r, "lockpick_auto_attempt", 5, left+290, 740);
        auto saved = MF32(manager+0x20) = 20;
        auto h = frame(&cpu);
        assert(std::abs(h[0]*canvas.w-left-416)<.01f && h[1]>0 && h[2]>h[4] && h[4]>0);
        auto n = flicks;
        input(0, 120, -26000);
        frame(&cpu);
        input(0, 850, -26000);
        frame(&cpu);
        assert(flicks == n+1);
        input(0);
        auto tick = [&](unsigned expected) {
            MF32(manager+0x20) = saved;
            MF32(manager+0x28) = -12;
            MF32(m+0x148) = centers[M32(m+0x160)];
            cpu.r[1] = m;
            lock_update(&cpu);
            assert(M32(m+0x160) == expected);
            assert(MF32(manager+0x20) == saved && MF32(manager+0x28) == -12);
            auto hints = frame(&cpu);
            assert(std::abs(hints[0]*canvas.w-left-centers[expected]) < .01f);
            assert(hints[2] && hints[4] && hide_cursor());
        };
        OblivionPad pad{};
        pad.rx = 25000;
        pad.ry = -30000;
        oblivion_filter_menu_input(&pad, 860);
        assert(!pad.rx && !pad.ry && frame(&cpu) == h);
        tick(2);
        MF32(m+0x158) = 1; // queued move during lift
        push(4);
        tick(2);
        MF32(m+0x158) = 0;
        tick(1);
        push(4);
        tick(0);
        push(4);
        tick(0);
        for (int i=1; i<=4; ++i) {
            push(8);
            tick(i);
        }
        for (int step : {-1,1}) {
            for (int i=1; i<=4; ++i) {
                pad.lx = step*25000;
                pad.rx = 8000; // right stick must not steal control
                oblivion_filter_menu_input(&pad, 900+i*50);
                assert(!pad.lx && !pad.rx);
                frame(&cpu);
                tick(step < 0 ? 4-i : i);
                input(0);
            }
        }
        expect_click(aKey, panel);
        assert(click_slot == 2);
        expect_click(xKey, attempt);
        assert(click_slot == 2);
        // A genuine pointer event still releases the native cursor. Resume
        // with the D-pad from the pin under the pointer.
        oblivion_menu_pointer_event();
        assert(frame(&cpu) == Hints{} && !hide_cursor());
        M32(m+0x160) = 2;
        push(8);
        tick(3);
        M32(m+0x160) = ~0u;
        auto before = clicks;
        assert(!push(aKey)[0] && clicks == before);
        assert(!input(bKey));
        frame(&cpu);
        assert(clicked == exit && click_slot == 2);
        M32(manager+0xE0) = 0;
        assert(input(bKey) == 0);
        input(0);
        frame(&cpu);
        assert(MF32(manager+0x20) == saved);
    }
}

static void test_services() {
    mode_now = journal_policy::Mode::Paused;
    // A native service over Tab keeps its own nested dialogs.
    M32(manager+0xE0) = 1;
    M32(manager+0xE4) = oblivion_journal::message_menu;
    assert(Stack::read(manager).journal_modal() == oblivion_journal::message_menu);
    M32(manager+0xE4) = repair;
    M32(manager+0xE8) = oblivion_journal::quantity_menu;
    auto nested = Stack::read(manager);
    assert(nested.journal && nested.top == oblivion_journal::quantity_menu && nested.journal_modal() == repair);
    M32(manager+0xE8) = 0;
    test_reading();
    test_barter();
    test_workshops();
    test_secondary_services();
    test_wheel();
    test_dialogue_transition();
    test_lockpick();
    for (auto mode : {journal_policy::Mode::Live, journal_policy::Mode::LiveNoNative, journal_policy::Mode::Off}) {
        mode_now = mode;
        assert(input(rb | aKey) == (rb | aKey));
        assert(frame(&cpu) == Hints{});
    }
}
}
