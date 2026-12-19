#pragma once
#include "d3d9_bridge.h"
#include "oblivion_ui.h"
#include <memory>

namespace oblivion_journal_render {
using namespace oblivion_ui;
constexpr uint32_t ni_dx9_renderer = 0xB3F928;

struct ReleaseSurface {
    void operator()(IDirect3DSurface9 *surface) const { if (surface) surface->Release(); }
};
using Surface = std::unique_ptr<IDirect3DSurface9, ReleaseSurface>;
inline IDirect3DDevice9 *device() {
    uint32_t renderer = M32(ni_dx9_renderer);
    uint32_t handle = guest_range(renderer, 0x284) ? M32(renderer + 0x280) : 0;
    return guest_range(handle, 12) ? static_cast<IDirect3DDevice9 *>(com_host_if(handle, IFACE_IDirect3DDevice9)) : nullptr;
}

} // namespace oblivion_journal_render
