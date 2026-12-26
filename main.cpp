#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/binding/CCMenuItemSpriteExtra.hpp>
#include <Geode/binding/CCMenuItemToggler.hpp>
#include <Geode/binding/PlayLayer.hpp>
#include <Geode/modify/CCTouchDispatcher.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>

#include <algorithm>
#include <chrono>
#include <string>
#include <unordered_set>

using namespace geode::prelude;

// ───────────────────────── Настройки ─────────────────────────

struct Config {
    bool enabled = true;
    bool holdMode = false;
    int frames = 4;   // физические тики (240 TPS)
    int from = 0;
    int to = 100;
};

static Config& cfg() {
    static Config config = [] {
        auto mod = Mod::get();
        Config c;
        c.enabled = mod->getSavedValue<bool>("enabled", true);
        c.holdMode = mod->getSavedValue<bool>("hold-mode", false);
        c.frames = std::clamp<int>(mod->getSavedValue<int64_t>("frames", 4), 0, 10);
        c.from = std::clamp<int>(mod->getSavedValue<int64_t>("from", 0), 0, 100);
        c.to = std::clamp<int>(mod->getSavedValue<int64_t>("to", 100), c.from, 100);
        return c;
    }();
    return config;
}

static void saveConfig() {
    auto mod = Mod::get();
    auto& c = cfg();
    mod->setSavedValue<bool>("enabled", c.enabled);
    mod->setSavedValue<bool>("hold-mode", c.holdMode);
    mod->setSavedValue<int64_t>("frames", c.frames);
    mod->setSavedValue<int64_t>("from", c.from);
    mod->setSavedValue<int64_t>("to", c.to);
}

static bool buttonShown() {
    return Mod::get()->getSettingValue<bool>("show-button");
}

static void refreshButton();

// ───────────────────────── Меню настроек ─────────────────────────

class SettingsPopup : public geode::Popup {
protected:
    CCLabelBMFont* m_modeLabel = nullptr;
    CCLabelBMFont* m_framesLabel = nullptr;
    CCLabelBMFont* m_fromLabel = nullptr;
    CCLabelBMFont* m_toLabel = nullptr;
    CCMenu* m_menu = nullptr;
    ButtonSprite* m_hideSprite = nullptr;

    CCLabelBMFont* addLabel(char const* text, float x, float y, float scale) {
        auto label = CCLabelBMFont::create(text, "bigFont.fnt");
        label->setScale(scale);
        label->setPosition({x, y});
        m_mainLayer->addChild(label);
        return label;
    }

    // field: 0 = frames, 1 = from, 2 = to
    void addStep(char const* text, float x, float y, int field, int delta) {
        auto sprite = ButtonSprite::create(text, "bigFont.fnt", "GJ_button_01.png", 0.7f);
        auto button = CCMenuItemSpriteExtra::create(
            sprite, this, menu_selector(SettingsPopup::onStep)
        );
        button->setTag(field * 100 + delta + 50);
        button->setPosition({x, y});
        m_menu->addChild(button);
    }

    CCMenuItemToggler* addToggle(float x, float y, bool value, SEL_MenuHandler callback) {
        auto toggle = CCMenuItemToggler::createWithStandardSprites(this, callback, 0.8f);
        toggle->setPosition({x, y});
        toggle->toggle(value);
        m_menu->addChild(toggle);
        return toggle;
    }

    bool init() {
        if (!geode::Popup::init(360.f, 290.f)) return false;

        this->setID("settings-popup"_spr);
        this->setTitle("Frame-Perfect Buffer");

        m_menu = CCMenu::create();
        m_menu->setPosition({0.f, 0.f});
        m_mainLayer->addChild(m_menu);

        addLabel("Enabled", 130.f, 235.f, 0.5f);
        addToggle(250.f, 235.f, cfg().enabled, menu_selector(SettingsPopup::onEnabled));

        m_modeLabel = addLabel("", 150.f, 200.f, 0.45f);
        addToggle(300.f, 200.f, cfg().holdMode, menu_selector(SettingsPopup::onMode));

        addLabel("Buffer frames", 75.f, 160.f, 0.4f);
        addStep("-", 160.f, 160.f, 0, -1);
        m_framesLabel = addLabel("", 205.f, 160.f, 0.6f);
        addStep("+", 250.f, 160.f, 0, 1);

        for (int field = 1; field <= 2; ++field) {
            float y = field == 1 ? 118.f : 76.f;
            addLabel(field == 1 ? "From %" : "To %", 45.f, y, 0.4f);
            addStep("-5", 105.f, y, field, -5);
            addStep("-1", 150.f, y, field, -1);
            auto value = addLabel("", 200.f, y, 0.5f);
            (field == 1 ? m_fromLabel : m_toLabel) = value;
            addStep("+1", 250.f, y, field, 1);
            addStep("+5", 300.f, y, field, 5);
        }

        m_hideSprite = ButtonSprite::create("HIDE BUTTON", "bigFont.fnt", "GJ_button_06.png", 0.7f);
        auto hide = CCMenuItemSpriteExtra::create(
            m_hideSprite, this, menu_selector(SettingsPopup::onHide)
        );
        hide->setPosition({180.f, 38.f});
        m_menu->addChild(hide);

        addLabel("1 frame = 1 physics tick (240 TPS)", 180.f, 12.f, 0.25f);
        refresh();
        return true;
    }

