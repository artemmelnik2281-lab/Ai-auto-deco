#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/web.hpp>
#include <Geode/utils/async.hpp>
#include <algorithm>
#include <map>
#include <unordered_set>
#include <chrono>
#include <cmath>
#include <ctime>
#include <functional>
#include <string>
#include <vector>
#include "Deco.hpp"

using namespace geode::prelude;

namespace {

constexpr int DECO_OBJECT = 211; // plain 30x30 colour square
constexpr int ROTATE_TRIGGER = 1346;
constexpr float GROUND = 90.f; // level strings store y without the ground height

int intSetting(char const* key) { return static_cast<int>(Mod::get()->getSettingValue<int64_t>(key)); }
int decoLayer() { return intSetting("deco-layer"); }
int bgLayer() { return intSetting("bg-layer"); }
int decoChannel() { return intSetting("base-channel"); }               // 6 channels
int bgChannel() { return intSetting("base-channel") + deco::SlotCount; } // 4 channels

bool flag(char const* key) { return Mod::get()->getSavedValue<bool>(key, true); }
int sawSize() { return std::clamp(static_cast<int>(Mod::get()->getSavedValue<int64_t>("saw-size", 100)), 50, 150); }
int detailLevel() { return std::clamp(static_cast<int>(Mod::get()->getSavedValue<int64_t>("detail", 3)), 1, 3); }

bool isDecoOn(GameObject* obj, int layer) {
    return (obj->m_objectID == DECO_OBJECT || obj->m_objectID == ROTATE_TRIGGER) && obj->m_editorLayer == layer;
}
bool isOurs(GameObject* obj) { return isDecoOn(obj, decoLayer()) || isDecoOn(obj, bgLayer()); }

struct Area {
    float minX = -1e9f, maxX = 1e9f;
    bool has(float x) const { return x >= minX && x <= maxX; }
};

struct Layout {
    std::vector<deco::Box> boxes;
    std::vector<GameObject*> objects; // same order as boxes
    Area area;
};

bool isSpikeId(int id) {
    switch (id) {
        case 8: case 39: case 103: case 392: case 144: case 145: case 177: case 178: case 179:
        case 205: case 216: case 217: case 218: case 458: case 459: return true;
        default: return false;
    }
}

// selection if there is one, otherwise the whole level
Layout readLayout(EditorUI* ui) {
    Layout layout;
    CCArray* source = ui->getSelectedObjects();
    bool selected = source && source->count() > 0;
    if (!selected) source = ui->m_editorLayer->m_objects;

    float lo = 1e9f, hi = -1e9f;
    for (auto obj : CCArrayExt<GameObject*>(source)) {
        if (!obj || isOurs(obj)) continue;

        CCPoint p = obj->getPosition();
        deco::Box box{p.x, p.y, 30.f, 30.f, deco::Kind::Other};

        if (obj->m_objectType == GameObjectType::Solid) {
            CCRect r = obj->getObjectRect();
            box = {r.getMidX(), r.getMidY(), r.size.width, r.size.height, deco::Kind::Block};
        } else if (obj->m_objectType == GameObjectType::Slope) {
            CCRect r = obj->getObjectRect();
            box = {r.getMidX(), r.getMidY(), r.size.width, r.size.height, deco::Kind::Slope};
            box.rot = obj->getRotation();
            box.flipX = obj->m_isFlipX;
            box.flipY = obj->m_isFlipY;
            // the rect is already rotated, the generator wants the unrotated size
            if (std::abs(static_cast<int>(std::lround(box.rot))) % 180 == 90) std::swap(box.w, box.h);
        } else if (obj->m_objectType == GameObjectType::Hazard ||
                   obj->m_objectType == GameObjectType::AnimatedHazard) {
            float sx = std::abs(obj->getScaleX()), sy = std::abs(obj->getScaleY());
            float w = obj->getContentSize().width * sx;
            float h = obj->getContentSize().height * sy;
            if (obj->m_objectType == GameObjectType::Hazard && obj->m_objectRadius > 0.f) {
                box.kind = deco::Kind::Saw;
                // the sprite has empty borders, the hitbox radius follows the real size better
                float visible = std::min(std::max(w, h), obj->m_objectRadius * std::max(sx, sy) * 2.4f);
                box.w = box.h = std::clamp(visible * sawSize() / 100.f, 8.f, 400.f);
            } else if (isSpikeId(obj->m_objectID)) {
                box.kind = deco::Kind::Spike;
                box.w = w;
                box.h = h;
                box.rot = obj->getRotation();
                box.flipY = obj->m_isFlipY;
            }
        } else continue; // orbs, portals and triggers stay untouched

        bool wantHide = ((box.kind == deco::Kind::Block || box.kind == deco::Kind::Slope) && flag("hide-blocks")) ||
                        (box.kind == deco::Kind::Spike && flag("hide-spikes") && flag("deco-spikes")) ||
                        (box.kind == deco::Kind::Saw && flag("invisible-saws") && flag("deco-saws"));
        box.hide = wantHide && !obj->m_isHide; // leave objects the user hid alone

        layout.boxes.push_back(box);
        layout.objects.push_back(obj);
        lo = std::min(lo, box.x);
        hi = std::max(hi, box.x);
    }
    if (selected && !layout.boxes.empty()) layout.area = {lo - 110.f, hi + 110.f};
    return layout;
}

// removes our pieces from one editor layer and shows the objects they had replaced
int clearLayer(EditorUI* ui, Area area, int layer) {
    // keep the user's layout selected, so buttons can be pressed again
    if (auto selected = ui->getSelectedObjects())
        for (auto obj : CCArrayExt<GameObject*>(selected))
            if (obj && isDecoOn(obj, layer)) {
                ui->deselectAll();
                break;
            }

    std::vector<GameObject*> doomed, triggers;
    std::vector<CCPoint> markers;
    std::unordered_set<int> groups;
    for (auto obj : CCArrayExt<GameObject*>(ui->m_editorLayer->m_objects)) {
        if (!obj || !isDecoOn(obj, layer)) continue;
        if (obj->m_objectID == ROTATE_TRIGGER) {
            triggers.push_back(obj);
            continue;
        }
        if (!area.has(obj->getPositionX())) continue;
        doomed.push_back(obj);
        if (obj->m_groups)
            for (int i = 0; i < obj->m_groupCount; ++i) groups.insert((*obj->m_groups)[i]);
        if (obj->m_zOrder == deco::MARKER) markers.push_back(obj->getPosition());
    }
    bool everything = area.minX < -1e8f;
    for (auto obj : triggers) {
        auto trigger = typeinfo_cast<EffectGameObject*>(obj);
        if (everything || (trigger && groups.count(trigger->m_targetGroupID))) doomed.push_back(obj);
    }

    if (!markers.empty()) {
        auto byX = [](CCPoint const& a, CCPoint const& b) { return a.x < b.x; };
        std::sort(markers.begin(), markers.end(), byX);
        auto marked = [&](CCPoint p) {
            auto it = std::lower_bound(markers.begin(), markers.end(), CCPoint{p.x - 1.5f, 0}, byX);
            for (; it != markers.end() && it->x <= p.x + 1.5f; ++it)
                if (std::abs(it->y - p.y) <= 1.5f) return true;
            return false;
        };
        for (auto obj : CCArrayExt<GameObject*>(ui->m_editorLayer->m_objects)) {
            if (!obj || isOurs(obj) || !obj->m_isHide) continue;
            CCRect r = obj->getObjectRect();
            if (marked(obj->getPosition()) || marked({r.getMidX(), r.getMidY()})) obj->m_isHide = false;
        }
    }

    for (auto obj : doomed) ui->m_editorLayer->removeObject(obj, true);
    ui->updateButtons();
    return static_cast<int>(doomed.size());
}

void setChannel(LevelEditorLayer* lel, int id, deco::RGB c, bool blending, float opacity) {
    auto action = lel->m_levelSettings->m_effectManager->getColorAction(id);
    if (!action) return;
    ccColor3B color{static_cast<GLubyte>(c.r), static_cast<GLubyte>(c.g), static_cast<GLubyte>(c.b)};
    action->m_color = color;
    action->m_fromColor = color;
    action->m_toColor = color;
    action->m_blending = blending;
    action->m_currentOpacity = opacity;
    action->m_fromOpacity = opacity;
    action->m_toOpacity = opacity;
    action->m_copyID = 0;
}

void refreshColours(LevelEditorLayer* lel) {
    lel->levelSettingsUpdated();
    lel->updateBlendValues();
}

// every group that an object is in, or that a trigger points at
std::vector<bool> usedGroups(LevelEditorLayer* lel) {
    std::vector<bool> used(10000, false);
    auto mark = [&](int g) {
        if (g > 0 && g < 10000) used[g] = true;
    };
    for (auto obj : CCArrayExt<GameObject*>(lel->m_objects)) {
        if (!obj) continue;
        if (obj->m_groups)
            for (int i = 0; i < obj->m_groupCount; ++i) mark((*obj->m_groups)[i]);
        if (auto trigger = typeinfo_cast<EffectGameObject*>(obj)) {
            mark(trigger->m_targetGroupID);
            mark(trigger->m_centerGroupID);
        }
    }
    return used;
}

struct Placed {
    size_t objects = 0;
    int spinning = 0;
    int still = 0; // saws left static because no group was free
};

Placed place(EditorUI* ui, std::vector<deco::Piece> const& pieces, int editorLayer, int channel) {
    Placed result;
    std::vector<bool> used;
    int next = 1;
    auto freeGroup = [&]() {
        while (next < 10000 && used[next]) ++next;
        return next < 10000 ? next++ : 0;
    };

    // one group for the rotating pieces and one for the centre of each saw
    std::map<int, std::pair<int, int>> saws;
    for (auto const& p : pieces) {
        if (p.spin < 0 || !p.pivot) continue;
        if (used.empty()) used = usedGroups(ui->m_editorLayer);
        int ring = freeGroup(), centre = freeGroup();
        if (ring && centre) saws[p.spin] = {ring, centre};
        else ++result.still;
    }

    std::string data;
    data.reserve(pieces.size() * 100);
    for (auto const& p : pieces) {
        data += fmt::format(
            "1,{},2,{:.2f},3,{:.2f},6,{:.1f},20,{},21,{},24,{},25,{},121,1,128,{:.3f},129,{:.3f}",
            DECO_OBJECT, p.x, p.y - GROUND, p.rot, editorLayer, channel + p.slot, p.zLayer, p.zOrder,
            p.w / 30.f, p.h / 30.f
        );
        auto saw = saws.find(p.spin);
        if (saw != saws.end()) data += fmt::format(",57,{}", p.pivot ? saw->second.second : saw->second.first);
        data += ';';
    }
    // rotate triggers at the level start: one turn per second for ten minutes
    for (auto const& [box, ids] : saws) {
        data += fmt::format("1,{},2,0,3,{},20,{},36,1,51,{},71,{},10,600,68,0,69,600,30,0;",
                            ROTATE_TRIGGER, 450 + 30 * (result.spinning % 40), editorLayer, ids.first, ids.second);
        ++result.spinning;
    }
    if (!data.empty()) ui->m_editorLayer->createObjectsFromString(data, true, false);
    ui->updateButtons();
    result.objects = pieces.size() + saws.size();
    return result;
}

unsigned newSeed() {
    static unsigned counter = 0;
    return static_cast<unsigned>(std::time(nullptr)) + 7919 * ++counter;
}

size_t applyBackground(EditorUI* ui, deco::BgType type, deco::Style const& palette, float density, unsigned seed) {
    auto layout = readLayout(ui);
    clearLayer(ui, layout.area, bgLayer());

    float minX = 0.f, maxX = 1500.f, minY = GROUND;
    if (!layout.boxes.empty()) {
        minX = 1e9f;
        maxX = -1e9f;
        minY = 1e9f;
        for (auto const& b : layout.boxes) {
            minX = std::min(minX, b.x);
            maxX = std::max(maxX, b.x);
            minY = std::min(minY, b.y - b.h / 2);
        }
    }

    auto lel = ui->m_editorLayer;
    int ch = bgChannel();
    setChannel(lel, ch + deco::Fill, deco::shadeOf(palette.detail), false, 1.f);
    setChannel(lel, ch + deco::Detail, palette.detail, false, 1.f);
    setChannel(lel, ch + deco::Edge, palette.edge, false, .75f);
    setChannel(lel, ch + deco::Glow, palette.glow, true, .18f);
    if (flag("paint-bg")) {
        setChannel(lel, 1000, palette.bg, false, 1.f);
        setChannel(lel, 1001, palette.ground, false, 1.f);
    }
    refreshColours(lel);

    auto res = deco::generateBackground(type, minX, maxX, std::max(minY, GROUND), density, seed,
                                        static_cast<size_t>(intSetting("object-limit")));
    place(ui, res.pieces, bgLayer(), ch);
    return res.pieces.size();
}

void applyStyle(EditorUI* ui, deco::Style const& style, unsigned seed) {
    // old deco goes first, so previously hidden objects are read as visible again
    clearLayer(ui, readLayout(ui).area, decoLayer());
    auto layout = readLayout(ui);
    if (layout.boxes.empty()) {
        Notification::create("No blocks or spikes found", NotificationIcon::Error)->show();
        return;
    }

    auto lel = ui->m_editorLayer;
    int ch = decoChannel();
    setChannel(lel, ch + deco::Fill, style.fill, false, 1.f);
    setChannel(lel, ch + deco::Detail, style.detail, false, 1.f);
    setChannel(lel, ch + deco::Edge, style.edge, false, 1.f);
    setChannel(lel, ch + deco::Glow, style.glow, true, .2f);
    setChannel(lel, ch + deco::Shade, deco::shadeOf(style.fill), false, 1.f);
    setChannel(lel, ch + deco::Light, deco::lightOf(style.detail), false, 1.f);
    if (flag("paint-bg")) setChannel(lel, 1002, style.edge, true, 1.f);
    refreshColours(lel);

    deco::Options opt{detailLevel(), flag("deco-spikes"), flag("deco-saws")};
    auto res = deco::generate(layout.boxes, style, opt, seed, static_cast<size_t>(intSetting("object-limit")));
    auto placed = place(ui, res.pieces, decoLayer(), ch);

    for (size_t i = 0; i < layout.boxes.size(); ++i)
        if (layout.boxes[i].hide && res.covered[i]) layout.objects[i]->m_isHide = true;

    size_t total = placed.objects;
    if (flag("auto-bg")) total += applyBackground(ui, style.back, style, style.density, seed);

    auto msg = fmt::format("{}: {} objects{}{}", style.name, total,
                           res.truncated ? " (limit! select a smaller part)" : "",
                           placed.still ? " (no free groups for some saws)" : "");
    Notification::create(msg, res.truncated ? NotificationIcon::Warning : NotificationIcon::Success)->show();
}

int showHidden(EditorUI* ui) {
    auto layout = readLayout(ui);
    int count = 0;
    for (auto obj : layout.objects)
        if (obj->m_isHide) {
            obj->m_isHide = false;
            ++count;
        }
    return count;
}

// ---------- live preview ----------

ccColor4F toColor(deco::RGB c, float a = 1.f) { return {c.r / 255.f, c.g / 255.f, c.b / 255.f, a}; }

void drawPieces(CCDrawNode* node, std::vector<deco::Piece> pieces, std::function<ccColor4F(int)> const& color,
                CCSize size, float scale, float baseLine) {
    std::stable_sort(pieces.begin(), pieces.end(), [](deco::Piece const& a, deco::Piece const& b) {
        return a.zLayer != b.zLayer ? a.zLayer < b.zLayer : a.zOrder < b.zOrder;
    });
    for (auto const& p : pieces) {
        float a = p.rot * 3.14159265f / 180.f, c = std::cos(a), s = std::sin(a);
        float const corners[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
        CCPoint v[4];
        for (int i = 0; i < 4; ++i) {
            float dx = corners[i][0] * p.w / 2, dy = corners[i][1] * p.h / 2;
            float x = (p.x + dx * c + dy * s) * scale;
            float y = baseLine + (p.y - dx * s + dy * c) * scale;
            v[i] = ccp(std::clamp(x, 0.f, size.width), std::clamp(y, 0.f, size.height));
        }
        float minX = std::min({v[0].x, v[1].x, v[2].x, v[3].x}), maxX = std::max({v[0].x, v[1].x, v[2].x, v[3].x});
        float minY = std::min({v[0].y, v[1].y, v[2].y, v[3].y}), maxY = std::max({v[0].y, v[1].y, v[2].y, v[3].y});
        if (maxX - minX < .1f || maxY - minY < .1f) continue;
        auto col = color(p.slot);
        node->drawPolygon(v, 4, col, 0.f, col);
    }
}

std::vector<deco::Box> sampleLayout() {
    std::vector<deco::Box> boxes;
    auto block = [&](int cx, int cy) {
        boxes.push_back({cx * 30.f + 15, cy * 30.f + 15, 30, 30, deco::Kind::Block, 0, false, true});
    };
    for (int i = 0; i < 10; ++i) block(i, 0);
    block(3, 1);
    block(4, 1);
    block(4, 2);
    block(7, 2);
    block(8, 2);
    boxes.push_back({165, 45, 30, 30, deco::Kind::Slope, 0, false, true, true});
    boxes.push_back({45, 45, 30, 30, deco::Kind::Spike, 0, false, flag("hide-spikes")});
    boxes.push_back({210, 45, 30, 30, deco::Kind::Spike, 0, false, flag("hide-spikes")});
    boxes.push_back({270, 48, 36, 36, deco::Kind::Saw, 0, false, flag("invisible-saws")});
    return boxes;
}

constexpr float PREVIEW_W = 380.f, PREVIEW_H = 92.f;

void paintPreview(CCDrawNode* node, deco::Style const& s, deco::BgType bg, float density, bool withDeco) {
    node->clear();
    CCSize size{PREVIEW_W, PREVIEW_H};
    float scale = .68f, baseLine = 10.f, width = PREVIEW_W / scale;

    CCPoint sky[4] = {{0, 0}, {size.width, 0}, {size.width, size.height}, {0, size.height}};
    node->drawPolygon(sky, 4, toColor(s.bg), 0.f, toColor(s.bg));

    auto back = deco::generateBackground(bg, 90, width - 90, 0, density, 42, 1500);
    float bgScale = withDeco ? scale : .34f;
    drawPieces(node, back.pieces, [&](int slot) {
        switch (slot) {
            case deco::Fill: return toColor(deco::shadeOf(s.detail));
            case deco::Detail: return toColor(s.detail);
            case deco::Edge: return toColor(s.edge, .75f);
            default: return toColor(s.glow, .18f);
        }
    }, size, bgScale, baseLine);

    CCPoint ground[4] = {{0, 0}, {size.width, 0}, {size.width, baseLine}, {0, baseLine}};
    node->drawPolygon(ground, 4, toColor(s.ground), 0.f, toColor(s.ground));
    if (!withDeco) return;

    auto boxes = sampleLayout();
    for (auto& b : boxes) b.x += (width - 300) / 2;
    deco::Options opt{detailLevel(), flag("deco-spikes"), flag("deco-saws")};
    auto res = deco::generate(boxes, s, opt, 42, 1500);
    drawPieces(node, res.pieces, [&](int slot) {
        switch (slot) {
            case deco::Fill: return toColor(s.fill);
            case deco::Detail: return toColor(s.detail);
            case deco::Edge: return toColor(s.edge);
            case deco::Glow: return toColor(s.glow, .2f);
            case deco::Shade: return toColor(deco::shadeOf(s.fill));
            default: return toColor(deco::lightOf(s.detail));
        }
    }, size, scale, baseLine);
}

// ---------- AI: the model only picks colours and patterns, the mod draws ----------

deco::RGB readColor(matjson::Value const& v, deco::RGB fallback) {
    if (!v.isArray() || v.size() != 3) return fallback;
    auto one = [&](size_t i, int def) {
        return std::clamp(static_cast<int>(v[i].asInt().unwrapOr(def)), 0, 255);
    };
    return {one(0, fallback.r), one(1, fallback.g), one(2, fallback.b)};
}

template <class E>
E readEnum(matjson::Value const& v, E fallback) {
    int n = static_cast<int>(v.asInt().unwrapOr(static_cast<int>(fallback)));
    return static_cast<E>(std::clamp(n, 0, static_cast<int>(E::COUNT) - 1));
}

deco::Style styleFromJson(matjson::Value const& j) {
    deco::Style s = deco::presets().front();
    s.name = "AI style";
    s.fill = readColor(j["fill"], s.fill);
    s.detail = readColor(j["detail"], s.detail);
    s.edge = readColor(j["edge"], s.edge);
    s.glow = readColor(j["glow"], s.glow);
    s.bg = readColor(j["bg"], s.bg);
    s.ground = readColor(j["ground"], s.ground);
    s.fillType = readEnum(j["fillType"], s.fillType);
    s.edgeType = readEnum(j["edgeType"], s.edgeType);
    s.top = readEnum(j["top"], s.top);
    s.back = readEnum(j["back"], s.back);
    s.hazard = readEnum(j["hazard"], s.hazard);
    s.spike = readEnum(j["spike"], s.spike);
    s.saw = readEnum(j["saw"], s.saw);
    s.glowLayers = std::clamp(static_cast<int>(j["glowLayers"].asInt().unwrapOr(2)), 0, 4);
    s.lineWidth = static_cast<float>(j["lineWidth"].asDouble().unwrapOr(2.0));
    s.density = static_cast<float>(j["density"].asDouble().unwrapOr(0.6));
    return s;
}

constexpr char const* AI_PROMPT =
    "You design decoration themes for Geometry Dash levels. Reply with ONLY one JSON object, no markdown. Keys: "
    "fill, detail, edge, glow, bg, ground (each [r,g,b] 0-255); "
    "fillType 0..16 (solid,inset,diamond,hstripes,vstripes,cross,checker,corners,bricks,bevel,circuit,tiles,rings,panel,weave,gem,scales); "
    "edgeType 0..5 (none,line,double,dashed,thick,brackets); "
    "top 0..7 (none,grass,crystals,icicles,pillars,spires,chains,flowers); "
    "back 0..16 (none,stars,frames,city,diamonds,beams,bubbles,grid,mountains,moon,pyramids,clouds,waves,circuits,ruins,rain,gears); "
    "hazard 0..3 (none,aura,diamond,cross); spike 0..4 (outline,layered,split,striped,core); "
    "saw 0..3 (star,gear,rings,shuriken); glowLayers 0..4; lineWidth 0.75..5; density 0.1..1. "
    "Make edges clearly contrast with fill and bg so the gameplay stays readable. Theme: ";

// ---------- menu ----------

enum Tab { TabDeco, TabBg, TabOptions, TabAI, TabCount };

class DecoPopup : public geode::Popup {
protected:
    static inline int s_style = 0;
    static inline int s_bg = 1;
    static inline int s_palette = 0;
    static inline int s_density = 6;
    static inline int s_tab = TabDeco;

    EditorUI* m_ui = nullptr;
    CCNode* m_pages[TabCount]{};
    CCMenu* m_menus[TabCount]{};
    CCLayerColor* m_underline = nullptr;
    CCLabelBMFont* m_styleName = nullptr;
    CCLabelBMFont* m_styleCount = nullptr;
    CCLabelBMFont* m_bgName = nullptr;
    CCLabelBMFont* m_paletteName = nullptr;
    CCLabelBMFont* m_densityName = nullptr;
    CCLabelBMFont* m_detailName = nullptr;
    CCLabelBMFont* m_sawName = nullptr;
    CCLabelBMFont* m_status = nullptr;
    CCDrawNode* m_preview = nullptr;
    CCDrawNode* m_bgPreview = nullptr;
    TextInput* m_prompt = nullptr;
    async::TaskHolder<web::WebResponse> m_request;
    bool m_busy = false;

    CCMenuItemSpriteExtra* button(CCMenu* menu, char const* text, CCPoint pos, SEL_MenuHandler cb,
                                  float scale = .6f, char const* texture = "GJ_button_01.png") {
        auto spr = ButtonSprite::create(text, "goldFont.fnt", texture, .8f);
        spr->setScale(scale);
        auto btn = CCMenuItemSpriteExtra::create(spr, this, cb);
        btn->setPosition(pos);
        menu->addChild(btn);
        return btn;
    }

    void arrow(CCMenu* menu, CCPoint pos, bool right, SEL_MenuHandler cb) {
        auto spr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
        spr->setScale(.55f);
        spr->setFlipX(right);
        auto btn = CCMenuItemSpriteExtra::create(spr, this, cb);
        btn->setPosition(pos);
        menu->addChild(btn);
    }

    CCLabelBMFont* label(CCNode* parent, char const* text, CCPoint pos, float scale) {
        auto l = CCLabelBMFont::create(text, "bigFont.fnt");
        l->setScale(scale);
        l->setPosition(pos);
        parent->addChild(l);
        return l;
    }

    void toggle(CCMenu* menu, CCNode* page, char const* text, char const* key, CCPoint pos) {
        auto t = CCMenuItemToggler::createWithStandardSprites(this, menu_selector(DecoPopup::onToggle), .55f);
        t->setPosition(pos);
        t->toggle(flag(key));
        t->setUserObject(CCString::create(key));
        menu->addChild(t);
        auto l = label(page, text, {pos.x + 18, pos.y}, .35f);
        l->setAnchorPoint({0, .5f});
    }

    CCDrawNode* previewBox(CCNode* page) {
        auto frame = CCLayerColor::create({255, 255, 255, 90}, PREVIEW_W + 4, PREVIEW_H + 4);
        frame->setPosition({18, 114});
        page->addChild(frame);
        auto holder = CCNode::create();
        holder->setContentSize({PREVIEW_W, PREVIEW_H});
        holder->setAnchorPoint({.5f, .5f});
        holder->setPosition({210, 162});
        page->addChild(holder);
        auto draw = CCDrawNode::create();
        draw->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
        holder->addChild(draw);
        return draw;
    }

    static void pop(CCNode* node, float to, float delay = 0.f) {
        node->stopAllActions();
        node->setScale(to * .3f);
        node->runAction(CCSequence::create(
            CCDelayTime::create(delay),
            CCEaseBackOut::create(CCScaleTo::create(.3f, to)),
            nullptr
        ));
    }

    void addSparkles() {
        for (int i = 0; i < 18; ++i) {
            float size = 2.f + (i % 3) * 1.5f;
            auto dot = CCLayerColor::create({255, 255, 255, 0}, size, size);
            dot->setPosition({14.f + (i * 67) % 390, 10.f + (i * 41) % 250});
            m_mainLayer->addChild(dot, 1);
            float time = .8f + (i % 5) * .25f;
            dot->runAction(CCRepeatForever::create(CCSequence::create(
                CCFadeTo::create(time, 120), CCFadeTo::create(time, 0), nullptr)));
            dot->runAction(CCRepeatForever::create(CCSequence::create(
                CCMoveBy::create(time * 2, {0, 9}), CCMoveBy::create(time * 2, {0, -9}), nullptr)));
        }
    }

    bool init(EditorUI* ui) {
        if (!Popup::init(420.f, 280.f)) return false;
        m_ui = ui;
        this->setTitle("Auto Deco");
        if (m_title) {
            m_title->runAction(CCRepeatForever::create(CCSequence::create(
                CCTintTo::create(1.f, 120, 255, 255), CCTintTo::create(1.f, 255, 140, 255),
                CCTintTo::create(1.f, 255, 255, 255), nullptr)));
        }
        addSparkles();

        char const* names[TabCount] = {"Deco", "Background", "Options", "AI"};
        float const tabX[TabCount] = {80, 180, 280, 355};
        for (int i = 0; i < TabCount; ++i) {
            auto b = button(m_buttonMenu, names[i], {tabX[i], 232}, menu_selector(DecoPopup::onTab), .55f, "GJ_button_04.png");
            b->setTag(i);

            m_pages[i] = CCNode::create();
            m_mainLayer->addChild(m_pages[i], 2);
            m_menus[i] = CCMenu::create();
            m_menus[i]->setPosition({0, 0});
            m_pages[i]->addChild(m_menus[i], 5);
        }
        m_underline = CCLayerColor::create({80, 255, 255, 255}, 46, 3);
        m_underline->setPosition({tabX[s_tab] - 23, 216});
        m_mainLayer->addChild(m_underline, 3);

        // deco tab
        auto page = m_pages[TabDeco];
        auto menu = m_menus[TabDeco];
        m_preview = previewBox(page);
        m_styleName = label(page, "", {210, 96}, .6f);
        m_styleCount = label(page, "", {370, 96}, .3f);
        arrow(menu, {55, 96}, false, menu_selector(DecoPopup::onPrevStyle));
        arrow(menu, {335, 96}, true, menu_selector(DecoPopup::onNextStyle));
        button(menu, "Decorate", {105, 55}, menu_selector(DecoPopup::onApply), .75f);
        button(menu, "Random", {225, 55}, menu_selector(DecoPopup::onRandom), .7f, "GJ_button_02.png");
        button(menu, "Clear", {325, 55}, menu_selector(DecoPopup::onClear), .7f, "GJ_button_06.png");
        label(page, "Selected objects only, or the whole level", {210, 22}, .3f)->setOpacity(150);

        // background tab
        page = m_pages[TabBg];
        menu = m_menus[TabBg];
        m_bgPreview = previewBox(page);
        m_bgName = label(page, "", {210, 96}, .5f);
        arrow(menu, {55, 96}, false, menu_selector(DecoPopup::onPrevBg));
        arrow(menu, {365, 96}, true, menu_selector(DecoPopup::onNextBg));
        m_paletteName = label(page, "", {210, 67}, .4f);
        arrow(menu, {55, 67}, false, menu_selector(DecoPopup::onPrevPalette));
        arrow(menu, {365, 67}, true, menu_selector(DecoPopup::onNextPalette));
        button(menu, "Create", {75, 30}, menu_selector(DecoPopup::onCreateBg), .65f);
        button(menu, "Clear", {160, 30}, menu_selector(DecoPopup::onClearBg), .65f, "GJ_button_06.png");
        button(menu, "-", {245, 30}, menu_selector(DecoPopup::onLessDense), .65f);
        m_densityName = label(page, "", {305, 30}, .3f);
        button(menu, "+", {365, 30}, menu_selector(DecoPopup::onMoreDense), .65f);

        // options tab
        page = m_pages[TabOptions];
        menu = m_menus[TabOptions];
        toggle(menu, page, "Invisible blocks", "hide-blocks", {40, 190});
        toggle(menu, page, "Invisible spikes", "hide-spikes", {40, 160});
        toggle(menu, page, "Invisible saws", "invisible-saws", {40, 130});
        toggle(menu, page, "Spike deco", "deco-spikes", {230, 190});
        toggle(menu, page, "Saw deco", "deco-saws", {230, 160});
        toggle(menu, page, "Background with deco", "auto-bg", {230, 130});
        toggle(menu, page, "BG and ground colors", "paint-bg", {230, 100});
        m_sawName = label(page, "", {110, 100}, .3f);
        arrow(menu, {42, 100}, false, menu_selector(DecoPopup::onSmallerSaw));
        arrow(menu, {180, 100}, true, menu_selector(DecoPopup::onBiggerSaw));
        m_detailName = label(page, "", {210, 67}, .45f);
        arrow(menu, {115, 67}, false, menu_selector(DecoPopup::onLessDetail));
        arrow(menu, {305, 67}, true, menu_selector(DecoPopup::onMoreDetail));
        button(menu, "Show hidden objects", {210, 30}, menu_selector(DecoPopup::onShow), .6f, "GJ_button_02.png");

        // AI tab
        page = m_pages[TabAI];
        menu = m_menus[TabAI];
        label(page, "Describe a theme (in English is best)", {210, 185}, .38f);
        m_prompt = TextInput::create(360.f, "e.g. red hell with chains");
        m_prompt->setCommonFilter(CommonFilter::Any);
        m_prompt->setMaxCharCount(120);
        m_prompt->setPosition({210, 150});
        page->addChild(m_prompt);
        button(menu, "Decorate (free)", {135, 100}, menu_selector(DecoPopup::onPrompt), .65f);
        button(menu, "Claude API", {305, 100}, menu_selector(DecoPopup::onAI), .65f);
        m_status = label(page, "", {210, 62}, .35f);
        label(page, "Needs an Anthropic API key in mod settings", {210, 25}, .3f)->setOpacity(150);

        refresh(false);
        showTab(s_tab, false);
        return true;
    }

    deco::Style const& style() { return deco::presets()[s_style]; }

    void refresh(bool animate = true) {
        int n = static_cast<int>(deco::presets().size());
        m_styleName->setString(style().name.c_str());
        m_styleCount->setString(fmt::format("{}/{}", s_style + 1, n).c_str());
        paintPreview(m_preview, style(), style().back, style().density, true);

        auto bg = static_cast<deco::BgType>(s_bg);
        auto const& palette = deco::presets()[s_palette];
        m_bgName->setString(fmt::format("Pattern: {}", deco::bgName(bg)).c_str());
        m_paletteName->setString(fmt::format("Colors: {}", palette.name).c_str());
        m_densityName->setString(fmt::format("Density {}", s_density).c_str());
        paintPreview(m_bgPreview, palette, bg, s_density / 10.f, false);

        m_sawName->setString(fmt::format("Saw size {}%", sawSize()).c_str());

        char const* levels[] = {"Low", "Medium", "High"};
        m_detailName->setString(fmt::format("Detail: {}", levels[detailLevel() - 1]).c_str());

        if (animate) {
            pop(m_styleName, .6f);
            pop(m_bgName, .5f);
            for (auto draw : {m_preview, m_bgPreview}) {
                auto holder = draw->getParent();
                holder->stopAllActions();
                holder->setScale(.9f);
                holder->runAction(CCEaseBackOut::create(CCScaleTo::create(.25f, 1.f)));
            }
        }
    }

    void showTab(int tab, bool animate) {
        s_tab = tab;
        for (int i = 0; i < TabCount; ++i) {
            m_pages[i]->setVisible(i == tab);
            m_menus[i]->setEnabled(i == tab);
        }
        m_prompt->setEnabled(tab == TabAI);

        float const tabX[TabCount] = {80, 180, 280, 355};
        m_underline->stopAllActions();
        CCPoint target{tabX[tab] - 23, 216};
        if (!animate) m_underline->setPosition(target);
        else m_underline->runAction(CCEaseExponentialOut::create(CCMoveTo::create(.35f, target)));

        auto page = m_pages[tab];
        page->stopAllActions();
        page->setPosition({40, 0});
        page->runAction(CCEaseBackOut::create(CCMoveTo::create(.3f, {0, 0})));

        float delay = .05f;
        for (auto node : CCArrayExt<CCNode*>(m_menus[tab]->getChildren())) {
            pop(node, 1.f, delay);
            delay += .03f;
        }
    }

    void onTab(CCObject* sender) {
        int tab = static_cast<CCNode*>(sender)->getTag();
        if (tab != s_tab) showTab(tab, true);
    }

    static int wrap(int value, int count) { return (value % count + count) % count; }
    void stepStyle(int d) { s_style = wrap(s_style + d, static_cast<int>(deco::presets().size())); refresh(); }
    void stepBg(int d) { s_bg = 1 + wrap(s_bg - 1 + d, static_cast<int>(deco::BgType::COUNT) - 1); refresh(); }
    void stepPalette(int d) { s_palette = wrap(s_palette + d, static_cast<int>(deco::presets().size())); refresh(); }
    void stepDetail(int d) {
        Mod::get()->setSavedValue<int64_t>("detail", std::clamp(detailLevel() + d, 1, 3));
        refresh();
    }

    void stepSaw(int d) {
        Mod::get()->setSavedValue<int64_t>("saw-size", std::clamp(sawSize() + d, 50, 150));
        refresh(false);
    }
    void onSmallerSaw(CCObject*) { stepSaw(-5); }
    void onBiggerSaw(CCObject*) { stepSaw(5); }

    void onPrevStyle(CCObject*) { stepStyle(-1); }
    void onNextStyle(CCObject*) { stepStyle(1); }
    void onPrevBg(CCObject*) { stepBg(-1); }
    void onNextBg(CCObject*) { stepBg(1); }
    void onPrevPalette(CCObject*) { stepPalette(-1); }
    void onNextPalette(CCObject*) { stepPalette(1); }
    void onLessDense(CCObject*) { s_density = std::max(1, s_density - 1); refresh(); }
    void onMoreDense(CCObject*) { s_density = std::min(10, s_density + 1); refresh(); }
    void onLessDetail(CCObject*) { stepDetail(-1); }
    void onMoreDetail(CCObject*) { stepDetail(1); }

    void onToggle(CCObject* sender) {
        auto t = static_cast<CCMenuItemToggler*>(sender);
        auto key = static_cast<CCString*>(t->getUserObject())->getCString();
        // the toggler flips after this callback
        Mod::get()->setSavedValue<bool>(key, !t->isToggled());
        refresh(false);
    }

    void onApply(CCObject*) { applyStyle(m_ui, style(), newSeed()); }
    void onRandom(CCObject*) {
        auto seed = newSeed();
        auto random = deco::randomStyle(seed);
        m_styleName->setString(random.name.c_str());
        pop(m_styleName, .6f);
        paintPreview(m_preview, random, random.back, random.density, true);
        applyStyle(m_ui, random, seed);
    }
    void onClear(CCObject*) {
        auto n = clearLayer(m_ui, readLayout(m_ui).area, decoLayer());
        Notification::create(fmt::format("Removed {} objects", n), NotificationIcon::Success)->show();
    }
    void onCreateBg(CCObject*) {
        auto n = applyBackground(m_ui, static_cast<deco::BgType>(s_bg), deco::presets()[s_palette],
                                 s_density / 10.f, newSeed());
        Notification::create(fmt::format("Background: {} objects", n), NotificationIcon::Success)->show();
    }
    void onClearBg(CCObject*) {
        auto n = clearLayer(m_ui, readLayout(m_ui).area, bgLayer());
        Notification::create(fmt::format("Removed {} objects", n), NotificationIcon::Success)->show();
    }
    void onShow(CCObject*) {
        auto n = showHidden(m_ui);
        Notification::create(fmt::format("Shown {} objects", n), NotificationIcon::Success)->show();
    }

    void onPrompt(CCObject*) {
        std::string theme = m_prompt->getString();
        if (theme.empty()) {
            m_status->setString("Type a prompt first");
            return;
        }
        auto made = deco::promptStyle(theme, newSeed());
        m_status->setString(made.found.empty() ? "No known words, made a random style"
                                               : ("Understood: " + made.found).c_str());
        m_status->limitLabelWidth(380.f, .35f, .1f);
        applyStyle(m_ui, made.style, newSeed());
    }

    void onAI(CCObject*) {
        if (m_busy) return;
        auto key = Mod::get()->getSettingValue<std::string>("api-key");
        std::string theme = m_prompt->getString();
        if (key.empty()) {
            FLAlertLayer::create("AI", "Add your Anthropic API key in the mod settings first.", "OK")->show();
            return;
        }
        if (theme.empty()) {
            m_status->setString("Type a theme first");
            return;
        }

        auto message = matjson::makeObject({
            {"role", "user"},
            {"content", std::string(AI_PROMPT) + theme}
        });
        auto messages = matjson::Value::array();
        messages.push(message);
        auto body = matjson::makeObject({
            {"model", Mod::get()->getSettingValue<std::string>("model")},
            {"max_tokens", 2000},
            {"messages", messages}
        });

        auto req = web::WebRequest();
        req.header("x-api-key", key);
        req.header("anthropic-version", "2023-06-01");
        req.header("Content-Type", "application/json");
        req.timeout(std::chrono::seconds(60));
        req.bodyJSON(body);

        m_busy = true;
        m_status->setString("Thinking... keep this window open");
        // the TaskHolder cancels the request if the popup is destroyed
        m_request.spawn(
            req.post("https://api.anthropic.com/v1/messages"),
            [this](web::WebResponse res) {
                m_busy = false;
                if (!res.ok()) {
                    log::warn("AI error {}: {}", res.code(), res.string().unwrapOr(""));
                    m_status->setString(fmt::format("API error {} (see Geode log)", res.code()).c_str());
                    return;
                }
                auto root = res.json().unwrapOr(matjson::Value());
                std::string text;
                for (auto const& block : root["content"])
                    text += block["text"].asString().unwrapOr("");

                auto from = text.find('{');
                auto to = text.rfind('}');
                if (from == std::string::npos || to == std::string::npos || to < from) {
                    m_status->setString("Bad AI answer, try again");
                    return;
                }
                auto parsed = matjson::parse(text.substr(from, to - from + 1));
                if (!parsed) {
                    m_status->setString("Bad AI answer, try again");
                    return;
                }
                m_status->setString("Done");
                applyStyle(m_ui, styleFromJson(parsed.unwrap()), newSeed());
            }
        );
    }

public:
    static DecoPopup* create(EditorUI* ui) {
        auto ret = new DecoPopup();
        if (ret->init(ui)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

}

class $modify(AutoDecoEditorUI, EditorUI) {
    bool init(LevelEditorLayer* layer) {
        if (!EditorUI::init(layer)) return false;

        auto spr = ButtonSprite::create("Deco", "goldFont.fnt", "GJ_button_01.png", .8f);
        spr->setScale(.55f);
        spr->runAction(CCRepeatForever::create(CCSequence::create(
            CCEaseSineInOut::create(CCScaleTo::create(.7f, .6f)),
            CCEaseSineInOut::create(CCScaleTo::create(.7f, .55f)),
            nullptr)));
        auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(AutoDecoEditorUI::onAutoDeco));
        btn->setID("auto-deco-button"_spr);

        if (auto menu = this->getChildByID("editor-buttons-menu")) {
            menu->addChild(btn);
            menu->updateLayout();
        } else {
            auto own = CCMenu::create();
            auto win = CCDirector::get()->getWinSize();
            own->setPosition({win.width - 90.f, win.height - 60.f});
            own->addChild(btn);
            this->addChild(own, 100);
        }
        return true;
    }

    void onAutoDeco(CCObject*) {
        if (auto popup = DecoPopup::create(this)) popup->show();
    }
};
