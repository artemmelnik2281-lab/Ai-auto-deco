#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/binding/FMODAudioEngine.hpp>
#include <Geode/utils/file.hpp>
#include <chrono>
#include <map>
#include "Core.hpp"

using namespace geode::prelude;

namespace {

enum class Mode { Idle, Record, Play, Analyze };

struct Bot {
    Mode mode = Mode::Idle;
    fwc::Macro saved;       // the macro of the current level
    fwc::Macro take;        // the attempt being recorded
    int takeBest = 0;       // longest attempt of this recording session
    fwc::Analyzer analyzer;
    int step = 0;           // physics steps since the start of the attempt
    size_t cursor = 0;      // next input to replay
    bool injecting = false;
    bool safe = false;      // the bot played in this attempt: do not save progress
    bool died = false, completed = false, trialReady = false, loadedCheckpoint = false;
    int deathStep = 0;
    std::map<CheckpointObject*, int> checkpoints;
} g;

int setting(char const* key) { return static_cast<int>(Mod::get()->getSettingValue<int64_t>(key)); }
bool overlayOn() { return Mod::get()->getSavedValue<bool>("overlay", true); }

std::filesystem::path macroPath(GJGameLevel* level) {
    std::string name = std::to_string(level->m_levelID.value());
    if (level->m_levelID.value() <= 0) {
        name = "local-";
        for (unsigned char c : std::string(level->m_levelName.c_str())) name += std::isalnum(c) ? char(c) : '_';
    }
    return Mod::get()->getSaveDir() / "macros" / (name + ".fwc");
}

void writeMacro() {
    auto pl = PlayLayer::get();
    if (!pl) return;
    auto path = macroPath(pl->m_level);
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    auto res = file::writeString(path, g.saved.save());
    if (res.isErr()) log::warn("cannot save macro: {}", res.unwrapErr());
}

void commitTake() {
    if (g.mode != Mode::Record || g.take.inputs.empty() || g.step < g.takeBest) return;
    g.takeBest = g.step;
    g.saved = g.take;
    g.saved.reach = g.step;
    writeMacro();
}

void press(GJBaseGameLayer* layer, bool down, int button, bool player1) {
    g.injecting = true;
    layer->handleButton(down, button, player1);
    g.injecting = false;
}

std::vector<fwc::Input> const& playing() {
    return g.mode == Mode::Analyze ? g.analyzer.inputs() : g.saved.inputs;
}

std::string windowText(fwc::Input const& i) {
    if (i.window < 0) return "?";
    return fmt::format("{}{}f", i.window, i.more ? "+" : "");
}

ccColor3B windowColor(fwc::Input const& i) {
    if (i.window < 0 || i.more) return {200, 200, 200};
    if (i.window <= 1) return {255, 60, 60};
    if (i.window <= 3) return {255, 150, 40};
    if (i.window <= 6) return {255, 230, 60};
    return {90, 240, 110};
}

// ---------- overlay ----------

class Overlay : public CCNode {
    CCLabelBMFont* m_mode = nullptr;
    CCLabelBMFont* m_big = nullptr;
    CCLabelBMFont* m_next = nullptr;
    CCLabelBMFont* m_stats = nullptr;
    int m_shown = -1;

    CCLabelBMFont* make(char const* font, float scale, CCPoint pos, CCPoint anchor) {
        auto l = CCLabelBMFont::create("", font);
        l->setScale(scale);
        l->setAnchorPoint(anchor);
        l->setPosition(pos);
        this->addChild(l);
        return l;
    }

public:
    static Overlay* create() {
        auto ret = new Overlay();
        ret->init();
        ret->autorelease();
        ret->setup();
        return ret;
    }

    void setup() {
        auto size = CCDirector::get()->getWinSize();
        m_mode = make("chatFont.fnt", .6f, {6, size.height - 6}, {0, 1});
        m_stats = make("chatFont.fnt", .55f, {6, size.height - 22}, {0, 1});
        m_big = make("bigFont.fnt", 1.f, {size.width / 2, size.height - 45}, {.5f, .5f});
        m_next = make("chatFont.fnt", .6f, {size.width / 2, size.height - 66}, {.5f, .5f});
        this->setZOrder(1000);
    }

