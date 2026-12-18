#include <Geode/Geode.hpp>
#include <Geode/modify/GJRobotSprite.hpp>
#include <asp/iter.hpp>
#include "EngineModule.hpp"

using namespace geode::prelude;

namespace blaze {

class $modify(GJRobotSprite) {
    static void onModify(auto& self) {
        EngineModule::get().addHooks(self);

        (void) self.setHookPriority("GJRobotSprite::updateFrame", Priority::Replace * 1000);
    }

    void updateFrame(int frame) {
        auto sfc = CCSpriteFrameCache::get();
        int last = m_iconType == IconType::Robot ? 68 : 69;
        frame = std::clamp(frame, 1, last);

        auto texture = GameManager::get()->loadIcon(frame, (int)m_iconType, m_iconRequestID);
        this->setTexture(texture);

        auto parts = m_paSprite->m_spriteParts;
        for (auto [i, part] : asp::iter::enumerate(parts->asExt<CCSprite>())) {
            int tag = part->getTag();

            StringBuffer<> base;
            if (m_iconType == IconType::Robot) {
                base.append("robot_{:02}_{:02}", frame, tag);
            } else {
                base.append("spider_{:02}_{:02}", frame, tag);
            }

            StringBuffer<> main;
            main.append("{}_001.png", base.str());
            StringBuffer<> second;
            second.append("{}_2_001.png", base.str());
            StringBuffer<> glow;
            glow.append("{}_glow_001.png", base.str());

            part->setDisplayFrame(sfc->spriteFrameByName(main.c_str()));
            auto overlay = m_secondArray->asExt<CCSprite>()[i];
            overlay->setDisplayFrame(sfc->spriteFrameByName(second.c_str()));
            CCSize size = part->getContentSize();
            overlay->setPosition(size / 2.f);

            auto glowSprite = m_glowSprite->getChildrenExt<CCSprite>()[i];
            glowSprite->setDisplayFrame(sfc->spriteFrameByName(glow.c_str()));
            if (part == m_headSprite) {
                StringBuffer<> extra;
                extra.append("{}_extra_001.png", base.str());

                auto extraFrame = sfc->spriteFrameByName(extra.c_str());
                if (extraFrame) {
                    if (!m_extraSprite) {
                        m_extraSprite = CCSprite::createWithSpriteFrame(extraFrame);
                        m_headSprite->addChild(m_extraSprite, 2);
                    } else {
                        m_extraSprite->setDisplayFrame(extraFrame);
                    }
                    CCSize size = part->getContentSize();
                    m_extraSprite->setPosition(size / 2.f);
                }

                m_hasExtra = extraFrame != nullptr;
                m_extraSprite->setVisible(m_hasExtra);
            }
        }
    }
};

}
