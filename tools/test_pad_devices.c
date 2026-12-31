/* Host test with SDL virtual devices. No controller events leave this process. */
#include "oblivion_pad.h"
#define SDL_MAIN_HANDLED
#include <SDL2/SDL.h>
#include <assert.h>
#include <stdio.h>

int g_log_level;
extern int input_oblivion_pad_id(void);
extern void input_handle_event(const SDL_Event *);
extern void input_set_nintendo(int);
void oblivion_menu_pointer_event(void) {}
void oblivion_filter_menu_input(OblivionPad *pad, uint32_t now) { (void)pad; (void)now; }

static void events(void) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) input_handle_event(&e);
}

int main(void) {
    SDL_SetMainReady();
    assert(SDL_Init(SDL_INIT_GAMECONTROLLER) == 0);
    int a = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, 6, 16, 0);
    int b = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, 6, 16, 0);
    assert(a >= 0 && b > a);
    events();
    int first = SDL_JoystickGetDeviceInstanceID(a), second = SDL_JoystickGetDeviceInstanceID(b);
    assert(input_oblivion_pad_id() == first);
    SDL_Joystick *external = SDL_JoystickFromInstanceID(second);
    assert(external);
    assert(!SDL_JoystickSetVirtualAxis(external, SDL_CONTROLLER_AXIS_LEFTX, 1024));
    events();
    assert(input_oblivion_pad_id() == first);
    assert(!SDL_JoystickSetVirtualButton(external, SDL_CONTROLLER_BUTTON_A, 1));
    events();
    assert(input_oblivion_pad_id() == second);
    OblivionPad pad;
    assert(input_read_oblivion_pad(&pad) && pad.buttons == 0x1000);
    input_set_nintendo(1);
    assert(input_read_oblivion_pad(&pad) && pad.buttons == 0x2000);
    assert(!SDL_JoystickDetachVirtual(b));
    events();
    assert(input_oblivion_pad_id() == first && input_read_oblivion_pad(&pad) && !pad.buttons);
    assert(!SDL_JoystickDetachVirtual(a));
    events();
    assert(input_oblivion_pad_id() == -1 && !input_read_oblivion_pad(&pad));
    SDL_Quit();
    puts("Virtual gamepad switch, drift threshold, layout swap and disconnect passed");
    return 0;
}