    void refresh() {
        this->setVisible(overlayOn());
        if (!overlayOn()) return;
        auto const& inputs = g.saved.inputs;

        std::string mode;
        if (g.mode == Mode::Record) mode = fmt::format("REC  {} inputs", g.take.inputs.size());
        if (g.mode == Mode::Play) mode = "PLAY (progress is not saved)";
        if (g.mode == Mode::Analyze)
            mode = g.analyzer.baseline()
                       ? std::string("ANALYSIS: checking the macro... (pause to stop)")
                       : fmt::format("ANALYSIS: input {}/{}  (pause to stop)", g.analyzer.index() + 1, g.analyzer.count());
        m_mode->setString(mode.c_str());

        if (g.mode == Mode::Analyze) {
            m_big->setString("");
            m_next->setString("");
            m_stats->setString("");
            return;
        }

        int tight = setting("tight");
        auto st = fwc::statsOf(inputs, tight);
        if (!st.measured) {
            m_big->setString("");
            m_next->setString("");
            m_stats->setString("");
            return;
        }

        // last input that has passed and the next one
        int last = -1;
        size_t k = 0;
        for (; k < inputs.size() && inputs[k].step <= g.step; ++k)
            if (inputs[k].down || !inputs[k].more) last = static_cast<int>(k);

        if (last >= 0 && g.step - inputs[last].step < 180) {
            auto const& in = inputs[last];
            m_big->setString(fmt::format("{}{}", windowText(in), in.down ? "" : " release").c_str());
            m_big->setColor(windowColor(in));
            if (last != m_shown) {
                m_shown = last;
                m_big->stopAllActions();
                m_big->setScale(1.4f);
                m_big->runAction(CCEaseBackOut::create(CCScaleTo::create(.15f, .9f)));
            }
        } else {
            m_big->setString("");
            m_shown = -1;
        }

        std::string next;
        for (; k < inputs.size(); ++k) {
            if (inputs[k].window < 0 || inputs[k].more) continue;
            next = fmt::format("next: {} in {:.1f}s", windowText(inputs[k]), (inputs[k].step - g.step) / 240.f);
            break;
        }
        m_next->setString(next.c_str());

        auto text = fmt::format("tight (<={}f): {}\ntight/s: {}\nsmallest: {}f\n", tight, st.tight,
                                fwc::tightPerSecond(inputs, g.step, tight), st.smallest);
        for (auto const& [window, count] : st.histogram)
            if (window <= 10) text += fmt::format("{}f x{}\n", window, count);
        m_stats->setString(text.c_str());
    }
};

Overlay* overlay() {
    auto pl = PlayLayer::get();
    if (!pl || !pl->m_uiLayer) return nullptr;
    return static_cast<Overlay*>(pl->m_uiLayer->getChildByID("overlay"_spr));
}

// ---------- analysis ----------

void startMode(Mode mode);

void quietAudio() {
    auto audio = FMODAudioEngine::sharedEngine();
    audio->stopAllMusic(true);
    audio->stopAllEffects();
}

void finishAnalysis(bool complete) {
    g.saved.inputs = g.analyzer.results();
    writeMacro();
    auto st = fwc::statsOf(g.saved.inputs, setting("tight"));
    int reach = g.analyzer.reach(), recorded = g.saved.reach;
    startMode(Mode::Idle);
    std::string text = fmt::format("Measured <cy>{}</c> of {} inputs.\nTight: <cr>{}</c>, smallest window: <cr>{}f</c>.",
                                   st.measured, g.saved.inputs.size(), st.tight, st.smallest);
    if (reach + 24 < recorded)
        text += fmt::format("\n<co>The replay died at {:.1f}s of {:.1f}s (desync).</c>", reach / 240.f, recorded / 240.f);
    if (!complete) text += "\nStopped early.";
    FLAlertLayer::create("Frame Windows", text, "OK")->show();
}

void startMode(Mode mode) {
    auto pl = PlayLayer::get();
    if (!pl) return;
    commitTake();
    g.mode = mode;
    g.trialReady = false;
    g.take = {};
    if (mode == Mode::Record) g.takeBest = 0;
    if (mode == Mode::Play || mode == Mode::Analyze) g.safe = true;
    if (mode == Mode::Play || mode == Mode::Analyze)
        if (pl->m_isPracticeMode) pl->togglePracticeMode(false);
    if (mode == Mode::Analyze) {
        g.analyzer.start(g.saved, setting("horizon"), setting("max-offset"));
        quietAudio();
    } else {
        pl->resetLevelFromStart();
    }
}

}

