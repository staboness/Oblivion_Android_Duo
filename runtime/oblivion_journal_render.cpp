#if defined(__ANDROID__) && defined(GAME_OBLIVION)
#include "d3d9_bridge.h"
#include "oblivion_ui.h"
#include <SDL2/SDL.h>
#include <jni.h>
#include <array>
#include <memory>
#include <mutex>
#include <vector>
#include <unordered_map>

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
std::shared_ptr<const std::vector<jint>> local_image;
uint32_t image_revision = 0;
uint32_t local_cell = 0;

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

using MapPixel = std::array<uint8_t, 4>; // BGRA, straight alpha
struct MapTexture {
    std::vector<MapPixel> pixels;
    bool scene = false;
};
using MapTextures = std::unordered_map<IDirect3DTexture9 *, MapTexture>;

IDirect3DTexture9 *map_texture(uint32_t geometry, bool &textured, bool &modulate) {
    // The local-map builder attaches textured geometry directly to its NiNode.
    uint32_t link = M32(geometry + 0x9C); // NiAVObject::m_propertyList.start
    for (unsigned i = 0; i < 10 && guest_range(link, 12); ++i, link = M32(link)) {
        uint32_t property = M32(link + 8);
        if (!guest_range(property, 0x30) || M32(property) != 0xA7DB5C) continue; // NiTexturingProperty
        uint32_t maps = M32(property + 0x20);
        uint32_t base = guest_range(maps, 4) ? M32(maps) : 0;
        uint32_t texture = guest_range(base, 12) ? M32(base + 8) : 0;
        textured = texture != 0;
        modulate = (M16(property + 0x18) & 0xE) != 0;
        uint32_t data = guest_range(texture, 0x28) ? M32(texture + 0x24) : 0;
        uint32_t handle = guest_range(data, 0x54) ? M32(data + 0x50) : 0;
        return guest_range(handle, 12) ? static_cast<IDirect3DTexture9 *>(com_host_if(handle, IFACE_IDirect3DTexture9)) : nullptr;
    }
    return nullptr;
}

