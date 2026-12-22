#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/web.hpp>
#include <Geode/utils/async.hpp>
#include <algorithm>
#include <chrono>
#include <ctime>
#include <string>
#include <vector>
#include "Deco.hpp"

using namespace geode::prelude;

namespace {

constexpr int DECO_OBJECT = 211; // plain 30x30 colour square

int decoLayer() { return static_cast<int>(Mod::get()->getSettingValue<int64_t>("deco-layer")); }
int baseChannel() { return static_cast<int>(Mod::get()->getSettingValue<int64_t>("base-channel")); }

bool isDeco(GameObject* obj) {
    return obj->m_objectID == DECO_OBJECT && obj->m_editorLayer == decoLayer();
}

struct Area {
    float minX = -1e9f, maxX = 1e9f;
    bool has(float x) const { return x >= minX && x <= maxX; }
};

// selection if there is one, otherwise the whole level
std::vector<deco::Box> readLayout(EditorUI* ui, Area& area) {
    std::vector<deco::Box> boxes;
    CCArray* source = ui->getSelectedObjects();
    bool selected = source && source->count() > 0;
    if (!selected) source = ui->m_editorLayer->m_objects;

    float lo = 1e9f, hi = -1e9f;
    for (auto obj : CCArrayExt<GameObject*>(source)) {
        if (!obj || isDeco(obj)) continue;
        deco::Kind kind;
        if (obj->m_objectType == GameObjectType::Solid) kind = deco::Kind::Block;
        else if (obj->m_objectType == GameObjectType::Hazard ||
                 obj->m_objectType == GameObjectType::AnimatedHazard) kind = deco::Kind::Hazard;
        else continue; // orbs, portals, triggers, slopes stay untouched

        CCRect r = obj->getObjectRect();
        CCPoint p = obj->getPosition();
        // hazard hitboxes are tiny, so use one block for their decoration
        float w = kind == deco::Kind::Hazard ? 24.f : r.size.width;
        float h = kind == deco::Kind::Hazard ? 24.f : r.size.height;
        float x = kind == deco::Kind::Hazard ? p.x : r.getMidX();
        float y = kind == deco::Kind::Hazard ? p.y : r.getMidY();
        boxes.push_back({x, y, w, h, kind});
        lo = std::min(lo, x);
        hi = std::max(hi, x);
    }
    if (selected && !boxes.empty()) area = {lo - 110.f, hi + 110.f};
    return boxes;
}

int clearDeco(EditorUI* ui, Area area) {
    // keep the user's layout selected, so Decorate / Random can be pressed again
    if (auto selected = ui->getSelectedObjects())
        for (auto obj : CCArrayExt<GameObject*>(selected))
            if (obj && isDeco(obj)) {
                ui->deselectAll();
                break;
            }
    std::vector<GameObject*> doomed;
    for (auto obj : CCArrayExt<GameObject*>(ui->m_editorLayer->m_objects))
        if (obj && isDeco(obj) && area.has(obj->getPositionX())) doomed.push_back(obj);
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

void applyStyle(EditorUI* ui, deco::Style const& style, unsigned seed, bool paintBg) {
    Area area;
    auto layout = readLayout(ui, area);
    if (layout.empty()) {
        Notification::create("No blocks or spikes found", NotificationIcon::Error)->show();
        return;
    }

    auto lel = ui->m_editorLayer;
    clearDeco(ui, area);

    int base = baseChannel();
    setChannel(lel, base + deco::Fill, style.fill, false, 1.f);
    setChannel(lel, base + deco::Detail, style.detail, false, 1.f);
    setChannel(lel, base + deco::Edge, style.edge, false, 1.f);
    setChannel(lel, base + deco::Glow, style.glow, true, .22f);
    if (paintBg) {
        setChannel(lel, 1000, style.bg, false, 1.f);
        setChannel(lel, 1001, style.ground, false, 1.f);
        setChannel(lel, 1002, style.edge, true, 1.f);
    }
    lel->levelSettingsUpdated(); // repaint the editor with the new colours
    lel->updateBlendValues();

    auto max = static_cast<size_t>(Mod::get()->getSettingValue<int64_t>("max-objects"));
    auto pieces = deco::generate(layout, style, seed, max);

    std::string data;
    data.reserve(pieces.size() * 90);
    for (auto const& p : pieces) {
        data += fmt::format(
            "1,{},2,{:.2f},3,{:.2f},6,{:.1f},20,{},21,{},24,{},25,{},121,1,128,{:.3f},129,{:.3f};",
            DECO_OBJECT, p.x, p.y, p.rot, decoLayer(), base + p.slot, p.zLayer, p.zOrder,
            p.w / 30.f, p.h / 30.f
        );
    }
    lel->createObjectsFromString(data, true, false);
    ui->updateButtons();

    auto msg = fmt::format("{}: {} objects{}", style.name, pieces.size(),
                           pieces.size() >= max ? " (limit reached)" : "");
    Notification::create(msg, NotificationIcon::Success)->show();
}

// ---------- AI: the model only picks a palette and patterns, the mod draws ----------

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
    s.glowLayers = std::clamp(static_cast<int>(j["glowLayers"].asInt().unwrapOr(2)), 0, 4);
    s.lineWidth = static_cast<float>(j["lineWidth"].asDouble().unwrapOr(2.0));
    s.density = static_cast<float>(j["density"].asDouble().unwrapOr(0.6));
    return s;
}

constexpr char const* AI_PROMPT =
    "You design decoration themes for Geometry Dash levels. Reply with ONLY one JSON object, no markdown. Keys: "
    "fill, detail, edge, glow, bg, ground (each [r,g,b] 0-255); "
    "fillType 0..8 (none,solid,inset,diamond,hstripes,vstripes,cross,checker,corners); "
    "edgeType 0..3 (none,line,double,dashed); "
    "top 0..5 (none,grass,crystals,icicles,pillars,spires); "
    "back 0..8 (none,stars,frames,city,diamonds,beams,bubbles,grid,mountains); "
    "hazard 0..3 (none,aura,diamond,cross); glowLayers 0..4; lineWidth 0.75..5; density 0.1..1. "
    "Make edges clearly contrast with fill and bg so the gameplay stays readable. Theme: ";

class DecoPopup : public geode::Popup {
protected:
    EditorUI* m_ui = nullptr;
    size_t m_index = 0;
    CCLabelBMFont* m_name = nullptr;
    CCLabelBMFont* m_status = nullptr;
    TextInput* m_prompt = nullptr;
    CCMenuItemToggler* m_paintBg = nullptr;
    async::TaskHolder<web::WebResponse> m_request;
    bool m_busy = false;

