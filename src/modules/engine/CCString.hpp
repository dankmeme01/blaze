#pragma once
#include <Geode/utils/cocos.hpp>
#include <fmt/format.h>

using namespace geode::prelude;

namespace blaze {

Ref<CCString> ccStringV(std::string_view view);
Ref<CCString> ccStringS(std::string&& view);
Ref<CCString> ccStringInt(int num);

template <typename T>
Ref<CCString> ccString(T&& arg) {
    using Y = std::decay_t<T>;
    if constexpr (std::is_same_v<Y, std::string_view>) {
        return ccStringV(arg);
    } else if constexpr (std::is_same_v<Y, std::string>) {
        return ccStringS(std::forward<T>(arg));
    } else {
        return ccStringS(std::string(arg));
    }
}

template <typename... Args>
Ref<CCString> ccStringFmt(fmt::format_string<Args...> fmt, Args&&... args) {
    return ccStringS(fmt::format(fmt, std::forward<Args>(args)...));
}

}
