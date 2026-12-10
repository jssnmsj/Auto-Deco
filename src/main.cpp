#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <map>
#include <queue>
#include <set>
#include <string>
#include <string_view>
#include <vector>

using namespace geode::prelude;

struct DecoStyle {
    std::string name   = "Balanced";
    int baseObj        = 211;  // Tintable solid fill block
    int innerObj       = 1755; // Primary interior pattern
    int secondaryObj   = 1764; // Secondary structural overlay
    int cornerObj      = 1757; // Smart corner bracket detail
    int edgeTrimObj    = 1764; // Smart flat-edge trim detail
    int glowObj        = 503;  // Directional edge glow
    int radialGlowObj  = 504;  // Soft radial / core glow
    int airObj         = 1765; // Ambient air / particle visual
    int bgGearObj      = 1705; // Background mechanical / ring visual
    int spikeBaseObj   = 1757; // Spike socket / base anchor
    int spikeCoreObj   = 503;  // Spike inner highlight
    int sawRingObj     = 1705; // Saw outer mechanical / deco ring
    int sawHubObj      = 1765; // Saw center hub cap
    bool forceGlow     = false;
};

struct SpikeInfo {
    CCPoint pos;
    float rotation = 0.f;
    float scale = 1.f;
    int gx = 0;
    int gy = 0;
};

struct SawInfo {
    CCPoint pos;
    float rotation = 0.f;
    float scale = 1.f;
    int gx = 0;
    int gy = 0;
    int objectID = 88;
};

struct StructureAnalysis {
    std::set<std::pair<int, int>> occupiedBlocks;
    std::map<std::pair<int, int>, CCPoint> blockCenters;
    std::map<std::pair<int, int>, int> originalBlockID;
    std::vector<SpikeInfo> spikes;
    std::vector<SawInfo> saws;

    int islandCount = 0;
    std::string archetype = "Empty";
    std::string suggestedStyle = "Tech";

    float minX = 0.f, maxX = 0.f, minY = 0.f, maxY = 0.f;
    bool hasBounds = false;
};

static bool isKnownSpikeID(int id) {
    switch (id) {
        case 8: case 39: case 103: case 135:
        case 177: case 178: case 179:
        case 216: case 217: case 218:
        case 458: case 1715: case 1716: case 1717: case 1718:
            return true;
        default:
            return false;
    }
}

static bool isKnownSawID(int id) {
    switch (id) {
        case 88: case 89: case 98:
        case 183: case 184: case 185:
        case 397: case 398: case 399:
        case 678: case 679: case 680:
        case 740: case 741: case 742:
        case 1705: case 1706: case 1707:
        case 1708: case 1709: case 1710:
            return true;
        default:
            return false;
    }
}

static std::vector<int> parseCustomObjectIDs(std::string_view text) {
    std::vector<int> ids;
    size_t i = 0;
    while (i < text.size()) {
        while (i < text.size() && !std::isdigit(static_cast<unsigned char>(text[i]))) {
            ++i;
        }
        if (i >= text.size()) break;
        size_t start = i;
        while (i < text.size() && std::isdigit(static_cast<unsigned char>(text[i]))) {
            ++i;
        }
        int val = 0;
        auto [ptr, ec] = std::from_chars(text.data() + start, text.data() + i, val);
        if (ec == std::errc() && val > 0 && val <= 6000) {
            ids.push_back(val);
        }
    }
    return ids;
}

