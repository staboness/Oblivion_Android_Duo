#if defined(__ANDROID__) && defined(GAME_OBLIVION)
#include "d3d9_bridge.h"
#include "oblivion_ui.h"
#include <jni.h>
#include <array>
#include <memory>
#include <mutex>
#include <vector>

using namespace oblivion_ui;

bool oblivion_journal_rendering();
float oblivion_journal_preview_angle();
extern "C" void __real_f_57F170(CPU *);

namespace {
constexpr uint32_t interface_3d_scene = 0xB333D4;
constexpr uint32_t ni_dx9_renderer = 0xB3F928;

struct ReleaseSurface {
    void operator()(IDirect3DSurface9 *surface) const { if (surface) surface->Release(); }
};
using Surface = std::unique_ptr<IDirect3DSurface9, ReleaseSurface>;
Surface blur_target;
IDirect3DDevice9 *blur_device = nullptr;

std::mutex map_lock;
std::shared_ptr<const std::vector<uint8_t>> local_image;
uint32_t image_revision = 0;
uint32_t local_root = 0;

IDirect3DDevice9 *device() {
    uint32_t renderer = M32(ni_dx9_renderer);
    uint32_t handle = guest_range(renderer, 0x284) ? M32(renderer + 0x280) : 0;
    return guest_range(handle, 12) ? static_cast<IDirect3DDevice9 *>(com_host_if(handle, IFACE_IDirect3DDevice9)) : nullptr;
}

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

struct MapCell {
    uint32_t geometry;
    float x, z;
};

IDirect3DTexture9 *map_texture(uint32_t geometry) {
    // The local-map builder attaches textured geometry directly to its NiNode.
    uint32_t link = M32(geometry + 0x98);
    for (unsigned i = 0; i < 10 && guest_range(link, 12); ++i, link = M32(link)) {
        uint32_t property = M32(link + 8);
        if (!guest_range(property, 0x30) || M32(property) != 0xA7DB5C) continue; // NiTexturingProperty
        uint32_t maps = M32(property + 0x20);
        uint32_t base = guest_range(maps, 4) ? M32(maps) : 0;
        uint32_t texture = guest_range(base, 12) ? M32(base + 8) : 0;
        uint32_t data = guest_range(texture, 0x28) ? M32(texture + 0x24) : 0;
        uint32_t handle = guest_range(data, 0x54) ? M32(data + 0x50) : 0;
        return guest_range(handle, 12) ? static_cast<IDirect3DTexture9 *>(com_host_if(handle, IFACE_IDirect3DTexture9)) : nullptr;
    }
    return nullptr;
}

bool read_map_cell(IDirect3DDevice9 *d, const MapCell &cell, uint8_t *pixels, size_t stride, unsigned side) {
    auto *texture = map_texture(cell.geometry);
    IDirect3DSurface9 *surface = nullptr;
    if (!texture || FAILED(texture->GetSurfaceLevel(0, &surface)) || !surface) return false;
    Surface source(surface);
    D3DSURFACE_DESC desc;
    if (FAILED(source->GetDesc(&desc)) || !desc.Width || !desc.Height || desc.Width > 2048 || desc.Height > 2048) return false;
    if (desc.Format != D3DFMT_X8R8G8B8 && desc.Format != D3DFMT_A8R8G8B8 && desc.Format != D3DFMT_R5G6B5) return false;
    surface = nullptr;
    if (FAILED(d->CreateOffscreenPlainSurface(desc.Width, desc.Height, desc.Format, D3DPOOL_SYSTEMMEM, &surface, nullptr))) return false;
    Surface copy(surface);
    if (FAILED(d->GetRenderTargetData(source.get(), copy.get()))) return false;
    D3DLOCKED_RECT locked;
    if (FAILED(copy->LockRect(&locked, nullptr, D3DLOCK_READONLY))) return false;
    for (unsigned y = 0; y < side; ++y) {
        const auto *line = static_cast<const uint8_t *>(locked.pBits) + (y * desc.Height / side) * locked.Pitch;
        auto *out = pixels + y * stride;
        for (unsigned x = 0; x < side; ++x, out += 4) {
            unsigned column = x * desc.Width / side;
            if (desc.Format == D3DFMT_R5G6B5) {
                uint16_t rgb;
                std::memcpy(&rgb, line + column * 2, sizeof(rgb));
                out[0] = (rgb & 31) * 255 / 31;
                out[1] = ((rgb >> 5) & 63) * 255 / 63;
                out[2] = ((rgb >> 11) & 31) * 255 / 31;
            } else {
                std::memcpy(out, line + column * 4, 3);
            }
            out[3] = 255;
        }
    }
    copy->UnlockRect();
    return true;
}
} // namespace

