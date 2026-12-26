#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/binding/CCMenuItemSpriteExtra.hpp>
#include <Geode/binding/CCMenuItemToggler.hpp>
#include <Geode/binding/UILayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>

#include <algorithm>
#include <string>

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

static void refreshButtons();

// ───────────────────────── Меню настроек ─────────────────────────

class SettingsPopup : public geode::Popup {
protected:
    CCLabelBMFont* m_modeLabel = nullptr;
    CCLabelBMFont* m_framesLabel = nullptr;
    CCLabelBMFont* m_fromLabel = nullptr;
    CCLabelBMFont* m_toLabel = nullptr;
    CCMenu* m_menu = nullptr;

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
        if (!geode::Popup::init(360.f, 260.f)) return false;

        this->setID("settings-popup"_spr);
        this->setTitle("Frame-Perfect Buffer");

        m_menu = CCMenu::create();
        m_menu->setPosition({0.f, 0.f});
        m_mainLayer->addChild(m_menu);

        addLabel("Enabled", 130.f, 205.f, 0.5f);
        addToggle(250.f, 205.f, cfg().enabled, menu_selector(SettingsPopup::onEnabled));

        m_modeLabel = addLabel("", 150.f, 170.f, 0.45f);
        addToggle(300.f, 170.f, cfg().holdMode, menu_selector(SettingsPopup::onMode));

        addLabel("Buffer frames", 75.f, 130.f, 0.4f);
        addStep("-", 160.f, 130.f, 0, -1);
        m_framesLabel = addLabel("", 205.f, 130.f, 0.6f);
        addStep("+", 250.f, 130.f, 0, 1);

        for (int field = 1; field <= 2; ++field) {
            float y = field == 1 ? 88.f : 46.f;
            addLabel(field == 1 ? "From %" : "To %", 45.f, y, 0.4f);
            addStep("-5", 105.f, y, field, -5);
            addStep("-1", 150.f, y, field, -1);
            auto value = addLabel("", 200.f, y, 0.5f);
            (field == 1 ? m_fromLabel : m_toLabel) = value;
            addStep("+1", 250.f, y, field, 1);
            addStep("+5", 300.f, y, field, 5);
        }