static DecoStyle parseStylePrompt(std::string_view rawPrompt, std::string_view aiFallback) {
    std::string prompt(rawPrompt.empty() ? aiFallback : rawPrompt);
    std::transform(prompt.begin(), prompt.end(), prompt.begin(),
        [](unsigned char c) { return std::tolower(c); });

    DecoStyle s;
    if (prompt.find("tech") != std::string::npos || prompt.find("cyber") != std::string::npos || prompt.find("sci") != std::string::npos) {
        s.name          = "Tech / Cyber";
        s.baseObj       = 211;
        s.innerObj      = 1755;
        s.secondaryObj  = 1764;
        s.cornerObj     = 1757;
        s.edgeTrimObj   = 1764;
        s.glowObj       = 503;
        s.radialGlowObj = 504;
        s.airObj        = 1765;
        s.bgGearObj     = 1705;
        s.spikeBaseObj  = 1757;
        s.spikeCoreObj  = 503;
        s.sawRingObj    = 1705;
        s.sawHubObj     = 1757;
    } else if (prompt.find("modern") != std::string::npos || prompt.find("clean") != std::string::npos || prompt.find("minimal") != std::string::npos) {
        s.name          = "Modern Clean";
        s.baseObj       = 211;
        s.innerObj      = 211;
        s.secondaryObj  = 504;
        s.cornerObj     = 1765;
        s.edgeTrimObj   = 211;
        s.glowObj       = 503;
        s.radialGlowObj = 504;
        s.airObj        = 1765;
        s.bgGearObj     = 504;
        s.spikeBaseObj  = 211;
        s.spikeCoreObj  = 504;
        s.sawRingObj    = 504;
        s.sawHubObj     = 1765;
    } else if (prompt.find("neon") != std::string::npos || prompt.find("glow") != std::string::npos || prompt.find("synth") != std::string::npos) {
        s.name          = "Neon Glow";
        s.baseObj       = 211;
        s.innerObj      = 504;
        s.secondaryObj  = 1757;
        s.cornerObj     = 503;
        s.edgeTrimObj   = 503;
        s.glowObj       = 503;
        s.radialGlowObj = 504;
        s.airObj        = 1765;
        s.bgGearObj     = 1705;
        s.spikeBaseObj  = 504;
        s.spikeCoreObj  = 503;
        s.sawRingObj    = 504;
        s.sawHubObj     = 1765;
        s.forceGlow     = true;
    } else if (prompt.find("hell") != std::string::npos || prompt.find("lava") != std::string::npos || prompt.find("fire") != std::string::npos || prompt.find("demon") != std::string::npos) {
        s.name          = "Hell / Inferno";
        s.baseObj       = 211;
        s.innerObj      = 1755;
        s.secondaryObj  = 1757;
        s.cornerObj     = 503;
        s.edgeTrimObj   = 1757;
        s.glowObj       = 503;
        s.radialGlowObj = 504;
        s.airObj        = 1765;
        s.bgGearObj     = 88;
        s.spikeBaseObj  = 1755;
        s.spikeCoreObj  = 503;
        s.sawRingObj    = 88;
        s.sawHubObj     = 504;
        s.forceGlow     = true;
    } else if (prompt.find("space") != std::string::npos || prompt.find("galaxy") != std::string::npos || prompt.find("cosmic") != std::string::npos) {
        s.name          = "Cosmic Space";
        s.baseObj       = 211;
        s.innerObj      = 504;
        s.secondaryObj  = 1765;
        s.cornerObj     = 1757;
        s.edgeTrimObj   = 1765;
        s.glowObj       = 503;
        s.radialGlowObj = 504;
        s.airObj        = 1765;
        s.bgGearObj     = 1705;
        s.spikeBaseObj  = 1765;
        s.spikeCoreObj  = 504;
        s.sawRingObj    = 1705;
        s.sawHubObj     = 1765;
        s.forceGlow     = true;
    } else if (prompt.find("1.9") != std::string::npos || prompt.find("classic") != std::string::npos || prompt.find("retro") != std::string::npos) {
        s.name          = "1.9 Classic";
        s.baseObj       = 1;
        s.innerObj      = 5;
        s.secondaryObj  = 211;
        s.cornerObj     = 1;
        s.edgeTrimObj   = 5;
        s.glowObj       = 503;
        s.radialGlowObj = 504;
        s.airObj        = 88;
        s.bgGearObj     = 88;
        s.spikeBaseObj  = 211;
        s.spikeCoreObj  = 503;
        s.sawRingObj    = 88;
        s.sawHubObj     = 5;
    }

    auto cfgBase   = Mod::get()->getSettingValue<int64_t>("custom-base-id");
    auto cfgDetail = Mod::get()->getSettingValue<int64_t>("custom-detail-id");
    auto cfgGlow   = Mod::get()->getSettingValue<int64_t>("custom-glow-id");
    auto cfgSaw    = Mod::get()->getSettingValue<int64_t>("custom-saw-id");

    if (cfgBase > 0)   { s.baseObj = static_cast<int>(cfgBase); s.name = "Custom"; }
    if (cfgDetail > 0) { s.innerObj = static_cast<int>(cfgDetail); s.edgeTrimObj = static_cast<int>(cfgDetail); s.name = "Custom"; }
    if (cfgGlow > 0)   { s.glowObj = static_cast<int>(cfgGlow); s.radialGlowObj = static_cast<int>(cfgGlow); s.name = "Custom"; }
    if (cfgSaw > 0)    { s.sawRingObj = static_cast<int>(cfgSaw); s.name = "Custom"; }

    return s;
}

