#pragma once

extern "C" {
#include "rt.h"
}
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <string_view>

namespace oblivion_ui {
constexpr uint32_t interface_manager = 0x00B3A6E0;
constexpr uint32_t interface_scene = 0x00B333D0;
constexpr uint32_t first_menu = 0x3E9;
constexpr uint32_t tile_menu_array = 0x00B13970;
constexpr uint16_t visible = 0xFA1;
constexpr uint16_t alpha = 0xFA7;
constexpr uint16_t id = 0xFA8;
constexpr uint16_t list_index = 0xFAA;
constexpr uint16_t y = 0xFAC;
constexpr uint16_t x = 0xFAD;
constexpr uint16_t user = 0xFAE;
constexpr uint16_t height = 0xFCA;
constexpr uint16_t width = 0xFCB;
constexpr uint16_t text = 0xFDE;
constexpr uint16_t filename = 0xFE6;
constexpr uint32_t scene_node = 0x24;
constexpr uint32_t node_flags = 0x18;
constexpr uint16_t app_culled = 1;

inline bool guest_range(uint32_t address, uint32_t bytes) {
    return address >= 0x10000 && address <= UINT32_MAX - bytes;
}

inline void quote(std::string &json, std::string_view value) {
    json += '"';
    for (unsigned char c : value) {
        if (c == '"' || c == '\\') { json += '\\'; json += c; }
        else if (c == '\n') json += "\\n";
        else if (c == '\r') json += "\\n";
        else if (c == '\t') json += ' ';
        else if (c >= 32) json += c;
    }
    json += '"';
}

inline std::string read_bs_string(uint32_t address, size_t limit) {
    if (!guest_range(address, 8)) return {};
    uint32_t data = M32(address);
    size_t size = std::min<size_t>(M16(address + 4), limit);
    if (!size || !guest_range(data, static_cast<uint32_t>(size))) return {};
    return std::string(GSTR(data), strnlen(GSTR(data), size));
}

inline uint32_t value(uint32_t tile, uint16_t trait) {
    if (!guest_range(tile, 0x20)) return 0;
    uint32_t link = M32(tile + 0x18);
    for (unsigned i = 0; i < 128 && guest_range(link, 12); ++i, link = M32(link)) {
        uint32_t v = M32(link + 8);
        if (guest_range(v, 0x1C) && M16(v + 0x18) == trait) return v;
    }
    return 0;
}

inline float number(uint32_t tile, uint16_t trait, float otherwise = 0) {
    uint32_t v = value(tile, trait);
    if (!v || M8(v + 0x1A) != 1) return otherwise;
    float result = MF32(v + 4);
    return std::isfinite(result) ? result : otherwise;
}

inline std::string string(uint32_t tile, uint16_t trait, size_t limit = 750) {
    uint32_t v = value(tile, trait);
    return v && M8(v + 0x1A) == 0 ? read_bs_string(v + 8, limit) : std::string{};
}

inline uint32_t menu_tile(uint32_t menu_id) {
    uint32_t index = menu_id - first_menu;
    if (M16(tile_menu_array + 8) <= index) return 0;
    uint32_t array = M32(tile_menu_array + 4);
    return guest_range(array, (index + 1) * 4) ? M32(array + index * 4) : 0;
}

inline uint32_t menu_object(uint32_t tile) {
    return guest_range(tile, 0x48) ? M32(tile + 0x44) : 0;
}

template <typename Visit>
bool children(uint32_t tile, Visit visit, unsigned limit = 2048) {
    if (!guest_range(tile, 0x40)) return false;
    uint32_t link = M32(tile + 0x34);
    for (unsigned i = 0; i < limit && guest_range(link, 12); ++i, link = M32(link)) {
        uint32_t child = M32(link + 8);
        if (guest_range(child, 0x40) && visit(child)) return true;
    }
    return false;
}

inline uint32_t find_tile(uint32_t tile, const char *name, int depth = 14) {
    if (!depth || !guest_range(tile, 0x40)) return 0;
    if (read_bs_string(tile + 8, 120) == name) return tile;
    uint32_t result = 0;
    children(tile, [&](uint32_t child) { return (result = find_tile(child, name, depth - 1)) != 0; });
    return result;
}

inline uint32_t call(CPU *cpu, uint32_t function, uint32_t self, int argc = 0, const uint32_t *args = nullptr) {
    CPU saved = *cpu;
    if (self) cpu->r[1] = self;
    uint32_t result = rt_invoke(cpu, function, argc, args);
    *cpu = saved;
    return result;
}
}
