#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <algorithm>
#include <cmath>
#include <cstring>

using namespace geode::prelude;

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
        auto selected = this->getSelectedObjects();
        if (!selected || selected->count() == 0) {
            Notification::create("Select a pad, orb or portal first", NotificationIcon::Warning)->show();
            return;
        }

        int count = 0;
        std::string summary;
        for (auto obj : CCArrayExt<GameObject*>(selected)) {
            count++;
            this->previewObject(obj);

            if (count <= 4) {
                if (!summary.empty()) summary += " | ";
                summary += fmt::format(
                    "id{} P:{} S:{}",
                    obj->m_objectID,
                    obj->m_particle ? "ada" : "tidak",
                    obj->m_hasParticles ? "ya" : "tidak"
                );
            }
        }

        Notification::create(
            fmt::format("{} objek -> {}", count, summary),
            NotificationIcon::Success
        )->show();
    }

    void previewObject(GameObject* obj) {
        // catat data objek ke log Geode, untuk membantu menyempurnakan mod ini
        log::info(
            "[EffectPreview] id={} type={} hasParticles={} particle={} particleString='{}' children={}",
            obj->m_objectID,
            static_cast<int>(obj->m_objectType),
            obj->m_hasParticles,
            obj->m_particle != nullptr,
            obj->m_particleString,
            obj->getChildrenCount()
        );

        // 1) efek kilau bawaan GD (dipakai pad dan orb)
        obj->playShineEffect();

        // 2) partikel BAWAAN GD milik objek, kalau sudah dibuat GD
        if (auto particle = obj->m_particle) {
            if (!particle->getParent()) {
                m_editorLayer->m_objectLayer->addChild(particle, 200);
            }
            particle->setPosition(obj->getPosition());
            particle->setVisible(true);
            particle->resetSystem();
        }
    }
};