static StructureAnalysis analyzeObjects(CCArray* sourceObjects) {
    StructureAnalysis info;
    if (!sourceObjects) return info;

    auto expandBounds = [&](float x, float y) {
        if (!info.hasBounds) {
            info.minX = info.maxX = x;
            info.minY = info.maxY = y;
            info.hasBounds = true;
        } else {
            info.minX = std::min(info.minX, x);
            info.maxX = std::max(info.maxX, x);
            info.minY = std::min(info.minY, y);
            info.maxY = std::max(info.maxY, y);
        }
    };

    for (auto* obj : CCArrayExt<GameObject*>(sourceObjects)) {
        if (!obj) continue;

        float x = obj->getPositionX();
        float y = obj->getPositionY();
        int gx = static_cast<int>(std::round((x - 15.f) / 30.f));
        int gy = static_cast<int>(std::round((y - 15.f) / 30.f));
        int id = obj->m_objectID;

        if (isKnownSawID(id)) {
            SawInfo saw;
            saw.pos = ccp(x, y);
            saw.rotation = obj->getRotation();
            saw.scale = std::max(0.4f, obj->getScale());
            saw.gx = gx;
            saw.gy = gy;
            saw.objectID = id;
            info.saws.push_back(saw);
            expandBounds(x, y);
        } else if (obj->m_objectType == GameObjectType::Solid) {
            info.occupiedBlocks.insert({gx, gy});
            info.blockCenters[{gx, gy}] = ccp(x, y);
            info.originalBlockID[{gx, gy}] = id;
            expandBounds(x, y);
        } else if (obj->m_objectType == GameObjectType::Hazard || isKnownSpikeID(id)) {
            SpikeInfo sp;
            sp.pos = ccp(x, y);
            sp.rotation = obj->getRotation();
            sp.scale = std::max(0.5f, obj->getScale());
            sp.gx = gx;
            sp.gy = gy;
            info.spikes.push_back(sp);
            expandBounds(x, y);
        }
    }

    std::set<std::pair<int, int>> visited;
    const int dx[4] = {1, -1, 0, 0};
    const int dy[4] = {0, 0, 1, -1};

    for (const auto& cell : info.occupiedBlocks) {
        if (visited.contains(cell)) continue;
        info.islandCount++;
        std::queue<std::pair<int, int>> q;
        q.push(cell);
        visited.insert(cell);

        while (!q.empty()) {
            auto cur = q.front();
            q.pop();
            for (int i = 0; i < 4; ++i) {
                std::pair<int, int> next = {cur.first + dx[i], cur.second + dy[i]};
                if (info.occupiedBlocks.contains(next) && !visited.contains(next)) {
                    visited.insert(next);
                    q.push(next);
                }
            }
        }
    }

    size_t bCount = info.occupiedBlocks.size();
    size_t sCount = info.spikes.size();
    size_t wCount = info.saws.size();

    if (bCount == 0 && wCount > 0) {
        info.archetype = "Saw Field";
        info.suggestedStyle = "Cosmic Space";
    } else if (bCount == 0 && sCount > 0) {
        info.archetype = "Spike Gauntlet";
        info.suggestedStyle = "Neon Glow";
    } else if (bCount > 0 && (sCount > 0 || wCount > 0)) {
        float spanW = info.maxX - info.minX;
        float spanH = info.maxY - info.minY;
        if (wCount > 0) {
            info.archetype = "Saw & Block Rig";
            info.suggestedStyle = "Tech";
        } else if (spanH > spanW * 1.35f) {
            info.archetype = "Hazard Pillar";
            info.suggestedStyle = "Hell";
        } else {
            info.archetype = "Spike Platform";
            info.suggestedStyle = "Tech";
        }
    } else if (bCount > 0) {
        float spanW = info.maxX - info.minX;
        float spanH = info.maxY - info.minY;
        if (info.islandCount > 1) {
            info.archetype = "Multi-Island";
            info.suggestedStyle = "Cosmic Space";
        } else if (spanH > spanW * 1.4f) {
            info.archetype = "Tower / Wall";
            info.suggestedStyle = "Tech";
        } else {
            info.archetype = "Block Structure";
            info.suggestedStyle = "Modern Clean";
        }
    }

    return info;
}

class AutoDecoPopup : public geode::Popup {
protected:
    EditorUI* m_editorUI = nullptr;
    TextInput* m_styleInput = nullptr;
    TextInput* m_customObjsInput = nullptr;

    int m_targetPerPart = 85;
    bool m_copyAllStructure = true;
    bool m_enableGlow = true;
    bool m_moveMode = true;
    bool m_smartDeco = true;

    CCLabelBMFont* m_sizeLabel = nullptr;
    CCLabelBMFont* m_aiStatsLabel = nullptr;
    CCLabelBMFont* m_aiShapeLabel = nullptr;
    CCLabelBMFont* m_moveInfoLabel = nullptr;
    CCDrawNode* m_previewDraw = nullptr;

    StructureAnalysis m_analysis;

    bool init(EditorUI* editorUI) {
        m_editorUI   = editorUI;
        m_enableGlow = Mod::get()->getSettingValue<bool>("enable-glow");
        m_moveMode   = Mod::get()->getSettingValue<bool>("move-mode");
        m_smartDeco  = Mod::get()->getSettingValue<bool>("smart-deco");

        if (!Popup::init(430.f, 322.f)) return false;

        this->setTitle("Smart AI Auto Decorate");
        auto winSize = m_mainLayer->getContentSize();

        refreshAIAnalysis();

        float boxW = 138.f;
        float boxH = 112.f;
        float boxX = 20.f;
        float boxY = winSize.height - 156.f;

        auto* previewBg = CCLayerColor::create({15, 20, 32, 215}, boxW, boxH);
        previewBg->setPosition({boxX, boxY});
        m_mainLayer->addChild(previewBg);

        auto* previewTitle = CCLabelBMFont::create("AI Structure View", "goldFont.fnt");
        previewTitle->setScale(0.35f);
        previewTitle->setPosition({boxX + boxW / 2.f, boxY + boxH - 8.f});
        m_mainLayer->addChild(previewTitle);

        m_previewDraw = CCDrawNode::create();
        m_previewDraw->setPosition({boxX, boxY});
        m_mainLayer->addChild(m_previewDraw, 5);
        renderStructurePreview(boxW, boxH - 16.f);

        float rightCenterX = 290.f;

        m_aiStatsLabel = CCLabelBMFont::create(
            fmt::format("AI: {} Blk, {} Spk, {} Saw ({} Parts)",
                m_analysis.occupiedBlocks.size(),
                m_analysis.spikes.size(),
                m_analysis.saws.size(),
                std::max(1, m_analysis.islandCount)
            ).c_str(),
            "bigFont.fnt"
        );
        m_aiStatsLabel->setScale(0.32f);
        m_aiStatsLabel->setPosition({rightCenterX, winSize.height - 52.f});
        m_mainLayer->addChild(m_aiStatsLabel);

        m_aiShapeLabel = CCLabelBMFont::create(
            fmt::format("Shape: {} | AI: {}", m_analysis.archetype, m_analysis.suggestedStyle).c_str(),
            "goldFont.fnt"
        );
        m_aiShapeLabel->setScale(0.36f);
        m_aiShapeLabel->setPosition({rightCenterX, winSize.height - 68.f});
        m_mainLayer->addChild(m_aiShapeLabel);

        m_styleInput = TextInput::create(238.f, "Style prompt (tech, neon, hell, space, 1.9)");
        m_styleInput->setPosition({rightCenterX, winSize.height - 98.f});
        m_styleInput->setCommonFilter(CommonFilter::Any);
        m_mainLayer->addChild(m_styleInput);

        m_customObjsInput = TextInput::create(238.f, "Custom Obj IDs (e.g. 211,1755,503,1705)");
        m_customObjsInput->setPosition({rightCenterX, winSize.height - 134.f});
        m_customObjsInput->setCommonFilter(CommonFilter::Any);
        m_mainLayer->addChild(m_customObjsInput);

        m_sizeLabel = CCLabelBMFont::create("Quality Mode: Med (85 objs/part)", "goldFont.fnt");
        m_sizeLabel->setScale(0.48f);
        m_sizeLabel->setPosition({winSize.width / 2.f, winSize.height - 174.f});
        m_mainLayer->addChild(m_sizeLabel);

        auto* sizeMenu = CCMenu::create();
        sizeMenu->setPosition({winSize.width / 2.f, winSize.height - 202.f});
        sizeMenu->setLayout(RowLayout::create()->setGap(7.f));

        auto makeSizeBtn = [&](const char* text, int count, const char* sprite) {
            auto* spr = ButtonSprite::create(text, 76, true, "bigFont.fnt", sprite, 24.f, 0.43f);
            auto* btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(AutoDecoPopup::onSelectSize));
            btn->setTag(count);
            sizeMenu->addChild(btn);
        };

