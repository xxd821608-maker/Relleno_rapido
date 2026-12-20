#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <set>
#include <queue>
#include <utility>

using namespace geode::prelude;

struct FillOption { int id; const char* name; };
static const FillOption OPTIONS[] = {
    {1,   "Bloque"},
    {40,  "Losa"},
    {211, "Deco"},
};
static const int OPTION_COUNT = 3;
static const int MAX_CELLS = 600;
static const float GRID = 30.f;

class $modify(FillUI, EditorUI) {
    struct Fields {
        bool fillOn = false;
        int channel = 1;
        int optionIdx = 0;
        CCMenu* toggleMenu = nullptr;
        CCMenu* panel = nullptr;
        CCLabelBMFont* info = nullptr;
    };

    bool init(LevelEditorLayer* lel) {
        if (!EditorUI::init(lel)) return false;

        auto win = CCDirector::get()->getWinSize();

        auto toggleMenu = CCMenu::create();
        toggleMenu->setPosition({win.width - 45.f, win.height - 110.f});
        auto btnSpr = ButtonSprite::create("Relleno", 60, true, "bigFont.fnt", "GJ_button_01.png", 30.f, 0.5f);
        auto btn = CCMenuItemSpriteExtra::create(btnSpr, this, menu_selector(FillUI::onToggle));
        toggleMenu->addChild(btn);
        this->addChild(toggleMenu, 100);
        m_fields->toggleMenu = toggleMenu;

        auto panel = CCMenu::create();
        panel->setPosition({0, 0});
        panel->setVisible(false);
        this->addChild(panel, 100);
        m_fields->panel = panel;

        float startX = win.width / 2 - 140.f;
        float y = win.height - 60.f;
        for (int ch = 1; ch <= 8; ch++) {
            auto spr = CCSprite::createWithSpriteFrameName("whiteSquare60_001.png");
            spr->setScale(0.45f);
            if (auto cs = lel->m_effectManager->getColorSprite(ch)) {
                spr->setColor(cs->m_color);
            }
            auto lbl = CCLabelBMFont::create(std::to_string(ch).c_str(), "bigFont.fnt");
            lbl->setScale(0.5f);
            lbl->setPosition(spr->getContentSize() / 2);
            spr->addChild(lbl);
            auto item = CCMenuItemSpriteExtra::create(spr, this, menu_selector(FillUI::onChannel));
            item->setTag(ch);
            item->setPosition({startX + (ch - 1) * 35.f, y});
            panel->addChild(item);
        }

        for (int i = 0; i < OPTION_COUNT; i++) {
            auto s = ButtonSprite::create(OPTIONS[i].name, 50, true, "bigFont.fnt", "GJ_button_04.png", 25.f, 0.4f);
            auto item = CCMenuItemSpriteExtra::create(s, this, menu_selector(FillUI::onOption));
            item->setTag(i);
            item->setPosition({win.width / 2 - 70.f + i * 70.f, y - 32.f});
            panel->addChild(item);
        }

        auto info = CCLabelBMFont::create("", "goldFont.fnt");
        info->setScale(0.45f);
        info->setPosition({win.width / 2, y - 58.f});
        this->addChild(info, 100);
        info->setVisible(false);
        m_fields->info = info;

        refreshInfo();
        return true;
    }

    void refreshInfo() {
        auto f = m_fields.self();
        auto txt = fmt::format("Relleno: canal {} | {} | toca un hueco", f->channel, OPTIONS[f->optionIdx].name);
        f->info->setString(txt.c_str());
    }

    void onToggle(CCObject*) {
        auto f = m_fields.self();
        f->fillOn = !f->fillOn;
        f->panel->setVisible(f->fillOn);
        f->info->setVisible(f->fillOn);
        refreshInfo();
        Notification::create(f->fillOn ? "Relleno ACTIVADO" : "Relleno apagado",
            NotificationIcon::Info, 0.8f)->show();
    }

    void onChannel(CCObject* s) {
        m_fields->channel = static_cast<CCNode*>(s)->getTag();
        refreshInfo();
    }

    void onOption(CCObject* s) {
        m_fields->optionIdx = static_cast<CCNode*>(s)->getTag();
        refreshInfo();
    }

    void doFill(CCPoint pos) {
        auto f = m_fields.self();
        auto lel = m_editorLayer;

        std::set<std::pair<int, int>> occupied;
        for (auto obj : CCArrayExt<GameObject*>(lel->m_objects)) {
            occupied.insert({
                (int)floorf(obj->getPositionX() / GRID),
                (int)floorf(obj->getPositionY() / GRID)
            });
        }

        int sx = (int)floorf(pos.x / GRID);
        int sy = (int)floorf(pos.y / GRID);
        if (sy < 0 || sx < 0) return;
        if (occupied.count({sx, sy})) {
            Notification::create("Ahi ya hay un objeto", NotificationIcon::Warning, 0.8f)->show();
            return;
        }

        std::set<std::pair<int, int>> visited;
        std::queue<std::pair<int, int>> q;
        q.push({sx, sy});
        visited.insert({sx, sy});
        bool leaked = false;
        while (!q.empty()) {
            auto [x, y] = q.front(); q.pop();
            if ((int)visited.size() > MAX_CELLS) { leaked = true; break; }
            const int dx[4] = {1, -1, 0, 0};
            const int dy[4] = {0, 0, 1, -1};
            for (int i = 0; i < 4; i++) {
                int nx = x + dx[i], ny = y + dy[i];
                if (nx < 0 || ny < 0 || ny > 200) { leaked = true; continue; }
                if (occupied.count({nx, ny}) || visited.count({nx, ny})) continue;
                visited.insert({nx, ny});
                q.push({nx, ny});
            }
            if (leaked) break;
        }

        if (leaked) {
            Notification::create("El hueco es muy abierto (se escapa). Cierralo primero.",
                NotificationIcon::Warning, 1.2f)->show();
            return;
        }

        for (auto& c : visited) {
            auto obj = lel->createObject(
                OPTIONS[f->optionIdx].id,
                {c.first * GRID + GRID / 2, c.second * GRID + GRID / 2},
                false
            );
            if (obj && obj->m_baseColor) {
                obj->m_baseColor->m_colorID = f->channel;
            }
        }
    }

    bool ccTouchBegan(CCTouch* t, CCEvent* e) {
        if (m_fields->fillOn) {
            auto pos = m_editorLayer->m_objectLayer->convertToNodeSpace(t->getLocation());
            doFill(pos);
            return true;
        }
        return EditorUI::ccTouchBegan(t, e);
    }

    void ccTouchMoved(CCTouch* t, CCEvent* e) {
        if (m_fields->fillOn) return;
        EditorUI::ccTouchMoved(t, e);
    }

    void ccTouchEnded(CCTouch* t, CCEvent* e) {
        if (m_fields->fillOn) return;
        EditorUI::ccTouchEnded(t, e);
    }

    void ccTouchCancelled(CCTouch* t, CCEvent* e) {
        if (m_fields->fillOn) return;
        EditorUI::ccTouchCancelled(t, e);
    }
};
