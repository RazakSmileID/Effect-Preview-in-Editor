#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <algorithm>
#include <cmath>

using namespace geode::prelude;

// Effect Preview v0.4.0 - manual, selected-object preview.
// This version intentionally previews only effects that GD has already
// created for the selected GameObject. It does not alter the object's
// saved Extra / No Particle setting.

class $modify(EffectPreviewUI, EditorUI) {
    struct Fields {
        CCMenuItemSpriteExtra* m_button = nullptr;
        CCPoint m_offset = {0.f, 0.f};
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

        const float pitchX = m_pasteBtn->getPositionX() - m_copyBtn->getPositionX();
        const float pitchY = m_copyBtn->getPositionY() - m_editSpecialBtn->getPositionY();
        const CCPoint pos = {
            m_copyBtn->getPositionX() - pitchX,
            m_editSpecialBtn->getPositionY() - pitchY
        };

        auto label = CCLabelBMFont::create("Effect\nPreview", "bigFont.fnt");
        if (!label) return;
        label->setAlignment(kCCTextAlignmentCenter);
        label->setScale(0.22f);

        auto sprite = EditorButtonSprite::create(
            label, EditorBaseColor::Green, EditorBaseSize::Normal
        );
        if (!sprite) return;

        const float target = m_copyBtn->getScaledContentSize().width;
        if (target > 0.f && sprite->getContentSize().width > 0.f) {
            sprite->setScale(target / sprite->getContentSize().width);
        }

        auto button = CCMenuItemSpriteExtra::create(
            sprite, this, menu_selector(EffectPreviewUI::onPreview)
        );
        if (!button) return;
        button->setID("effect-preview-button"_spr);

        auto menu = CCMenu::create();
        if (!menu) return;
        menu->setPosition({0.f, 0.f});
        menu->addChild(button);
        this->addChild(menu, 100);

        m_fields->m_button = button;
        m_fields->m_offset = pos - m_copyBtn->getPosition();
        m_fields->m_copyBaseScale = m_copyBtn->getScale();

        this->schedule(schedule_selector(EffectPreviewUI::syncPreviewButton));
        this->syncPreviewButton(0.f);
    }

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
            Notification::create("Select one object first", NotificationIcon::Warning)->show();
            return;
        }
        if (selected->count() != 1) {
            Notification::create("Select only one object for manual preview", NotificationIcon::Warning)->show();
            return;
        }

        auto obj = static_cast<GameObject*>(selected->objectAtIndex(0));
        if (!obj) {
            Notification::create("Selected object is invalid", NotificationIcon::Warning)->show();
            return;
        }

        this->previewObject(obj);
    }

    void previewObject(GameObject* obj) {
        if (!m_editorLayer || !m_editorLayer->m_objectLayer) return;

        log::info(
            "[EffectPreview] id={} type={} noParticles={} hasParticles={} particle={} particleString='{}'",
            obj->m_objectID,
            static_cast<int>(obj->m_objectType),
            obj->m_hasNoParticles,
            obj->m_hasParticles,
            obj->m_particle != nullptr,
            obj->m_particleString
        );

        // GD's native shine effect, used by interactive objects such as orbs/pads.
        obj->playShineEffect();

        // Replay the native particle system only when GD has already instantiated it.
        // Do not temporarily clear m_hasNoParticles: doing so here would not recreate
        // the original particle definition and could change the object's editor state.
        if (auto particle = obj->m_particle) {
            if (particle->getParent() != m_editorLayer->m_objectLayer) {
                if (particle->getParent()) particle->removeFromParentAndCleanup(false);
                m_editorLayer->m_objectLayer->addChild(particle, 200);
            }
            particle->setPosition(obj->getPosition() + obj->m_particleOffset);
            particle->setVisible(true);
            particle->resetSystem();
            Notification::create("Native particle previewed", NotificationIcon::Success)->show();
            return;
        }

        if (obj->m_hasNoParticles) {
            Notification::create(
                "No Particle is enabled; this object has no cached particle to replay yet",
                NotificationIcon::Warning
            )->show();
        } else {
            Notification::create(
                "Shine preview played. GD has no cached particle for this object",
                NotificationIcon::Info
            )->show();
        }
    }
};
