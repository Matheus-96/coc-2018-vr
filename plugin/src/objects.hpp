// Short ways to ask something of an object of the game.
#pragma once

#include "hands.hpp"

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

inline Bone world_of(uevr::API::UObject* component) {
    alignas(16) Bone result;
    component->call_function(L"K2_GetComponentToWorld", &result);
    return result;
}

// Of a property in what has it, or of a parameter in a call. -1 if it is missing.
inline int offset_of(const uevr::API::UStruct* type, const wchar_t* name) {
    const auto* const found = type ? type->find_property(name) : nullptr;
    return found ? found->get_offset() : -1;
}

} // namespace coc