        makeSizeBtn("Small (40)", 40, "GJ_button_01.png");
        makeSizeBtn("Med (85)", 85, "GJ_button_02.png");
        makeSizeBtn("Large (120)", 120, "GJ_button_05.png");
        makeSizeBtn("Extra (200)", 200, "GJ_button_03.png");
        sizeMenu->updateLayout();
        m_mainLayer->addChild(sizeMenu);

        auto* toggleMenu = CCMenu::create();
        toggleMenu->setPosition({winSize.width / 2.f, winSize.height - 240.f});

        auto addToggle = [&](float xPos, const char* label, bool initial, SEL_MenuHandler cb) {
            auto* tog = CCMenuItemToggler::createWithStandardSprites(this, cb, 0.56f);
            tog->toggle(initial);
            tog->setPosition({xPos, 0.f});
            toggleMenu->addChild(tog);

            auto* lbl = CCLabelBMFont::create(label, "bigFont.fnt");
            lbl->setScale(0.32f);
            lbl->setAnchorPoint({0.f, 0.5f});
            lbl->setPosition({xPos + 14.f, 0.f});
            toggleMenu->addChild(lbl);
        };

        addToggle(-192.f, "Copy All",   m_copyAllStructure, menu_selector(AutoDecoPopup::onToggleCopy));
        addToggle(-102.f, "Glow",       m_enableGlow,       menu_selector(AutoDecoPopup::onToggleGlow));
        addToggle(-28.f,  "Move Mode",  m_moveMode,         menu_selector(AutoDecoPopup::onToggleMove));
        addToggle(76.f,   "Smart Deco", m_smartDeco,        menu_selector(AutoDecoPopup::onToggleSmart));

        m_mainLayer->addChild(toggleMenu);

        auto moveX  = Mod::get()->getSettingValue<int64_t>("move-offset-x");
        auto moveY  = Mod::get()->getSettingValue<int64_t>("move-offset-y");
        auto moveMs = Mod::get()->getSettingValue<int64_t>("move-duration-ms");
        m_moveInfoLabel = CCLabelBMFont::create(
            fmt::format("Move Trigger: dX={} dY={} ({:.2f}s) | Edit in Mod Settings",
                moveX, moveY, static_cast<float>(moveMs) / 1000.f).c_str(),
            "bigFont.fnt"
        );
        m_moveInfoLabel->setScale(0.28f);
        m_moveInfoLabel->setOpacity(190);
        m_moveInfoLabel->setPosition({winSize.width / 2.f, winSize.height - 263.f});
        m_mainLayer->addChild(m_moveInfoLabel);

        auto* genMenu = CCMenu::create();
        genMenu->setPosition({winSize.width / 2.f, 30.f});
        auto* genSpr = ButtonSprite::create("Decorate!", "goldFont.fnt", "GJ_button_01.png", 0.85f);
        auto* genBtn = CCMenuItemSpriteExtra::create(genSpr, this, menu_selector(AutoDecoPopup::onGenerate));
        genMenu->addChild(genBtn);
        m_mainLayer->addChild(genMenu);

