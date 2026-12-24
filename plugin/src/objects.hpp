// Short ways to ask something of an object of the game.
#pragma once

#include <uevr/API.hpp>

namespace coc {

// Zero if the object or the property is missing.
template <typename T> T property(const uevr::API::UObject* object, const wchar_t* name) {
    const T* const value = object ? object->get_property_data<T>(name) : nullptr;
    return value ? *value : T{};
}

inline bool ask(uevr::API::UObject* object, const wchar_t* name) {
    bool answer = false;
    object->call_function(name, &answer);
    return answer;
}

} // namespace coc