bool read_map_texture(IDirect3DDevice9 *d, IDirect3DTexture9 *texture, MapTexture &result, unsigned side) {
    IDirect3DSurface9 *surface = nullptr;
    if (!d || !texture || FAILED(texture->GetSurfaceLevel(0, &surface)) || !surface) return false;
    Surface source(surface);
    D3DSURFACE_DESC desc;
    if (FAILED(source->GetDesc(&desc)) || !desc.Width || !desc.Height || desc.Width > 2048 || desc.Height > 2048) return false;
    const bool bc = desc.Format == D3DFMT_DXT1 || desc.Format == D3DFMT_DXT2
        || desc.Format == D3DFMT_DXT3 || desc.Format == D3DFMT_DXT4 || desc.Format == D3DFMT_DXT5;
    result.scene = (desc.Usage & D3DUSAGE_RENDERTARGET) != 0;
    if (!bc && desc.Format != D3DFMT_X8R8G8B8 && desc.Format != D3DFMT_A8R8G8B8
            && desc.Format != D3DFMT_R5G6B5 && desc.Format != D3DFMT_A8
            && desc.Format != D3DFMT_L8) return false;
    D3DLOCKED_RECT locked;
    Surface copy;
    IDirect3DSurface9 *readable = source.get();
    // A render target can have a stale CPU shadow. Read the actual GPU
    // contents first; managed/file-backed textures can be locked directly.
    if (result.scene) {
        surface = nullptr;
        if (SUCCEEDED(d->CreateRenderTarget(desc.Width, desc.Height, desc.Format,
                                            D3DMULTISAMPLE_NONE, 0, TRUE, &surface, nullptr)) && surface) {
            copy.reset(surface);
            HRESULT read = d->StretchRect(source.get(), nullptr, copy.get(), nullptr, D3DTEXF_NONE);
            if (SUCCEEDED(read)) readable = copy.get();
        }
        if (readable == source.get()) {
            surface = nullptr;
            if (SUCCEEDED(d->CreateOffscreenPlainSurface(desc.Width, desc.Height, desc.Format,
                                                           D3DPOOL_SYSTEMMEM, &surface, nullptr)) && surface) {
                copy.reset(surface);
                if (SUCCEEDED(d->GetRenderTargetData(source.get(), copy.get()))) readable = copy.get();
            }
        }
    }
    if (FAILED(readable->LockRect(&locked, nullptr, D3DLOCK_READONLY))) return false;
    std::vector<MapPixel> decoded;
    if (bc) {
        decoded.resize(desc.Width * desc.Height);
        bool ok = decode_bc_surface(desc.Format, static_cast<const uint8_t *>(locked.pBits),
                                    locked.Pitch, desc.Width, desc.Height, reinterpret_cast<uint8_t *>(decoded.data()));
        readable->UnlockRect();
        if (!ok) return false;
    }
    result.pixels.resize(side * side);
    auto *pixels = reinterpret_cast<uint8_t *>(result.pixels.data());
    size_t stride = side * 4;
    bool rgb = false, opaque = false;
    for (unsigned y = 0; y < side; ++y) {
        const auto *line = bc
            ? reinterpret_cast<const uint8_t *>(decoded.data() + (y * desc.Height / side) * desc.Width)
            : static_cast<const uint8_t *>(locked.pBits) + (y * desc.Height / side) * locked.Pitch;
        auto *out = pixels + y * stride;
        for (unsigned x = 0; x < side; ++x, out += 4) {
            unsigned column = x * desc.Width / side;
            if (desc.Format == D3DFMT_R5G6B5) {
                uint16_t rgb;
                std::memcpy(&rgb, line + column * 2, sizeof(rgb));
                out[0] = (rgb & 31) * 255 / 31;
                out[1] = ((rgb >> 5) & 63) * 255 / 63;
                out[2] = ((rgb >> 11) & 31) * 255 / 31;
                out[3] = 255;
            } else if (desc.Format == D3DFMT_A8) {
                out[0] = out[1] = out[2] = 255; out[3] = line[column];
            } else if (desc.Format == D3DFMT_L8) {
                out[0] = out[1] = out[2] = line[column]; out[3] = 255;
            } else {
                std::memcpy(out, line + column * 4, 4);
                if (desc.Format == D3DFMT_X8R8G8B8) out[3] = 255;
            }
            rgb |= out[0] || out[1] || out[2];
            opaque |= out[3] != 0;
        }
    }
    if (!bc) readable->UnlockRect();
    // Some generated local-map textures carry their RGB image with an
    // unused alpha channel. Android premultiplies that channel to zero.
    if (rgb && !opaque && desc.Format != D3DFMT_A8) {
        for (unsigned y = 0; y < side; ++y)
            for (unsigned x = 0; x < side; ++x) pixels[y * stride + x * 4 + 3] = 255;
    }
    // Never cache a completely empty render target as a finished map tile.
    if ((desc.Format != D3DFMT_A8 && rgb) || opaque) return true;
    result.pixels.clear();
    return false;
}
// Composite the native color/visibility layer with its texture. Both local
// map meshes are generated by the original game's local-map builder with
// 17x17 vertices in the X/Z plane. No guest geometry is changed here.
struct MapVertex {
    float x, y, u, v;
    std::array<float, 4> color;
};

void blend_pixel(uint8_t *out, const MapPixel &src) {
    unsigned sa = src[3], da = out[3];
    if (!sa) return;
    unsigned total = sa * 255 + da * (255 - sa);
    for (unsigned i = 0; i < 3; ++i)
        out[i] = (src[i] * sa * 255 + out[i] * da * (255 - sa) + total / 2) / total;
    out[3] = (total + 127) / 255;
}

float edge(const MapVertex &a, const MapVertex &b, float x, float y) {
    return (b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x);
}