        addLabel("1 frame = 1 physics tick (240 TPS)", 180.f, 16.f, 0.25f);
        refresh();
        return true;
    }

    void refresh() {
        auto& c = cfg();
        m_modeLabel->setString(c.holdMode ? "Mode: Hold Buffer" : "Mode: Tap Buffer");
        m_framesLabel->setString(std::to_string(c.frames).c_str());
        m_fromLabel->setString(std::to_string(c.from).c_str());
        m_toLabel->setString(std::to_string(c.to).c_str());
    }

    void onEnabled(CCObject* sender) {
        // в колбэке isToggled() ещё возвращает старое состояние
        cfg().enabled = !static_cast<CCMenuItemToggler*>(sender)->isToggled();
        saveConfig();
        refreshButtons();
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

// ───────────────────────── Плавающая кнопка ─────────────────────────

class FloatingButton : public CCLayer {
    static constexpr float SIZE = 36.f;
    static constexpr float DRAG_THRESHOLD = 6.f;

    bool m_inPause = false;
    bool m_dragged = false;
    CCPoint m_touchStart;
    CCPoint m_grabOffset;
    CCLabelBMFont* m_label = nullptr;

    bool init(bool inPause) {
        if (!CCLayer::init()) return false;
        m_inPause = inPause;

        this->ignoreAnchorPointForPosition(false);
        this->setAnchorPoint({0.5f, 0.5f});
        this->setContentSize({SIZE, SIZE});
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

        (inPause ? s_pauseButton : s_gameButton) = this;

        this->loadPosition();
        this->refresh();
        this->setTouchEnabled(true);
        return true;
    }

    static CCPoint clampToScreen(CCPoint p) {
        auto win = CCDirector::get()->getWinSize();
        return {
            std::clamp(p.x, SIZE / 2, win.width - SIZE / 2),
            std::clamp(p.y, SIZE / 2, win.height - SIZE / 2)
        };
    }

    void savePosition() {
        Mod::get()->setSavedValue<double>("button-x", this->getPositionX());
        Mod::get()->setSavedValue<double>("button-y", this->getPositionY());
    }

    void openSettings() {
        // открыли во время игры: сначала пауза, чтобы не умереть
        if (!m_inPause) {
            if (auto pl = PlayLayer::get()) pl->pauseGame(false);
        }
        if (auto popup = SettingsPopup::create()) popup->show();
    }

public:
    static inline FloatingButton* s_gameButton = nullptr;
    static inline FloatingButton* s_pauseButton = nullptr;

    static FloatingButton* create(bool inPause) {
        auto ret = new FloatingButton();
        if (ret->init(inPause)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }

    ~FloatingButton() override {
        if (s_gameButton == this) s_gameButton = nullptr;
        if (s_pauseButton == this) s_pauseButton = nullptr;
    }

    void loadPosition() {
        auto win = CCDirector::get()->getWinSize();
        float x = Mod::get()->getSavedValue<double>("button-x", 40.0);
        float y = Mod::get()->getSavedValue<double>("button-y", win.height / 2);
        this->setPosition(clampToScreen({x, y}));
    }

    void refresh() {
        m_label->setColor(cfg().enabled ? ccColor3B{120, 255, 120} : ccColor3B{170, 170, 170});
    }

    // пока открыта пауза, игровая копия кнопки скрыта
    void onEnter() override {
        CCLayer::onEnter();
        if (m_inPause && s_gameButton) s_gameButton->setVisible(false);
    }

    void onExit() override {
        if (m_inPause && s_gameButton) {
            s_gameButton->loadPosition();
            s_gameButton->setVisible(true);
        }
        CCLayer::onExit();
    }

    void registerWithTouchDispatcher() override {
        // выше UILayer и проглатывает касание: тап по кнопке не даёт прыжок
        CCTouchDispatcher::get()->addTargetedDelegate(this, -500, true);
    }

    bool ccTouchBegan(CCTouch* touch, CCEvent*) override {
        if (!this->isVisible() || !this->getParent()) return false;
        if (CCScene::get()->getChildByID("settings-popup"_spr)) return false;

        auto pos = this->getParent()->convertToNodeSpace(touch->getLocation());
        if (ccpDistance(pos, this->getPosition()) > SIZE * 0.7f) return false;

        m_dragged = false;
        m_touchStart = touch->getLocation();
        m_grabOffset = this->getPosition() - pos;
        return true;
    }

    void ccTouchMoved(CCTouch* touch, CCEvent*) override {
        if (!m_dragged && ccpDistance(touch->getLocation(), m_touchStart) < DRAG_THRESHOLD) return;
        m_dragged = true;
        auto pos = this->getParent()->convertToNodeSpace(touch->getLocation());
        this->setPosition(clampToScreen(pos + m_grabOffset));
    }

    void ccTouchEnded(CCTouch*, CCEvent*) override {
        if (m_dragged) this->savePosition();
        else this->openSettings();
    }

    void ccTouchCancelled(CCTouch*, CCEvent*) override {
        if (m_dragged) this->savePosition();
    }
};

static void refreshButtons() {
    if (FloatingButton::s_gameButton) FloatingButton::s_gameButton->refresh();
    if (FloatingButton::s_pauseButton) FloatingButton::s_pauseButton->refresh();
}

// ───────────────────────── Буфер кликов ─────────────────────────

// Корабль, волна (m_isDart), НЛО (m_isBird), свинг: клик работает везде
static bool isFlyingMode(PlayerObject* p) {
    return p->m_isShip || p->m_isDart || p->m_isBird || p->m_isSwing;
}

static bool canActNow(PlayerObject* p) {
    bool touchingRing = p->m_touchingRings && p->m_touchingRings->count() > 0;
    return isFlyingMode(p) || p->m_isOnGround || touchingRing;
}

static bool inPercentRange(PlayerObject* p) {
    auto pl = PlayLayer::get();
    if (!pl) return false;
    // в платформере процентов нет: работаем только при диапазоне 0-100
    if (p->m_isPlatformer) return cfg().from == 0 && cfg().to == 100;
    int percent = static_cast<int>(pl->getCurrentPercent());
    return percent >= cfg().from && percent <= cfg().to;
}

class $modify(BufferPlayer, PlayerObject) {
    struct Fields {
        int ticksLeft = 0;        // сколько тиков ещё живёт отложенный клик
        bool held = false;        // палец всё ещё на экране
        bool releaseNext = false; // отпустить синтетический тап на следующем тике
        bool injecting = false;   // защита от рекурсии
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

    bool pushButton(PlayerButton button) {
        if (button != PlayerButton::Jump || !isGamePlayer() || m_fields->injecting) {
            return PlayerObject::pushButton(button);
        }

        // настоящий клик пришёл раньше, чем отпустился синтетический
        if (m_fields->releaseNext) {
            m_fields->releaseNext = false;
            inject(false);
        }

        // проверяем ДО оригинала: он может сразу активировать орб
        bool actsNow = canActNow(this);
        bool result = PlayerObject::pushButton(button);

        m_fields->held = true;
        bool shouldBuffer = !actsNow && cfg().enabled && inPercentRange(this);
        m_fields->ticksLeft = shouldBuffer ? cfg().frames : 0;
        return result;
    }

    bool releaseButton(PlayerButton button) {
        if (button == PlayerButton::Jump && !m_fields->injecting) {
            m_fields->held = false; // отложенный клик при этом сохраняется
        }
        return PlayerObject::releaseButton(button);
    }

    void tickBuffer() {
        if (m_fields->releaseNext) {
            m_fields->releaseNext = false;
            if (!m_fields->held) inject(false);
        }
        if (m_fields->ticksLeft <= 0) return;

        // клик уже потрачен игрой на орб, либо мод выключен / игрок мёртв
        if (!cfg().enabled || m_isDead || m_ringJumpedSincePress) {
            m_fields->ticksLeft = 0;
            return;
        }

        if (!canActNow(this)) {
            --m_fields->ticksLeft;
            return;
        }

        // окно открылось
        m_fields->ticksLeft = 0;

        if (!m_fields->held) {
            // быстрый тап: нажимаем сейчас, отпускаем через тик
            inject(true);
            m_fields->releaseNext = true;
        }
        else if (cfg().holdMode) {
            // палец зажат: свежее нажатие, отпустит сам игрок
            inject(false);
            inject(true);
        }
        // Tap-режим с зажатым пальцем: ничего, это обрабатывает сама игра
    }

    void clearBuffer() {
        m_fields->ticksLeft = 0;
        if (m_fields->releaseNext) {
            m_fields->releaseNext = false;
            if (!m_fields->held) inject(false);
        }
    }
};

// processCommands вызывается на каждом физическом шаге (postUpdate — только раз за кадр экрана)
class $modify(GJBaseGameLayer) {
    void processCommands(float dt, bool isHalfTick, bool isLastTick) {
        auto pl = PlayLayer::get();
        if (!isHalfTick && pl && static_cast<GJBaseGameLayer*>(pl) == this) {
            if (m_player1) static_cast<BufferPlayer*>(m_player1)->tickBuffer();
            if (m_player2) static_cast<BufferPlayer*>(m_player2)->tickBuffer();
        }
        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
    }
};

// ───────────────────────── Хуки слоёв ─────────────────────────

class $modify(PlayLayer) {
    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) return false;
        if (m_uiLayer) {
            if (auto button = FloatingButton::create(false)) {
                m_uiLayer->addChild(button, 1000);
            }
        }
        return true;
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        if (m_player1) static_cast<BufferPlayer*>(m_player1)->clearBuffer();
        if (m_player2) static_cast<BufferPlayer*>(m_player2)->clearBuffer();
    }
};

class $modify(PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();
        if (auto button = FloatingButton::create(true)) {
            this->addChild(button, 1000);
        }
    }
};
