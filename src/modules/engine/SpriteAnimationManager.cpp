#include <Geode/Geode.hpp>
#include <Geode/modify/SpriteAnimationManager.hpp>
#include <gtl/phmap.hpp>
#include "EngineModule.hpp"
#include "CCString.hpp"

// TODO idk what platforms will work here
#ifndef GEODE_IS_IOS

using namespace geode::prelude;

namespace blaze {

static std::string firstKey(std::string_view animation) {
    StringBuffer<> buf;
    buf.append("{}_first", animation);
    return buf.str();
}

struct CachedAnim {
    int priority;
    bool looped;
    bool usesParts;
    bool dontPlayNext;
    bool singleFrame;
    Ref<CCString> sound;
    Ref<CCString> soundDelay;
    Ref<CCAnimation> animation;
};

struct CachedAnimations {
    std::vector<std::pair<std::string, CachedAnim>> animations;
};

static gtl::flat_hash_map<std::string, CachedAnimations> g_cachedAnimations;

static CachedAnimations& getCachedAnimations(ZStringView definition) {
    auto it = g_cachedAnimations.find(definition.view());
    if (it != g_cachedAnimations.end()) {
        return it->second;
    }

    auto cache = CCAnimationCache::sharedAnimationCache();
    auto dict = ObjectManager::instance()->getDefinition(definition.c_str());
    auto animations = (CCDictionary*)dict->objectForKey("animations");

    auto [it2, _] = g_cachedAnimations.emplace(std::string{definition}, CachedAnimations{});
    auto& out = it2->second;

    for (auto [key, animation] : CCDictionaryExt<std::string, CCDictionary>(animations)) {
        CachedAnim anim{};
        anim.priority = animation->valueForKey("prio")->intValue();
        anim.looped = animation->valueForKey("looped")->boolValue();
        anim.usesParts = animation->valueForKey("usesParts")->boolValue();
        anim.dontPlayNext = animation->valueForKey("dontPlayNext")->boolValue();

        auto sound = (CCString*)animation->objectForKey("sound");
        if (sound && sound->m_sString != "0") {
            anim.sound = sound;
            float soundDelay = animation->valueForKey("soundDelay")->floatValue();
            anim.soundDelay = ccStringFmt("{}", soundDelay);
        }

        auto cacheName = fmt::format("{}_{}", definition, key);
        anim.animation = cache->animationByName(cacheName.c_str());
        anim.singleFrame = animation->objectForKey("singleFrame");

        out.animations.emplace_back(std::move(key), std::move(anim));
    }

    return out;
}

class $modify(SpriteAnimationManager) {
    static void onModify(auto& self) {
        EngineModule::get().addHooks(self);

        (void) self.setHookPriority("SpriteAnimationManager::initWithOwner", Priority::Replace * 1000);
        (void) self.setHookPriority("SpriteAnimationManager::loadAnimations", Priority::Replace * 1000);
        (void) self.setHookPriority("SpriteAnimationManager::storeAnimation", Priority::Replace * 1000);
        (void) self.setHookPriority("SpriteAnimationManager::runAnimation", Priority::Replace * 1000);
        (void) self.setHookPriority("SpriteAnimationManager::executeAnimation", Priority::Replace * 1000);
    }

    bool initWithOwner(CCAnimatedSprite* sprite, std::string definition) {
        // lol
        static auto ninety_nine = ccString("99");

        m_sprite = sprite;
        m_frameDict = CCDictionary::create();
        m_frameDict->retain();
        m_soundDict = CCDictionary::create();
        m_soundDict->retain();
        m_animateDict = CCDictionary::create();
        m_animateDict->retain();
        m_priorityDict = CCDictionary::create();
        m_priorityDict->retain();
        m_priorityDict->setObject(ninety_nine, "not_used");
        m_typeDict = CCDictionary::create();
        m_typeDict->retain();
        m_typeDict->setObject(ninety_nine, "not_used");
        m_queuedAnimation = "not_used";
        m_currentAnimation = "not_used";
        m_nextAnimation = "not_used";
        this->createAnimations(definition);
        this->loadAnimations(definition);

        return true;
    }

