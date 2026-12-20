#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/ui/GeodeUI.hpp>
#include <Geode/ui/Popup.hpp>
#include <algorithm>
#include <cmath>
#include <cstdio>

using namespace geode::prelude;

static ccColor3B hsvToRgb(float h, float s, float v) {
    float c = v * s;
    float x = c * (1.f - std::fabs(std::fmod(h / 60.f, 2.f) - 1.f));
    float m = v - c;
    float r = 0.f, g = 0.f, b = 0.f;

    if (h < 60.f) { r = c; g = x; b = 0.f; }
    else if (h < 120.f) { r = x; g = c; b = 0.f; }
    else if (h < 180.f) { r = 0.f; g = c; b = x; }
    else if (h < 240.f) { r = 0.f; g = x; b = c; }
    else if (h < 300.f) { r = x; g = 0.f; b = c; }
    else { r = c; g = 0.f; b = x; }

    return {
        static_cast<GLubyte>((r + m) * 255.f),
        static_cast<GLubyte>((g + m) * 255.f),
        static_cast<GLubyte>((b + m) * 255.f)
    };
}

// Geode v6 syntax: Popup is no longer a template (no <>) and uses init() instead of initAnchored()
class MusicQuestPopup : public geode::Popup {
protected:
    CCNode* m_listContainer = nullptr;

    bool init() {
        if (!Popup::init(380.f, 220.f)) {
            return false;
        }

        this->setTitle("Music Quests");

        m_listContainer = CCNode::create();
        m_listContainer->setContentSize(m_mainLayer->getContentSize());
        m_mainLayer->addChild(m_listContainer);

        refreshQuests();
        return true;
    }

    void addQuestRow(
        float yPos,
        std::string const& title,
        std::string const& desc,
        int orbReward,
        std::string const& doneKey,
        std::string const& claimedKey
    ) {
        auto winW = m_mainLayer->getContentSize().width;

        auto card = CCLayerColor::create({ 0, 0, 0, 95 }, winW - 44.f, 64.f);
        card->setPosition({ 22.f, yPos });
        m_listContainer->addChild(card);

        auto titleLbl = CCLabelBMFont::create(title.c_str(), "goldFont.fnt");
        titleLbl->setScale(0.55f);
        titleLbl->setAnchorPoint({ 0.f, 0.5f });
        titleLbl->setPosition({ 10.f, 46.f });
        card->addChild(titleLbl);

        auto descLbl = CCLabelBMFont::create(desc.c_str(), "bigFont.fnt");
        descLbl->setScale(0.32f);
        descLbl->setAnchorPoint({ 0.f, 0.5f });
        descLbl->setPosition({ 10.f, 22.f });
        card->addChild(descLbl);

        char rewardBuf[32];
        std::snprintf(rewardBuf, sizeof(rewardBuf), "+%d Orbs", orbReward);
        auto rewardLbl = CCLabelBMFont::create(rewardBuf, "bigFont.fnt");
        rewardLbl->setScale(0.36f);
        rewardLbl->setColor({ 110, 235, 255 });
        rewardLbl->setPosition({ card->getContentSize().width - 55.f, 48.f });
        card->addChild(rewardLbl);

        bool isDone = Mod::get()->getSavedValue<bool>(doneKey, false);
        bool isClaimed = Mod::get()->getSavedValue<bool>(claimedKey, false);

        auto menu = CCMenu::create();
        menu->setPosition({ card->getContentSize().width - 55.f, 20.f });
        card->addChild(menu);

        if (isClaimed) {
            auto spr = ButtonSprite::create("Claimed", "goldFont.fnt", "GJ_button_04.png", 0.7f);
            spr->setScale(0.55f);
            auto btn = CCMenuItemExt::createSpriteExtra(spr, [](auto*) {});
            menu->addChild(btn);
        } else if (isDone) {
            auto spr = ButtonSprite::create("Claim!", "goldFont.fnt", "GJ_button_01.png", 0.7f);
            spr->setScale(0.6f);
            auto btn = CCMenuItemExt::createSpriteExtra(spr, [this, orbReward, claimedKey](auto*) {
                if (Mod::get()->getSavedValue<bool>(claimedKey, false)) return;

                Mod::get()->setSavedValue(claimedKey, true);

                if (auto* gsm = GameStatsManager::sharedState()) {
                    int currentOrbs = gsm->getStat("14");
                    gsm->setStat("14", currentOrbs + orbReward);
                }

                FMODAudioEngine::sharedEngine()->playEffect("buyItem01.ogg");
                Notification::create(
                    fmt::format("Claimed +{} Mana Orbs!", orbReward),
                    NotificationIcon::Success
                )->show();

                this->refreshQuests();
            });
            menu->addChild(btn);
        } else {
            auto spr = ButtonSprite::create("Locked", "goldFont.fnt", "GJ_button_04.png", 0.7f);
            spr->setScale(0.55f);
            auto btn = CCMenuItemExt::createSpriteExtra(spr, [](auto*) {
                Notification::create(
                    "Beat a level in Normal Mode meeting the BPM & accuracy!",
                    NotificationIcon::Info
                )->show();
            });
            menu->addChild(btn);
        }
    }

