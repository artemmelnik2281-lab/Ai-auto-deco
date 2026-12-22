#include "Deco.hpp"
#include <algorithm>
#include <cmath>
#include <random>
#include <unordered_map>

namespace deco {

// z layers in GD: B4=-3 B3=-1 B2=1 B1=3 T1=5 T2=7
static constexpr int B4 = -3, B3 = -1, B1 = 3, T1 = 5, T2 = 7;

std::vector<Style> const& presets() {
    using F = FillType; using E = EdgeType; using T = TopType; using B = BgType; using H = HazardType;
    static std::vector<Style> const list = {
        // name        fill           detail          edge            glow            bg             ground          types... glow width density
        {"Neon",       {10,10,25},    {30,20,70},     {0,255,255},    {0,180,255},    {10,5,35},     {15,10,50},     F::Inset,    E::Line,   T::None,     B::Frames,    H::Aura,    3, 2.f,  .5f},
        {"Hell",       {25,0,0},      {90,10,0},      {255,60,0},     {255,30,0},     {40,0,0},      {25,0,0},       F::Diamond,  E::Line,   T::Spires,   B::Mountains, H::Aura,    3, 2.5f, .6f},
        {"Ice",        {40,90,140},   {110,180,230},  {230,250,255},  {120,220,255},  {20,60,110},   {30,80,130},    F::Corners,  E::Line,   T::Icicles,  B::Diamonds,  H::Diamond, 2, 2.f,  .6f},
        {"Forest",     {45,30,15},    {80,55,25},     {80,220,60},    {150,255,90},   {20,55,40},    {25,45,20},     F::Checker,  E::Line,   T::Grass,    B::Mountains, H::None,    1, 3.f,  .8f},
        {"Space",      {8,8,20},      {25,25,60},     {180,160,255},  {140,90,255},   {3,3,15},      {10,8,30},      F::Cross,    E::Double, T::None,     B::Stars,     H::Aura,    2, 1.5f, .8f},
        {"City",       {20,20,28},    {255,205,90},   {120,130,160},  {255,170,60},   {25,20,55},    {15,15,25},     F::VStripes, E::Line,   T::Pillars,  B::City,      H::None,    1, 2.f,  .6f},
        {"Crystal",    {45,10,60},    {120,40,170},   {255,150,255},  {220,80,255},   {30,5,50},     {40,10,55},     F::Diamond,  E::Line,   T::Crystals, B::Diamonds,  H::Diamond, 2, 2.f,  .6f},
        {"Candy",      {255,120,170}, {255,190,215},  {255,255,255},  {255,140,200},  {120,200,255}, {255,110,170},  F::HStripes, E::Line,   T::None,     B::Bubbles,   H::Aura,    1, 3.f,  .7f},
        {"Matrix",     {0,15,0},      {0,90,25},      {60,255,90},    {0,255,60},     {0,8,0},       {0,20,5},       F::HStripes, E::Dashed, T::None,     B::Beams,     H::Cross,   2, 1.5f, .8f},
        {"Desert",     {190,130,60},  {150,95,40},    {255,220,140},  {255,190,90},   {235,150,80},  {160,105,45},   F::Checker,  E::Line,   T::Grass,    B::Mountains, H::None,    0, 2.5f, .4f},
        {"Synthwave",  {30,5,50},     {255,0,150},    {0,230,255},    {255,0,180},    {25,0,55},     {35,0,65},      F::HStripes, E::Double, T::None,     B::Grid,      H::Diamond, 3, 1.5f, .7f},
        {"Glow",       {0,0,0},       {20,20,20},     {255,255,255},  {255,255,255},  {25,25,35},    {10,10,15},     F::Solid,    E::Line,   T::None,     B::None,      H::Aura,    4, 1.5f, .5f},
        {"Mono",       {20,20,20},    {70,70,70},     {240,240,240},  {200,200,200},  {110,110,110}, {50,50,50},     F::Inset,    E::Double, T::None,     B::Frames,    H::Cross,   0, 1.5f, .5f},
        {"Tech",       {35,45,60},    {70,95,120},    {255,170,0},    {255,140,0},    {20,30,45},    {30,40,55},     F::Corners,  E::Dashed, T::Pillars,  B::Grid,      H::Cross,   1, 2.f,  .5f},
        {"Ocean",      {5,45,80},     {10,90,130},    {90,255,220},   {0,220,200},    {0,35,75},     {0,30,60},      F::Cross,    E::Line,   T::Grass,    B::Bubbles,   H::Aura,    2, 2.f,  .8f},
        {"Gold",       {60,40,0},     {170,120,10},   {255,225,90},   {255,200,40},   {35,25,5},     {70,45,0},      F::Diamond,  E::Double, T::Spires,   B::Beams,     H::Diamond, 2, 2.f,  .5f},
    };
    return list;
}

Style randomStyle(unsigned seed) {
    std::mt19937 rng(seed);
    auto pick = [&](int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(rng); };
    auto hsv = [](float h, float s, float v) {
        h = std::fmod(h, 360.f) / 60.f;
        float c = v * s, x = c * (1 - std::fabs(std::fmod(h, 2.f) - 1)), m = v - c;
        float r = 0, g = 0, b = 0;
        if (h < 1) { r = c; g = x; } else if (h < 2) { r = x; g = c; }
        else if (h < 3) { g = c; b = x; } else if (h < 4) { g = x; b = c; }
        else if (h < 5) { r = x; b = c; } else { r = c; b = x; }
        return RGB{int((r + m) * 255), int((g + m) * 255), int((b + m) * 255)};
    };
    float h = float(pick(0, 359)), h2 = h + float(pick(90, 180));
    Style s;
    s.name = "Random #" + std::to_string(seed % 1000);
    s.fill = hsv(h, .8f, .18f); s.detail = hsv(h, .75f, .45f);
    s.edge = hsv(h2, .45f, 1.f); s.glow = hsv(h2, .85f, 1.f);
    s.bg = hsv(h, .7f, .22f); s.ground = hsv(h, .7f, .3f);
    s.fillType = FillType(pick(1, int(FillType::COUNT) - 1));
    s.edgeType = EdgeType(pick(1, int(EdgeType::COUNT) - 1));
    s.top = TopType(pick(0, int(TopType::COUNT) - 1));
    s.back = BgType(pick(1, int(BgType::COUNT) - 1));
    s.hazard = HazardType(pick(0, int(HazardType::COUNT) - 1));
    s.glowLayers = pick(1, 3);
    s.lineWidth = pick(3, 6) * .5f;
    s.density = pick(4, 8) * .1f;
    return s;
}

namespace {

struct Grid {
    std::unordered_map<long long, std::vector<Box const*>> cells;
    static long long key(int x, int y) { return (static_cast<long long>(x) << 32) ^ static_cast<unsigned>(y); }
    static int cell(float v) { return int(std::floor(v / 30.f)); }
    void add(Box const& b) {
        // cap protects against giant scaled blocks
        int x0 = cell(b.x - b.w / 2), x1 = std::min(cell(b.x + b.w / 2), x0 + 200);
        int y0 = cell(b.y - b.h / 2), y1 = std::min(cell(b.y + b.h / 2), y0 + 200);
        for (int x = x0; x <= x1; ++x)
            for (int y = y0; y <= y1; ++y) cells[key(x, y)].push_back(&b);
    }
    bool solidAt(float x, float y) const {
        auto it = cells.find(key(cell(x), cell(y)));
        if (it == cells.end()) return false;
        for (auto b : it->second)
            if (std::fabs(x - b->x) < b->w / 2 && std::fabs(y - b->y) < b->h / 2) return true;
        return false;
    }
};

struct Out {
    std::vector<Piece> pieces;
    size_t max;
    void add(float x, float y, float w, float h, int slot, int z, int order = 0, float rot = 0) {
        if (pieces.size() < max && w > .2f && h > .2f) pieces.push_back({x, y, w, h, rot, slot, z, order});
    }
};

}

std::vector<Piece> generate(std::vector<Box> const& layout, Style const& s, unsigned seed, size_t maxPieces) {
    Out out{{}, maxPieces};
    if (layout.empty()) return out.pieces;

    std::mt19937 rng(seed);
    auto rnd = [&](float lo, float hi) { return std::uniform_real_distribution<float>(lo, hi)(rng); };
    auto chance = [&](float p) { return rnd(0, 1) < p; };

    Grid grid;
    for (auto const& b : layout)
        if (b.kind == Kind::Block) grid.add(b);

    float lw = std::clamp(s.lineWidth, .75f, 5.f);
    float minX = 1e9f, maxX = -1e9f, minY = 1e9f;
    for (auto const& b : layout) {
        minX = std::min(minX, b.x - b.w / 2);
        maxX = std::max(maxX, b.x + b.w / 2);
        minY = std::min(minY, b.y - b.h / 2);
    }

    // 1) gameplay blocks: texture, outline, glow, top decor
    for (auto const& b : layout) {
        float x = b.x, y = b.y, w = b.w, h = b.h, m = std::min(w, h);

        if (b.kind == Kind::Hazard) {
            float r = std::max(w, h);
            switch (s.hazard) {
                case HazardType::Aura:
                    out.add(x, y, r * 2.2f, r * 2.2f, Glow, B1, 0, 45);
                    out.add(x, y, r * 1.6f, r * 1.6f, Glow, B1, 1);
                    break;
                case HazardType::Diamond:
                    out.add(x, y, r * 1.5f, r * 1.5f, Edge, B1, 0, 45);
                    out.add(x, y, r * 1.2f, r * 1.2f, Fill, B1, 1, 45);
                    break;
                case HazardType::Cross:
                    out.add(x, y, r * 2.f, lw, Edge, B1, 0, 45);
                    out.add(x, y, r * 2.f, lw, Edge, B1, 0, -45);
                    break;
                default: break;
            }
            continue;
        }

        if (s.fillType != FillType::None) out.add(x, y, w, h, Fill, T1, 0);
        switch (s.fillType) {
            case FillType::Inset:
                out.add(x, y, w * .65f, h * .65f, Detail, T1, 1);
                out.add(x, y, w * .4f, h * .4f, Fill, T1, 2);
                break;
            case FillType::Diamond:
                out.add(x, y, m * .55f, m * .55f, Detail, T1, 1, 45);
                out.add(x, y, m * .25f, m * .25f, Fill, T1, 2, 45);
                break;
            case FillType::HStripes:
                for (int i = -1; i <= 1; ++i) out.add(x, y + i * h * .28f, w, h * .09f, Detail, T1, 1);
                break;
            case FillType::VStripes:
                for (int i = -1; i <= 1; ++i) out.add(x + i * w * .28f, y, w * .11f, h * .65f, Detail, T1, 1);
                break;
            case FillType::Cross:
                out.add(x, y, m * 1.05f, 1.5f, Detail, T1, 1, 45);
                out.add(x, y, m * 1.05f, 1.5f, Detail, T1, 1, -45);
                break;
            case FillType::Checker:
                out.add(x - w / 4, y + h / 4, w / 2, h / 2, Detail, T1, 1);
                out.add(x + w / 4, y - h / 4, w / 2, h / 2, Detail, T1, 1);
                break;
            case FillType::Corners:
                for (int i : {-1, 1}) for (int j : {-1, 1})
                    out.add(x + i * w * .32f, y + j * h * .32f, m * .16f, m * .16f, Detail, T1, 1);
                break;
            default: break;
        }

        // faces: top, bottom, left, right
        struct Face { float nx, ny; };
        for (Face f : {Face{0, 1}, Face{0, -1}, Face{-1, 0}, Face{1, 0}}) {
            float cx = x + f.nx * w / 2, cy = y + f.ny * h / 2;
            if (grid.solidAt(cx + f.nx, cy + f.ny)) continue; // hidden face

            bool flat = f.ny != 0;
            float len = flat ? w : h;
            auto strip = [&](float inward, float thick, float part, int slot, int z, int order) {
                float px = cx - f.nx * inward, py = cy - f.ny * inward;
                out.add(px, py, flat ? len * part : thick, flat ? thick : len * part, slot, z, order);
            };
            switch (s.edgeType) {
                case EdgeType::Line: strip(lw / 2, lw, 1.f, Edge, T2, 1); break;
                case EdgeType::Double:
                    strip(lw / 2, lw, 1.f, Edge, T2, 1);
                    strip(lw * 2.8f, lw * .7f, 1.f, Edge, T2, 1);
                    break;
                case EdgeType::Dashed: strip(lw / 2, lw, .55f, Edge, T2, 1); break;
                default: break;
            }
            int layers = std::clamp(s.glowLayers, 0, 4);
            for (int i = 1; i <= layers; ++i) {
                // overlapping translucent strips fake a soft gradient
                float size = i * 4.f;
                strip(-size / 2, size, 1.f, Glow, B1, -i);
            }
        }

        // top / bottom decorations
        bool openTop = !grid.solidAt(x, y + h / 2 + 1);
        bool openBottom = !grid.solidAt(x, y - h / 2 - 1);
        float top = y + h / 2, bottom = y - h / 2;
        switch (s.top) {
            case TopType::Grass:
                if (openTop)
                    for (float gx = x - w / 2 + 3; gx < x + w / 2 - 1; gx += 5) {
                        if (!chance(s.density)) continue;
                        float len = rnd(4, 11);
                        out.add(gx, top + len / 2 - 1, 1.8f, len, Edge, T2, 0, rnd(-18, 18));
                    }
                break;
            case TopType::Crystals:
                if (openTop && chance(s.density * .6f)) {
                    float size = rnd(6, 13), px = x + rnd(-w / 4, w / 4);
                    out.add(px, top, size, size, Edge, B1, 2, 45);
                    out.add(px + size * .8f, top, size * .6f, size * .6f, Detail, B1, 3, 45);
                }
                break;
            case TopType::Icicles:
                if (openBottom)
                    for (float gx = x - w / 2 + 4; gx < x + w / 2 - 2; gx += 7) {
                        if (!chance(s.density)) continue;
                        float len = rnd(5, 18);
                        out.add(gx, bottom - len * .3f, 3, len * .6f, Edge, B1, 2);
                        out.add(gx, bottom - len * .75f, 1.4f, len * .5f, Edge, B1, 2);
                    }
                break;
            case TopType::Pillars:
                if (openBottom && chance(s.density * .25f)) {
                    float len = std::min(bottom - (minY - 60), 150.f);
                    out.add(x, bottom - len / 2, 7, len, Detail, B3, 0);
                    out.add(x, bottom - len / 2, 1.5f, len, Edge, B3, 1);
                }
                break;
            case TopType::Spires:
                if (openTop && chance(s.density * .35f)) {
                    float len = rnd(15, 40);
                    out.add(x, top + len * .25f, 8, len * .5f, Detail, B1, 2);
                    out.add(x, top + len * .65f, 4, len * .4f, Detail, B1, 2);
                    out.add(x, top + len, 1.5f, len * .35f, Edge, B1, 3);
                }
                break;
            default: break;
        }
    }

    // 2) background, one column every 3 blocks
    float d = std::clamp(s.density, .1f, 1.f);
    float base = std::max(minY, 0.f);
    for (float x = minX - 90; x <= maxX + 90 && out.pieces.size() < maxPieces; x += 90) {
        switch (s.back) {
            case BgType::Stars:
                for (int i = 0; i < int(7 * d) + 1; ++i) {
                    float size = rnd(1.5f, 4);
                    out.add(x + rnd(0, 90), base + rnd(20, 300), size, size, chance(.3f) ? Glow : Edge, B4, 0, chance(.5f) ? 45.f : 0.f);
                }
                break;
            case BgType::Frames:
                if (chance(d + .2f)) {
                    float size = rnd(30, 80), cx = x + rnd(0, 90), cy = base + rnd(60, 250), rot = rnd(-30, 30);
                    out.add(cx, cy, size, size, Detail, B4, 0, rot);
                    out.add(cx, cy, size - 6, size - 6, Fill, B4, 1, rot);
                }
                break;
            case BgType::City:
                for (int i = 0; i < 2; ++i) {
                    float w = rnd(28, 44), h = rnd(60, 210), cx = x + i * 45 + 22;
                    out.add(cx, base + h / 2, w, h, Fill, B4, 0);
                    out.add(cx, base + h - 1, w, 2, Edge, B4, 2);
                    for (float wy = base + 15; wy < base + h - 10; wy += 18)
                        for (int k : {-1, 1})
                            if (chance(d * .6f)) out.add(cx + k * w * .22f, wy, 5, 7, Detail, B4, 1);
                }
                break;
            case BgType::Diamonds:
                if (chance(d + .2f)) {
                    float size = rnd(20, 55), cx = x + rnd(0, 90), cy = base + rnd(50, 260);
                    out.add(cx, cy, size, size, Detail, B4, 0, 45);
                    out.add(cx, cy, size * .5f, size * .5f, Fill, B4, 1, 45);
                }
                break;
            case BgType::Beams:
                for (int i = 0; i < int(3 * d) + 1; ++i) {
                    float h = rnd(60, 280);
                    out.add(x + rnd(0, 90), base + h / 2 + rnd(0, 60), rnd(1.5f, 7), h, chance(.3f) ? Glow : Detail, B4, 0);
                }
                break;
            case BgType::Bubbles:
                for (int i = 0; i < int(3 * d) + 1; ++i) {
                    float size = rnd(8, 26), cx = x + rnd(0, 90), cy = base + rnd(30, 270);
                    out.add(cx, cy, size, size, Glow, B4, 0);
                    out.add(cx, cy, size, size, Glow, B4, 1, 45);
                }
                break;
            case BgType::Grid:
                out.add(x, base + 150, 1.5f, 300, Detail, B4, 0);
                for (int i = 0; i < 6; ++i) out.add(x + 45, base + 25 + i * 50, 90, 1.5f, Detail, B4, 0);
                break;
            case BgType::Mountains: {
                float cx = x + rnd(0, 90), h = rnd(70, 180);
                for (int i = 0; i < 5; ++i)
                    out.add(cx, base + h * (i + .5f) / 5, 120 * (1 - i / 5.5f), h / 5, Fill, B4, 0);
                out.add(cx, base + h + 3, 16, 6, Detail, B4, 1);
                break;
            }
            default: break;
        }
    }
    return out.pieces;
}

}
