// Pure C++ generator: no Geode here, so it can be tested on any PC.
#pragma once
#include <string>
#include <vector>

namespace deco {

enum class Kind { Block, Hazard };
struct Box { float x, y, w, h; Kind kind; }; // centre + size, GD units (30 = 1 block)

// colour slots -> level colour channels
enum Slot { Fill = 0, Detail = 1, Edge = 2, Glow = 3 };
struct Piece { float x, y, w, h, rot; int slot; int zLayer; int zOrder; };

struct RGB { int r, g, b; };

enum class FillType   { None, Solid, Inset, Diamond, HStripes, VStripes, Cross, Checker, Corners, COUNT };
enum class EdgeType   { None, Line, Double, Dashed, COUNT };
enum class TopType    { None, Grass, Crystals, Icicles, Pillars, Spires, COUNT };
enum class BgType     { None, Stars, Frames, City, Diamonds, Beams, Bubbles, Grid, Mountains, COUNT };
enum class HazardType { None, Aura, Diamond, Cross, COUNT };

struct Style {
    std::string name;
    RGB fill, detail, edge, glow, bg, ground;
    FillType fillType;
    EdgeType edgeType;
    TopType top;
    BgType back;
    HazardType hazard;
    int glowLayers;   // 0..4
    float lineWidth;  // 0.75..5
    float density;    // 0.1..1
};

std::vector<Style> const& presets();
Style randomStyle(unsigned seed);
std::vector<Piece> generate(std::vector<Box> const& layout, Style const& style, unsigned seed, size_t maxPieces);

}