bool draw_map_cell(IDirect3DDevice9 *d, const MapCell &cell, uint8_t *pixels, size_t stride, unsigned side, MapTextures &textures) {
    uint32_t data = M32(cell.geometry + 0xB4);
    if (!guest_range(data, 0x58) || M32(data) != 0xA7F5A4) return false; // NiTriShapeData
    unsigned n = M16(data + 8), indices = M32(data + 0x44);
    if (!((n == 289 && indices == 1536) || (n == 4 && indices == 6))) return false;
    uint32_t positions = M32(data + 0x1C), colors = M32(data + 0x24);
    uint32_t uv = M32(data + 0x28), triangles = M32(data + 0x48);
    if (!guest_range(positions, n * 12) || !guest_range(triangles, indices * 2)
            || (colors && !guest_range(colors, n * 16)) || (uv && !guest_range(uv, n * 8))) return false;
    bool textured = false, modulate = true;
    auto *texture = map_texture(cell.geometry, textured, modulate);
    const MapTexture *texels = nullptr;
    if (textured) {
        if (!uv || !texture) return false;
        // Don't read back an undiscovered fog layer which is fully transparent.
        if (modulate && colors) {
            bool visible = false;
            for (unsigned i = 0; i < n; ++i) visible |= MF32(colors + i * 16 + 12) > 0;
            if (!visible) return false;
        }
        auto [it, inserted] = textures.try_emplace(texture);
        if (inserted) read_map_texture(d, texture, it->second, side);
        if (it->second.pixels.empty()) return false;
        texels = &it->second;
    } else if (!colors) return false;
    std::vector<MapVertex> vertices(n);
    for (unsigned i = 0; i < n; ++i) {
        float x = MF32(positions + i * 12), z = MF32(positions + i * 12 + 8);
        if (!std::isfinite(x) || !std::isfinite(z) || std::abs(x) > 257 || std::abs(z) > 257) return false;
        auto &v = vertices[i];
        v.x = (x + 256) * side / 512;
        v.y = (256 - z) * side / 512;
        v.u = uv ? MF32(uv + i * 8) : 0;
        v.v = uv ? MF32(uv + i * 8 + 4) : 0;
        if (!std::isfinite(v.u) || !std::isfinite(v.v)) return false;
        for (unsigned j = 0; j < 4; ++j) {
            float c = colors ? MF32(colors + i * 16 + j * 4) : 1;
            if (!std::isfinite(c)) return false;
            v.color[j] = std::clamp(c, 0.f, 1.f);
        }
    }
    for (unsigned i = 0; i < indices; ++i)
        if (M16(triangles + i * 2) >= n) return false;

    std::vector<MapPixel> layer(side * side);
    for (unsigned i = 0; i < indices; i += 3) {
        const auto &a = vertices[M16(triangles + i * 2)];
        const auto &b = vertices[M16(triangles + i * 2 + 2)];
        const auto &c = vertices[M16(triangles + i * 2 + 4)];
        float area = edge(a, b, c.x, c.y);
        if (std::abs(area) < 0.0001f) continue;
        int left = std::max(0, int(std::floor(std::min({a.x, b.x, c.x}))));
        int top = std::max(0, int(std::floor(std::min({a.y, b.y, c.y}))));
        int right = std::min(int(side), int(std::ceil(std::max({a.x, b.x, c.x}))));
        int bottom = std::min(int(side), int(std::ceil(std::max({a.y, b.y, c.y}))));
        for (int y = top; y < bottom; ++y) for (int x = left; x < right; ++x) {
            float wa = edge(b, c, x + .5f, y + .5f) / area;
            float wb = edge(c, a, x + .5f, y + .5f) / area;
            float wc = 1 - wa - wb;
            if (std::min({wa, wb, wc}) < -0.00001f) continue;
            MapPixel sample{255, 255, 255, 255};
            if (textured) {
                unsigned tx = std::min(side - 1, unsigned(std::clamp(wa*a.u + wb*b.u + wc*c.u, 0.f, 1.f) * side));
                unsigned ty = std::min(side - 1, unsigned(std::clamp(wa*a.v + wb*b.v + wc*c.v, 0.f, 1.f) * side));
                sample = texels->pixels[ty * side + tx];
            }
            if (!textured || modulate) for (unsigned j = 0; j < 4; ++j) {
                unsigned k = j == 3 ? 3 : 2 - j; // RGBA -> BGRA
                sample[j] = std::lround(sample[j] * std::clamp(wa*a.color[k] + wb*b.color[k] + wc*c.color[k], 0.f, 1.f));
            }
            layer[y * side + x] = sample;
        }
    }
    bool visible = false;
    bool detail = false;
    MapPixel first{};
    // Blend each pixel only once, including pixels on shared triangle edges.
    for (unsigned y = 0; y < side; ++y) for (unsigned x = 0; x < side; ++x) {
        const auto &p = layer[y * side + x];
        if (p[3]) {
            if (!visible) first = p;
            else detail |= p[0] != first[0] || p[1] != first[1] || p[2] != first[2];
            visible = true;
        }
        blend_pixel(pixels + y * stride + x * 4, p);
    }
    // A repeating paper background is not a successful terrain capture.
    return visible && detail && (!textured || texels->scene);
}
} // namespace

void oblivion_journal_release_render_target() {
    blur_target.reset();
    blur_device = nullptr;
}

uint32_t oblivion_journal_cached_map(uint32_t cell) {
    std::lock_guard<std::mutex> lock(map_lock);
    return cell && cell == local_cell && local_image ? image_revision : 0;
}

