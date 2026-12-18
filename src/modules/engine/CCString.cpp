#include "CCString.hpp"
#include <gtl/phmap.hpp>
#include <Geode/modify/CCString.hpp>

using namespace geode::prelude;

namespace blaze {

static gtl::flat_hash_map<std::string, Ref<CCString>> g_cache;

// small integer cache
static std::array<Ref<CCString>, 128> g_intCache;

static Ref<CCString> newString(std::string s) {
    auto out = new CCString();
    out->m_sString = std::move(s);
    return Ref<CCString>::adopt(out);
}

Ref<CCString> ccStringV(std::string_view view) {
    auto it = g_cache.find(view);
    if (it != g_cache.end()) {
        return it->second;
    }

    auto str = newString(std::string(view));
    g_cache.emplace_hint(it, std::string{view}, str);
    return str;
}

Ref<CCString> ccStringS(std::string&& s) {
    auto it = g_cache.find(s);
    if (it != g_cache.end()) {
        return it->second;
    }

    auto str = newString(std::move(s));
    g_cache.emplace_hint(it, std::string{str->m_sString}, str);
    return str;
}

Ref<CCString> ccStringInt(int num) {
    if (num >= 0 && num < g_intCache.size()) {
        auto& cached = g_intCache[num];
        if (!cached) {
            fmt::format_int f{num};
            cached = ccStringS(f.str());
        }
        return cached;
    }

    fmt::format_int f{num};
    return ccStringS(f.str());
}


// hooks


#ifndef GEODE_IS_IOS
struct CCStringHook : Modify<CCStringHook, CCString> {
    static void onModify(auto& self) {
        (void) self.setHookPriority("cocos2d::CCString::intValue", Priority::Replace * 2);
        (void) self.setHookPriority("cocos2d::CCString::uintValue", Priority::Replace * 2);
    }

    int intValue() {
        return utils::numFromString<int>(m_sString).unwrapOr(0);
    }

    unsigned int uintValue() {
        return utils::numFromString<unsigned int>(m_sString).unwrapOr(0);
    }
};
#endif

bool CCString_initHook(CCString* self, const char* format, va_list args) {
    // check if we can cheat, %i is a very common case and we can do it faster
    std::string_view fmtstr{format};
    if (fmtstr == "%i" || fmtstr == "%d") {
        va_list tmplist;
        va_copy(tmplist, args);
        int value = va_arg(tmplist, int);
        va_end(tmplist);

        fmt::format_int f{value};
        self->m_sString = f.str();
        return true;
    }

    // Note: this size excludes the null terminator
    int size = std::vsnprintf(nullptr, 0, format, args);
    self->m_sString = std::string(size, '\0');

    std::vsnprintf(self->m_sString.data(), self->m_sString.size() + 1, format, args);

    return true;
}

CCString* CCString_createHook(const char* format, ...) {
    auto ret = new CCString();
    ret->autorelease();

    va_list args;
    va_start(args, format);
    CCString_initHook(ret, format, args);
    va_end(args);

    return ret;
}

}

// To find: search xrefs to vsnprintf, the function that calls malloc(0x19000) and std::string::assign is it
#define CCSTRING_IOS_INIT_OFFSET 0x306220

$execute {
    void* initAddr = nullptr;
    void* createAddr = nullptr;

#ifdef GEODE_IS_WINDOWS
    initAddr = reinterpret_cast<void*>(GetProcAddress(
        GetModuleHandleW(L"libcocos2d.dll"),
        "?initWithFormatAndValist@CCString@cocos2d@@AEAA_NPEBDPEAD@Z")
    );
#elif defined(GEODE_IS_ANDROID)
    void* handle = dlopen("libcocos2dcpp.so", RTLD_LAZY | RTLD_NOLOAD);
    initAddr = dlsym(handle, "_ZN7cocos2d8CCString23initWithFormatAndValistEPKcSt9__va_list");
#elif defined(GEODE_IS_MACOS)
    // static_assert(GEODE_COMP_GD_VERSION == 22081, "Update function");
    // // createWithFormat
    // createAddr = (void*)(geode::base::get() +
    //     GEODE_ARM_MAC(0x6b2048)
    //     GEODE_INTEL_MAC(0x7ab580)
    // );

    // tulip does not support var arg functions and macos has the init inlined :)
    return;
#elif defined(GEODE_IS_IOS)
    static_assert(GEODE_COMP_GD_VERSION == 22091, "Update function");
    // initWithFormatAndValist ios
    if (Loader::get()->isPatchless()) {
        auto hook = GEODE_MOD_STATIC_HOOK(CCSTRING_IOS_INIT_OFFSET, &blaze::CCString_initHook, cocos2d::CCString::initWithFormatAndValist);
        if (hook) {
            hook.unwrap()->setPriority(Priority::Replace);
        }
        return;
    } else {
        initAddr = (void*)(geode::base::get() + CCSTRING_IOS_INIT_OFFSET);
    }
#endif

    if (initAddr) {
        auto hook = Mod::get()->hook(
            initAddr,
            &blaze::CCString_initHook,
            "cocos2d::CCString::initWithFormatAndValist"
        ).unwrapOrDefault();
        if (hook) hook->setPriority(Priority::Replace);
    } else {
        log::error("Failed to find CCString function to hook");
    }
}