    void refreshQuests() {
        if (!m_listContainer) return;
        m_listContainer->removeAllChildren();

        addQuestRow(
            106.f,
            "Quest 1: Steady Tempo",
            "Hit 90% accuracy on a 140+ BPM level",
            1250,
            "quest-140-done",
            "quest-140-claimed"
        );

        addQuestRow(
            32.f,
            "Quest 2: Speed Demon",
            "Hit 80% accuracy on a 180+ BPM level",
            2000,
            "quest-180-done",
            "quest-180-claimed"
        );
    }

public:
    static MusicQuestPopup* create() {
        auto ret = new MusicQuestPopup();
        if (ret->init()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

class $modify(RhythmMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) {
            return false;
        }

        if (auto* rightMenu = this->getChildByID("right-side-menu")) {
            auto spr = ButtonSprite::create("Music Quest", "goldFont.fnt", "GJ_button_01.png", 0.8f);
            spr->setScale(0.55f);

            auto btn = CCMenuItemExt::createSpriteExtra(spr, [](auto*) {
                if (auto* popup = MusicQuestPopup::create()) {
                    popup->show();
                }
            });
            btn->setID("music-quest-button"_spr);

            rightMenu->addChild(btn);
            rightMenu->updateLayout();
        }

        return true;
    }
};

class $modify(RhythmPlayLayer, PlayLayer) {
    struct Fields {
        CCLayerGradient* m_barBg = nullptr;
        CCDrawNode* m_glowNode = nullptr;
        CCNode* m_markerContainer = nullptr;
        CCLabelBMFont* m_accLabel = nullptr;
        float m_beatTimer = 0.f;
        float m_rainbowHue = 0.f;
        int m_totalClicks = 0;
        float m_totalScore = 0.f;
    };

    bool init(GJGameLevel* level, bool useReplay) {
        if (!PlayLayer::init(level, useReplay)) {
            return false;
        }

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        float barW = 260.f;
        float barH = 22.f;
        CCPoint barPos = { (winSize.width - barW) / 2.f, 12.f };

        m_fields->m_glowNode = CCDrawNode::create();
        m_fields->m_glowNode->setPosition(barPos);
        m_fields->m_glowNode->setZOrder(99);
        this->addChild(m_fields->m_glowNode);

        m_fields->m_barBg = CCLayerGradient::create({ 0, 0, 0, 140 }, { 0, 0, 0, 140 }, { 1.f, 0.f });
        m_fields->m_barBg->setContentSize({ barW, barH });
        m_fields->m_barBg->setPosition(barPos);
        m_fields->m_barBg->setZOrder(100);
        this->addChild(m_fields->m_barBg);

        m_fields->m_markerContainer = CCNode::create();
        m_fields->m_barBg->addChild(m_fields->m_markerContainer);

        auto nowLine = CCLayerColor::create({ 255, 255, 255, 220 }, 2.f, barH);
        nowLine->setPosition({ 220.f, 0.f });
        m_fields->m_barBg->addChild(nowLine);

        m_fields->m_accLabel = CCLabelBMFont::create("100.0%", "bigFont.fnt");
        m_fields->m_accLabel->setScale(0.45f);
        m_fields->m_accLabel->setAnchorPoint({ 0.f, 0.5f });
        m_fields->m_accLabel->setPosition({ barPos.x + barW + 10.f, barPos.y + (barH / 2.f) });
        m_fields->m_accLabel->setColor({ 120, 255, 140 });
        m_fields->m_accLabel->setZOrder(101);
        this->addChild(m_fields->m_accLabel);

        this->addEventListener(KeyboardInputEvent(), [this](KeyboardInputData& data) {
            if (data.action == KeyboardInputData::Action::Press && data.key == enumKeyCodes::KEY_P) {
                if (!this->m_isPaused) {
                    this->pauseGame(false);
                }
                geode::openSettingsPopup(Mod::get());
            }
            return ListenerResult::Propagate;
        });

        updateBarAppearance(0.f);
        return true;
    }

