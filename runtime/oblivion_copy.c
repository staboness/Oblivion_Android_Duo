#if defined(__ANDROID__) && defined(GAME_OBLIVION) && defined(DUO_SHORT_COPY)
#include "rt.h"

// Oblivion 1.2.0.416 CRT copy. Short, aligned forward copies normally take
// two guest jump tables (word count and byte tail) even for a single vector.
// Retain the lifted implementation for the reverse, unaligned and SSE paths.
extern void __real_f_9812C0(CPU *);
void __wrap_f_9812C0(CPU *c) {
    uint32_t dst = ARG(0), src = ARG(1), n = ARG(2), sp = c->r[4];
    if (n >= 256 || (dst & 3) || c->df || src > UINT32_MAX - n ||
            dst > UINT32_MAX - n || (dst > src && dst - src < n) ||
            (dst < sp + 16 && dst + n > sp - 12)) {
        __real_f_9812C0(c);
        return;
    }

    // Preserve the temporary stack writes and the final values of both
    // scratch registers as well as the cdecl result, including zero length.
    M32(sp - 4) = c->r[5];
    M32(sp - 8) = c->r[7];
    M32(sp - 12) = c->r[6];
    if (n) memmove(MEM + dst, MEM + src, n);
    c->r[1] = n < 32 ? n / 4 : 0;
    c->r[2] = n & 3;
    RETC(dst);
}
#endif
