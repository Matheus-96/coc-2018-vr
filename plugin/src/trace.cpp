#include "trace.hpp"

#include "objects.hpp"

#include <cstring>
#include <vector>

namespace coc {

using uevr::API;

std::optional<Hit> trace_ball(API::UObject* pawn, Vec3 from, Vec3 to, float radius) {
    static auto* const library = API::get()->find_uobject<API::UClass>(L"Class /Script/Engine.KismetSystemLibrary");
    static auto* const function = library ? library->find_function(L"SphereTraceSingle") : nullptr;
    static const int world = offset_of(function, L"WorldContextObject"), start = offset_of(function, L"Start"), end = offset_of(function, L"End");
    static const int ball = offset_of(function, L"Radius"), self = offset_of(function, L"bIgnoreSelf"), hit = offset_of(function, L"OutHit"), answer = offset_of(function, L"ReturnValue");
    static const auto* const result = hit < 0 ? nullptr : static_cast<API::FStructProperty*>(function->find_property(L"OutHit"))->get_struct();
    static const int place = offset_of(result, L"Location"), normal = offset_of(result, L"ImpactNormal");
    if (world < 0 || start < 0 || end < 0 || ball < 0 || self < 0 || place < 0 || normal < 0 || answer < 0) return std::nullopt;

    // The channel is the first one, of what blocks the view.
    std::vector<std::byte> values(function->get_properties_size() + sizeof(void*));
    std::memcpy(values.data() + world, &pawn, sizeof(pawn));
    std::memcpy(values.data() + start, &from, sizeof(from));
    std::memcpy(values.data() + end, &to, sizeof(to));
    std::memcpy(values.data() + ball, &radius, sizeof(radius));
    values[self] = std::byte{1};
    library->get_class_default_object()->process_event(function, values.data());
    if (values[answer] == std::byte{0}) return std::nullopt;
    Hit found;
    std::memcpy(&found.centre, values.data() + hit + place, sizeof(found.centre));
    std::memcpy(&found.normal, values.data() + hit + normal, sizeof(found.normal));
    return found;
}

} // namespace coc
