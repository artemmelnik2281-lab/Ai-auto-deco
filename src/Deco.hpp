// Pure C++ generator: no Geode here, so it can be tested on any PC.
#pragma once
#include <string>
#include <vector>

namespace deco {

enum class Kind { Block, Spike, Saw, Slope, Other }; // Other = any other hazard: glow only

// centre + size in GD units (30 = 1 block), rot is clockwise degrees
struct Box {
    float x, y, w, h;
    Kind kind;
    float rot = 0;
    bool flipY = false;
    bool hide = false; // the original object will be made invisible
    bool flipX = false;
};

enum Slot { Fill = 0, Detail, Edge, Glow, Shade, Light, SlotCount };
struct Piece { float x, y, w, h, rot; int slot; int zLayer; int zOrder;
    int spin = -1;       // index of the saw box this piece rotates with
    bool pivot = false;  // the single object a saw rotates around
};
struct RGB { int r, g, b; };

// z order of the piece that marks "the object under me was hidden by the mod"
inline constexpr int MARKER = -90;

enum class FillType { Solid, Inset, Diamond, HStripes, VStripes, Cross, Checker, Corners,
                      Bricks, Bevel, Circuit, Tiles, Rings, Panel, Weave, Gem, Scales, COUNT };
enum class EdgeType { None, Line, Double, Dashed, Thick, Brackets, COUNT };
enum class TopType { None, Grass, Crystals, Icicles, Pillars, Spires, Chains, Flowers, COUNT };
enum class BgType { None, Stars, Frames, City, Diamonds, Beams, Bubbles, Grid, Mountains,
                    Moon, Pyramids, Clouds, Waves, Circuits, Ruins, Rain, Gears, COUNT };
enum class HazardType { None, Aura, Diamond, Cross, COUNT };
enum class SpikeType { Outline, Layered, Split, Striped, Core, COUNT };
enum class SawType { Star, Gear, Rings, Shuriken, COUNT };

struct Style {
    std::string name;
    RGB fill, detail, edge, glow, bg, ground;
    FillType fillType;
    EdgeType edgeType;
    TopType top;
    BgType back;
    HazardType hazard;
    SpikeType spike;
    SawType saw;
    int glowLayers;  // 0..4
    float lineWidth; // 0.75..5
    float density;   // 0.1..1
};

struct Options {
    int detail = 3; // 1..3
    bool spikes = true;
    bool saws = true;
};

struct Result {
    std::vector<Piece> pieces;
    std::vector<char> covered; // per box: fully drawn, safe to hide the original
    bool truncated = false;
};

std::vector<Style> const& presets();
Style randomStyle(unsigned seed);

// offline "AI": builds a style from the words of a prompt (English or translit)
struct PromptStyle { Style style; std::string found; };
PromptStyle promptStyle(std::string const& prompt, unsigned seed);
RGB shadeOf(RGB c);
RGB lightOf(RGB c);
char const* bgName(BgType t);
Result generate(std::vector<Box> const& layout, Style const& style, Options const& options, unsigned seed, size_t maxPieces);
Result generateBackground(BgType type, float minX, float maxX, float baseY, float density, unsigned seed, size_t maxPieces);

}
