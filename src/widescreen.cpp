// The Polar Express (GBA): 16:9 margins.
//
// The level is drawn on 256px ring-buffered text layers, so only 16 spare
// pixels exist and the 22px-per-side margins must come from the level data.
// Each layer has a map object in IWRAM:
//   +04/+08 camera x/y (20.12 fixed)   +14 IWRAM shadow of its screenblock
//   +1C level struct {s16 w, s16 h, u32 map, u32 _, u32 defs}
//   +2C non-zero for streamed-graphics layers (not handled)
//   +3C/+40 tile wrap masks
// map[] holds u16 2x2 metatile ids (bit14 hflip, bit15 vflip); defs[] holds
// 4 screen entries per metatile. A layer is only used after its decode is
// checked against what is actually on screen, so anything else gets side bars.
#include "widescreen.h"
#include <cstring>

extern "C" int (*g_ws_tilemap_provider)(int bg, int hw_x, int screen_y, std::uint16_t* out_entry);
extern "C" int g_ws_pillarbox;
extern "C" int (*g_ws_obj_x_provider)(int raw_x, int* out_x);

namespace {

struct Mem { const gbarecomp::ExtendedViewFrameInfo* f; };
// The runtime passes a temporary; keep a copy for the scanline callbacks.
gbarecomp::ExtendedViewFrameInfo g_info;

const std::uint8_t* at(const Mem& m, std::uint32_t a, std::uint32_t n) {
    const std::uint32_t off = a & 0x00FFFFFFu;
    switch (a >> 24) {
        case 2: return off + n <= 0x40000 ? m.f->ewram + off : nullptr;
        case 3: return off + n <= 0x8000 ? m.f->iwram + off : nullptr;
        case 8: return off + n <= m.f->rom_size ? m.f->rom + off : nullptr;
        default: return nullptr;
    }
}
std::uint32_t rd32(const std::uint8_t* p) { std::uint32_t v; std::memcpy(&v, p, 4); return v; }
std::uint16_t rd16(const std::uint8_t* p) { std::uint16_t v; std::memcpy(&v, p, 2); return v; }

struct Layer {
    bool ok = false;
    std::int32_t cam_x = 0, cam_y = 0;
    std::uint32_t mask_x = 0, mask_y = 0, map = 0, defs = 0;
    int width = 0, height = 0;
};

Layer g_layer[4];
std::uint32_t g_obj[4];  // last IWRAM offset that matched each background
Mem g_mem{};

// Screen entry at world tile (tx, ty), or -1 outside the level.
int tile(const Layer& l, std::uint32_t tx, std::uint32_t ty) {
    tx &= l.mask_x;
    ty &= l.mask_y;
    if (tx >= static_cast<std::uint32_t>(l.width) * 2 || ty >= static_cast<std::uint32_t>(l.height) * 2)
        return -1;
    const auto* cell = at(g_mem, l.map + ((ty >> 1) * l.width + (tx >> 1)) * 2, 2);
    if (!cell) return -1;
    const unsigned m = rd16(cell), hf = (m >> 14) & 1, vf = m >> 15;
    const auto* def = at(g_mem, l.defs + (m & 0x3FFF) * 8 + (((ty & 1) ^ vf) * 2 + ((tx & 1) ^ hf)) * 2, 2);
    if (!def) return -1;
    return rd16(def) ^ (hf << 10) ^ (vf << 11);
}

// Full camera coordinate that agrees with the 8-bit hardware scroll register.
std::int32_t unwrap(std::int32_t cam, unsigned reg) {
    return cam + static_cast<std::int32_t>((reg - static_cast<unsigned>(cam) + 128u) & 255u) - 128;
}

bool try_object(std::uint32_t off, int bg, Layer& out) {
    const std::uint8_t* o = g_mem.f->iwram + off;
    const std::uint32_t shadow = rd32(o + 0x14), level = rd32(o + 0x1C);
    if ((shadow >> 24) != 3 || rd32(o + 0x2C) != 0) return false;
    const auto* sh = at(g_mem, shadow, 0x800);
    const auto* l = at(g_mem, level, 16);
    if (!sh || !l) return false;

    const std::uint8_t* io = g_mem.f->io;
    const std::uint16_t cnt = rd16(io + 0x08 + bg * 2);
    if (cnt >> 14) return false;  // only 256x256 layers are decoded
    const std::uint8_t* screen = g_mem.f->vram + ((cnt >> 8) & 31) * 0x800;

    Layer c;
    c.width = static_cast<std::int16_t>(rd16(l));
    c.height = static_cast<std::int16_t>(rd16(l + 2));
    if (c.width <= 0 || c.height <= 0 || c.width > 4096 || c.height > 4096) return false;
    c.map = rd32(l + 4);
    c.defs = rd32(l + 12);
    c.mask_x = rd32(o + 0x3C);
    c.mask_y = rd32(o + 0x40);
    c.cam_x = unwrap(static_cast<std::int32_t>(rd32(o + 4)) >> 12, rd16(io + 0x10 + bg * 4) & 511);
    c.cam_y = unwrap(static_cast<std::int32_t>(rd32(o + 8)) >> 12, rd16(io + 0x12 + bg * 4) & 511);

    int good = 0, total = 0;
    for (int y = 4; y < 160; y += 16) {
        for (int x = 4; x < 240; x += 16) {
            const std::uint32_t tx = static_cast<std::uint32_t>(c.cam_x + x) >> 3;
            const std::uint32_t ty = static_cast<std::uint32_t>(c.cam_y + y) >> 3;
            const int want = tile(c, tx, ty);
            ++total;
            good += want >= 0 && want == rd16(screen + ((ty & 31) * 32 + (tx & 31)) * 2);
        }
    }
    if (good * 100 < total * 95) return false;
    c.ok = true;
    out = c;
    return true;
}

int provide(int bg, int hw_x, int screen_y, std::uint16_t* out) {
    const Layer& l = g_layer[bg & 3];
    if (!l.ok) return 0;
    // Past the ends of a non-wrapping level, repeat its outermost column.
    int world_x = l.cam_x + hw_x;
    if (l.mask_x >= static_cast<std::uint32_t>(l.width) * 2) {
        if (world_x < 0) world_x = 0;
        if (world_x >= l.width * 16) world_x = l.width * 16 - 1;
    }
    const int e = tile(l, static_cast<std::uint32_t>(world_x) >> 3,
                       static_cast<std::uint32_t>(l.cam_y + screen_y) >> 3);
    if (e < 0) return 0;
    *out = static_cast<std::uint16_t>(e);
    return 1;
}

// Sprite X is 9 bits, so 256..261 would read as negative. Those values are the
// right margin here: no sprite ever starts that far to the left.
int g_right = 240;
int obj_x(int raw_x, int* out_x) {
    if (raw_x >= 240 && raw_x < g_right) { *out_x = raw_x; return 1; }
    return 0;
}

// The game's sprite builder clips against {left, top, right, bottom} in IWRAM.
void set_sprite_clip(const gbarecomp::ExtendedViewFrameInfo& f, bool wide) {
    auto* iwram = const_cast<std::uint8_t*>(f.iwram);
    const std::uint32_t ptr = rd32(iwram + 0x72E8);
    if ((ptr >> 24) != 3 || (ptr & 0xFFFFFF) + 16 > 0x8000) return;
    std::uint8_t* rect = iwram + (ptr & 0xFFFFFF);
    const auto left = static_cast<std::int32_t>(rd32(rect));
    const auto right = static_cast<std::int32_t>(rd32(rect + 8));
    const int el = f.extra_left, er = f.extra_right;
    // Only ever touch the full-screen rectangle (native or already widened).
    if (rd32(rect + 4) != 0 || rd32(rect + 12) != 160) return;
    if (!((left == 0 && right == 240) || (left == -el && right == 240 + er))) return;
    const std::int32_t new_left = wide ? -el : 0, new_right = wide ? 240 + er : 240;
    std::memcpy(rect, &new_left, 4);
    std::memcpy(rect + 8, &new_right, 4);
}

}  // namespace

void polar_widescreen_frame(const gbarecomp::ExtendedViewFrameInfo* f) {
    g_info = *f;
    g_mem.f = &g_info;
    for (auto& l : g_layer) l.ok = false;
    const std::uint16_t dispcnt = rd16(f->io);
    bool any_layer = false, all_layers = true;
    if (f->extra_left && (dispcnt & 7) == 0 && !(dispcnt & 0x80)) {
        for (int bg = 0; bg < 4; ++bg) {
            if (!(dispcnt & (0x100 << bg))) continue;
            bool found = g_obj[bg] && try_object(g_obj[bg], bg, g_layer[bg]);
            for (std::uint32_t off = 0; !found && off + 0x44 <= 0x8000; off += 4) {
                found = try_object(off, bg, g_layer[bg]);
                if (found) g_obj[bg] = off;
            }
            any_layer |= found;
            all_layers &= found;
        }
    }
    g_ws_tilemap_provider = provide;
    const bool wide = any_layer && all_layers;
    g_ws_pillarbox = !wide;
    g_right = wide ? 240 + static_cast<int>(f->extra_right) : 240;
    g_ws_obj_x_provider = obj_x;
    set_sprite_clip(*f, wide);
}