    void loadAnimations(std::string definition) {
        auto& animations = getCachedAnimations(definition);

        for (auto& [key, animation] : animations.animations) {
            if (animation.sound) {
                m_soundDict->setObject(animation.sound, key);
                m_soundDict->setObject(animation.soundDelay, key);
            }

            auto ccanim = animation.animation;

            CCObject* first;
            CCObject* animate;
            CCObject* action;
            if (!animation.singleFrame) {
                first = ccanim->getFrames()->objectAtIndex(0);
                if (first->m_eObjType == (CCObjectType)14) {
                    first = static_cast<CCAnimationFrame*>(first)->getSpriteFrame();
                }
                auto frames = CCAnimate::create(ccanim);
                frames->m_eObjType = (CCObjectType)0;
                animate = frames;

                if (animation.looped) {
                    action = CCRepeatForever::create(frames);
                } else if (animation.dontPlayNext) {
                    action = frames;
                } else {
                    action = CCSequence::create(
                        frames,
                        CCCallFunc::create(this, callfunc_selector(SpriteAnimationManager::animationFinished)),
                        nullptr
                    );
                }
                action->m_eObjType = (CCObjectType)0;
            } else {
                ccanim->m_eObjType = (CCObjectType)2;
                first = ccanim;
                animate = ccanim;
                action = ccanim;
            }

            this->storeAnimation(
                static_cast<CCAnimate*>(animate),
                static_cast<CCAnimate*>(action),
                key,
                animation.priority,
                animation.usesParts ? spriteMode::PartAnim : spriteMode::FrameByFrame,
                static_cast<CCSpriteFrame*>(first)
            );
        }
    }

    void storeAnimation(CCAnimate* action, CCAnimate* frames, std::string name, int priority, spriteMode type, CCSpriteFrame* first) {
        m_animateDict->setObject(action, name);
        m_frameDict->setObject(frames, name);

        m_frameDict->setObject(first, firstKey(name));

        m_typeDict->setObject(ccStringInt((int)type), name);
        m_priorityDict->setObject(ccStringInt(priority), name);
    }

    int getPrio(const std::string& animation) {
        auto priority = m_priorityDict->valueForKey(animation);
        return priority ? priority->intValue() : 99;
    }

    void runAnimation(std::string animation) {
        if (m_currentAnimation == animation) return;

        int priority = this->getPrio(animation);
        if (this->getPrio(m_currentAnimation) < priority) {
            this->queueAnimation(animation);
            return;
        }

        this->queueAnimation(m_currentAnimation);
        this->executeAnimation(animation);
    }

    void queueAnimation(std::string animation) {
        int priority = this->getPrio(animation);
        if (priority <= this->getPrio(m_queuedAnimation)) {
            m_queuedAnimation = animation;
        }
    }

    void executeAnimation(std::string animation) {
        if (m_currentAnimation == animation) return;

        m_sprite->m_sprite->stopAllActions();
        m_currentAnimation = animation;
        this->playSoundForAnimation(animation);

        auto type = this->getAnimType(animation);
        auto previousMode = m_sprite->m_spriteMode;
        m_sprite->stopActionByTag(1);
        m_sprite->m_activeTween = "";
        m_sprite->switchToMode(type);

        auto action = static_cast<CCAction*>(m_frameDict->objectForKey(animation));
        if (action->m_eObjType != (CCObjectType)0) {
            m_sprite->m_sprite->setDisplayFrame(reinterpret_cast<CCSpriteFrame*>(action));
            return;
        }

        if (previousMode != m_sprite->m_spriteMode || animation == "spawn") {
            auto first = (CCSpriteFrame*)m_frameDict->objectForKey(firstKey(animation));
            int firstType = (int)first->m_eObjType;

            if (firstType == 1 || firstType == 2) {
                m_sprite->m_sprite->setDisplayFrame(first);
            }
        }

        action->setTag(1);
        m_sprite->m_sprite->runAction(action);
    }

    void playSoundForAnimation(const std::string& animation) {
        auto sound = m_soundDict->valueForKey(animation);
        if (!sound) return;

        StringBuffer<> delayKey;
        delayKey.append("{}delay", animation);
        auto delay = m_soundDict->valueForKey(delayKey.str())->floatValue();
        if (delay == 0.f) {
            this->playSound(sound->m_sString);
        }
    }

    void playSound(std::string_view) {
        // this simply does nothing in gd
    }
};

$on_game(TexturesUnloaded) {
    g_cachedAnimations.clear();
}

}

#endif
