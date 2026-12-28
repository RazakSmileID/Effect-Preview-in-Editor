#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <algorithm>
#include <cmath>
#include <unordered_set>

using namespace geode::prelude;

namespace {
    // pad, orb, dan portal (ID objek)
    bool isEffectID(int id) {
        switch (id) {
            // pad
            case 35: case 67: case 140: case 1332: case 3005:
            // orb
            case 36: case 84: case 141: case 1022: case 1330: case 1333:
            case 1704: case 1751: case 3004:
            // portal
            case 10: case 11: case 12: case 13: case 45: case 46: case 47:
            case 99: case 101: case 111: case 200: case 201: case 202: case 203:
            case 286: case 287: case 660: case 745: case 747: case 1331:
            case 1334: case 1933:
                return true;
            default:
                return false;
        }
    }

    bool wantsPreview(GameObject* obj) {
        return isEffectID(obj->m_objectID) || obj->m_hasParticles;
    }
}

class $modify(EffectPreviewLayer, LevelEditorLayer) {
    struct Fields {
        std::unordered_set<GameObject*> m_done;
        float m_shineTimer = 0.f;
        int m_lastApplied = 0;
        int m_lastWithParticle = 0;
    };

    bool init(GJGameLevel* level, bool noUI) {
        if (!LevelEditorLayer::init(level, noUI)) return false;

        this->schedule(schedule_selector(EffectPreviewLayer::scanEffects), 0.5f);
        this->schedule(schedule_selector(EffectPreviewLayer::tickShine));
        return true;
    }

    // menyalakan efek bawaan GD untuk satu objek
    void applyEffects(GameObject* obj) {
        auto f = m_fields.self();
        auto mod = Mod::get();

        if (obj->m_particle) f->m_lastWithParticle++;

        log::info(
            "[EffectPreview] id={} type={} hasParticles={} particle={} particleString='{}' children={}",
            obj->m_objectID,
            static_cast<int>(obj->m_objectType),
            obj->m_hasParticles,
            obj->m_particle != nullptr,
            obj->m_particleString,
            obj->getChildrenCount()
        );

        // cara 1: partikel bawaan milik objek
        if (mod->getSettingValue<bool>("use-particles")) {
            if (auto particle = obj->m_particle) {
                if (!particle->getParent()) {
                    m_objectLayer->addChild(particle, 50);
                }
                particle->setPosition(obj->getPosition());
                particle->setVisible(true);
                particle->resetSystem();
            }
        }

        // cara 2: "aktifkan" objek seperti yang dilakukan GD saat gameplay
        if (mod->getSettingValue<bool>("use-activate")) {
            obj->activateObject();
        }
    }

    // proses semua pad, orb, dan portal yang belum diproses; kembalikan jumlahnya
    int scanNow() {
        auto f = m_fields.self();
        if (!Mod::get()->getSettingValue<bool>("auto-preview")) return 0;
        if (m_playbackMode == PlaybackMode::Playing) return 0;

        std::unordered_set<GameObject*> current;
        int applied = 0;

        for (auto obj : CCArrayExt<GameObject*>(m_objects)) {
            if (!obj->getParent() || !wantsPreview(obj)) continue;
            current.insert(obj);

            if (f->m_done.contains(obj)) continue;
            f->m_done.insert(obj);

            this->applyEffects(obj);
            applied++;
        }

        // buang objek yang sudah dihapus dari daftar
        for (auto it = f->m_done.begin(); it != f->m_done.end();) {
            if (!current.contains(*it)) it = f->m_done.erase(it);
            else ++it;
        }

        f->m_lastApplied = applied;
        return applied;
    }

    void scanEffects(float) {
        this->scanNow();
    }

    // cara 3: kilau bawaan GD diputar berulang supaya terlihat "hidup"
    void tickShine(float dt) {
        auto f = m_fields.self();
        const float interval = static_cast<float>(Mod::get()->getSettingValue<double>("shine-interval"));
        if (interval <= 0.f) return;

        f->m_shineTimer += dt;
        if (f->m_shineTimer < interval) return;
        f->m_shineTimer = 0.f;

        if (!Mod::get()->getSettingValue<bool>("auto-preview")) return;
        if (m_playbackMode == PlaybackMode::Playing) return;

        for (auto obj : CCArrayExt<GameObject*>(m_objects)) {
            if (!obj->getParent() || !obj->isVisible() || !wantsPreview(obj)) continue;
            obj->playShineEffect();
        }
    }

