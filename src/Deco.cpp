#include "Deco.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <random>
#include <unordered_map>

namespace deco {

// GD z layers
static constexpr int B4 = -3, B3 = -1, B1 = 3, T1 = 5, T2 = 7;
static constexpr float PI = 3.14159265f;

std::vector<Style> const& presets() {
    using F = FillType; using E = EdgeType; using T = TopType; using B = BgType;
    using H = HazardType; using S = SpikeType; using W = SawType;
    static std::vector<Style> const list = {
        {"Neon",        {10,10,25},   {30,25,80},    {0,255,255},   {0,180,255},   {10,5,35},    {15,10,50},   F::Inset,    E::Line,     T::None,     B::Frames,    H::Aura,    S::Layered, W::Rings,    3, 2.f,  .5f},
        {"Hell",        {30,0,0},     {110,15,0},    {255,60,0},    {255,30,0},    {40,0,0},     {25,0,0},     F::Diamond,  E::Line,     T::Spires,   B::Mountains, H::Aura,    S::Core,    W::Star,     3, 2.5f, .6f},
        {"Ice",         {40,90,140},  {110,180,230}, {230,250,255}, {120,220,255}, {20,60,110},  {30,80,130},  F::Gem,      E::Line,     T::Icicles,  B::Diamonds,  H::Diamond, S::Split,   W::Shuriken, 2, 2.f,  .6f},
        {"Forest",      {55,38,20},   {95,68,32},    {80,220,60},   {150,255,90},  {20,55,40},   {25,45,20},   F::Bricks,   E::Thick,    T::Grass,    B::Mountains, H::None,    S::Outline, W::Gear,     1, 2.f,  .8f},
        {"Space",       {12,12,30},   {40,40,90},    {180,160,255}, {140,90,255},  {3,3,15},     {10,8,30},    F::Cross,    E::Double,   T::None,     B::Stars,     H::Aura,    S::Outline, W::Rings,    2, 1.5f, .8f},
        {"City",        {25,25,35},   {255,205,90},  {120,130,160}, {255,170,60},  {25,20,55},   {15,15,25},   F::VStripes, E::Line,     T::Pillars,  B::City,      H::None,    S::Striped, W::Gear,     1, 2.f,  .6f},
        {"Crystal",     {50,15,70},   {130,50,180},  {255,150,255}, {220,80,255},  {30,5,50},    {40,10,55},   F::Gem,      E::Line,     T::Crystals, B::Diamonds,  H::Diamond, S::Split,   W::Shuriken, 2, 2.f,  .6f},
        {"Candy",       {255,120,170},{255,190,215}, {255,255,255}, {255,140,200}, {120,200,255},{255,110,170},F::HStripes, E::Thick,    T::Flowers,  B::Bubbles,   H::Aura,    S::Striped, W::Rings,    1, 2.f,  .7f},
        {"Matrix",      {0,20,0},     {0,100,30},    {60,255,90},   {0,255,60},    {0,8,0},      {0,20,5},     F::Circuit,  E::Dashed,   T::None,     B::Rain,      H::Cross,   S::Striped, W::Gear,     2, 1.5f, .8f},
        {"Desert",      {190,130,60}, {150,95,40},   {255,220,140}, {255,190,90},  {235,150,80}, {160,105,45}, F::Bricks,   E::Line,     T::Grass,    B::Pyramids,  H::None,    S::Layered, W::Star,     0, 2.f,  .4f},
        {"Synthwave",   {35,5,60},    {255,0,150},   {0,230,255},   {255,0,180},   {25,0,55},    {35,0,65},    F::HStripes, E::Double,   T::None,     B::Grid,      H::Diamond, S::Layered, W::Rings,    3, 1.5f, .7f},
        {"Glow",        {5,5,5},      {45,45,45},    {255,255,255}, {255,255,255}, {25,25,35},   {10,10,15},   F::Inset,    E::Line,     T::None,     B::Frames,    H::Aura,    S::Core,    W::Rings,    4, 1.5f, .5f},
        {"Mono",        {25,25,25},   {80,80,80},    {240,240,240}, {200,200,200}, {110,110,110},{50,50,50},   F::Tiles,    E::Double,   T::None,     B::Frames,    H::Cross,   S::Outline, W::Gear,     0, 1.5f, .5f},
        {"Tech",        {40,52,68},   {80,108,135},  {255,170,0},   {255,140,0},   {20,30,45},   {30,40,55},   F::Panel,    E::Brackets, T::Pillars,  B::Circuits,  H::Cross,   S::Striped, W::Gear,     1, 2.f,  .5f},
        {"Ocean",       {5,50,90},    {10,100,145},  {90,255,220},  {0,220,200},   {0,35,75},    {0,30,60},    F::Weave,    E::Line,     T::Grass,    B::Waves,     H::Aura,    S::Layered, W::Rings,    2, 2.f,  .8f},
        {"Gold",        {70,48,0},    {185,135,15},  {255,225,90},  {255,200,40},  {35,25,5},    {70,45,0},    F::Bevel,    E::Double,   T::Spires,   B::Beams,     H::Diamond, S::Split,   W::Star,     2, 2.f,  .5f},
        {"Lava",        {35,12,8},    {255,90,0},    {255,190,40},  {255,90,0},    {50,10,0},    {60,15,0},    F::Rings,    E::Thick,    T::Spires,   B::Mountains, H::Aura,    S::Core,    W::Star,     3, 2.f,  .6f},
        {"Abyss",       {3,8,18},     {10,35,60},    {40,140,200},  {20,100,190},  {1,3,10},     {2,6,15},     F::Scales,  E::Line,     T::Chains,   B::Bubbles,   H::Aura,    S::Outline, W::Shuriken, 3, 1.5f, .5f},
        {"Sakura",      {90,50,65},   {190,100,135}, {255,200,225}, {255,150,200}, {255,185,200},{120,70,90},  F::Corners,  E::Line,     T::Flowers,  B::Clouds,    H::None,    S::Layered, W::Rings,    2, 2.f,  .8f},
        {"Toxic",       {20,28,10},   {90,140,0},    {190,255,0},   {160,255,0},   {18,30,5},    {28,45,5},    F::Circuit,  E::Thick,    T::Icicles,  B::Gears,     H::Aura,    S::Split,   W::Gear,     3, 2.f,  .7f},
        {"Steampunk",   {70,45,28},   {150,100,55},  {230,180,100}, {255,160,70},  {55,35,25},   {45,30,20},   F::Panel,    E::Double,   T::Chains,   B::Gears,     H::None,    S::Striped, W::Gear,     1, 2.f,  .6f},
        {"Galaxy",      {25,10,50},   {90,40,150},   {255,190,255}, {170,60,255},  {10,0,30},    {20,5,45},    F::Gem,      E::Line,     T::Crystals, B::Moon,      H::Aura,    S::Core,    W::Shuriken, 4, 1.5f, .8f},
        {"Vaporwave",   {100,70,180}, {70,220,225},  {255,150,220}, {255,110,210}, {70,40,120},  {90,50,140},  F::Checker,  E::Line,     T::None,     B::Pyramids,  H::Diamond, S::Layered, W::Rings,    2, 2.f,  .6f},
        {"Blood Moon",  {15,5,8},     {70,8,20},     {230,20,50},   {255,0,40},    {45,0,12},    {12,0,4},     F::Cross,    E::Line,     T::Chains,   B::Moon,      H::Aura,    S::Outline, W::Star,     3, 2.f,  .5f},
        {"Aurora",      {10,30,45},   {30,100,110},  {120,255,190}, {80,255,200},  {8,15,40},    {10,30,45},   F::Weave,    E::Line,     T::Icicles,  B::Waves,     H::Aura,    S::Split,   W::Rings,    3, 1.5f, .5f},
        {"Ruins",       {85,85,75},   {120,120,105}, {190,190,165}, {150,180,120}, {70,90,90},   {60,70,55},   F::Bricks,   E::Line,     T::Grass,    B::Ruins,     H::None,    S::Outline, W::Gear,     0, 2.f,  .6f},
        {"Circuit",     {8,35,30},    {30,110,80},   {255,215,80},  {80,255,170},  {4,20,20},    {8,35,30},    F::Circuit,  E::Brackets, T::None,     B::Circuits,  H::Cross,   S::Core,    W::Gear,     1, 1.5f, .8f},
        {"Sunset",      {60,20,50},   {160,55,75},   {255,190,90},  {255,110,80},  {255,120,80}, {90,30,70},   F::HStripes, E::Line,     T::Grass,    B::Mountains, H::Aura,    S::Layered, W::Star,     2, 2.f,  .6f},
        {"Royal",       {30,15,75},   {75,45,160},   {255,215,110}, {150,100,255}, {18,8,50},    {25,12,65},   F::Rings,    E::Double,   T::Pillars,  B::Diamonds,  H::Diamond, S::Split,   W::Star,     2, 2.f,  .5f},
        {"Carbon",      {18,18,20},   {42,42,48},    {255,40,70},   {255,30,60},   {12,12,14},   {20,20,22},   F::Weave,    E::Brackets, T::None,     B::Grid,      H::Cross,   S::Core,    W::Shuriken, 2, 2.f,  .5f},
        {"Cloud",       {225,235,255},{185,205,245}, {255,255,255}, {255,255,255}, {90,160,240}, {150,190,245},F::Bevel,    E::Thick,    T::None,     B::Clouds,    H::Aura,    S::Layered, W::Rings,    2, 2.f,  .7f},
        {"Cyber Rain",  {18,14,32},   {60,45,105},   {255,70,200},  {60,200,255},  {10,8,28},    {14,10,35},   F::Panel,    E::Line,     T::Pillars,  B::Rain,      H::Diamond, S::Striped, W::Gear,     3, 1.5f, .8f},
    };
    return list;
}

RGB shadeOf(RGB c) { return {c.r * 55 / 100, c.g * 55 / 100, c.b * 55 / 100}; }
RGB lightOf(RGB c) { return {c.r + (255 - c.r) * 35 / 100, c.g + (255 - c.g) * 35 / 100, c.b + (255 - c.b) * 35 / 100}; }

char const* bgName(BgType t) {
    static char const* const names[] = {"None", "Stars", "Frames", "City", "Diamonds", "Beams", "Bubbles", "Grid",
        "Mountains", "Moon", "Pyramids", "Clouds", "Waves", "Circuits", "Ruins", "Rain", "Gears"};
    return names[std::clamp(int(t), 0, int(BgType::COUNT) - 1)];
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
    s.fill = hsv(h, .8f, .22f); s.detail = hsv(h, .75f, .52f);
    s.edge = hsv(h2, .45f, 1.f); s.glow = hsv(h2, .85f, 1.f);
    s.bg = hsv(h, .7f, .2f); s.ground = hsv(h, .7f, .3f);
    s.fillType = FillType(pick(1, int(FillType::COUNT) - 1));
    s.edgeType = EdgeType(pick(1, int(EdgeType::COUNT) - 1));
    s.top = TopType(pick(0, int(TopType::COUNT) - 1));
    s.back = BgType(pick(1, int(BgType::COUNT) - 1));
    s.hazard = HazardType(pick(0, int(HazardType::COUNT) - 1));
    s.spike = SpikeType(pick(0, int(SpikeType::COUNT) - 1));
    s.saw = SawType(pick(0, int(SawType::COUNT) - 1));
    s.glowLayers = pick(1, 3);
    s.lineWidth = pick(3, 5) * .5f;
    s.density = pick(4, 8) * .1f;
    return s;
}

PromptStyle promptStyle(std::string const& prompt, unsigned seed) {
    std::vector<std::string> words;
    std::string word;
    for (unsigned char ch : prompt + " ") {
        if (std::isalnum(ch)) word += char(std::tolower(ch));
        else if (!word.empty()) { words.push_back(word); word.clear(); }
    }

    PromptStyle res{randomStyle(seed), ""};
    Style& s = res.style;
    auto note = [&](char const* tag) {
        if (res.found.find(tag) != std::string::npos) return;
        if (!res.found.empty()) res.found += ", ";
        res.found += tag;
    };
    // a stem matches the beginning of a word, "=word" only the whole word
    auto is = [](std::string const& w, std::initializer_list<char const*> stems) {
        for (std::string stem : stems) {
            if (stem[0] == '=') { if (w == stem.substr(1)) return true; }
            else if (w.rfind(stem, 0) == 0) return true;
        }
        return false;
    };

    // 1. theme: take a whole preset as the base
    struct Theme { char const* preset; std::initializer_list<char const*> stems; };
    static std::initializer_list<Theme> const themes = {
        {"Hell", {"=hell", "inferno", "demon", "=ad", "=ada", "peklo"}},
        {"Ice", {"=ice", "=icy", "snow", "winter", "frozen", "frost", "led", "sneg", "zim", "=lid", "snig"}},
        {"Forest", {"forest", "jungle", "nature", "=les", "=lis", "prirod", "dzhungl"}},
        {"Space", {"space", "cosm", "kosm", "star", "zvezd"}},
        {"City", {"city", "town", "gorod", "misto"}},
        {"Crystal", {"crystal", "kristal", "gem"}},
        {"Candy", {"candy", "sweet", "konfet", "slad", "cuker"}},
        {"Matrix", {"matrix", "matric", "hack", "haker"}},
        {"Desert", {"desert", "sand", "egypt", "pustyn", "pesok", "egip"}},
        {"Synthwave", {"synth", "retro", "cyber", "kiber", "neonpunk"}},
        {"Neon", {"neon"}},
        {"Tech", {"tech", "robot", "factory", "tehno", "zavod", "mech"}},
        {"Ocean", {"ocean", "sea", "water", "underwater", "okean", "=more", "vod", "podvod"}},
        {"Gold", {"gold", "zolot"}},
        {"Lava", {"lava", "magma", "volcan", "vulkan", "fire", "flame", "ogon", "ogn", "vogo"}},
        {"Abyss", {"abyss", "deep", "bezdn", "glubin"}},
        {"Sakura", {"sakura", "japan", "yapon"}},
        {"Toxic", {"toxic", "poison", "acid", "toksi", "yad", "kislot"}},
        {"Steampunk", {"steam", "gear", "steampunk", "par", "shester"}},
        {"Galaxy", {"galax", "nebula", "galakt"}},
        {"Vaporwave", {"vapor", "aesthetic", "estetik"}},
        {"Blood Moon", {"blood", "krov", "horror", "scary", "uzhas", "strash"}},
        {"Aurora", {"aurora", "sianie", "syaivo"}},
        {"Ruins", {"ruin", "ancient", "temple", "stone", "castle", "drevn", "hram", "kamen", "zamok", "razval"}},
        {"Circuit", {"circuit", "computer", "kompyut", "shema"}},
        {"Sunset", {"sunset", "evening", "zakat", "vecher", "zahid"}},
        {"Royal", {"royal", "king", "korol", "carsk"}},
        {"Carbon", {"carbon", "karbon"}},
        {"Cloud", {"cloud", "sky", "heaven", "oblak", "nebo", "=rai", "=ray", "hmar"}},
        {"Cyber Rain", {"rain", "dozhd", "doshch"}},
    };
    bool themed = false;
    for (auto const& w : words) {
        for (auto const& t : themes) {
            if (themed || !is(w, t.stems)) continue;
            for (auto const& p : presets())
                if (p.name == t.preset) { s = p; themed = true; note(t.preset); }
        }
    }

    // 2. colours: the first one is for blocks, the second one for outlines and glow
    struct Colour { char const* tag; RGB rgb; std::initializer_list<char const*> stems; };
    static std::initializer_list<Colour> const colours = {
        {"red", {255, 40, 40}, {"=red", "krasn", "chervon", "alyi"}},
        {"orange", {255, 140, 20}, {"orange", "oranzh", "pomaranch"}},
        {"yellow", {255, 220, 40}, {"yellow", "zhelt", "zhovt"}},
        {"green", {50, 230, 80}, {"green", "zelen"}},
        {"cyan", {30, 235, 255}, {"cyan", "turquoise", "goluboy", "goluboi", "biryuz", "blakit"}},
        {"blue", {50, 100, 255}, {"blue", "sinii", "siniy", "=sin", "synii", "syniy"}},
        {"purple", {165, 60, 255}, {"purple", "violet", "fiolet"}},
        {"pink", {255, 80, 190}, {"pink", "rozov", "rozhev"}},
        {"white", {240, 240, 250}, {"white", "bel", "bil"}},
        {"black", {30, 30, 36}, {"black", "chern", "chorn"}},
        {"gray", {140, 140, 150}, {"gray", "grey", "ser", "sir"}},
        {"brown", {150, 95, 45}, {"brown", "korichn"}},
    };
    auto scale = [](RGB c, float k) {
        return RGB{std::clamp(int(c.r * k), 0, 255), std::clamp(int(c.g * k), 0, 255), std::clamp(int(c.b * k), 0, 255)};
    };
    std::vector<RGB> picked;
    for (auto const& w : words)
        for (auto const& col : colours)
            if (picked.size() < 2 && is(w, col.stems)) { picked.push_back(col.rgb); note(col.tag); }
    if (!picked.empty()) {
        RGB main = picked[0];
        s.fill = scale(main, .24f); s.detail = scale(main, .6f);
        s.bg = scale(main, .18f); s.ground = scale(main, .3f);
        RGB accent = picked.size() > 1 ? picked[1] : main;
        if (accent.r + accent.g + accent.b < 150) accent = {170, 170, 185}; // black outlines are invisible
        s.edge = {(accent.r + 255) / 2, (accent.g + 255) / 2, (accent.b + 255) / 2};
        if (picked.size() > 1) s.edge = accent;
        s.glow = accent;
    }

    // 3. details, "no X" / "bez X" turns them off
    auto top = [&](TopType t, char const* tag, bool off) { s.top = off ? TopType::None : t; note(tag); };
    bool off = false;
    for (auto const& w : words) {
        if (is(w, {"=no", "=bez", "without"})) { off = true; continue; }
        if (is(w, {"glow", "svechen", "svet", "siian", "=glou"})) { s.glowLayers = off ? 0 : 4; note(off ? "no glow" : "glow"); }
        else if (is(w, {"grass", "trav"})) top(TopType::Grass, "grass", off);
        else if (is(w, {"icicle", "sosul", "burul"})) top(TopType::Icicles, "icicles", off);
        else if (is(w, {"chain", "cep", "lancyug"})) top(TopType::Chains, "chains", off);
        else if (is(w, {"flower", "cvet", "kvit"})) top(TopType::Flowers, "flowers", off);
        else if (is(w, {"pillar", "column", "kolonn"})) top(TopType::Pillars, "pillars", off);
        else if (is(w, {"spire", "tower", "bashn", "shpil"})) top(TopType::Spires, "spires", off);
        else if (is(w, {"brick", "kirpich", "cegl"})) { s.fillType = FillType::Bricks; note("bricks"); }
        else if (is(w, {"mountain", "=gory", "=gor", "hory"})) { s.back = BgType::Mountains; note("mountains"); }
        else if (is(w, {"moon", "luna", "misyac"})) { s.back = BgType::Moon; note("moon"); }
        else if (is(w, {"pyramid", "piramid"})) { s.back = BgType::Pyramids; note("pyramids"); }
        else if (is(w, {"bubble", "puzyr"})) { s.back = BgType::Bubbles; note("bubbles"); }
        else if (is(w, {"wave", "voln", "hvil"})) { s.back = BgType::Waves; note("waves"); }
        else if (is(w, {"dark", "temn", "mrachn"})) {
            s.fill = scale(s.fill, .6f); s.detail = scale(s.detail, .7f);
            s.bg = scale(s.bg, .5f); s.ground = scale(s.ground, .5f); note("dark");
        } else if (is(w, {"bright", "yark", "yaskr", "light", "svetl"})) {
            s.fill = scale(s.fill, 1.7f); s.detail = scale(s.detail, 1.4f);
            s.bg = scale(s.bg, 1.8f); s.ground = scale(s.ground, 1.6f); note("bright");
        } else if (is(w, {"simple", "minimal", "clean", "prost", "chist"})) {
            s.top = TopType::None; s.glowLayers = 1; s.fillType = FillType::Inset; note("simple");
        }
        off = false;
    }

    s.name = res.found.empty() ? s.name : "Prompt style";
    return res;
}

namespace {

struct Grid {
    std::unordered_map<long long, std::vector<Box const*>> cells;
    static long long key(int x, int y) { return (static_cast<long long>(x) << 32) ^ static_cast<unsigned>(y); }
    static int cell(float v) { return int(std::floor(v / 30.f)); }
    void add(Box const& b) {
        // rotated slopes may swap width and height, so use the larger one
        float hw = b.w / 2, hh = b.h / 2;
        if (b.kind == Kind::Slope) hw = hh = std::max(b.w, b.h) / 2;
        int x0 = cell(b.x - hw), x1 = std::min(cell(b.x + hw), x0 + 200);
        int y0 = cell(b.y - hh), y1 = std::min(cell(b.y + hh), y0 + 200);
        for (int x = x0; x <= x1; ++x)
            for (int y = y0; y <= y1; ++y) cells[key(x, y)].push_back(&b);
    }
    bool solidAt(float x, float y) const {
        auto it = cells.find(key(cell(x), cell(y)));
        if (it == cells.end()) return false;
        for (auto b : it->second)
        {
            if (b->kind != Kind::Slope) {
                if (std::fabs(x - b->x) < b->w / 2 && std::fabs(y - b->y) < b->h / 2) return true;
                continue;
            }
            // back into the slope's own frame
            float a = b->rot * PI / 180.f, c = std::cos(a), s = std::sin(a);
            float wx = x - b->x, wy = y - b->y;
            float dx = wx * c - wy * s, dy = wx * s + wy * c;
            if (b->flipX) dx = -dx;
            if (b->flipY) dy = -dy;
            if (std::fabs(dx) < b->w / 2 && std::fabs(dy) < b->h / 2 && dy / b->h < dx / b->w) return true;
        }
        return false;
    }
};

struct Out {
    Result& res;
    size_t max;
    void add(float x, float y, float w, float h, int slot, int z, int order = 0, float rot = 0) {
        if (w <= .2f || h <= .2f) return;
        if (res.pieces.size() >= max) { res.truncated = true; return; }
        res.pieces.push_back({x, y, w, h, rot, slot, z, order});
    }
    // round-ish shape out of rotated squares
    void disc(float x, float y, float r, int slot, int z, int order) {
        for (int i = 0; i < 3; ++i) add(x, y, r * 1.55f, r * 1.55f, slot, z, order, i * 30.f);
    }
};

// place pieces in an object's own rotated / flipped frame
struct Local {
    Out& out;
    Box const& b;
    int z;
    void add(float dx, float dy, float w, float h, int slot, int order, float rot = 0) {
        if (b.flipY) { dy = -dy; rot = -rot; }
        float a = b.rot * PI / 180.f, c = std::cos(a), s = std::sin(a);
        out.add(b.x + dx * c + dy * s, b.y - dx * s + dy * c, w, h, slot, z, order, b.rot + rot);
    }
};

void drawSpike(Out& out, Box const& b, Style const& s, int detail, int z) {
    Local l{out, b, z};
    float w = b.w, h = b.h, lw = std::clamp(s.lineWidth, .75f, 3.f);
    int n = 5 + detail * 2;
    float step = h / n;

    // triangle built from strips
    auto body = [&](float scale, float lift, int slot, int order) {
        for (int i = 0; i < n; ++i) {
            float wi = w * scale * (1.f - (i + .5f) / n);
            l.add(0, -h / 2 + lift + (i + .5f) * step * scale, wi, step * scale + .4f, slot, order);
        }
    };
    body(1.f, 0, s.spike == SpikeType::Core ? Shade : Fill, 11);
    switch (s.spike) {
        case SpikeType::Layered:
            body(.62f, h * .08f, Detail, 12);
            body(.3f, h * .14f, Light, 13);
            break;
        case SpikeType::Split:
            for (int i = 0; i < n; ++i) {
                float wi = w * (1.f - (i + .5f) / n) / 2;
                l.add(-wi / 2, -h / 2 + (i + .5f) * step, wi, step + .4f, Detail, 12);
            }
            l.add(0, -h * .1f, 1.f, h * .7f, Light, 13);
            break;
        case SpikeType::Striped:
            for (int i = 1; i < 4; ++i) {
                float t = i * .22f;
                l.add(0, -h / 2 + t * h, w * (1 - t) * .85f, h * .07f, Detail, 12);
            }
            break;
        case SpikeType::Core:
            body(.55f, h * .1f, Glow, 12);
            l.add(0, -h * .18f, w * .16f, w * .16f, Light, 14, 45);
            break;
        default:
            if (detail > 1) body(.5f, h * .1f, Shade, 12);
            break;
    }

    // crisp slanted outline
    float side = std::hypot(w / 2, h);
    float angle = std::atan2(h, w / 2) * 180.f / PI;
    l.add(-w / 4, 0, side, lw, Edge, 20, -angle);
    l.add(w / 4, 0, side, lw, Edge, 20, angle);
    l.add(0, -h / 2 + lw / 2, w, lw, Edge, 20);
    if (detail > 1) l.add(0, h / 2, lw * 1.8f, lw * 1.8f, Light, 21, 45);
}

// everything stays inside radius r, so the deco is exactly as big as the saw
void drawSaw(Out& out, Box const& b, Style const& s, int detail, int z) {
    float x = b.x, y = b.y, r = std::max(b.w, b.h) / 2;
    auto ring = [&](float radius, int slot, int order) { out.disc(x, y, radius * .92f, slot, z, order); };
    auto bar = [&](float w, float h, int slot, int order, float rot) { out.add(x, y, w, h, slot, z, order, rot); };
    auto dot = [&](float angle, float dist, float size, int slot, int order) {
        float a = angle * PI / 180.f;
        out.add(x + std::cos(a) * dist, y - std::sin(a) * dist, size, size, slot, z, order, angle + 45);
    };
    switch (s.saw) {
        case SawType::Star:
            for (int i = 0; i < 4; ++i) bar(r * 1.4f, r * 1.4f, Edge, 11, i * 22.5f);
            ring(r * .82f, Fill, 12);
            for (int i = 0; i < 4; ++i) bar(r * 1.5f, r * .13f, Detail, 13, i * 45.f);
            ring(r * .52f, Shade, 14);
            ring(r * .34f, Detail, 15);
            break;
        case SawType::Gear:
            for (int i = 0; i < 4; ++i) bar(r * 1.97f, r * .28f, Edge, 11, i * 45.f);
            ring(r * .82f, Edge, 12);
            ring(r * .7f, Fill, 13);
            for (int i = 0; i < 3; ++i) bar(r * 1.25f, r * .15f, Detail, 14, i * 60.f);
            ring(r * .34f, Shade, 15);
            break;
        case SawType::Rings:
            for (int i = 0; i < 6; ++i) dot(i * 60.f, r * .84f, r * .22f, Edge, 11);
            ring(r * .9f, Edge, 11);
            ring(r * .78f, Shade, 12);
            ring(r * .62f, Detail, 13);
            ring(r * .48f, Fill, 14);
            for (int i = 0; i < 3; ++i) bar(r * .9f, r * .12f, Light, 15, i * 60.f);
            break;
        default: // Shuriken
            for (int i = 0; i < 4; ++i) bar(r * 1.98f, r * (i % 2 ? .1f : .2f), Edge, 11, i * 45.f);
            ring(r * .68f, Edge, 12);
            ring(r * .56f, Fill, 13);
            bar(r * .66f, r * .66f, Detail, 14, 45);
            bar(r * .66f, r * .66f, Shade, 14, 0);
            break;
    }
    bar(r * .22f, r * .22f, Light, 16, 45);
    if (detail > 1)
        for (int i = 0; i < 6; ++i) dot(i * 60.f + 30, r * .44f, r * .11f, Light, 17);
}

// local point of a slope (triangle with the right angle at bottom right) in world space
struct Point { float x, y; };
Point slopePoint(Box const& b, float dx, float dy) {
    if (b.flipX) dx = -dx;
    if (b.flipY) dy = -dy;
    float a = b.rot * PI / 180.f, c = std::cos(a), s = std::sin(a);
    return {b.x + dx * c + dy * s, b.y - dx * s + dy * c};
}

void drawSlope(Out& out, Box const& b, Style const& s, int detail) {
    float w = b.w, h = b.h, len = std::hypot(w, h);
    float height = w * h / len; // distance from the long side to the right angle
    float lw = std::clamp(s.lineWidth, .75f, 4.f);
    int n = std::clamp(int(std::max(w, h) / 2.5f), 8, 32);

    // a rectangle given in the triangle's frame, mirrored and rotated with it
    auto put = [&](float dx, float dy, float pw, float ph, int slot, int order, float angle, int z) {
        float dir = angle * PI / 180.f;
        float vx = std::cos(dir) * (b.flipX ? -1 : 1), vy = std::sin(dir) * (b.flipY ? -1 : 1);
        float world = std::atan2(vy, vx) * 180.f / PI; // counter-clockwise
        auto p = slopePoint(b, dx, dy);
        out.add(p.x, p.y, pw, ph, slot, z, order, b.rot - world);
    };
    float diag = std::atan2(h, w) * 180.f / PI;
    // segment parallel to the long side, f = 0 on the side and 1 at the right angle
    auto parallel = [&](float f, float thick, int slot, int order, int z, float part = 1.f) {
        put(f * w / 2, -f * h / 2, len * (1 - f) * part, thick, slot, order, diag, z);
    };

    // staircase fill that stays under the long side, plus a band that closes the steps
    for (int i = 0; i < n; ++i) {
        float t = float(i + 1) / n, width = w * (1 - t);
        if (width > .2f) put(w / 2 - width / 2, -h / 2 + (i + .5f) * h / n, width, h / n + .3f, Fill, -80, 0, T1);
    }
    float step = (h / n) * w / len;
    parallel((step / 2 + .3f) / height, step + 1.2f, Fill, -79, T1, .95f);

    parallel(.2f, height * .09f, Detail, 3, T1);
    parallel(.36f, height * .07f, Shade, 3, T1);
    parallel(.5f, height * .08f, Detail, 4, T1);
    if (detail > 1) {
        parallel(.13f, .9f, Light, 5, T1);
        parallel(.65f, height * .06f, Shade, 4, T1);
        put(w * .28f, -h * .28f, std::min(w, h) * .16f, std::min(w, h) * .16f, Detail, 6, 45, T1);
    }
    if (detail > 2)
        for (int i = 1; i <= 3; ++i)
            put(w / 2 - 3, -h / 2 + i * h * .22f, 1.8f, 1.8f, Light, 8, 45, T1);

    if (s.edgeType != EdgeType::None) {
        parallel(lw / 2 / height, lw, Edge, 2, T2);
        if (s.edgeType == EdgeType::Double) parallel(lw * 2.8f / height, lw * .6f, Edge, 2, T2);
        if (s.edgeType == EdgeType::Thick) parallel(lw * 2.5f / height, lw, Light, 2, T2);
    }
}

// inner pattern of one block
void drawFill(Out& out, Box const& b, Style const& s, int detail, bool inner, std::mt19937& rng) {
    float x = b.x, y = b.y, w = b.w, h = b.h, m = std::min(w, h);
    auto rnd = [&](float lo, float hi) { return std::uniform_real_distribution<float>(lo, hi)(rng); };
    int D = inner ? int(Shade) : int(Detail); // buried blocks are a bit darker
    auto add = [&](float dx, float dy, float pw, float ph, int slot, int order, float rot = 0) {
        out.add(x + dx, y + dy, pw, ph, slot, T1, order, rot);
    };
    auto frame = [&](float fw, float fh, float t, int slot, int order) {
        add(0, fh / 2 - t / 2, fw, t, slot, order);
        add(0, -fh / 2 + t / 2, fw, t, slot, order);
        add(-fw / 2 + t / 2, 0, t, fh - 2 * t, slot, order);
        add(fw / 2 - t / 2, 0, t, fh - 2 * t, slot, order);
    };

    // soft shading under the pattern
    if (detail >= 2) {
        add(0, -h * .3f, w, h * .4f, Shade, 1);
        frame(w * .9f, h * .9f, .9f, Shade, 2);
    }

    switch (s.fillType) {
        case FillType::Inset:
            add(0, 0, w * .7f, h * .7f, D, 3);
            add(0, 0, w * .52f, h * .52f, Shade, 4);
            add(0, 0, w * .34f, h * .34f, D, 5);
            add(0, 0, w * .14f, h * .14f, Light, 6);
            break;
        case FillType::Diamond:
            add(0, 0, m * .62f, m * .62f, D, 3, 45);
            add(0, 0, m * .46f, m * .46f, Shade, 4, 45);
            add(0, 0, m * .28f, m * .28f, D, 5, 45);
            add(0, 0, m * .1f, m * .1f, Light, 6, 45);
            for (int i : {-1, 1}) for (int j : {-1, 1}) add(i * w * .38f, j * h * .38f, m * .13f, m * .13f, D, 3, 45);
            break;
        case FillType::HStripes:
            for (int i = -2; i <= 2; ++i) add(0, i * h * .18f, w * .96f, h * .08f, i % 2 ? int(Shade) : D, 3);
            for (int i = -1; i <= 1; ++i) add(0, i * h * .36f + h * .045f, w * .96f, .8f, Light, 4);
            break;
        case FillType::VStripes:
            for (int i = -1; i <= 1; ++i) {
                add(i * w * .28f, 0, w * .16f, h * .72f, D, 3);
                add(i * w * .28f - w * .045f, 0, w * .035f, h * .66f, Light, 4);
                add(i * w * .28f, 0, w * .2f, h * .06f, Shade, 5);
            }
            break;
        case FillType::Cross:
            for (float r : {45.f, -45.f}) {
                add(0, 0, m * 1.18f, m * .16f, D, 3, r);
                add(0, 0, m * 1.1f, .9f, Light, 4, r);
            }
            add(0, 0, m * .28f, m * .28f, Shade, 5);
            add(0, 0, m * .12f, m * .12f, Light, 6, 45);
            break;
        case FillType::Checker:
            for (int i = 0; i < 4; ++i) for (int j = 0; j < 4; ++j)
                if ((i + j) % 2 == 0) add((i - 1.5f) * w / 4, (j - 1.5f) * h / 4, w / 4, h / 4, D, 3);
            break;
        case FillType::Corners:
            for (int i : {-1, 1}) for (int j : {-1, 1}) {
                add(i * w * .28f, j * h * .28f, w * .3f, h * .3f, D, 3);
                add(i * w * .28f, j * h * .28f, w * .14f, h * .14f, Light, 4, 45);
            }
            add(0, 0, m * .2f, m * .2f, D, 3, 45);
            break;
        case FillType::Bricks:
            for (int row = 0; row < 3; ++row) {
                float dy = (row - 1) * h / 3;
                if (row % 2 == 0) {
                    for (int i : {-1, 1}) {
                        add(i * w * .25f, dy, w * .44f, h * .26f, D, 3);
                        add(i * w * .25f, dy + h * .11f, w * .44f, 1.f, Light, 4);
                    }
                } else {
                    add(0, dy, w * .44f, h * .26f, D, 3);
                    add(0, dy + h * .11f, w * .44f, 1.f, Light, 4);
                    for (int i : {-1, 1}) add(i * w * .38f, dy, w * .22f, h * .26f, D, 3);
                }
            }
            break;
        case FillType::Bevel:
            add(0, h * .38f, w * .9f, h * .12f, Light, 3);
            add(-w * .39f, 0, w * .12f, h * .76f, D, 4);
            add(w * .39f, 0, w * .12f, h * .76f, Shade, 4);
            add(0, -h * .38f, w * .9f, h * .12f, Shade, 5);
            add(0, 0, w * .5f, h * .5f, D, 3);
            add(0, 0, m * .25f, m * .25f, Light, 4, 45);
            break;
        case FillType::Circuit:
            for (int i : {-1, 1}) {
                add(i * w * .22f, i * h * .08f, w * .08f, h * .62f, D, 3);
                add(i * w * .34f, -i * h * .23f, w * .3f, h * .07f, D, 3);
                add(i * w * .22f, i * h * .38f, m * .17f, m * .17f, Light, 4);
                add(i * w * .42f, -i * h * .23f, m * .13f, m * .13f, D, 4, 45);
            }
            add(0, 0, w * .36f, h * .07f, D, 3);
            break;
        case FillType::Tiles:
            for (int i = -1; i <= 1; ++i) for (int j = -1; j <= 1; ++j) {
                add(i * w * .31f, j * h * .31f, w * .26f, h * .26f, (i + j) % 2 ? int(Shade) : D, 3);
                add(i * w * .31f, j * h * .31f + h * .1f, w * .24f, .8f, Light, 4);
            }
            break;
        case FillType::Rings:
            out.disc(x, y, m * .4f, D, T1, 3);
            out.disc(x, y, m * .3f, Shade, T1, 4);
            out.disc(x, y, m * .18f, D, T1, 5);
            add(0, 0, m * .12f, m * .12f, Light, 6, 45);
            break;
        case FillType::Panel:
            add(0, 0, w * .76f, h * .76f, D, 3);
            add(0, 0, w * .66f, h * .66f, Shade, 4);
            for (int i = -1; i <= 1; ++i) add(0, i * h * .18f, w * .5f, h * .07f, D, 5);
            for (int i : {-1, 1}) for (int j : {-1, 1}) add(i * w * .4f, j * h * .4f, m * .09f, m * .09f, Light, 6);
            break;
        case FillType::Weave:
            for (int i = -1; i <= 1; ++i) {
                add(i * w * .31f, 0, w * .15f, h * .94f, Shade, 3);
                add(0, i * h * .31f, w * .94f, h * .15f, D, 4);
            }
            for (int i = -1; i <= 1; ++i) for (int j = -1; j <= 1; ++j)
                if ((i + j) % 2 == 0) add(i * w * .31f, j * h * .31f, w * .15f, h * .2f, D, 5);
            break;
        case FillType::Gem:
            add(0, 0, m * .66f, m * .66f, D, 3, 45);
            add(-m * .11f, m * .11f, m * .3f, m * .3f, Light, 4, 45);
            add(m * .11f, -m * .11f, m * .3f, m * .3f, Shade, 4, 45);
            add(0, 0, w * .96f, 1.f, D, 2);
            add(0, 0, 1.f, h * .96f, D, 2);
            break;
        case FillType::Scales:
            for (int row = 0; row < 3; ++row)
                for (int i = 0; i < (row % 2 ? 2 : 3); ++i) {
                    float dx = (i - (row % 2 ? .5f : 1.f)) * w * .32f, dy = (row - 1) * h * .28f;
                    add(dx, dy, m * .2f, m * .2f, D, 3 + row, 45);
                    add(dx, dy + h * .03f, m * .13f, m * .13f, Shade, 6 + row, 45);
                }
            break;
        default: // Solid
            frame(w * .72f, h * .72f, 1.6f, D, 3);
            add(0, 0, w * .2f, h * .2f, D, 4, 45);
            break;
    }

    if (detail >= 3) {
        // rivets and random grain so blocks do not look copy-pasted
        for (int i : {-1, 1}) for (int j : {-1, 1}) add(i * w * .43f, j * h * .43f, 1.8f, 1.8f, Light, 8, 45);
        for (int i = 0; i < 3; ++i) add(rnd(-w * .4f, w * .4f), rnd(-h * .4f, h * .4f), rnd(1, 2.4f), rnd(1, 2.4f), D, 7);
    }
}

}

Result generate(std::vector<Box> const& layout, Style const& s, Options const& opt, unsigned seed, size_t maxPieces) {
    Result res;
    res.covered.assign(layout.size(), 0);
    if (layout.empty()) return res;
    Out out{res, maxPieces};
    int detail = std::clamp(opt.detail, 1, 3);

    std::mt19937 rng(seed);
    auto rnd = [&](float lo, float hi) { return std::uniform_real_distribution<float>(lo, hi)(rng); };
    auto chance = [&](float p) { return rnd(0, 1) < p; };

    Grid grid;
    float minY = 1e9f;
    for (auto const& b : layout) {
        if (b.kind == Kind::Block || b.kind == Kind::Slope) grid.add(b);
        minY = std::min(minY, b.y - b.h / 2);
    }
    float lw = std::clamp(s.lineWidth, .75f, 5.f);

    auto open = [&](Box const& b, float nx, float ny) {
        return !grid.solidAt(b.x + nx * (b.w / 2 + 1), b.y + ny * (b.h / 2 + 1));
    };
    struct Face { float nx, ny; };
    Face const faces[] = {{0, 1}, {0, -1}, {-1, 0}, {1, 0}};
    auto strip = [&](Box const& b, Face f, float inward, float thick, float part, int slot, int z, int order, float along = 0) {
        bool flat = f.ny != 0;
        float len = flat ? b.w : b.h;
        float px = b.x + f.nx * (b.w / 2 - inward) + (flat ? along * len : 0);
        float py = b.y + f.ny * (b.h / 2 - inward) + (flat ? 0 : along * len);
        out.add(px, py, flat ? len * part : thick, flat ? thick : len * part, slot, z, order);
    };

    // pass 1: everything that replaces an original object (must not be cut off)
    for (size_t i = 0; i < layout.size(); ++i) {
        auto const& b = layout[i];
        size_t before = res.pieces.size();
        bool wasTruncated = res.truncated;
        if (b.kind == Kind::Block) {
            out.add(b.x, b.y, b.w, b.h, Fill, T1, b.hide ? MARKER : -80);
            for (auto f : faces) {
                if (!open(b, f.nx, f.ny)) continue;
                switch (s.edgeType) {
                    case EdgeType::Line: strip(b, f, lw / 2, lw, 1, Edge, T2, 1); break;
                    case EdgeType::Double:
                        strip(b, f, lw / 2, lw, 1, Edge, T2, 1);
                        strip(b, f, lw * 2.8f, lw * .6f, 1, Edge, T2, 1);
                        break;
                    case EdgeType::Dashed:
                        strip(b, f, lw / 2, lw, .36f, Edge, T2, 1, -.25f);
                        strip(b, f, lw / 2, lw, .36f, Edge, T2, 1, .25f);
                        break;
                    case EdgeType::Thick:
                        strip(b, f, lw, lw * 2, 1, Edge, T2, 1);
                        strip(b, f, lw * 2.5f, lw, 1, Light, T2, 1);
                        break;
                    case EdgeType::Brackets:
                        strip(b, f, lw / 4, lw / 2, 1, Edge, T2, 1);
                        strip(b, f, lw, lw * 2, .24f, Edge, T2, 2, -.38f);
                        strip(b, f, lw, lw * 2, .24f, Edge, T2, 2, .38f);
                        break;
                    default: break;
                }
            }
        } else if (b.kind == Kind::Slope) {
            if (b.hide) out.add(b.x, b.y, 2, 2, Fill, T1, MARKER);
            drawSlope(out, b, s, detail);
        } else if (b.kind == Kind::Spike && opt.spikes) {
            // visible originals get their art behind them, hidden ones are replaced
            if (b.hide) out.add(b.x, b.y, 3, 3, Fill, T1, MARKER);
            Box art = b;
            if (!b.hide) { art.w *= 1.3f; art.h *= 1.3f; }
            drawSpike(out, art, s, detail, b.hide ? T1 : B3);
        } else if (b.kind == Kind::Saw && opt.saws) {
            int z = b.hide ? T1 : B3;
            out.add(b.x, b.y, 3, 3, Fill, T1, b.hide ? MARKER : -80);
            if (res.pieces.size() > before) {
                res.pieces.back().spin = int(i);
                res.pieces.back().pivot = true;
            }
            Box art = b;
            if (!b.hide) { art.w *= 1.15f; art.h *= 1.15f; }
            size_t first = res.pieces.size();
            drawSaw(out, art, s, detail, z);
            for (size_t k = first; k < res.pieces.size(); ++k) res.pieces[k].spin = int(i);
        } else continue;
        bool complete = res.pieces.size() > before && res.truncated == wasTruncated && !wasTruncated;
        res.covered[i] = complete;
        // never leave a marker on an object that stays visible
        if (!complete && b.hide)
            for (size_t k = before; k < res.pieces.size(); ++k)
                if (res.pieces[k].zOrder == MARKER) res.pieces[k].zOrder = -80;
    }

    // pass 2: block patterns
    for (auto const& b : layout) {
        if (b.kind != Kind::Block) continue;
        if (detail >= 3 && std::min(b.w, b.h) >= 20) {
            // corner brackets and side ticks
            for (int i : {-1, 1}) {
                for (int j : {-1, 1}) {
                    out.add(b.x + i * b.w * .32f, b.y + j * b.h * .41f, b.w * .2f, 1.2f, Light, T1, 9);
                    out.add(b.x + i * b.w * .41f, b.y + j * b.h * .32f, 1.2f, b.h * .2f, Light, T1, 9);
                }
                out.add(b.x, b.y + i * b.h * .43f, b.w * .22f, 2.2f, Detail, T1, 9);
                out.add(b.x + i * b.w * .43f, b.y, 2.2f, b.h * .22f, Detail, T1, 9);
            }
        }
        bool inner = !open(b, 0, 1) && !open(b, 0, -1) && !open(b, -1, 0) && !open(b, 1, 0);
        drawFill(out, b, s, detail, inner, rng);
    }

    // pass 3: glow around open faces and hazards
    int layers = std::clamp(s.glowLayers, 0, 4);

    // neighbouring faces are joined into one strip, so there are no bright seams
    std::map<std::pair<int, int>, std::vector<std::pair<float, float>>> runs;
    for (auto const& b : layout) {
        if (b.kind != Kind::Block) continue;
        for (int f = 0; f < 4; ++f) {
            float nx = faces[f].nx, ny = faces[f].ny;
            if (!open(b, nx, ny)) continue;
            bool flat = ny != 0;
            float fixed = flat ? b.y + ny * b.h / 2 : b.x + nx * b.w / 2;
            float mid = flat ? b.x : b.y, half = (flat ? b.w : b.h) / 2;
            runs[{f, int(std::lround(fixed * 4))}].push_back({mid - half, mid + half});
        }
    }
    for (auto& [key, list] : runs) {
        int f = key.first;
        float nx = faces[f].nx, ny = faces[f].ny, fixed = key.second / 4.f;
        bool flat = ny != 0;
        std::sort(list.begin(), list.end());
        std::vector<std::pair<float, float>> merged;
        for (auto const& seg : list) {
            if (!merged.empty() && seg.first <= merged.back().second + .5f)
                merged.back().second = std::max(merged.back().second, seg.second);
            else merged.push_back(seg);
        }
        for (auto const& seg : merged) {
            // is there a wall sticking out at this end? is it an outer corner?
            auto solid = [&](float along, float out_) {
                return flat ? grid.solidAt(along, fixed + ny * out_) : grid.solidAt(fixed + nx * out_, along);
            };
            bool wallA = solid(seg.first - 1, 1), wallB = solid(seg.second + 1, 1);
            bool cornerA = !wallA && !solid(seg.first - 1, -1), cornerB = !wallB && !solid(seg.second + 1, -1);
            for (int i = 1; i <= layers; ++i) {
                float size = i * 3.5f, from = seg.first, to = seg.second;
                // side strips fill inner corners once, top and bottom strips fill outer corners
                if (!flat) {
                    if (wallA) from += size;
                    if (wallB) to -= size;
                } else {
                    if (cornerA) from -= size;
                    if (cornerB) to += size;
                }
                if (to - from <= .2f) continue;
                float along = (from + to) / 2, off = fixed + (flat ? ny : nx) * size / 2;
                out.add(flat ? along : off, flat ? off : along, flat ? to - from : size,
                        flat ? size : to - from, Glow, B1, -i);
            }
        }
    }

    for (auto const& b : layout) {
        if (b.kind == Kind::Block) continue;
        if (b.kind == Kind::Slope) {
            // glow along the long side only
            float len = std::hypot(b.w, b.h);
            auto mid = slopePoint(b, 0, 0);
            auto out_ = slopePoint(b, -b.h / len, b.w / len);
            auto end = slopePoint(b, b.w / 2, b.h / 2);
            float nx = out_.x - mid.x, ny = out_.y - mid.y;
            if (grid.solidAt(mid.x + nx, mid.y + ny)) continue;
            float rot = -std::atan2(end.y - mid.y, end.x - mid.x) * 180.f / PI;
            for (int i = 1; i <= layers; ++i) {
                float size = i * 3.5f;
                out.add(mid.x + nx * size / 2, mid.y + ny * size / 2, len, size, Glow, B1, -i, rot);
            }
            continue;
        }
        float r = std::max(b.w, b.h);
        // one square per layer: overlapping shapes of one layer looked blotchy
        if (s.hazard != HazardType::None && b.kind != Kind::Saw)
            for (int i = 0; i < std::min(layers, 3); ++i) {
                float size = r * (.75f + i * .22f);
                out.add(b.x, b.y, size, size, Glow, B3, -5 - i, 45);
            }
        if (s.hazard != HazardType::None && b.kind == Kind::Saw)
            out.disc(b.x, b.y, r * .56f, Glow, B3, -5);
        if (s.hazard == HazardType::Cross && b.kind != Kind::Saw) {
            out.add(b.x, b.y, r * 1.8f, lw, Glow, B3, -5, 45);
            out.add(b.x, b.y, r * 1.8f, lw, Glow, B3, -5, -45);
        }
    }

    // pass 4: decorations above / below blocks
    for (auto const& b : layout) {
        if (b.kind != Kind::Block) continue;
        float x = b.x, y = b.y, w = b.w, h = b.h;
        bool openTop = open(b, 0, 1), openBottom = open(b, 0, -1);
        float top = y + h / 2, bottom = y - h / 2;
        switch (s.top) {
            case TopType::Grass:
                if (openTop)
                    for (float gx = x - w / 2 + 2; gx < x + w / 2 - 1; gx += 4) {
                        if (!chance(s.density)) continue;
                        float len = rnd(4, 11);
                        out.add(gx, top + len / 2 - 1, 1.6f, len, Edge, T2, 3, rnd(-20, 20));
                    }
                break;
            case TopType::Flowers:
                if (openTop && chance(s.density * .6f)) {
                    float px = x + rnd(-w / 3, w / 3), len = rnd(6, 13);
                    out.add(px, top + len / 2, 1.2f, len, Detail, B1, 2);
                    for (float r : {0.f, 45.f}) out.add(px, top + len, 6, 6, Edge, B1, 3, r);
                    out.add(px, top + len, 2.5f, 2.5f, Light, B1, 4, 45);
                }
                break;
            case TopType::Crystals:
                if (openTop && chance(s.density * .6f)) {
                    float size = rnd(6, 13), px = x + rnd(-w / 4, w / 4);
                    out.add(px, top, size, size, Edge, B1, 2, 45);
                    out.add(px, top + size * .15f, size * .5f, size * .5f, Light, B1, 3, 45);
                    out.add(px + size * .8f, top, size * .6f, size * .6f, Detail, B1, 3, 45);
                }
                break;
            case TopType::Icicles:
                if (openBottom)
                    for (float gx = x - w / 2 + 4; gx < x + w / 2 - 2; gx += 7) {
                        if (!chance(s.density)) continue;
                        float len = rnd(5, 18);
                        out.add(gx, bottom - len * .3f, 3, len * .6f, Edge, B1, 2);
                        out.add(gx, bottom - len * .75f, 1.4f, len * .5f, Light, B1, 2);
                    }
                break;
            case TopType::Chains:
                if (openBottom && chance(s.density * .4f)) {
                    int links = int(rnd(3, 8));
                    for (int i = 0; i < links; ++i)
                        out.add(x, bottom - 3 - i * 6, i % 2 ? 2.f : 5.f, 7, i % 2 ? int(Edge) : int(Detail), B1, 2);
                    out.add(x, bottom - 5 - links * 6, 7, 7, Edge, B1, 3, 45);
                }
                break;
            case TopType::Pillars:
                if (openBottom && chance(s.density * .25f)) {
                    float len = std::min(bottom - (minY - 60), 150.f);
                    out.add(x, bottom - len / 2, 9, len, Detail, B3, 0);
                    out.add(x - 2.5f, bottom - len / 2, 1.5f, len, Light, B3, 1);
                    out.add(x + 2.5f, bottom - len / 2, 2.f, len, Shade, B3, 1);
                    for (float py = bottom - 8; py > bottom - len; py -= 24) out.add(x, py, 13, 3, Edge, B3, 2);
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
    return res;
}

Result generateBackground(BgType type, float minX, float maxX, float base, float density, unsigned seed, size_t maxPieces) {
    Result res;
    Out out{res, maxPieces};
    std::mt19937 rng(seed);
    auto rnd = [&](float lo, float hi) { return std::uniform_real_distribution<float>(lo, hi)(rng); };
    auto chance = [&](float p) { return rnd(0, 1) < p; };
    float d = std::clamp(density, .1f, 1.f);

    int column = 0;
    for (float x = minX - 90; x <= maxX + 90 && !res.truncated; x += 90, ++column) {
        switch (type) {
            case BgType::Stars:
                for (int i = 0; i < int(8 * d) + 1; ++i) {
                    float size = rnd(1.5f, 4);
                    out.add(x + rnd(0, 90), base + rnd(20, 300), size, size, chance(.3f) ? Glow : Edge, B4, 0, chance(.5f) ? 45.f : 0.f);
                }
                if (chance(d * .2f)) {
                    float cx = x + rnd(0, 90), cy = base + rnd(100, 280);
                    for (float r : {0.f, 90.f}) out.add(cx, cy, 16, 1.2f, Edge, B4, 1, r);
                    out.add(cx, cy, 5, 5, Glow, B4, 2, 45);
                }
                break;
            case BgType::Frames:
                if (chance(d + .2f)) {
                    float size = rnd(30, 80), cx = x + rnd(0, 90), cy = base + rnd(60, 250), rot = rnd(-30, 30);
                    out.add(cx, cy, size, size, Detail, B4, 0, rot);
                    out.add(cx, cy, size - 6, size - 6, Fill, B4, 1, rot);
                    out.add(cx, cy, size * .45f, size * .45f, Detail, B4, 2, rot + 45);
                    out.add(cx, cy, size * .45f - 5, size * .45f - 5, Fill, B4, 3, rot + 45);
                }
                break;
            case BgType::City:
                for (int i = 0; i < 2; ++i) {
                    float w = rnd(30, 46), h = rnd(60, 210), cx = x + i * 45 + 22;
                    out.add(cx, base + h / 2, w, h, Fill, B4, 0);
                    out.add(cx - w / 2 + 3, base + h / 2, 4, h, Detail, B4, 1);
                    out.add(cx, base + h - 1, w, 2, Edge, B4, 2);
                    if (chance(.35f)) out.add(cx, base + h + 10, 1.5f, 20, Edge, B4, 2);
                    for (float wy = base + 15; wy < base + h - 10; wy += 16)
                        for (int k : {-1, 0, 1})
                            if (chance(d * .5f)) out.add(cx + k * w * .25f, wy, 4, 6, k ? int(Glow) : int(Edge), B4, 2);
                }
                break;
            case BgType::Diamonds:
                if (chance(d + .2f)) {
                    float size = rnd(22, 58), cx = x + rnd(0, 90), cy = base + rnd(50, 260);
                    out.add(cx, cy, size * 1.25f, size * 1.25f, Glow, B4, -1, 45);
                    out.add(cx, cy, size, size, Detail, B4, 0, 45);
                    out.add(cx, cy, size * .7f, size * .7f, Fill, B4, 1, 45);
                    out.add(cx, cy, size * .3f, size * .3f, Detail, B4, 2, 45);
                }
                break;
            case BgType::Beams:
                for (int i = 0; i < int(4 * d) + 1; ++i) {
                    float h = rnd(60, 280), bx = x + rnd(0, 90), by = base + h / 2 + rnd(0, 60), w = rnd(2, 9);
                    out.add(bx, by, w * 2.5f, h, Glow, B4, 0);
                    out.add(bx, by, w, h, Detail, B4, 1);
                }
                break;
            case BgType::Bubbles:
                for (int i = 0; i < int(3 * d) + 1; ++i) {
                    float size = rnd(8, 26), cx = x + rnd(0, 90), cy = base + rnd(30, 270);
                    out.disc(cx, cy, size / 2, Glow, B4, 0);
                    out.add(cx - size * .18f, cy + size * .18f, size * .16f, size * .16f, Edge, B4, 1, 45);
                }
                break;
            case BgType::Grid:
                out.add(x, base + 150, 1.5f, 300, Detail, B4, 0);
                out.add(x + 45, base + 150, .8f, 300, Detail, B4, 0);
                for (int i = 0; i < 6; ++i) out.add(x + 45, base + 25 + i * 50, 90, 1.5f, Detail, B4, 0);
                if (chance(d * .5f)) out.add(x, base + 25 + int(rnd(0, 6)) * 50, 8, 8, Glow, B4, 1, 45);
                break;
            case BgType::Mountains: {
                for (int layer = 0; layer < 2; ++layer) {
                    float cx = x + rnd(0, 90), h = layer ? rnd(45, 100) : rnd(100, 200);
                    for (int i = 0; i < 9; ++i)
                        out.add(cx, base + h * (i + .5f) / 9, 140 * (1 - i / 9.6f), h / 9 + .5f, layer ? Fill : Detail, B4, layer * 2);
                    out.add(cx, base + h + 2, 12, 5, Edge, B4, layer * 2 + 1);
                }
                break;
            }
            case BgType::Moon: {
                if (column % 7 == 2) {
                    float cx = x + 45, cy = base + 150;
                    out.disc(cx, cy, 58, Glow, B4, 0);
                    out.disc(cx, cy, 44, Glow, B4, 1);
                    out.disc(cx, cy, 34, Edge, B4, 2);
                    out.disc(cx - 10, cy + 8, 8, Detail, B4, 3);
                    out.disc(cx + 12, cy - 11, 6, Detail, B4, 3);
                }
                for (int i = 0; i < int(5 * d) + 1; ++i) {
                    float size = rnd(1.5f, 3);
                    out.add(x + rnd(0, 90), base + rnd(30, 300), size, size, Edge, B4, -1, 45);
                }
                break;
            }
            case BgType::Pyramids: {
                float cx = x + rnd(10, 80), h = rnd(55, 140);
                for (int i = 0; i < 10; ++i) {
                    float wi = h * 1.5f * (1 - (i + .5f) / 10);
                    float yy = base + h * (i + .5f) / 10;
                    out.add(cx - wi / 4, yy, wi / 2, h / 10 + .4f, Detail, B4, 0);
                    out.add(cx + wi / 4, yy, wi / 2, h / 10 + .4f, Fill, B4, 0);
                }
                if (column % 6 == 1) out.disc(x + 45, base + 220, 30, Glow, B4, -1);
                break;
            }
            case BgType::Clouds:
                if (chance(d + .1f)) {
                    float cx = x + rnd(0, 90), cy = base + rnd(70, 220), r = rnd(12, 24);
                    out.add(cx, cy - r * .45f, r * 3.6f, r * .9f, Edge, B4, 0);
                    out.disc(cx - r, cy - r * .2f, r * .65f, Edge, B4, 0);
                    out.disc(cx, cy + r * .1f, r, Edge, B4, 0);
                    out.disc(cx + r * 1.1f, cy - r * .2f, r * .7f, Edge, B4, 0);
                }
                break;
            case BgType::Waves:
                for (int layer = 0; layer < 3; ++layer)
                    for (int i = 0; i < 6; ++i) {
                        float wx = x + i * 15 + 7.5f;
                        float h = 30 + layer * 35 + std::sin(wx / 55.f + layer * 2.f) * 18;
                        out.add(wx, base + h / 2, 15.5f, h, layer == 0 ? Detail : Fill, B4, -layer);
                        out.add(wx, base + h, 15.5f, 2, layer == 0 ? Edge : Glow, B4, -layer + 1);
                    }
                break;
            case BgType::Circuits:
                for (int i = 0; i < int(4 * d) + 1; ++i) {
                    float cx = x + rnd(0, 90), cy = base + rnd(30, 260), a = rnd(25, 70), b = rnd(20, 60);
                    float dir = chance(.5f) ? 1.f : -1.f;
                    out.add(cx + a / 2, cy, a, 2, Detail, B4, 0);
                    out.add(cx + a, cy + dir * b / 2, 2, b, Detail, B4, 0);
                    out.add(cx, cy, 6, 6, Edge, B4, 1);
                    out.add(cx + a, cy + dir * b, 7, 7, Glow, B4, 1, 45);
                }
                break;
            case BgType::Ruins:
                if (chance(d + .2f)) {
                    float cx = x + rnd(10, 80), h = rnd(60, 180);
                    out.add(cx, base + 4, 30, 8, Detail, B4, 1);
                    out.add(cx, base + h / 2, 20, h, Fill, B4, 0);
                    for (int k : {-1, 0, 1}) out.add(cx + k * 6, base + h / 2, 2, h - 12, Detail, B4, 1);
                    if (chance(.6f)) out.add(cx, base + h + 4, 32, 8, Detail, B4, 2);
                    else out.add(cx + 3, base + h, 16, 12, Fill, B4, 2, rnd(20, 40));
                }
                break;
            case BgType::Rain:
                for (int i = 0; i < int(12 * d) + 1; ++i) {
                    float h = rnd(8, 34);
                    out.add(x + rnd(0, 90), base + rnd(20, 290), 1.2f, h, chance(.3f) ? Edge : Detail, B4, 0, 12);
                }
                break;
            case BgType::Gears:
                if (chance(d + .15f)) {
                    float cx = x + rnd(0, 90), cy = base + rnd(50, 260), r = rnd(18, 44), a = rnd(0, 45);
                    for (int i = 0; i < 4; ++i) out.add(cx, cy, r * 2.3f, r * .3f, Detail, B4, 0, a + i * 45);
                    out.disc(cx, cy, r, Detail, B4, 1);
                    out.disc(cx, cy, r * .6f, Fill, B4, 2);
                    out.disc(cx, cy, r * .22f, Detail, B4, 3);
                }
                break;
            default: break;
        }
    }
    return res;
}

}