class $modify(GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        bool inLevel = static_cast<GJBaseGameLayer*>(PlayLayer::get()) == this;
        bool bot = g.mode == Mode::Play || g.mode == Mode::Analyze;
        if (inLevel && bot && !g.injecting) return; // the player's taps are ignored while the bot plays
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
        if (inLevel && g.mode == Mode::Record) g.take.inputs.push_back({g.step, button, isPlayer1, down});
    }

    void processCommands(float dt, bool isHalfTick, bool isLastTick) {
        if (static_cast<GJBaseGameLayer*>(PlayLayer::get()) != this || isHalfTick)
            return GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);

        if (g.mode == Mode::Play || g.mode == Mode::Analyze) {
            auto const& list = playing();
            while (g.cursor < list.size() && list[g.cursor].step <= g.step) {
                auto const& in = list[g.cursor++];
                press(this, in.down, in.button, in.player1);
            }
        }
        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
        ++g.step;
    }

    void update(float dt) {
        auto pl = PlayLayer::get();
        if (static_cast<GJBaseGameLayer*>(pl) != this) return GJBaseGameLayer::update(dt);

        if (g.mode != Mode::Analyze) {
            GJBaseGameLayer::update(dt);
            if (auto o = overlay()) o->refresh();
            return;
        }

        // run as many attempts as fit into one screen frame
        using clock = std::chrono::steady_clock;
        auto until = clock::now() + std::chrono::milliseconds(25);
        while (g.mode == Mode::Analyze && clock::now() < until) {
            if (g.analyzer.done()) {
                finishAnalysis(true);
                break;
            }
            if (!g.trialReady) {
                pl->resetLevel();
                quietAudio();
                g.trialReady = true;
            }
            int before = g.step;
            GJBaseGameLayer::update(1.f / 60.f);

            int target = g.analyzer.target();
            bool failed = g.died && g.deathStep < target;
            bool passed = !failed && (g.completed || g.step >= target);
            if (failed || passed) {
                g.analyzer.report(passed, failed ? g.deathStep : g.step);
                g.trialReady = false;
            } else if (g.step == before) {
                break; // the level is not moving yet, continue next frame
            }
        }
        if (auto o = overlay()) o->refresh();
    }
};

class $modify(FWCPlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        g.mode = Mode::Idle;
        g.step = 0;
        g.cursor = 0;
        g.safe = false;
        g.take = {};
        g.saved = {};
        g.checkpoints.clear();
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) return false;
        auto text = file::readString(macroPath(level));
        if (text.isOk()) g.saved = fwc::Macro::load(text.unwrap());
        if (m_uiLayer) {
            auto o = Overlay::create();
            o->setID("overlay"_spr);
            m_uiLayer->addChild(o);
        }
        return true;
    }

    void resetLevel() {
        commitTake();
        size_t old = g.take.inputs.size();
        g.step = 0;
        g.died = g.completed = g.loadedCheckpoint = false;
        bool test = m_isTestMode;
        if (g.safe) m_isTestMode = true; // the attempt being left may be a bot attempt

        PlayLayer::resetLevel(); // may load a practice checkpoint and change g.step
        m_isTestMode = test;
        if (g.mode == Mode::Idle || g.mode == Mode::Record) g.safe = false;

        // drop recorded inputs that are now in the future, keep the ones made during the reset
        auto& in = g.take.inputs;
        old = std::min(old, in.size());
        in.erase(std::remove_if(in.begin(), in.begin() + old,
                                [](fwc::Input const& i) { return !g.loadedCheckpoint || i.step >= g.step; }),
                 in.begin() + old);
        for (auto& i : in) i.step = std::min(i.step, g.step);

        g.cursor = 0;
        if (g.mode == Mode::Play || g.mode == Mode::Analyze) {
            auto const& list = playing();
            while (g.cursor < list.size() && list[g.cursor].step < g.step) ++g.cursor;
            press(this, false, 1, true);
            press(this, false, 1, false);
        }
    }

    void storeCheckpoint(CheckpointObject* checkpoint) {
        if (checkpoint) g.checkpoints[checkpoint] = g.step;
        PlayLayer::storeCheckpoint(checkpoint);
    }

    void loadFromCheckpoint(CheckpointObject* checkpoint) {
        PlayLayer::loadFromCheckpoint(checkpoint);
        auto it = g.checkpoints.find(checkpoint);
        if (it != g.checkpoints.end()) {
            g.step = it->second;
            g.loadedCheckpoint = true;
        }
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        if (object == m_anticheatSpike) return PlayLayer::destroyPlayer(player, object);
        if (g.mode == Mode::Analyze) {
            // no death effect: just note where this attempt failed
            if (!g.died) {
                g.died = true;
                g.deathStep = g.step;
            }
            return;
        }
        bool test = m_isTestMode;
        if (g.safe) m_isTestMode = true;
        PlayLayer::destroyPlayer(player, object);
        m_isTestMode = test;
        if (player && player->m_isDead) commitTake();
    }

    void levelComplete() {
        if (g.mode == Mode::Analyze) {
            g.completed = true;
            return;
        }
        commitTake();
        bool test = m_isTestMode;
        if (g.safe) m_isTestMode = true;
        PlayLayer::levelComplete();
        m_isTestMode = test;
    }

    void onQuit() {
        commitTake();
        g.mode = Mode::Idle;
        g.checkpoints.clear();
        if (g.safe) m_isTestMode = true;
        PlayLayer::onQuit();
    }
};