    // proses ulang semua objek dari awal (dipakai tombol Effect Preview)
    int reapplyAll() {
        m_fields->m_done.clear();
        m_fields->m_lastWithParticle = 0;
        return this->scanNow();
    }
};

class $modify(EffectPreviewUI, EditorUI) {
    struct Fields {
        CCMenuItemSpriteExtra* m_button = nullptr;
        CCPoint m_offset = {0.f, 0.f};   // posisi tombol relatif terhadap tombol Copy
        float m_copyBaseScale = 1.f;
        float m_lastScale = -1.f;
    };

    bool init(LevelEditorLayer* lel) {
        if (!EditorUI::init(lel)) return false;
        this->setupPreviewButton();
        return true;
    }

    void setupPreviewButton() {
        if (!m_copyBtn || !m_pasteBtn || !m_editSpecialBtn) return;
        if (!m_copyBtn->getParent()) return;

        // satu kolom di kiri tombol Copy, dua baris di bawah Edit Extras
        // (baris pertama di bawahnya dipakai mod Object Aligner)
        const float pitchX = m_pasteBtn->getPositionX() - m_copyBtn->getPositionX();
        const float pitchY = m_copyBtn->getPositionY() - m_editSpecialBtn->getPositionY();
        const CCPoint pos = {
            m_copyBtn->getPositionX() - pitchX,
            m_editSpecialBtn->getPositionY() - pitchY
        };

        auto label = CCLabelBMFont::create("Effect\nPreview", "bigFont.fnt");
        label->setAlignment(kCCTextAlignmentCenter);
        label->setScale(0.22f);

        auto sprite = EditorButtonSprite::create(
            label, EditorBaseColor::Green, EditorBaseSize::Normal
        );

        const float target = m_copyBtn->getScaledContentSize().width;
        if (target > 0.f && sprite->getContentSize().width > 0.f) {
            sprite->setScale(target / sprite->getContentSize().width);
        }

        auto button = CCMenuItemSpriteExtra::create(
            sprite, this, menu_selector(EffectPreviewUI::onPreview)
        );
        button->setID("effect-preview-button"_spr);

        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        menu->addChild(button);
        this->addChild(menu, 100);

        m_fields->m_button = button;
        m_fields->m_offset = pos - m_copyBtn->getPosition();
        m_fields->m_copyBaseScale = m_copyBtn->getScale();

        this->schedule(schedule_selector(EffectPreviewUI::syncPreviewButton));
        this->syncPreviewButton(0.f);
    }

    // tombol ikut tampil/hilang/bergeser bersama tombol Copy
    void syncPreviewButton(float) {
        auto button = m_fields->m_button;
        if (!button || !m_copyBtn) return;

        auto parent = m_copyBtn->getParent();

        bool visible = parent != nullptr;
        for (CCNode* node = m_copyBtn; node && visible; node = node->getParent()) {
            if (!node->isVisible()) visible = false;
        }
        button->setVisible(visible);
        if (!visible) return;

        const float base = m_fields->m_copyBaseScale;
        const float rawRatio = base > 0.f ? m_copyBtn->getScale() / base : 1.f;
        const float ratio = std::min(1.f, rawRatio);

        const CCPoint targetInParent = m_copyBtn->getPosition() + m_fields->m_offset * ratio;
        button->setPosition(this->convertToNodeSpace(parent->convertToWorldSpace(targetInParent)));

        const CCPoint p0 = this->convertToNodeSpace(parent->convertToWorldSpace({0.f, 0.f}));
        const CCPoint p1 = this->convertToNodeSpace(parent->convertToWorldSpace({1.f, 0.f}));
        const float unit = p1.x - p0.x;
        const float newScale = ratio * (unit > 0.f ? unit : 1.f);
        if (std::abs(newScale - m_fields->m_lastScale) > 0.001f) {
            m_fields->m_lastScale = newScale;
            button->setScale(newScale);
        }
    }

    void onPreview(CCObject*) {
        auto layer = reinterpret_cast<EffectPreviewLayer*>(m_editorLayer);
        const int applied = layer->reapplyAll();
        const int withParticle = layer->m_fields->m_lastWithParticle;

        Notification::create(
            fmt::format("Preview diterapkan ke {} objek ({} punya partikel GD)", applied, withParticle),
            NotificationIcon::Success
        )->show();
    }
};
