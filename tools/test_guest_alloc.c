/* Only exercises the allocator's region table. No guest RAM is required. */
#include "rt.h"
#include <assert.h>
#include <stdio.h>

extern uint32_t gvalloc_ex(uint32_t, uint32_t, uint32_t);
uint8_t *MEM;
int g_log_level;

int main(void) {
    const uint32_t reserve = 0x2000, commit = 0x1000;
    assert(!gvalloc(0, 0) && !gvalloc(0, UINT32_MAX));
    assert(!gvalloc_ex(0x1000000, UINT32_MAX, reserve));
    assert(!gvalloc_ex(0x1000000, 0, reserve));
    assert(gvalloc_ex(0x1000001, 0x10000, reserve) == 0x1000000);
    assert(!gvalloc_ex(0x1010000, 1, reserve));
    assert(gvalloc_ex(0x101FFFC, 4, commit) == 0x101FFFC);
    assert(!gvalloc_ex(0x101FFFC, 5, commit));
    assert(!gvalloc_ex(GUEST_VA_END-1, 2, reserve));
    assert(gvalloc(0, 0x20000000) == GUEST_VA_BASE);
    assert(gvalloc(0, 1) == 0x80000000u);
    assert(gvalloc(0x8000ffffu, 1) == 0x8000ffffu);
    assert(!gvalloc(0x8000ffffu, 2));
    assert(gvalloc(0, GUEST_VA_END - 0x80010000u) == 0x80010000u);
    assert(!gvalloc(0, 1));
    puts("Guest reservation boundaries and high addresses passed");
    return 0;
}
