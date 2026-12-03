#pragma once
#include <AsyncLoad/util/Encoding.hpp>
#include <Geode/utils/string.hpp>

namespace blaze {

/// Converts the string to UTF-8 or returns it unchanged
using ToUtf8Maybe = AsyncLoad::Converter<[](auto self) {
#ifdef GEODE_IS_WINDOWS
    if (geode::utils::string::isUtf8(self->view())) {
        return true;
    }
#endif
    return self->_detail_to_utf8();
}>;

}