    void levelComplete() {
        PlayLayer::levelComplete();

        if (!this->m_isPracticeMode && m_fields->m_totalClicks >= 10) {
            float bpm = static_cast<float>(Mod::get()->getSettingValue<double>("bpm"));
            float accuracy = m_fields->m_totalScore / static_cast<float>(m_fields->m_totalClicks);

            if (bpm >= 140.f && accuracy >= 90.f && !Mod::get()->getSavedValue<bool>("quest-140-done", false)) {
                Mod::get()->setSavedValue("quest-140-done", true);
                Notification::create(
                    "Music Quest Complete! Claim 1,250 Orbs on the menu!",
                    NotificationIcon::Success
                )->show();
            }

            if (bpm >= 180.f && accuracy >= 80.f && !Mod::get()->getSavedValue<bool>("quest-180-done", false)) {
                Mod::get()->setSavedValue("quest-180-done", true);
                Notification::create(
                    "Music Quest Complete! Claim 2,000 Orbs on the menu!",
                    NotificationIcon::Success
                )->show();
            }
        }
    }

    void resetLevel() {
        PlayLayer::resetLevel();

        m_fields->m_beatTimer = 0.f;
        m_fields->m_totalClicks = 0;
        m_fields->m_totalScore = 0.f;

        if (m_fields->m_accLabel) {
            m_fields->m_accLabel->setString("100.0%");
            m_fields->m_accLabel->setColor({ 120, 255, 140 });
        }
    }

    void drawGlowBorder(ccColor3B color, bool enabled, float thickness) {
        if (!m_fields->m_glowNode) return;
        m_fields->m_glowNode->clear();
        if (!enabled || thickness <= 0.f) return;

        float w = 260.f;
        float h = 22.f;
        float r = color.r / 255.f;
        float g = color.g / 255.f;
        float b = color.b / 255.f;

        for (int i = 3; i >= 1; --i) {
            float pad = i * thickness;
            float alpha = (4 - i) * 0.12f;
            CCPoint verts[4] = {
                { -pad, -pad },
                { w + pad, -pad },
                { w + pad, h + pad },
                { -pad, h + pad }
            };
            m_fields->m_glowNode->drawPolygon(verts, 4, { r, g, b, alpha }, 0.f, { 0, 0, 0, 0 });
        }

        float borderWidth = std::max(0.75f, thickness * 0.45f);
        float halfBorder = borderWidth * 0.5f;
        CCPoint borderVerts[4] = {
            { -halfBorder, -halfBorder },
            { w + halfBorder, -halfBorder },
            { w + halfBorder, h + halfBorder },
            { -halfBorder, h + halfBorder }
        };
        m_fields->m_glowNode->drawPolygon(borderVerts, 4, { 0, 0, 0, 0 }, borderWidth, { r, g, b, 0.85f });
    }

    void updateBarAppearance(float dt) {
        if (!m_fields->m_barBg) return;

        auto theme = Mod::get()->getSettingValue<std::string>("bar-theme");
        bool glowEnabled = Mod::get()->getSettingValue<bool>("bar-glow");
        float glowThickness = static_cast<float>(Mod::get()->getSettingValue<double>("glow-thickness"));
        ccColor3B glowColor = { 255, 255, 255 };

        if (theme == "Rainbow") {
            m_fields->m_rainbowHue = std::fmod(m_fields->m_rainbowHue + dt * 90.f, 360.f);
            float secondHue = std::fmod(m_fields->m_rainbowHue + 70.f, 360.f);
            auto startCol = hsvToRgb(m_fields->m_rainbowHue, 0.85f, 0.9f);
            auto endCol = hsvToRgb(secondHue, 0.85f, 0.9f);

            m_fields->m_barBg->setStartColor(startCol);
            m_fields->m_barBg->setEndColor(endCol);
            m_fields->m_barBg->setStartOpacity(170);
            m_fields->m_barBg->setEndOpacity(170);
            glowColor = startCol;
        } else if (theme == "Black & Grey") {
            m_fields->m_barBg->setStartColor({ 15, 15, 18 });
            m_fields->m_barBg->setEndColor({ 95, 95, 105 });
            m_fields->m_barBg->setStartOpacity(190);
            m_fields->m_barBg->setEndOpacity(190);
            glowColor = { 170, 175, 185 };
        } else if (theme == "Silver") {
            m_fields->m_barBg->setStartColor({ 145, 150, 160 });
            m_fields->m_barBg->setEndColor({ 235, 240, 248 });
            m_fields->m_barBg->setStartOpacity(200);
            m_fields->m_barBg->setEndOpacity(200);
            glowColor = { 235, 242, 255 };
        } else {
            auto custom = Mod::get()->getSettingValue<ccColor4B>("bar-color");
            ccColor3B rgb = { custom.r, custom.g, custom.b };
            m_fields->m_barBg->setStartColor(rgb);
            m_fields->m_barBg->setEndColor(rgb);
            m_fields->m_barBg->setStartOpacity(custom.a);
            m_fields->m_barBg->setEndOpacity(custom.a);

            if (custom.r < 25 && custom.g < 25 && custom.b < 25) {
                glowColor = { 210, 230, 255 };
            } else {
                glowColor = rgb;
            }
        }

        drawGlowBorder(glowColor, glowEnabled, glowThickness);
    }