void oblivion_journal_release_render_target() {
    blur_target.reset();
    blur_device = nullptr;
}

uint32_t oblivion_journal_local_map(uint32_t tile) {
    if (tile == local_root && local_image) return image_revision;
    if (!tile) {
        std::lock_guard<std::mutex> lock(map_lock);
        local_root = 0;
        local_image.reset();
        return 0;
    }
    uint32_t node = guest_range(tile, 0x28) ? M32(tile + scene_node) : 0;
    if (!guest_range(node, 0xBC)) return 0;
    uint32_t data = M32(node + 0xB0);
    uint16_t count = M16(node + 0xB6);
    if (!count || count > 64 || !guest_range(data, count * 4)) return 0;
    std::vector<MapCell> cells;
    float min_x = 0, max_x = 0, min_z = 0, max_z = 0;
    for (unsigned i = 0; i < count; ++i) {
        uint32_t geometry = M32(data + i * 4);
        if (!guest_range(geometry, 0xAC)) continue;
        float gx = MF32(geometry + 0x54), gz = MF32(geometry + 0x5C);
        if (!std::isfinite(gx) || !std::isfinite(gz) || std::abs(gx) > 32768 || std::abs(gz) > 32768) continue;
        min_x = cells.empty() ? gx : std::min(min_x, gx);
        max_x = cells.empty() ? gx : std::max(max_x, gx);
        min_z = cells.empty() ? gz : std::min(min_z, gz);
        max_z = cells.empty() ? gz : std::max(max_z, gz);
        cells.push_back({geometry, gx, gz});
    }
    if (cells.empty()) return 0;
    // Oblivion's local-map tiles are placed at 512-unit intervals in its UI scene.
    constexpr float step = 512;
    constexpr unsigned tile_pixels = 160;
    unsigned columns = std::lround((max_x - min_x) / step) + 1;
    unsigned rows = std::lround((max_z - min_z) / step) + 1;
    auto *d = device();
    if (columns > 8 || rows > 8 || !d) return 0;
    uint32_t w = columns * tile_pixels, h = rows * tile_pixels;
    size_t stride = w * 4;
    constexpr unsigned header = 54;
    auto bitmap = std::make_shared<std::vector<uint8_t>>(header + stride * h);
    auto *bytes = bitmap->data();
    auto put = [&](unsigned offset, uint32_t value) { std::memcpy(bytes + offset, &value, 4); };
    bytes[0] = 'B';
    bytes[1] = 'M';
    put(2, bitmap->size());
    put(10, header);
    put(14, 40);
    put(18, w);
    put(22, 0u - h);
    put(26, 1 | (32 << 16));
    bool copied = false;
    for (const auto &cell : cells) {
        unsigned col = std::lround((cell.x - min_x) / step);
        unsigned row = std::lround((max_z - cell.z) / step);
        auto *pixels = bytes + header + row * tile_pixels * stride + col * tile_pixels * 4;
        copied |= read_map_cell(d, cell, pixels, stride, tile_pixels);
    }
    if (!copied) return 0;
    std::lock_guard<std::mutex> lock(map_lock);
    local_image = std::move(bitmap);
    local_root = tile;
    return ++image_revision;
}

extern "C" JNIEXPORT jbyteArray JNICALL
Java_com_tj_oblivion_DuoJournal_readLocalMap(JNIEnv *env, jclass, jint revision) {
    std::shared_ptr<const std::vector<uint8_t>> image;
    {
        std::lock_guard<std::mutex> lock(map_lock);
        if (static_cast<uint32_t>(revision) != image_revision) return nullptr;
        image = local_image;
    }
    if (!image) return nullptr;
    auto bytes = env->NewByteArray(image->size());
    if (bytes) env->SetByteArrayRegion(bytes, 0, image->size(), reinterpret_cast<const jbyte *>(image->data()));
    return bytes;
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