uint32_t oblivion_journal_local_map(uint32_t tile, uint32_t cell) {
    static uint32_t attempted_tile = 0, attempted_at = 0;
    if (!cell || cell != local_cell) {
        attempted_tile = 0;
        std::lock_guard<std::mutex> lock(map_lock);
        local_cell = cell;
        local_image.reset();
    }
    if (!cell) return 0;
    uint32_t now = SDL_GetTicks();
    // Re-read occasionally while the player explores the same cell: fog
    // and tile contents can change without replacing the native root.
    const bool cached = local_image != nullptr;
    const uint32_t previous = cached ? image_revision : 0;
    if (!tile || (cached && now - attempted_at < 5000u)
            || (tile == attempted_tile && now - attempted_at < 250u)) return previous;
    attempted_tile = tile;
    attempted_at = now;
    uint32_t node = guest_range(tile, 0x28) ? M32(tile + scene_node) : 0;
    if (!guest_range(node, 0xBC)) return previous;
    uint32_t data = M32(node + 0xB0);
    uint16_t count = M16(node + 0xB6);
    if (!count || count > 64 || !guest_range(data, count * 4)) return previous;
    std::vector<MapCell> cells;
    float min_x = 0, max_x = 0, min_z = 0, max_z = 0;
    for (unsigned i = 0; i < count; ++i) {
        uint32_t geometry = M32(data + i * 4);
        if (!guest_range(geometry, 0xC0)) continue;
        uint32_t type = M32(geometry);
        if (type != 0xA3FC04 && type != 0xA7ED5C) continue; // BSTriShape / NiTriShape
        float gx = MF32(geometry + 0x54), gz = MF32(geometry + 0x5C);
        if (!std::isfinite(gx) || !std::isfinite(gz) || std::abs(gx) > 32768 || std::abs(gz) > 32768) continue;
        min_x = cells.empty() ? gx : std::min(min_x, gx);
        max_x = cells.empty() ? gx : std::max(max_x, gx);
        min_z = cells.empty() ? gz : std::min(min_z, gz);
        max_z = cells.empty() ? gz : std::max(max_z, gz);
        cells.push_back({geometry, gx, gz});
    }
    if (cells.empty()) return previous;
    // Oblivion's local-map tiles are placed at 512-unit intervals in its UI scene.
    constexpr float step = 512;
    constexpr unsigned tile_pixels = 160;
    unsigned columns = std::lround((max_x - min_x) / step) + 1;
    unsigned rows = std::lround((max_z - min_z) / step) + 1;
    auto *d = device();
    if (columns > 8 || rows > 8) return previous;
    uint32_t w = columns * tile_pixels, h = rows * tile_pixels;
    size_t stride = w * 4;
    auto bitmap = std::make_shared<std::vector<jint>>(2 + w * h);
    (*bitmap)[0] = w;
    (*bitmap)[1] = h;
    auto *bytes = reinterpret_cast<uint8_t *>(bitmap->data() + 2);
    bool copied = false;
    MapTextures textures;
    // Each native tile may have multiple geometry layers. Do not overwrite
    // a rendered cell with its visibility mesh.
    for (const auto &cell : cells) {
        unsigned col = std::lround((cell.x - min_x) / step);
        unsigned row = std::lround((max_z - cell.z) / step);
        if (col >= columns || row >= rows) continue;
        auto *pixels = bytes + row * tile_pixels * stride + col * tile_pixels * 4;
        copied |= draw_map_cell(d, cell, pixels, stride, tile_pixels, textures);
    }
    if (!copied) return previous;
    // A layer with only a constant fill is not a map; retry until the
    // native cell artwork is available instead of caching an empty view.
    if (std::all_of(bitmap->begin() + 2, bitmap->end(), [&](jint p) { return p == (*bitmap)[2]; })) return previous;
    std::lock_guard<std::mutex> lock(map_lock);
    if (cached && *bitmap == *local_image) return image_revision;
    local_image = std::move(bitmap);
    return ++image_revision;
}

extern "C" JNIEXPORT jintArray JNICALL
Java_com_tj_oblivion_DuoJournal_readLocalMap(JNIEnv *env, jclass, jint revision) {
    std::shared_ptr<const std::vector<jint>> image;
    {
        std::lock_guard<std::mutex> lock(map_lock);
        if (static_cast<uint32_t>(revision) != image_revision) return nullptr;
        image = local_image;
    }
    if (!image) return nullptr;
    auto pixels = env->NewIntArray(image->size());
    if (pixels) env->SetIntArrayRegion(pixels, 0, image->size(), image->data());
    return pixels;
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
