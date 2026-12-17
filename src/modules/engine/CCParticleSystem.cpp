#include <Geode/Geode.hpp>
#include <Geode/modify/CCParticleSystem.hpp>
#include <AsyncLoad/FileUtils.hpp>
#include <AsyncLoad/Particles.hpp>
#include <gtl/phmap.hpp>
#include "EngineModule.hpp"

using namespace geode::prelude;

static gtl::flat_hash_map<std::string, AsyncLoad::ParticleData> g_particleCache;

namespace blaze {

static Result<AsyncLoad::ParticleData&> getParticle(std::string_view name) {
    auto fullPath = AsyncLoad::fullPathForFilename(name);
    if (fullPath.empty()) {
        return Err("could not resolve full path");
    }

    // check cache
    auto it = g_particleCache.find(fullPath);
    if (it != g_particleCache.end()) {
        return Ok(it->second);
    }

    auto loadResult = AsyncLoad::getFileData(fullPath, true);
    if (!loadResult) {
        return Err("failed to read file: {}", loadResult.unwrapErr());
    }

    auto data = std::move(loadResult).unwrap();

    auto parseResult = AsyncLoad::parseParticleData(data.data(), data.size());
    if (!parseResult) {
        return Err("failed to parse particle data: {}", parseResult.unwrapErr());
    }

    // cache
    auto [it2, _] = g_particleCache.emplace(std::move(fullPath), std::move(parseResult).unwrap());
    return Ok(it2->second);
}

class $modify(CCParticleSystem) {
    static void onModify(auto& self) {
        EngineModule::get().addHooks(self);

        (void) self.setHookPriority("cocos2d::CCParticleSystem::initWithFile", Priority::Replace * 1000);
    }

    bool initWithFile(const char* name, bool disableSchedule) {
        auto res = getParticle(name);
        if (!res) {
            log::error("CCParticleSystem::initWithFile('{}') failed: {}", name, res.unwrapErr());
            return false;
        }

        std::string_view dirName = name;
        auto lastSlash = dirName.rfind('/');
        if (lastSlash != std::string::npos) {
            dirName = dirName.substr(0, lastSlash + 1);
        } else {
            dirName = "";
        }

        if (!AsyncLoad::initParticleSystem(this, res.unwrap(), dirName, disableSchedule)) {
            log::error("CCParticleSystem::initWithFile('{}') failed to initialize particle system", name);
            return false;
        }

        return true;
    }
};

}