// ---------- menu ----------

class FWCPopup : public Popup {
    PauseLayer* m_pause = nullptr;

    bool setup(PauseLayer* pause) {
        if (!Popup::init(340.f, 230.f)) return false;
        m_pause = pause;
        this->setTitle("Frame Window Counter");

        auto inputs = g.saved.inputs.size();
        auto st = fwc::statsOf(g.saved.inputs, setting("tight"));
        auto info = inputs ? fmt::format("Macro: {} inputs, {:.1f}s, measured: {}", inputs, g.saved.reach / 240.f, st.measured)
                           : std::string("No macro yet: press Record and play");
        auto label = CCLabelBMFont::create(info.c_str(), "chatFont.fnt");
        label->setScale(.7f);
        label->setPosition({170, 182});
        m_mainLayer->addChild(label);

        add("Record", {95, 145}, menu_selector(FWCPopup::onRecord));
        add("Play macro", {245, 145}, menu_selector(FWCPopup::onPlay));
        add("Analyze", {95, 105}, menu_selector(FWCPopup::onAnalyze));
        add("Stop", {245, 105}, menu_selector(FWCPopup::onStop));
        add("Overlay on/off", {95, 65}, menu_selector(FWCPopup::onOverlay));
        add("Export list", {245, 65}, menu_selector(FWCPopup::onExport));

        auto note = CCLabelBMFont::create("Turn off Click Between Frames / Steps and noclip", "chatFont.fnt");
        note->setScale(.55f);
        note->setOpacity(170);
        note->setPosition({170, 28});
        m_mainLayer->addChild(note);
        return true;
    }

    void add(char const* text, CCPoint pos, SEL_MenuHandler handler) {
        auto sprite = ButtonSprite::create(text);
        sprite->setScale(.7f);
        auto button = CCMenuItemSpriteExtra::create(sprite, this, handler);
        button->setPosition(m_buttonMenu->convertToNodeSpace(m_mainLayer->convertToWorldSpace(pos)));
        m_buttonMenu->addChild(button);
    }

    void leaveTo(Mode mode) {
        auto pause = m_pause;
        this->onClose(nullptr);
        pause->onResume(nullptr);
        startMode(mode);
    }

    bool needMacro() {
        if (!g.saved.inputs.empty()) return false;
        FLAlertLayer::create("FWC", "Record a macro on this level first.", "OK")->show();
        return true;
    }

    void onRecord(CCObject*) { leaveTo(Mode::Record); }
    void onPlay(CCObject*) { if (!needMacro()) leaveTo(Mode::Play); }
    void onAnalyze(CCObject*) { if (!needMacro()) leaveTo(Mode::Analyze); }
    void onStop(CCObject*) {
        if (g.mode == Mode::Analyze) {
            auto pause = m_pause;
            this->onClose(nullptr);
            pause->onResume(nullptr);
            finishAnalysis(false);
        } else {
            leaveTo(Mode::Idle);
        }
    }
    void onOverlay(CCObject*) {
        Mod::get()->setSavedValue<bool>("overlay", !overlayOn());
        if (auto o = overlay()) o->refresh();
        Notification::create(overlayOn() ? "Overlay on" : "Overlay off")->show();
    }
    void onExport(CCObject*) {
        if (needMacro()) return;
        std::string text = "time_s\tstep\taction\tbutton\tplayer\twindow\n";
        for (auto const& i : g.saved.inputs)
            text += fmt::format("{:.3f}\t{}\t{}\t{}\t{}\t{}\n", i.step / 240.f, i.step, i.down ? "press" : "release",
                                i.button, i.player1 ? 1 : 2, windowText(i));
        auto path = macroPath(PlayLayer::get()->m_level);
        path.replace_extension(".txt");
        auto res = file::writeString(path, text);
        FLAlertLayer::create("FWC", res.isOk() ? fmt::format("Saved to\n{}", path.filename().string()) : "Could not save", "OK")->show();
    }

public:
    static FWCPopup* create(PauseLayer* pause) {
        auto ret = new FWCPopup();
        if (ret->setup(pause)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

class $modify(FWCPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();
        auto menu = this->getChildByID("right-button-menu");
        if (!menu) return;
        auto sprite = ButtonSprite::create("FWC");
        sprite->setScale(.6f);
        auto button = CCMenuItemSpriteExtra::create(sprite, this, menu_selector(FWCPauseLayer::onFWC));
        button->setID("fwc-button"_spr);
        menu->addChild(button);
        menu->updateLayout();
    }

    void onFWC(CCObject*) {
        if (auto popup = FWCPopup::create(this)) popup->show();
    }
};
