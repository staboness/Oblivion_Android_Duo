#if defined(__ANDROID__) && defined(GAME_OBLIVION) && defined(DUO_VERTEX_STREAM)
#include "rt.h"
#include <string.h>

// Oblivion 1.2.0.416, vertex attribute upload. Specialize the copy size
// once per stream so the indexed path avoids a guest CRT call per vertex.
extern void __real_f_76E610(CPU *);

static inline bool overlaps(uint32_t a, uint64_t end_a, uint32_t b, uint64_t end_b) {
    return a < end_b && b < end_a;
}

static inline __attribute__((always_inline)) void copy_stream(
        uint32_t dst, uint32_t out_stride, uint32_t src, uint32_t in_stride,
        uint32_t indices, uint32_t count, uint32_t size) {
    if (!indices && in_stride == size && out_stride == size) {
        memcpy(MEM + dst, MEM + src, count * size);
        return;
    }
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t vertex = indices ? M16(indices + 2 * i) : i;
        memcpy(MEM + dst + i * out_stride, MEM + src + vertex * in_stride, size);
    }
}

void __wrap_f_76E610(CPU *c) {
    uint32_t sp = c->r[4], desc = ARG(0);
    if (!desc || desc > UINT32_MAX - 0x28 || sp < 56 || sp > UINT32_MAX - 8 ||
        overlaps(desc, desc + 0x28, sp - 56, sp + 8)) goto original;

    uint32_t n = M16(desc + 8), indices = M32(desc + 0x0c);
    uint32_t src = M32(desc + 0x10), width = M32(desc + 0x14);
    uint32_t in_stride = indices ? 4u * M16(desc + 4) : M32(desc + 0x18);
    uint32_t step = M32(desc + 0x1c), out_stride = M32(desc + 0x20);
    uint32_t dst = M32(desc + 0x24);
    if (!n || !src || !dst || c->df || ((dst | out_stride) & 3)) goto original;

    // Bound indexed reads by the largest possible 16-bit index. Leave
    // wrapping or aliasing guest ranges to the original ordered loop.
    uint64_t src_end = src + (uint64_t)(indices ? UINT16_MAX : n - 1) * in_stride + width;
    uint64_t dst_end = dst + (uint64_t)(n - 1) * out_stride + width;
    uint64_t idx_end = (uint64_t)indices + 2 * n;
    if (src_end > UINT32_MAX || dst_end > UINT32_MAX || idx_end > UINT32_MAX ||
        overlaps(src, src_end, dst, dst_end) || overlaps(dst, dst_end, desc, desc + 0x28) ||
        overlaps(src, src_end, sp - 56, sp + 8) || overlaps(dst, dst_end, sp - 56, sp + 8) ||
        (indices && (overlaps(indices, idx_end, dst, dst_end) ||
                     overlaps(indices, idx_end, sp - 56, sp + 8)))) goto original;

    switch (width) {
        case 4:  copy_stream(dst, out_stride, src, in_stride, indices, n, 4);  break;
        case 8:  copy_stream(dst, out_stride, src, in_stride, indices, n, 8);  break;
        case 12: copy_stream(dst, out_stride, src, in_stride, indices, n, 12); break;
        case 16: copy_stream(dst, out_stride, src, in_stride, indices, n, 16); break;
        default: goto original;
    }

    // Reproduce the cdecl scratch registers and guest stack, including the
    // final short-copy frame for indexed attributes and packed colors.
    M32(sp - 16) = c->r[3];
    M32(sp - 20) = c->r[5];
    M32(sp - 24) = c->r[6];
    M32(sp - 28) = c->r[7];
    M32(sp - 12) = n * step;
    M32(sp + 4) = indices ? indices : step;
    if (!indices) M32(sp - 4) = out_stride;
    if (indices || width == 4) {
        uint32_t last = indices ? M16(indices + 2 * (n - 1)) : n - 1;
        M32(sp - 8) = indices ? in_stride / 4 : n;
        M32(sp - 32) = width;
        M32(sp - 36) = src + last * in_stride;
        M32(sp - 40) = dst + (n - 1) * out_stride;
        M32(sp - 44) = indices ? 0x76E6B1 : 0x76E71B;
        M32(sp - 48) = indices ? n : in_stride;
        M32(sp - 52) = desc;
        M32(sp - 56) = dst + (n - 1) * out_stride;
        c->r[1] = indices ? width / 4 : n;
        c->r[2] = step;
    } else {
        c->r[1] = out_stride;
        c->r[2] = 0;
    }
    RETC(n * step);

original:
    __real_f_76E610(c);
}
#endif
