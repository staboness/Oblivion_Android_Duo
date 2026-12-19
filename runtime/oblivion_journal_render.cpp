#if defined(__ANDROID__) && defined(GAME_OBLIVION)
#include "oblivion_journal_render_device.h"
#include <SDL2/SDL.h>
#include <array>
#include <memory>

using namespace oblivion_ui;
using namespace oblivion_journal_render;

bool oblivion_journal_rendering();
float oblivion_journal_preview_angle();
extern "C" void __real_f_57F170(CPU *);

namespace {
constexpr uint32_t interface_3d_scene = 0xB333D4;
Surface blur_target;
IDirect3DDevice9 *blur_device = nullptr;

void blur_background() {
    auto *d = device();
    IDirect3DSurface9 *surface = nullptr;
    if (!d || FAILED(d->GetRenderTarget(0, &surface)) || !surface) return;
    Surface back(surface);
    D3DSURFACE_DESC source;
    if (FAILED(back->GetDesc(&source)) || source.Width < 64 || source.Height < 48) return;
    UINT w = source.Width / 12;
    UINT h = source.Height / 12;
    D3DSURFACE_DESC downsampled;
    if (d != blur_device || !blur_target || FAILED(blur_target->GetDesc(&downsampled))
            || downsampled.Width != w || downsampled.Height != h || downsampled.Format != source.Format) {
        blur_target.reset();
        surface = nullptr;
        if (FAILED(d->CreateRenderTarget(w, h, source.Format, D3DMULTISAMPLE_NONE, 0, FALSE, &surface, nullptr))) return;
        blur_target.reset(surface);
        blur_device = d;
    }
    if (SUCCEEDED(d->StretchRect(back.get(), nullptr, blur_target.get(), nullptr, D3DTEXF_LINEAR))) {
        d->StretchRect(blur_target.get(), nullptr, back.get(), nullptr, D3DTEXF_LINEAR);
    }
}

} // namespace

void oblivion_journal_release_render_target() {
    blur_target.reset();
    blur_device = nullptr;
}

extern "C" void __wrap_f_57F170(CPU *cpu) {
    uint32_t manager = cpu->r[1];
    if (!oblivion_journal_rendering() || manager != M32(interface_manager) || !guest_range(manager, 0x64)) {
        __real_f_57F170(cpu);
        return;
    }
    uint32_t scene = M32(interface_3d_scene);
    uint32_t model = M32(manager + 0x60);
    uint32_t camera = guest_range(scene, 0xE0) ? M32(scene + 0xDC) : 0;
    blur_background();
    if (!guest_range(model, 0xDC) || M32(model) != 0xA7E38C || !M16(model + 0xB6)
            || !guest_range(camera, 0x124) || M32(camera) != 0xA7E4C4 || M32(manager + 4) != scene) {
        __real_f_57F170(cpu);
        return;
    }

    // The menu renderer consumes these transforms after culling. Keep the
    // adjustment for the whole render pass, then restore the engine camera.
    std::array<float, 9> rotation;
    std::array<float, 4> frustum;
    std::memcpy(rotation.data(), GPTR(model + 0x30), sizeof(rotation));
    std::memcpy(frustum.data(), GPTR(camera + 0xEC), sizeof(frustum));
    uint16_t flags = M16(model + node_flags);
    M16(model + node_flags) &= ~app_culled;
    float angle = oblivion_journal_preview_angle();
    float cs = std::cos(angle), sn = std::sin(angle);
    for (int i = 0; i < 3; ++i) {
        MF32(model + 0x30 + i * 4) = cs * rotation[i] - sn * rotation[i + 3];
        MF32(model + 0x3C + i * 4) = sn * rotation[i] + cs * rotation[i + 3];
    }
    constexpr uint32_t update_model = 0x70A0D0;
    constexpr uint32_t update_camera = 0x70D430;
    const uint32_t args[] = {0, 0};
    call(cpu, update_model, model, 2, args);

    float point[3];
    for (int i = 0; i < 3; ++i) point[i] = MF32(model + 0x20 + i * 4) - MF32(camera + 0x88 + i * 4);
    const float *basis = static_cast<const float *>(GPTR(camera + 0x64));
    float depth = point[0] * basis[0] + point[1] * basis[3] + point[2] * basis[6];
    float divisor = M8(camera + 0x104) ? 1.f : depth;
    // Give the equipped character room to turn in the full-screen preview.
    constexpr float preview_zoom_out = 2.25f;
    float half_width = (frustum[1] - frustum[0]) * .5f * preview_zoom_out;
    float half_height = (frustum[2] - frustum[3]) * .5f * preview_zoom_out;
    if (std::isfinite(divisor) && divisor > 0 && half_width > 0 && half_height > 0) {
        float right = (point[0] * basis[2] + point[1] * basis[5] + point[2] * basis[8]) / divisor;
        float up = (point[0] * basis[1] + point[1] * basis[4] + point[2] * basis[7]) / divisor;
        if (std::isfinite(right) && std::isfinite(up) && std::abs(right) < 8 * half_width && std::abs(up) < 8 * half_height) {
            MF32(camera + 0xEC) = right - half_width;
            MF32(camera + 0xF0) = right + half_width;
            MF32(camera + 0xF4) = up + half_height;
            MF32(camera + 0xF8) = up - half_height;
            call(cpu, update_camera, camera);
        }
    }
    __real_f_57F170(cpu);
    std::memcpy(GPTR(model + 0x30), rotation.data(), sizeof(rotation));
    std::memcpy(GPTR(camera + 0xEC), frustum.data(), sizeof(frustum));
    M16(model + node_flags) = flags;
    call(cpu, update_model, model, 2, args);
    call(cpu, update_camera, camera);
}
#endif
