#include "trace.hpp"

#include "objects.hpp"

#include <cstring>
#include <vector>

namespace coc {

using uevr::API;

namespace {

constexpr float kBullet = 1; // the radius

struct Found {
    Hit hit;
    Vec3 point;
    API::UObject *actor, *component, *material;
};

// Of a weak pointer, as the result of a trace has them.
API::UObject* object_at(const std::byte* data) {
    int index, serial;
    std::memcpy(&index, data, sizeof(index));
    std::memcpy(&serial, data + sizeof(index), sizeof(serial));
    const auto* const item = serial ? API::FUObjectArray::get()->get_item(index) : nullptr;
    return item && item->object && item->serial_number == serial ? static_cast<API::UObject*>(item->object) : nullptr;
}

std::optional<Found> trace(API::UObject* pawn, Vec3 from, Vec3 to, float radius) {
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
    static const int point = offset_of(result, L"ImpactPoint"), actor = offset_of(result, L"Actor"), component = offset_of(result, L"Component"), material = offset_of(result, L"PhysMaterial");
    const auto* const data = values.data() + hit;
    Found found{};
    std::memcpy(&found.hit.centre, data + place, sizeof(found.hit.centre));
    std::memcpy(&found.hit.normal, data + normal, sizeof(found.hit.normal));
    if (point < 0 || actor < 0 || component < 0 || material < 0) return found;
    std::memcpy(&found.point, data + point, sizeof(found.point));
    found.actor = object_at(data + actor);
    found.component = object_at(data + component);
    found.material = object_at(data + material);
    return found;
}

} // namespace

std::optional<Hit> trace_ball(API::UObject* pawn, Vec3 from, Vec3 to, float radius) {
    const auto found = trace(pawn, from, to, radius);
    return found ? std::optional(found->hit) : std::nullopt;
}

std::optional<Block> trace_bullet(API::UObject* pawn, Vec3 from, Vec3 to) {
    const auto found = trace(pawn, from, to, kBullet);
    return found ? std::optional(Block{found->hit.centre, found->actor}) : std::nullopt;
}

void hit_thing(API::UObject* weapon, API::UObject* pawn, Vec3 from, Vec3 to) {
    const auto found = trace(pawn, from, to, kBullet);
    if (!found || !found->component) return;
    struct {
        API::UObject *actor, *component, *material;
        Vec3 place, normal;
    } call{found->actor, found->component, found->material, found->point, found->hit.normal};
    weapon->call_function(L"OnHit", &call);
}

} // namespace coc
