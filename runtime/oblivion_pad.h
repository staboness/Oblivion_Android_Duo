#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Standard Xbox/XInput button bits, SDL axis polarity (positive Y = down). */
typedef struct {
    uint16_t buttons;
    int16_t lx, ly, rx, ry;
    uint8_t lt, rt;
} OblivionPad;
int input_read_oblivion_pad(OblivionPad *pad);
int input_oblivion_pad_connected(void);
void oblivion_filter_menu_input(OblivionPad *pad, uint32_t now);
void oblivion_menu_pointer_event(void);
int oblivion_pad_native_enabled(void);
int oblivion_pad_prompt_layout(void);
int oblivion_pad_native_menu(void);
int oblivion_pad_menu_keyboard_focus(void);
int oblivion_pad_action(unsigned action, unsigned query);
#ifdef __cplusplus
}
#endif
