#pragma once
#include "hcom.h"

/* Audio COM objects live in a dedicated guest arena. Slot ownership and
 * references are host-side, so the real-time audio lifetime never depends on
 * a guest heap free-list entry or an exposed guest reference count. */
uint32_t audio_com_new(HComClass *type, void *owner);
void *audio_com_host(uint32_t guest);
uint32_t audio_com_addref(uint32_t guest);
int audio_com_release(uint32_t guest, uint32_t *left);
