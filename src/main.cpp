#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <algorithm>
#include <cmath>
#include <cstring>

using namespace geode::prelude;

namespace {
    struct Look {
        ccColor3B color;
        bool stream; // false = ledakan sekali (pad/orb), true = aliran terus (portal)
    };

    // warna dan jenis efek perkiraan berdasarkan ID objek
    Look lookFor(int id) {
        switch (id) {
            // pad
            case 35:   return {{255, 255, 0}, false};     // kuning
            case 140:  return {{255, 90, 255}, false};    // pink
            case 1332: return {{255, 60, 60}, false};     // merah
            case 67:   return {{0, 170, 255}, false};     // biru (gravitasi)
            case 3005: return {{170, 60, 255}, false};    // spider
            // orb
            case 36:   return {{255, 255, 0}, false};
            case 141:  return {{255, 90, 255}, false};
            case 1333: return {{255, 60, 60}, false};
            case 84:   return {{0, 170, 255}, false};
            case 1022: return {{0, 255, 70}, false};      // hijau
            case 1330: return {{120, 120, 160}, false};   // hitam
            case 1704: return {{0, 255, 100}, false};     // dash hijau
            case 1751: return {{255, 90, 255}, false};    // dash pink
            case 3004: return {{170, 60, 255}, false};    // spider
            // portal gravitasi
            case 10:   return {{0, 200, 255}, true};
            case 11:   return {{255, 255, 0}, true};
            // portal mode
            case 12:   return {{0, 255, 100}, true};      // cube
            case 13:   return {{255, 70, 255}, true};     // ship
            case 47:   return {{255, 60, 60}, true};      // ball
            case 111:  return {{255, 160, 0}, true};      // ufo
            case 660:  return {{0, 255, 255}, true};      // wave
            case 745:  return {{220, 220, 220}, true};    // robot
            case 1331: return {{170, 60, 255}, true};     // spider
            case 1933: return {{255, 255, 0}, true};      // swing
            // portal ukuran
            case 99:   return {{0, 255, 100}, true};      // besar
            case 101:  return {{255, 80, 255}, true};     // kecil
            // portal kecepatan
            case 200:  return {{255, 255, 0}, true};
            case 201:  return {{0, 170, 255}, true};
            case 202:  return {{0, 255, 70}, true};
            case 203:  return {{255, 80, 255}, true};
            case 1334: return {{255, 60, 60}, true};
            // teleport, mirror, dual
            case 747:  return {{0, 150, 255}, true};
            case 45:   return {{255, 140, 0}, true};
            case 46:   return {{0, 150, 255}, true};
            case 286:  return {{255, 140, 0}, true};
            case 287:  return {{0, 150, 255}, true};
            default:   return {{0, 255, 255}, false};
        }
    }

    // tekstur kotak putih kecil untuk partikel (dibuat sendiri, tanpa file gambar)
    CCTexture2D* squareTexture() {
        static Ref<CCTexture2D> texture = [] {
            unsigned char data[4 * 4 * 4];
            std::memset(data, 255, sizeof(data));
            auto tex = new CCTexture2D();
            tex->initWithData(data, kCCTexture2DPixelFormat_RGBA8888, 4, 4, CCSize(4.f, 4.f));
            tex->autorelease();
            return Ref<CCTexture2D>(tex);
        }();
        return texture;
    }

    CCParticleSystemQuad* makeParticles(ccColor3B color, bool stream) {
        const int total = stream ? 80 : 40;
        auto p = CCParticleSystemQuad::createWithTotalParticles(total, false);
        if (!p) return nullptr;

        p->setTexture(squareTexture());
        p->setEmitterMode(kCCParticleModeGravity);
        p->setPositionType(kCCPositionTypeFree);
        p->setBlendAdditive(true);
        p->setAutoRemoveOnFinish(true);

        const float r = color.r / 255.f;
        const float g = color.g / 255.f;
        const float b = color.b / 255.f;
        p->setStartColor(ccc4f(r, g, b, 1.f));
        p->setStartColorVar(ccc4f(0.f, 0.f, 0.f, 0.f));
        p->setEndColor(ccc4f(r, g, b, 0.f));
        p->setEndColorVar(ccc4f(0.f, 0.f, 0.f, 0.f));

        p->setGravity(ccp(0.f, 0.f));
        p->setAngle(90.f);
        p->setAngleVar(360.f);

        if (stream) {
            // portal: partikel terus muncul di sekitar portal selama 3 detik
            p->setDuration(3.f);
            p->setEmissionRate(total / 1.2f);
            p->setLife(1.2f);
            p->setLifeVar(0.4f);
            p->setSpeed(10.f);
            p->setSpeedVar(8.f);
            p->setStartSize(4.f);
            p->setStartSizeVar(1.5f);
            p->setEndSize(2.f);
            p->setPosVar(ccp(14.f, 20.f));
        } else {
            // pad/orb: ledakan singkat
            p->setDuration(0.12f);
            p->setEmissionRate(total / 0.12f);
            p->setLife(0.55f);
            p->setLifeVar(0.2f);
            p->setSpeed(70.f);
            p->setSpeedVar(35.f);
            p->setStartSize(5.f);
            p->setStartSizeVar(1.5f);
            p->setEndSize(2.f);
            p->setPosVar(ccp(5.f, 5.f));
        }

        p->setSourcePosition(ccp(0.f, 0.f));
        return p;
    }
}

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
        for (auto obj : CCArrayExt<GameObject*>(selected)) {
            count++;
            this->previewObject(obj);
        }

        Notification::create(fmt::format("Previewing {} object(s)", count), NotificationIcon::Success)->show();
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

        // 2) partikel perkiraan buatan mod ini (warna menurut jenis objek)
        const auto look = lookFor(obj->m_objectID);
        if (auto burst = makeParticles(look.color, look.stream)) {
            burst->setPosition(obj->getPosition());
            m_editorLayer->m_objectLayer->addChild(burst, 300);
        }

        // 3) partikel bawaan objek, kalau sudah dibuat GD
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