    void refresh() {
        auto& c = cfg();
        m_modeLabel->setString(c.holdMode ? "Mode: Hold Buffer" : "Mode: Tap Buffer");
        m_framesLabel->setString(std::to_string(c.frames).c_str());
        m_fromLabel->setString(std::to_string(c.from).c_str());
        m_toLabel->setString(std::to_string(c.to).c_str());
        m_hideSprite->setString(buttonShown() ? "HIDE BUTTON" : "SHOW BUTTON");
    }

    void onEnabled(CCObject* sender) {
        // в колбэке isToggled() ещё возвращает старое состояние
        cfg().enabled = !static_cast<CCMenuItemToggler*>(sender)->isToggled();
        saveConfig();
        refreshButton();
    }

    void onHide(CCObject*) {
        Mod::get()->setSettingValue<bool>("show-button", !buttonShown());
        refreshButton();
        refresh();
    }

    void onMode(CCObject* sender) {
        cfg().holdMode = !static_cast<CCMenuItemToggler*>(sender)->isToggled();
        saveConfig();
        refresh();
    }

    void onStep(CCObject* sender) {
        int tag = static_cast<CCNode*>(sender)->getTag();
        int field = tag / 100;
        int delta = tag % 100 - 50;
        auto& c = cfg();

        if (field == 0) {
            c.frames = std::clamp(c.frames + delta, 0, 10);
        }
        else if (field == 1) {
            c.from = std::clamp(c.from + delta, 0, 100);
            c.to = std::max(c.to, c.from);
        }
        else {
            c.to = std::clamp(c.to + delta, 0, 100);
            c.from = std::min(c.from, c.to);
        }

        saveConfig();
        refresh();
    }

public:
    static SettingsPopup* create() {
        auto ret = new SettingsPopup();
        if (ret->init()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

// ───────────────────────── Глобальная кнопка ─────────────────────────

static void openSettings() {
    auto scene = CCDirector::get()->getRunningScene();
    if (!scene || typeinfo_cast<CCTransitionScene*>(scene)) return;
    if (scene->getChildByID("settings-popup"_spr)) return;

    // в уровне сначала пауза, чтобы не разбиться
    if (auto pl = PlayLayer::get(); pl && !pl->m_isPaused && !pl->m_hasCompletedLevel) {
        pl->pauseGame(false);
    }
    if (auto popup = SettingsPopup::create()) popup->show();
}

// Узел в OverlayManager. Касания он получает из хука CCTouchDispatcher ниже.
class FloatingButton : public CCNode {
    static constexpr float SIZE = 36.f;
    static constexpr float DRAG_THRESHOLD = 6.f;

    CCLabelBMFont* m_label = nullptr;
    CCPoint m_touchStart;
    CCPoint m_grabOffset;
    int m_dragTouch = -1;
    bool m_dragged = false;

    std::unordered_set<int> m_fingers;
    std::chrono::steady_clock::time_point m_threeSince;
    bool m_threeActive = false;
    bool m_threeFired = false;

    bool init() override {
        if (!CCNode::init()) return false;
        this->setContentSize({SIZE, SIZE});
        this->setAnchorPoint({0.5f, 0.5f});
        this->setID("floating-button"_spr);

        auto circle = CCDrawNode::create();
        circle->drawDot({0.f, 0.f}, SIZE / 2, ccc4f(0.f, 0.f, 0.f, 0.45f));
        circle->setPosition({SIZE / 2, SIZE / 2});
        this->addChild(circle);

        m_label = CCLabelBMFont::create("FP", "bigFont.fnt");
        m_label->setScale(0.45f);
        m_label->setOpacity(200);
        m_label->setPosition({SIZE / 2, SIZE / 2});
        this->addChild(m_label);

        auto win = CCDirector::get()->getWinSize();
        float x = Mod::get()->getSavedValue<double>("button-x", 40.0);
        float y = Mod::get()->getSavedValue<double>("button-y", win.height / 2);
        this->setPosition(clampToScreen({x, y}));
        this->schedule(schedule_selector(FloatingButton::checkFingers));
        return true;
    }

    static CCPoint clampToScreen(CCPoint p) {
        auto win = CCDirector::get()->getWinSize();
        return {
            std::clamp(p.x, SIZE / 2, win.width - SIZE / 2),
            std::clamp(p.y, SIZE / 2, win.height - SIZE / 2)
        };
    }

    void checkFingers(float) {
        if (!m_threeActive || m_threeFired) return;
        auto held = std::chrono::steady_clock::now() - m_threeSince;
        if (held >= std::chrono::milliseconds(1500)) {
            m_threeFired = true;
            openSettings();
        }
    }

    void updateFingers() {
        bool three = m_fingers.size() >= 3;
        if (three && !m_threeActive) m_threeSince = std::chrono::steady_clock::now();
        if (!three) m_threeFired = false;
        m_threeActive = three;
    }

public:
    static inline FloatingButton* s_instance = nullptr;

    static void ensure() {
        if (s_instance) return;
        auto button = new FloatingButton();
        if (!button->init()) {
            delete button;
            return;
        }
        button->autorelease();
        s_instance = button;
        OverlayManager::get()->addChild(button, 1000);
        button->refresh();
    }

    ~FloatingButton() override {
        if (s_instance == this) s_instance = nullptr;
    }

    void refresh() {
        this->setVisible(buttonShown());
        m_label->setColor(cfg().enabled ? ccColor3B{120, 255, 120} : ccColor3B{170, 170, 170});
    }

    // true: касание принадлежит кнопке и не должно дойти до игры
    bool handleTouch(CCTouch* touch, unsigned int type) {
        int id = touch->getID();
        auto pos = touch->getLocation();
        bool ended = type == CCTOUCHENDED || type == CCTOUCHCANCELLED;

        if (type == CCTOUCHBEGAN) m_fingers.insert(id);
        else if (ended) m_fingers.erase(id);
        this->updateFingers();

        if (type == CCTOUCHBEGAN) {
            auto scene = CCDirector::get()->getRunningScene();
            bool popupOpen = scene && scene->getChildByID("settings-popup"_spr);
            if (m_dragTouch != -1 || popupOpen || !buttonShown()) return false;
            if (ccpDistance(pos, this->getPosition()) > SIZE * 0.7f) return false;
            m_dragTouch = id;
            m_dragged = false;
            m_touchStart = pos;
            m_grabOffset = this->getPosition() - pos;
            return true;
        }

        if (id != m_dragTouch) return false;

        if (type == CCTOUCHMOVED) {
            if (m_dragged || ccpDistance(pos, m_touchStart) >= DRAG_THRESHOLD) {
                m_dragged = true;
                this->setPosition(clampToScreen(pos + m_grabOffset));
            }
            return true;
        }

        m_dragTouch = -1;
        if (m_dragged) {
            Mod::get()->setSavedValue<double>("button-x", this->getPositionX());
            Mod::get()->setSavedValue<double>("button-y", this->getPositionY());
        }
        else if (type == CCTOUCHENDED) {
            queueInMainThread([] { openSettings(); });
        }
        return true;
    }
};

static void refreshButton() {
    if (FloatingButton::s_instance) FloatingButton::s_instance->refresh();
}

$on_mod(Loaded) {
    listenForSettingChanges<bool>("show-button", [](bool) { refreshButton(); });
}

class $modify(CCTouchDispatcher) {
    void touches(CCSet* set, CCEvent* event, unsigned int type) {
        auto button = FloatingButton::s_instance;
        if (!button || !set) return CCTouchDispatcher::touches(set, event, type);

        auto rest = new CCSet();
        for (auto it = set->begin(); it != set->end(); ++it) {
            auto touch = static_cast<CCTouch*>(*it);
            if (!button->handleTouch(touch, type)) rest->addObject(touch);
        }
        if (rest->count() > 0) CCTouchDispatcher::touches(rest, event, type);
        rest->release();
    }
};

class $modify(MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        FloatingButton::ensure();
        return true;
    }
};

// ───────────────────────── Action Retry ─────────────────────────

// Корабль, волна, НЛО и свинг: клик работает в любой момент, повторять нечего
static bool isFlyingMode(PlayerObject* p) {
    return p->m_isShip || p->m_isDart || p->m_isBird || p->m_isSwing;
}

static bool inPercentRange(PlayerObject* p) {
    auto pl = PlayLayer::get();
    if (!pl) return false;
    // в платформере процентов нет: работаем только при диапазоне 0-100
    if (p->m_isPlatformer) return cfg().from == 0 && cfg().to == 100;
    int percent = static_cast<int>(pl->getCurrentPercent());
    return percent >= cfg().from && percent <= cfg().to;
}

// скорость "вверх" с учётом гравитации
static double upVelocity(PlayerObject* p) {
    return p->m_isUpsideDown ? -p->m_yVelocity : p->m_yVelocity;
}

class $modify(RetryPlayer, PlayerObject) {
    struct Fields {
        int retryTicksLeft = 0;
        bool held = false;      // настоящий палец на экране
        bool synthetic = false; // наше повторное нажатие ещё не отпущено
        bool skipCheck = false; // дать физике один тик после настоящего клика
        bool injecting = false;
        bool wasUpsideDown = false;
        double oldUpVelocity = 0.0;
    };

    bool isGamePlayer() {
        auto pl = PlayLayer::get();
        return pl && (this == pl->m_player1 || this == pl->m_player2);
    }

    void inject(bool down) {
        m_fields->injecting = true;
        if (down) PlayerObject::pushButton(PlayerButton::Jump);
        else PlayerObject::releaseButton(PlayerButton::Jump);
        m_fields->injecting = false;
    }

    void remember() {
        m_fields->wasUpsideDown = m_isUpsideDown;
        m_fields->oldUpVelocity = upVelocity(this);
    }

    // прыжок, орб, шар или паук
    bool clickWorked() {
        if (m_ringJumpedSincePress) return true;
        if (m_isUpsideDown != m_fields->wasUpsideDown) return true;
        double now = upVelocity(this);
        // приземление даёт около 0, поэтому прыжком не считается
        return now > 1.0 && now - m_fields->oldUpVelocity > 1.0;
    }

    void stopRetry() {
        m_fields->retryTicksLeft = 0;
        m_fields->skipCheck = false;
        if (m_fields->synthetic) {
            m_fields->synthetic = false;
            if (!m_fields->held) inject(false);
        }
    }

    bool pushButton(PlayerButton button) {
        if (button != PlayerButton::Jump || m_fields->injecting || !isGamePlayer()) {
            return PlayerObject::pushButton(button);
        }

        stopRetry();
        remember();

        // оригинальный клик всегда и без задержек
        bool result = PlayerObject::pushButton(button);
        m_fields->held = true;

        if (cfg().enabled && cfg().frames > 0 && !isFlyingMode(this)
            && inPercentRange(this) && !clickWorked()) {
            m_fields->retryTicksLeft = cfg().frames;
            m_fields->skipCheck = true;
        }
        return result;
    }

    bool releaseButton(PlayerButton button) {
        if (button == PlayerButton::Jump && !m_fields->injecting) {
            m_fields->held = false;
            m_fields->synthetic = false;
            // HOLD: повторяем, только пока палец на экране
            if (cfg().holdMode) m_fields->retryTicksLeft = 0;
        }
        return PlayerObject::releaseButton(button);
    }

    void retryStep() {
        if (m_fields->retryTicksLeft <= 0 && !m_fields->synthetic) return;

        if (!cfg().enabled || m_isDead || isFlyingMode(this)) return stopRetry();

        if (m_fields->skipCheck) {
            m_fields->skipCheck = false;
            return;
        }
        // сработал клик с прошлого тика
        if (clickWorked()) return stopRetry();
        if (m_fields->retryTicksLeft <= 0) return stopRetry();

        --m_fields->retryTicksLeft;

        // отпускаем, чтобы следующее нажатие считалось новым
        inject(false);
        remember();
        inject(true);
        m_fields->synthetic = !m_fields->held;

        // орб активируется прямо внутри pushButton
        if (clickWorked()) stopRetry();
    }

    void playerDestroyed(bool noEffects) {
        stopRetry();
        PlayerObject::playerDestroyed(noEffects);
    }
};

class $modify(GJBaseGameLayer) {
    void processCommands(float dt, bool isHalfTick, bool isLastTick) {
        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);

        auto pl = PlayLayer::get();
        if (isHalfTick || !pl || static_cast<GJBaseGameLayer*>(pl) != this) return;

        if (m_player1) static_cast<RetryPlayer*>(m_player1)->retryStep();
        if (m_player2) {
            auto second = static_cast<RetryPlayer*>(m_player2);
            if (m_gameState.m_isDualMode) second->retryStep();
            else second->stopRetry();
        }
    }
};

// ───────────────────────── Сброс при смерти ─────────────────────────

class $modify(PlayLayer) {
    void resetLevel() {
        if (m_player1) static_cast<RetryPlayer*>(m_player1)->stopRetry();
        if (m_player2) static_cast<RetryPlayer*>(m_player2)->stopRetry();
        PlayLayer::resetLevel();
    }
};