        return true;
    }

    void refreshAIAnalysis() {
        if (!m_editorUI || !m_editorUI->m_editorLayer) return;
        auto* src = m_editorUI->getSelectedObjects();
        if (!src || src->count() == 0) {
            src = m_editorUI->m_editorLayer->m_objects;
        }
        m_analysis = analyzeObjects(src);
    }

    void renderStructurePreview(float areaW, float areaH) {
        if (!m_previewDraw) return;
        m_previewDraw->clear();

        if (!m_analysis.hasBounds) return;

        float spanW = std::max(30.f, m_analysis.maxX - m_analysis.minX + 30.f);
        float spanH = std::max(30.f, m_analysis.maxY - m_analysis.minY + 30.f);

        float pad = 10.f;
        float scale = std::min((areaW - pad * 2.f) / spanW, (areaH - pad * 2.f) / spanH);
        scale = std::clamp(scale, 0.04f, 0.45f);

        float drawW = spanW * scale;
        float drawH = spanH * scale;
        float offsetX = (areaW - drawW) / 2.f;
        float offsetY = (areaH - drawH) / 2.f;
        float tile = std::max(2.5f, 30.f * scale);

        ccColor4F blockFill   = {0.15f, 0.85f, 1.0f, 0.85f};
        ccColor4F blockBorder = {0.85f, 0.98f, 1.0f, 1.0f};
        ccColor4F spikeFill   = {1.0f, 0.25f, 0.35f, 0.95f};
        ccColor4F spikeBorder = {1.0f, 0.85f, 0.4f, 1.0f};
        ccColor4F sawFill     = {0.95f, 0.45f, 1.0f, 0.85f};
        ccColor4F sawBorder   = {1.0f, 0.90f, 0.3f, 1.0f};

        for (const auto& [cell, pos] : m_analysis.blockCenters) {
            float cx = offsetX + (pos.x - m_analysis.minX + 15.f) * scale;
            float cy = offsetY + (pos.y - m_analysis.minY + 15.f) * scale;
            float h = tile * 0.46f;

            CCPoint rect[4] = {
                ccp(cx - h, cy - h),
                ccp(cx + h, cy - h),
                ccp(cx + h, cy + h),
                ccp(cx - h, cy + h)
            };
            m_previewDraw->drawPolygon(rect, 4, blockFill, 0.6f, blockBorder);
        }

        for (const auto& sp : m_analysis.spikes) {
            float cx = offsetX + (sp.pos.x - m_analysis.minX + 15.f) * scale;
            float cy = offsetY + (sp.pos.y - m_analysis.minY + 15.f) * scale;
            float h = tile * 0.48f;

            CCPoint tri[3] = {
                ccp(cx - h, cy - h),
                ccp(cx + h, cy - h),
                ccp(cx,     cy + h)
            };
            m_previewDraw->drawPolygon(tri, 3, spikeFill, 0.6f, spikeBorder);
        }

        for (const auto& saw : m_analysis.saws) {
            float cx = offsetX + (saw.pos.x - m_analysis.minX + 15.f) * scale;
            float cy = offsetY + (saw.pos.y - m_analysis.minY + 15.f) * scale;
            float r = tile * 0.65f * saw.scale;

            CCPoint oct[8];
            for (int i = 0; i < 8; ++i) {
                float a = i * 3.14159265f / 4.f;
                oct[i] = ccp(cx + std::cos(a) * r, cy + std::sin(a) * r);
            }
            m_previewDraw->drawPolygon(oct, 8, sawFill, 0.7f, sawBorder);
        }
    }

    void onSelectSize(CCObject* sender) {
        m_targetPerPart = sender->getTag();
        const char* name = "Med";
        if (m_targetPerPart == 40) name = "Small";
        else if (m_targetPerPart == 85) name = "Med";
        else if (m_targetPerPart == 120) name = "Large";
        else if (m_targetPerPart == 200) name = "Extra";

        m_sizeLabel->setString(fmt::format("Quality Mode: {} ({} objs/part)", name, m_targetPerPart).c_str());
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

    void onToggleMove(CCObject* sender) {
        auto* toggle = static_cast<CCMenuItemToggler*>(sender);
        m_moveMode = !toggle->isToggled();
        Mod::get()->setSettingValue<bool>("move-mode", m_moveMode);
    }

    void onToggleSmart(CCObject* sender) {
        auto* toggle = static_cast<CCMenuItemToggler*>(sender);
        m_smartDeco = !toggle->isToggled();
        Mod::get()->setSettingValue<bool>("smart-deco", m_smartDeco);
    }

    void onGenerate(CCObject*) {
        if (!m_editorUI || !m_editorUI->m_editorLayer) return;

        auto* editorLayer = m_editorUI->m_editorLayer;
        auto* sourceObjects = m_editorUI->getSelectedObjects();

        bool usingWholeLevel = false;
        if ((!sourceObjects || sourceObjects->count() == 0) && m_copyAllStructure) {
            sourceObjects = editorLayer->m_objects;
            usingWholeLevel = true;
        }

        if (!sourceObjects || sourceObjects->count() == 0) {
            FLAlertLayer::create("Auto Decorate", "No blocks, spikes, or saws found to decorate!", "OK")->show();
            return;
        }

        StructureAnalysis data = analyzeObjects(sourceObjects);
        if (data.occupiedBlocks.empty() && data.spikes.empty() && data.saws.empty()) {
            FLAlertLayer::create("Auto Decorate", "No solid blocks, spikes, or saws found in selection.", "OK")->show();
            return;
        }

        auto baseColor      = Mod::get()->getSettingValue<int64_t>("base-color-channel");
        auto detailColor    = Mod::get()->getSettingValue<int64_t>("detail-color-channel");
        auto glowColor      = Mod::get()->getSettingValue<int64_t>("glow-color-channel");
        auto glowLayers     = Mod::get()->getSettingValue<int64_t>("glow-layers");

        int nextGroupID     = static_cast<int>(Mod::get()->getSettingValue<int64_t>("move-start-group"));
        float moveOffsetX   = static_cast<float>(Mod::get()->getSettingValue<int64_t>("move-offset-x"));
        float moveOffsetY   = static_cast<float>(Mod::get()->getSettingValue<int64_t>("move-offset-y"));
        float moveDuration  = static_cast<float>(Mod::get()->getSettingValue<int64_t>("move-duration-ms")) / 1000.f;
        int moveEasing      = static_cast<int>(Mod::get()->getSettingValue<int64_t>("move-easing"));
        float moveLeadDist  = static_cast<float>(Mod::get()->getSettingValue<int64_t>("move-lead-blocks")) * 30.f;

        DecoStyle style = parseStylePrompt(m_styleInput->getString(), data.suggestedStyle);

        auto customIDs = parseCustomObjectIDs(m_customObjsInput->getString());
        if (!customIDs.empty()) {
            style.name = "Custom IDs";
            if (customIDs.size() >= 1) style.baseObj = customIDs[0];
            if (customIDs.size() >= 2) {
                style.innerObj = customIDs[1];
                style.edgeTrimObj = customIDs[1];
            }
            if (customIDs.size() >= 3) {
                style.glowObj = customIDs[2];
                style.radialGlowObj = customIDs[2];
            }
            if (customIDs.size() >= 4) {
                style.sawRingObj = customIDs[3];
            }
        }

        bool useGlow = m_enableGlow || style.forceGlow;

        std::set<std::pair<int, int>> visited;
        struct DecoPart {
            std::vector<std::pair<int, int>> blocks;
            std::vector<SpikeInfo> spikes;
            std::vector<SawInfo> saws;
        };
        std::vector<DecoPart> parts;

        const int dx[4] = {1, -1, 0, 0};
        const int dy[4] = {0, 0, 1, -1};

        for (const auto& cell : data.occupiedBlocks) {
            if (visited.contains(cell)) continue;
            DecoPart dp;
            std::queue<std::pair<int, int>> q;
            q.push(cell);
            visited.insert(cell);

            while (!q.empty()) {
                auto cur = q.front();
                q.pop();
                dp.blocks.push_back(cur);

                for (int i = 0; i < 4; ++i) {
                    std::pair<int, int> next = {cur.first + dx[i], cur.second + dy[i]};
                    if (data.occupiedBlocks.contains(next) && !visited.contains(next)) {
                        visited.insert(next);
                        q.push(next);
                    }
                }
            }
            parts.push_back(std::move(dp));
        }

        DecoPart standaloneHazards;
        for (const auto& sp : data.spikes) {
            bool attached = false;
            for (auto& dp : parts) {
                for (const auto& [bx, by] : dp.blocks) {
                    if (std::abs(bx - sp.gx) <= 1 && std::abs(by - sp.gy) <= 1) {
                        dp.spikes.push_back(sp);
                        attached = true;
                        break;
                    }
                }
                if (attached) break;
            }
            if (!attached) standaloneHazards.spikes.push_back(sp);
        }

        for (const auto& saw : data.saws) {
            bool attached = false;
            for (auto& dp : parts) {
                for (const auto& [bx, by] : dp.blocks) {
                    if (std::abs(bx - saw.gx) <= 2 && std::abs(by - saw.gy) <= 2) {
                        dp.saws.push_back(saw);
                        attached = true;
                        break;
                    }
                }
                if (attached) break;
            }
            if (!attached) standaloneHazards.saws.push_back(saw);
        }

        if (!standaloneHazards.spikes.empty() || !standaloneHazards.saws.empty()) {
            parts.push_back(std::move(standaloneHazards));
        }

        std::string objString;
        int totalCreated = 0;

        for (const auto& part : parts) {
            int partCount = 0;
            int partGroup = m_moveMode ? nextGroupID++ : 0;

            float partMinX = 1e9f, partAvgY = 0.f;
            int coordSamples = 0;
            for (const auto& [gx, gy] : part.blocks) {
                CCPoint p = data.blockCenters[{gx, gy}];
                partMinX = std::min(partMinX, p.x);
                partAvgY += p.y;
                coordSamples++;
            }
            for (const auto& sp : part.spikes) {
                partMinX = std::min(partMinX, sp.pos.x);
                partAvgY += sp.pos.y;
                coordSamples++;
            }
            for (const auto& saw : part.saws) {
                partMinX = std::min(partMinX, saw.pos.x);
                partAvgY += saw.pos.y;
                coordSamples++;
            }
            if (coordSamples > 0) partAvgY /= static_cast<float>(coordSamples);

            float spawnShiftX = m_moveMode ? -moveOffsetX : 0.f;
            float spawnShiftY = m_moveMode ? -moveOffsetY : 0.f;

            auto tryAppend = [&](int id, float x, float y, float rot, int64_t color, int zLayer, int zOrder, float scale = 1.f) {
                if (partCount >= m_targetPerPart) return false;
                if (m_moveMode && partGroup > 0) {
                    objString += fmt::format(
                        "1,{},2,{:.2f},3,{:.2f},6,{:.1f},21,{},24,{},25,{},32,{:.2f},57,{};",
                        id, x + spawnShiftX, y + spawnShiftY, rot, color, zLayer, zOrder, scale, partGroup
                    );
                } else {
                    objString += fmt::format(
                        "1,{},2,{:.2f},3,{:.2f},6,{:.1f},21,{},24,{},25,{},32,{:.2f};",
                        id, x, y, rot, color, zLayer, zOrder, scale
                    );
                }
                partCount++;
                totalCreated++;
                return true;
            };

            if (m_copyAllStructure && !usingWholeLevel) {
                for (const auto& [gx, gy] : part.blocks) {
                    CCPoint pos = data.blockCenters[{gx, gy}];
                    tryAppend(data.originalBlockID[{gx, gy}], pos.x, pos.y, 0.f, detailColor, 0, 2);
                }
            }

            for (const auto& [gx, gy] : part.blocks) {
                CCPoint pos = data.blockCenters[{gx, gy}];
                tryAppend(style.baseObj, pos.x, pos.y, 0.f, baseColor, -3, -2);
            }

            if (useGlow) {
                for (int layer = 0; layer < glowLayers; ++layer) {
                    for (const auto& [gx, gy] : part.blocks) {
                        CCPoint pos = data.blockCenters[{gx, gy}];
                        if (!data.occupiedBlocks.contains({gx, gy + 1}))
                            tryAppend(style.glowObj, pos.x, pos.y + 15.f, 0.f, glowColor, 1, 5 + layer);
                        if (!data.occupiedBlocks.contains({gx + 1, gy}))
                            tryAppend(style.glowObj, pos.x + 15.f, pos.y, 90.f, glowColor, 1, 5 + layer);
                        if (!data.occupiedBlocks.contains({gx, gy - 1}))
                            tryAppend(style.glowObj, pos.x, pos.y - 15.f, 180.f, glowColor, 1, 5 + layer);
                        if (!data.occupiedBlocks.contains({gx - 1, gy}))
                            tryAppend(style.glowObj, pos.x - 15.f, pos.y, 270.f, glowColor, 1, 5 + layer);
                    }
                }
            }

            for (const auto& sp : part.spikes) {
                float rad = sp.rotation * 3.14159265f / 180.f;
                float upX = std::sin(rad);
                float upY = std::cos(rad);

                tryAppend(
                    style.spikeBaseObj,
                    sp.pos.x - upX * 11.f * sp.scale,
                    sp.pos.y - upY * 11.f * sp.scale,
                    sp.rotation,
                    detailColor,
                    0,
                    4,
                    0.72f * sp.scale
                );

                if (useGlow) {
                    tryAppend(
                        style.spikeCoreObj,
                        sp.pos.x - upX * 2.f * sp.scale,
                        sp.pos.y - upY * 2.f * sp.scale,
                        sp.rotation,
                        glowColor,
                        1,
                        6,
                        0.68f * sp.scale
                    );
                }
            }

            for (const auto& saw : part.saws) {
                tryAppend(
                    style.sawRingObj,
                    saw.pos.x,
                    saw.pos.y,
                    saw.rotation,
                    detailColor,
                    -1,
                    2,
                    0.85f * saw.scale
                );
                tryAppend(
                    style.sawHubObj,
                    saw.pos.x,
                    saw.pos.y,
                    saw.rotation + 45.f,
                    glowColor,
                    1,
                    6,
                    0.58f * saw.scale
                );
                if (useGlow) {
                    tryAppend(
                        style.radialGlowObj,
                        saw.pos.x,
                        saw.pos.y,
                        0.f,
                        glowColor,
                        -2,
                        1,
                        1.35f * saw.scale
                    );
                }
            }

            if (m_smartDeco) {
                for (const auto& [gx, gy] : part.blocks) {
                    CCPoint pos = data.blockCenters[{gx, gy}];
                    bool n  = data.occupiedBlocks.contains({gx, gy + 1});
                    bool s  = data.occupiedBlocks.contains({gx, gy - 1});
                    bool e  = data.occupiedBlocks.contains({gx + 1, gy});
                    bool w  = data.occupiedBlocks.contains({gx - 1, gy});
                    bool ne = data.occupiedBlocks.contains({gx + 1, gy + 1});
                    bool nw = data.occupiedBlocks.contains({gx - 1, gy + 1});
                    bool se = data.occupiedBlocks.contains({gx + 1, gy - 1});
                    bool sw = data.occupiedBlocks.contains({gx - 1, gy - 1});

                    int openSides = (!n ? 1 : 0) + (!s ? 1 : 0) + (!e ? 1 : 0) + (!w ? 1 : 0);

                    if (openSides == 4) {
                        tryAppend(style.cornerObj, pos.x, pos.y, 0.f, detailColor, 0, 4, 0.92f);
                        if (useGlow) {
                            tryAppend(style.radialGlowObj, pos.x, pos.y, 0.f, glowColor, 1, 5, 0.90f);
                        }
                    } else if (!n && !w) {
                        tryAppend(style.cornerObj, pos.x, pos.y, 0.f, detailColor, 0, 4, 0.88f);
                    } else if (!n && !e) {
                        tryAppend(style.cornerObj, pos.x, pos.y, 90.f, detailColor, 0, 4, 0.88f);
                    } else if (!s && !e) {
                        tryAppend(style.cornerObj, pos.x, pos.y, 180.f, detailColor, 0, 4, 0.88f);
                    } else if (!s && !w) {
                        tryAppend(style.cornerObj, pos.x, pos.y, 270.f, detailColor, 0, 4, 0.88f);
                    } else if (openSides >= 1) {
                        float edgeRot = !n ? 0.f : (!e ? 90.f : (!s ? 180.f : 270.f));
                        tryAppend(style.edgeTrimObj, pos.x, pos.y, edgeRot, detailColor, -1, 2, 0.85f);
                    } else {
                        if (!ne || !nw || !se || !sw) {
                            float innerRot = !nw ? 0.f : (!ne ? 90.f : (!se ? 180.f : 270.f));
                            tryAppend(style.secondaryObj, pos.x, pos.y, innerRot, detailColor, -1, 2, 0.78f);
                        } else {
                            tryAppend(style.innerObj, pos.x, pos.y, 0.f, detailColor, -1, 1, 0.82f);
                        }
                    }
                }

                for (const auto& sp : part.spikes) {
                    if (data.occupiedBlocks.contains({sp.gx, sp.gy - 1})) {
                        tryAppend(style.edgeTrimObj, sp.pos.x, sp.pos.y - 15.f, 0.f, detailColor, 0, 3, 0.65f);
                    }
                }
                for (const auto& saw : part.saws) {
                    for (int ox = -1; ox <= 1; ++ox) {
                        for (int oy = -1; oy <= 1; ++oy) {
                            if (data.occupiedBlocks.contains({saw.gx + ox, saw.gy + oy})) {
                                CCPoint blk = data.blockCenters[{saw.gx + ox, saw.gy + oy}];
                                tryAppend(style.secondaryObj, (saw.pos.x + blk.x) * 0.5f, (saw.pos.y + blk.y) * 0.5f, 45.f, detailColor, -2, 0, 0.65f);
                                ox = 2; break;
                            }
                        }
                    }
                }
            } else {
                for (const auto& [gx, gy] : part.blocks) {
                    CCPoint pos = data.blockCenters[{gx, gy}];
                    tryAppend(style.innerObj, pos.x, pos.y, 0.f, detailColor, -1, 1);
                }
            }

            int pass = 0;
            while (partCount < m_targetPerPart && pass < 5) {
                int before = partCount;

                if (pass == 0) {
                    for (const auto& [gx, gy] : part.blocks) {
                        if (partCount >= m_targetPerPart) break;
                        CCPoint pos = data.blockCenters[{gx, gy}];
                        tryAppend(style.innerObj, pos.x, pos.y, 90.f * ((gx + gy) % 4), detailColor, -1, 2, 0.78f);
                    }
                } else if (pass == 1) {
                    for (const auto& sp : part.spikes) {
                        if (partCount >= m_targetPerPart) break;
                        if (useGlow) {
                            tryAppend(style.radialGlowObj, sp.pos.x, sp.pos.y, sp.rotation, glowColor, -1, 3, 0.85f * sp.scale);
                        }
                    }
                    for (const auto& saw : part.saws) {
                        if (partCount >= m_targetPerPart) break;
                        tryAppend(style.bgGearObj, saw.pos.x, saw.pos.y, saw.rotation + 22.5f, detailColor, -2, -1, 1.15f * saw.scale);
                    }
                } else if (pass == 2) {
                    for (const auto& [gx, gy] : part.blocks) {
                        if (partCount >= m_targetPerPart) break;
                        CCPoint pos = data.blockCenters[{gx, gy}];
                        if (!data.occupiedBlocks.contains({gx, gy + 1}) && ((gx + gy) % 2 == 0)) {
                            tryAppend(style.airObj, pos.x, pos.y + 30.f, 0.f, glowColor, -2, -1, 0.72f);
                        } else if (!data.occupiedBlocks.contains({gx, gy - 1}) && ((gx + gy) % 2 != 0)) {
                            tryAppend(style.airObj, pos.x, pos.y - 30.f, 180.f, detailColor, -2, -1, 0.65f);
                        }
                    }
                } else if (pass == 3) {
                    for (size_t i = 0; i < part.blocks.size(); i += 2) {
                        if (partCount >= m_targetPerPart) break;
                        CCPoint pos = data.blockCenters[part.blocks[i]];
                        tryAppend(style.bgGearObj, pos.x, pos.y, 45.f * (i % 4), baseColor, -3, -4, 1.15f);
                    }
                } else if (pass == 4 && useGlow) {
                    for (const auto& [gx, gy] : part.blocks) {
                        if (partCount >= m_targetPerPart) break;
                        CCPoint pos = data.blockCenters[{gx, gy}];
                        tryAppend(style.radialGlowObj, pos.x, pos.y, 0.f, glowColor, -3, -3, 1.35f);
                    }
                }

                if (partCount == before) break;
                pass++;
            }

            if (m_moveMode && partGroup > 0 && coordSamples > 0) {
                float triggerX = std::max(30.f, partMinX - moveLeadDist);
                float triggerY = partAvgY + 60.f;
                objString += fmt::format(
                    "1,901,2,{:.2f},3,{:.2f},51,{},28,{:.2f},29,{:.2f},10,{:.2f},30,{};",
                    triggerX, triggerY, partGroup, moveOffsetX, moveOffsetY, moveDuration, moveEasing
                );
                totalCreated++;
            }
        }

        if (!objString.empty()) {
            editorLayer->createObjectsFromString(objString, true, true);
            Notification::create(
                fmt::format("{} Deco: {} part(s), {} objs{}{}",
                    style.name,
                    parts.size(),
                    totalCreated,
                    m_smartDeco ? " [Smart]" : "",
                    m_moveMode ? " [Move]" : ""),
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
