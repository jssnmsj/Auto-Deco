#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <queue>
#include <set>
#include <string>
#include <string_view>
#include <vector>

using namespace geode::prelude;

// Decoration Style Profile
struct DecoStyle {
    int baseObj   = 211;  // Solid fill block
    int detailObj = 1755; // Inner detail overlay
    int accentObj = 1757; // Extra corner/surface detail
    int glowObj   = 503;  // Edge glow strip
    int airObj    = 1705; // Background/air accent
    bool forceGlow = false;
};

static DecoStyle parseStylePrompt(std::string_view rawPrompt) {
    std::string prompt(rawPrompt);
    std::transform(prompt.begin(), prompt.end(), prompt.begin(),
        [](unsigned char c) { return std::tolower(c); });

    DecoStyle style;
    if (prompt.find("tech") != std::string::npos || prompt.find("cyber") != std::string::npos) {
        style.baseObj   = 211;
        style.detailObj = 1755;
        style.accentObj = 1764;
        style.airObj    = 1705;
    } else if (prompt.find("modern") != std::string::npos || prompt.find("clean") != std::string::npos) {
        style.baseObj   = 211;
        style.detailObj = 211;
        style.accentObj = 504;
        style.airObj    = 1765;
    } else if (prompt.find("neon") != std::string::npos || prompt.find("glow") != std::string::npos) {
        style.baseObj   = 211;
        style.detailObj = 504;
        style.accentObj = 1757;
        style.forceGlow = true;
    } else if (prompt.find("1.9") != std::string::npos || prompt.find("classic") != std::string::npos) {
        style.baseObj   = 1;
        style.detailObj = 5;
        style.accentObj = 211;
        style.airObj    = 88;
    }
    return style;
}

class AutoDecoPopup : public geode::Popup {
protected:
    EditorUI* m_editorUI = nullptr;
    TextInput* m_styleInput = nullptr;

    int m_targetPerPart = 40; // Small = 40, Med = 85, Large = 120
    bool m_copyAllStructure = true;
    bool m_enableGlow = true;

    CCLabelBMFont* m_sizeLabel = nullptr;

    bool init(EditorUI* editorUI) {
        m_editorUI = editorUI;
        m_enableGlow = Mod::get()->getSettingValue<bool>("enable-glow");

        if (!Popup::init(340.f, 250.f)) return false;

        this->setTitle("Auto Decorate");
        auto winSize = m_mainLayer->getContentSize();

        // 1. Style Description TextBox
        m_styleInput = TextInput::create(280.f, "Describe what type deco u want");
        m_styleInput->setPosition({winSize.width / 2.f, winSize.height - 68.f});
        m_styleInput->setCommonFilter(CommonFilter::Any);
        m_mainLayer->addChild(m_styleInput);

        // 2. Size Selection Row (Small 40 / Med 85 / Large 120)
        m_sizeLabel = CCLabelBMFont::create("Part Size: Small (40 objs)", "goldFont.fnt");
        m_sizeLabel->setScale(0.55f);
        m_sizeLabel->setPosition({winSize.width / 2.f, winSize.height - 108.f});
        m_mainLayer->addChild(m_sizeLabel);

        auto* sizeMenu = CCMenu::create();
        sizeMenu->setPosition({winSize.width / 2.f, winSize.height - 138.f});
        sizeMenu->setLayout(RowLayout::create()->setGap(10.f));

        auto makeSizeBtn = [&](const char* text, int count, const char* sprite) {
            auto* spr = ButtonSprite::create(text, 75, true, "bigFont.fnt", sprite, 26.f, 0.5f);
            auto* btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(AutoDecoPopup::onSelectSize));
            btn->setTag(count);
            sizeMenu->addChild(btn);
        };

        makeSizeBtn("Small (40)", 40, "GJ_button_01.png");
        makeSizeBtn("Med (85)", 85, "GJ_button_02.png");
        makeSizeBtn("Large (120)", 120, "GJ_button_05.png");
        sizeMenu->updateLayout();
        m_mainLayer->addChild(sizeMenu);

        // 3. Toggles Row: Copy All Structure & Glow
        auto* toggleMenu = CCMenu::create();
        toggleMenu->setPosition({winSize.width / 2.f, winSize.height - 182.f});

        // Copy All Structure Toggle
        auto* copyToggle = CCMenuItemToggler::createWithStandardSprites(
            this, menu_selector(AutoDecoPopup::onToggleCopy), 0.7f
        );
        copyToggle->toggle(m_copyAllStructure);
        copyToggle->setPosition({-115.f, 0.f});
        toggleMenu->addChild(copyToggle);

        auto* copyLbl = CCLabelBMFont::create("Copy All Structure", "bigFont.fnt");
        copyLbl->setScale(0.4f);
        copyLbl->setAnchorPoint({0.f, 0.5f});
        copyLbl->setPosition({-95.f, 0.f});
        toggleMenu->addChild(copyLbl);