    float getBeatInterval() {
        float bpm = static_cast<float>(Mod::get()->getSettingValue<double>("bpm"));
        if (bpm <= 0.f) bpm = 120.f;
        return 60.f / bpm;
    }

    void updateRhythmBar(float dt) {
        if (!m_fields->m_markerContainer) return;

        updateBarAppearance(m_isPaused ? 0.f : dt);

        if (m_isPaused) return;

        float scrollSpeed = 120.f;
        for (auto* child : CCArrayExt<CCNode*>(m_fields->m_markerContainer->getChildren())) {
            child->setPositionX(child->getPositionX() - scrollSpeed * dt);
            if (child->getPositionX() < 0.f) {
                child->removeFromParent();
            }
        }

        float beatInterval = getBeatInterval();
        m_fields->m_beatTimer += dt;
        if (m_fields->m_beatTimer >= beatInterval) {
            m_fields->m_beatTimer -= beatInterval;
            auto beatTick = CCLayerColor::create({ 180, 180, 180, 110 }, 2.f, 14.f);
            beatTick->setPosition({ 220.f, 4.f });
            m_fields->m_markerContainer->addChild(beatTick);
        }
    }

    void spawnClickPulse() {
        if (!m_fields->m_markerContainer) return;

        float beatInterval = getBeatInterval();
        float timeSinceLast = m_fields->m_beatTimer;
        float timeUntilNext = std::max(0.f, beatInterval - m_fields->m_beatTimer);
        float offset = std::min(timeSinceLast, timeUntilNext);

        ccColor4B tickColor = { 255, 65, 65, 255 }; // Red: off-beat (0%)
        float clickPoints = 0.f;

        if (offset <= 0.05f) {
            tickColor = { 50, 255, 100, 255 }; // Green: on-beat (100%)
            clickPoints = 100.f;
        } else if (offset <= 0.12f) {
            tickColor = { 255, 220, 50, 255 }; // Yellow: close (50%)
            clickPoints = 50.f;
        }

        m_fields->m_totalClicks += 1;
        m_fields->m_totalScore += clickPoints;
        float accuracy = m_fields->m_totalScore / static_cast<float>(m_fields->m_totalClicks);

        if (m_fields->m_accLabel) {
            char buf[16];
            std::snprintf(buf, sizeof(buf), "%.1f%%", accuracy);
            m_fields->m_accLabel->setString(buf);

            if (accuracy >= 85.f) {
                m_fields->m_accLabel->setColor({ 120, 255, 140 });
            } else if (accuracy >= 60.f) {
                m_fields->m_accLabel->setColor({ 255, 225, 90 });
            } else {
                m_fields->m_accLabel->setColor({ 255, 95, 95 });
            }
        }

        auto clickTick = CCLayerColor::create(tickColor, 4.f, 22.f);
        clickTick->setPosition({ 220.f, 0.f });
        m_fields->m_markerContainer->addChild(clickTick);
    }
};

class $modify(GJBaseGameLayer) {
    void update(float dt) {
        GJBaseGameLayer::update(dt);
        if (auto* pl = static_cast<RhythmPlayLayer*>(PlayLayer::get())) {
            pl->updateRhythmBar(dt);
        }
    }

    void handleButton(bool down, int button, bool isPlayer1) {
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
        if (down && button == 1) {
            if (auto* pl = static_cast<RhythmPlayLayer*>(PlayLayer::get())) {
                pl->spawnClickPulse();
            }
        }
    }
};