    void button(char const* text, CCPoint pos, SEL_MenuHandler cb, float scale = .6f) {
        auto spr = ButtonSprite::create(text, "goldFont.fnt", "GJ_button_01.png", .8f);
        spr->setScale(scale);
        auto btn = CCMenuItemSpriteExtra::create(spr, this, cb);
        btn->setPosition(pos);
        m_buttonMenu->addChild(btn);
    }

    CCLabelBMFont* label(char const* text, CCPoint pos, float scale) {
        auto l = CCLabelBMFont::create(text, "bigFont.fnt");
        l->setScale(scale);
        l->setPosition(pos);
        m_mainLayer->addChild(l);
        return l;
    }

    bool init(EditorUI* ui) {
        if (!Popup::init(320.f, 240.f)) return false;
        m_ui = ui;
        this->setTitle("Auto Deco");
        float cx = 160.f;

        m_name = label(deco::presets()[0].name.c_str(), {cx, 185}, .7f);
        button("<", {40, 185}, menu_selector(DecoPopup::onPrev), .8f);
        button(">", {280, 185}, menu_selector(DecoPopup::onNext), .8f);

        button("Decorate", {85, 148}, menu_selector(DecoPopup::onApply));
        button("Random", {180, 148}, menu_selector(DecoPopup::onRandom));
        button("Clear", {260, 148}, menu_selector(DecoPopup::onClear));

        m_paintBg = CCMenuItemToggler::createWithStandardSprites(this, menu_selector(DecoPopup::onNothing), .6f);
        m_paintBg->setPosition({75, 112});
        m_paintBg->toggle(true);
        m_buttonMenu->addChild(m_paintBg);
        label("Change BG and ground", {180, 112}, .4f);

        m_prompt = TextInput::create(280.f, "AI theme, e.g. cyberpunk rain");
        m_prompt->setCommonFilter(CommonFilter::Any);
        m_prompt->setMaxCharCount(120);
        m_prompt->setPosition({cx, 74});
        m_mainLayer->addChild(m_prompt);

        button("AI Decorate", {cx, 40}, menu_selector(DecoPopup::onAI), .7f);
        m_status = label("", {cx, 16}, .3f);
        return true;
    }

    unsigned seed() {
        static unsigned counter = 0;
        return static_cast<unsigned>(std::time(nullptr)) + 7919 * ++counter;
    }

    void showName() {
        m_name->setString(deco::presets()[m_index].name.c_str());
    }

    void onNothing(CCObject*) {}
    void onPrev(CCObject*) {
        auto n = deco::presets().size();
        m_index = (m_index + n - 1) % n;
        showName();
    }
    void onNext(CCObject*) {
        m_index = (m_index + 1) % deco::presets().size();
        showName();
    }
    void onApply(CCObject*) {
        applyStyle(m_ui, deco::presets()[m_index], seed(), m_paintBg->isToggled());
    }
    void onRandom(CCObject*) {
        auto s = seed();
        auto style = deco::randomStyle(s);
        m_name->setString(style.name.c_str());
        applyStyle(m_ui, style, s, m_paintBg->isToggled());
    }
    void onClear(CCObject*) {
        Area area;
        readLayout(m_ui, area);
        auto n = clearDeco(m_ui, area);
        Notification::create(fmt::format("Removed {} objects", n), NotificationIcon::Success)->show();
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
                applyStyle(m_ui, styleFromJson(parsed.unwrap()), seed(), m_paintBg->isToggled());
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