        // Glow Toggle
        auto* glowToggle = CCMenuItemToggler::createWithStandardSprites(
            this, menu_selector(AutoDecoPopup::onToggleGlow), 0.7f
        );
        glowToggle->toggle(m_enableGlow);
        glowToggle->setPosition({45.f, 0.f});
        toggleMenu->addChild(glowToggle);

        auto* glowLbl = CCLabelBMFont::create("Glow", "bigFont.fnt");
        glowLbl->setScale(0.4f);
        glowLbl->setAnchorPoint({0.f, 0.5f});
        glowLbl->setPosition({65.f, 0.f});
        toggleMenu->addChild(glowLbl);

        m_mainLayer->addChild(toggleMenu);

        // 4. Generate Button
        auto* genMenu = CCMenu::create();
        genMenu->setPosition({winSize.width / 2.f, 36.f});
        auto* genSpr = ButtonSprite::create("Decorate!", "goldFont.fnt", "GJ_button_01.png", 0.85f);
        auto* genBtn = CCMenuItemSpriteExtra::create(genSpr, this, menu_selector(AutoDecoPopup::onGenerate));
        genMenu->addChild(genBtn);
        m_mainLayer->addChild(genMenu);

        return true;
    }

    void onSelectSize(CCObject* sender) {
        m_targetPerPart = sender->getTag();
        const char* name = (m_targetPerPart == 40) ? "Small" : (m_targetPerPart == 85 ? "Med" : "Large");
        m_sizeLabel->setString(fmt::format("Part Size: {} ({} objs)", name, m_targetPerPart).c_str());
    }

    void onToggleCopy(CCObject* sender) {
        auto* toggle = static_cast<CCMenuItemToggler*>(sender);
        m_copyAllStructure = !toggle->isToggled();
    }

    void onToggleGlow(CCObject* sender) {
        auto* toggle = static_cast<CCMenuItemToggler*>(sender);
        m_enableGlow = !toggle->isToggled();
        Mod::get()->setSettingValue<bool>("enable-glow", m_enableGlow);
    }

    void onGenerate(CCObject*) {
        if (!m_editorUI || !m_editorUI->m_editorLayer) return;

        auto* editorLayer = m_editorUI->m_editorLayer;
        auto* sourceObjects = m_editorUI->getSelectedObjects();

        // If "Copy All Structure" is ON and nothing is selected, grab all objects in the level
        bool usingWholeLevel = false;
        if ((!sourceObjects || sourceObjects->count() == 0) && m_copyAllStructure) {
            sourceObjects = editorLayer->m_objects;
            usingWholeLevel = true;
        }

        if (!sourceObjects || sourceObjects->count() == 0) {
            FLAlertLayer::create("Auto Decorate", "No structure blocks found to decorate!", "OK")->show();
            return;
        }

        // Read settings & prompt
        auto baseColor   = Mod::get()->getSettingValue<int64_t>("base-color-channel");
        auto detailColor = Mod::get()->getSettingValue<int64_t>("detail-color-channel");
        auto glowColor   = Mod::get()->getSettingValue<int64_t>("glow-color-channel");
        auto glowLayers  = Mod::get()->getSettingValue<int64_t>("glow-layers");

        DecoStyle style = parseStylePrompt(m_styleInput->getString());
        bool useGlow = m_enableGlow || style.forceGlow;

        // Map solid blocks to 30x30 grid
        std::set<std::pair<int, int>> occupied;
        std::map<std::pair<int, int>, CCPoint> tileCenters;
        std::map<std::pair<int, int>, int> originalObjID;

        for (auto* obj : CCArrayExt<GameObject*>(sourceObjects)) {
            if (!obj || obj->m_objectType != GameObjectType::Solid) continue;

            float x = obj->getPositionX();
            float y = obj->getPositionY();
            int gx = static_cast<int>(std::round((x - 15.f) / 30.f));
            int gy = static_cast<int>(std::round((y - 15.f) / 30.f));

            occupied.insert({gx, gy});
            tileCenters[{gx, gy}] = ccp(x, y);
            originalObjID[{gx, gy}] = obj->m_objectID;
        }

        if (occupied.empty()) {
            FLAlertLayer::create("Auto Decorate", "No solid blocks found in the selection.", "OK")->show();
            return;
        }

        // Split occupied grid into connected parts/structures using BFS
        std::set<std::pair<int, int>> visited;
        std::vector<std::vector<std::pair<int, int>>> parts;

        const int dx[4] = {1, -1, 0, 0};
        const int dy[4] = {0, 0, 1, -1};

        for (const auto& cell : occupied) {
            if (visited.contains(cell)) continue;
            std::vector<std::pair<int, int>> part;
            std::queue<std::pair<int, int>> q;
            q.push(cell);
            visited.insert(cell);

            while (!q.empty()) {
                auto cur = q.front();
                q.pop();
                part.push_back(cur);

                for (int i = 0; i < 4; ++i) {
                    std::pair<int, int> next = {cur.first + dx[i], cur.second + dy[i]};
                    if (occupied.contains(next) && !visited.contains(next)) {
                        visited.insert(next);
                        q.push(next);
                    }
                }
            }
            parts.push_back(std::move(part));
        }

        std::string objString;
        int totalCreated = 0;

        // Decorate each part up to m_targetPerPart (40, 85, or 120)
        for (const auto& part : parts) {
            int partCount = 0;

            auto tryAppend = [&](int id, float x, float y, float rot, int64_t color, int zLayer, int zOrder, float scale = 1.f) {
                if (partCount >= m_targetPerPart) return false;
                objString += fmt::format(
                    "1,{},2,{:.2f},3,{:.2f},6,{:.1f},21,{},24,{},25,{},32,{:.2f};",
                    id, x, y, rot, color, zLayer, zOrder, scale
                );
                partCount++;
                totalCreated++;
                return true;
            };

            // Pass 0: Copy structure outline if enabled (when decorating a selection)
            if (m_copyAllStructure && !usingWholeLevel) {
                for (const auto& [gx, gy] : part) {
                    CCPoint pos = tileCenters[{gx, gy}];
                    tryAppend(originalObjID[{gx, gy}], pos.x, pos.y, 0.f, detailColor, 0, 2);
                }
            }

            // Pass 1: Base block fills
            for (const auto& [gx, gy] : part) {
                CCPoint pos = tileCenters[{gx, gy}];
                tryAppend(style.baseObj, pos.x, pos.y, 0.f, baseColor, -3, -2);
            }

            // Pass 2: Edge glow on exposed sides (respects Glow toggle & intensity)
            if (useGlow) {
                for (int layer = 0; layer < glowLayers; ++layer) {
                    for (const auto& [gx, gy] : part) {
                        CCPoint pos = tileCenters[{gx, gy}];
                        if (!occupied.contains({gx, gy + 1}))
                            tryAppend(style.glowObj, pos.x, pos.y + 15.f, 0.f, glowColor, 1, 5 + layer);
                        if (!occupied.contains({gx + 1, gy}))
                            tryAppend(style.glowObj, pos.x + 15.f, pos.y, 90.f, glowColor, 1, 5 + layer);
                        if (!occupied.contains({gx, gy - 1}))
                            tryAppend(style.glowObj, pos.x, pos.y - 15.f, 180.f, glowColor, 1, 5 + layer);
                        if (!occupied.contains({gx - 1, gy}))
                            tryAppend(style.glowObj, pos.x - 15.f, pos.y, 270.f, glowColor, 1, 5 + layer);
                    }
                }
            }

            // Pass 3: Inner detail overlays
            for (const auto& [gx, gy] : part) {
                CCPoint pos = tileCenters[{gx, gy}];
                tryAppend(style.detailObj, pos.x, pos.y, 0.f, detailColor, -1, 1);
            }

            // Pass 4: Extra accents & air deco to reach Med (85) / Large (120) budgets
            int pass = 0;
            while (partCount < m_targetPerPart && pass < 3) {
                int before = partCount;
                for (const auto& [gx, gy] : part) {
                    if (partCount >= m_targetPerPart) break;
                    CCPoint pos = tileCenters[{gx, gy}];
                    if (pass == 0) {
                        tryAppend(style.accentObj, pos.x, pos.y, 90.f * ((gx + gy) % 4), detailColor, 0, 3, 0.85f);
                    } else if (pass == 1 && !occupied.contains({gx, gy + 1})) {
                        tryAppend(style.airObj, pos.x, pos.y + 30.f, 0.f, glowColor, -2, -1, 0.75f);
                    } else if (pass == 2 && useGlow) {
                        tryAppend(style.glowObj, pos.x, pos.y, 45.f * (gx % 4), glowColor, -2, 0, 1.25f);
                    }
                }
                if (partCount == before) break; // Avoid infinite loop on tiny 1-block parts
                pass++;
            }
        }

        if (!objString.empty()) {
            editorLayer->createObjectsFromString(objString, true, true);
            Notification::create(
                fmt::format("Decorated {} part(s) with {} objects!", parts.size(), totalCreated),
                NotificationIcon::Success
            )->show();
        }

        this->onClose(nullptr);
    }

public:
    static AutoDecoPopup* create(EditorUI* editorUI) {
        auto* ret = new AutoDecoPopup();
        if (ret->init(editorUI)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

class $modify(AutoDecoEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;

        if (auto* menu = this->getChildByID("editor-buttons-menu")) {
            auto* spr = EditorButtonSprite::createWithSpriteFrameName(
                "GJ_starsIcon_001.png",
                1.0f,
                EditorBaseColor::Cyan,
                EditorBaseSize::Normal
            );

            auto* btn = CCMenuItemSpriteExtra::create(
                spr,
                this,
                menu_selector(AutoDecoEditorUI::onOpenAutoDeco)
            );
            btn->setID("auto-decorate-btn"_spr);

            menu->addChild(btn);
            menu->updateLayout();
        }

        return true;
    }

    void onOpenAutoDeco(CCObject*) {
        AutoDecoPopup::create(this)->show();
    }
};
