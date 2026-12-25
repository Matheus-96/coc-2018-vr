#include "explorer.hpp"

#include "config.hpp"

#include <uevr/API.hpp>

#include <windows.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstring>
#include <format>
#include <fstream>
#include <iterator>
#include <list>
#include <share.h>
#include <string>
#include <utility>

namespace coc {
namespace {

using uevr::API;
using Object = API::UObject;
using Property = API::FProperty;

constexpr int kMaximumElements = 24;
constexpr int kMaximumDepth = 3;
// Of FUObjectItem::Flags, in Unreal 4.15.
constexpr std::int32_t kUnreachable = 1 << 28;
constexpr std::int32_t kPendingKill = 1 << 29;
// UProperty::ArrayDim, followed by ElementSize, UByteProperty::Enum and
// UEnum::Names, in Unreal 4.15. UEVR does not give them.
constexpr std::size_t kSizes = 0x30;
constexpr std::size_t kByteEnum = 0x70;
constexpr std::size_t kEnumNames = 0x40;

std::wstring environment(const wchar_t* name) {
    std::array<wchar_t, 1024> value;
    const DWORD size = GetEnvironmentVariableW(name, value.data(), static_cast<DWORD>(value.size()));
    return size < value.size() ? std::wstring(value.data(), size) : std::wstring();
}

std::string narrow(std::wstring_view text) {
    std::string result(WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), static_cast<int>(result.size()), nullptr, nullptr);
    return result;
}

std::wstring widen(std::string_view text) { return {text.begin(), text.end()}; }

// What a pointer leads to may be gone, or not be what this file expects.
template <typename T> bool read(const void* address, T* values, std::size_t count = 1) {
    SIZE_T done{};
    return address && ReadProcessMemory(GetCurrentProcess(), address, values, sizeof(T) * count, &done) && done == sizeof(T) * count;
}

struct ArrayHeader {
    std::byte* data;
    std::int32_t count, capacity;
};

std::string name_of(const Object* object) { return object ? narrow(object->get_fname()->to_string()) : "null"; }
std::string name_of(const API::FField* field) { return narrow(field->get_fname()->to_string()); }
std::string type_of(const API::FField* field) { return narrow(field->get_class()->get_name()); }

std::string full_name(const Object* object) { return object ? narrow(object->get_full_name()) : "null"; }

// Calls back with every live object. Templates of classes only if asked.
template <typename Function> void each_object(Function function, bool templates = false) {
    const auto* const array = API::FUObjectArray::get();
    const int count = array->get_object_count();
    for (int i = 0; i < count; ++i) {
        const auto* const item = array->get_item(i);
        if (!item || !item->object || (item->flags & (kUnreachable | kPendingKill))) continue;
        if (!templates && name_of(item->object).starts_with("Default__")) continue;
        function(item->object);
    }
}

API::UClass* find_class(std::string_view name) {
    API::UClass* found = nullptr;
    auto* const type = API::UClass::static_class();
    each_object([&](Object* object) {
        if (!found && object->is_a(type) && matches(name, name_of(object))) found = static_cast<API::UClass*>(object);
    });
    return found;
}

bool is_property(const API::FField* field) { return type_of(field).ends_with("Property"); }

std::vector<Property*> own_properties(const API::UStruct* type) {
    std::vector<Property*> result;
    for (auto* field = type->get_child_properties(); field; field = field->get_next()) {
        if (is_property(field)) result.push_back(static_cast<Property*>(field));
    }
    return result;
}

std::vector<API::UFunction*> own_functions(const API::UStruct* type) {
    std::vector<API::UFunction*> result;
    auto* const wanted = API::UFunction::static_class();
    for (auto* field = type->get_children(); field; field = field->get_next()) {
        if (field->is_a(wanted)) result.push_back(static_cast<API::UFunction*>(field));
    }
    return result;
}

API::UObject* enum_of(const Property* property, const std::string& type) {
    API::UObject* result = nullptr;
    if (type == "EnumProperty") return static_cast<const API::FEnumProperty*>(property)->get_enum();
    if (type == "ByteProperty") read(reinterpret_cast<const std::byte*>(property) + kByteEnum, &result);
    return result;
}

std::string enum_text(const Object* type, std::int64_t value) {
    struct Entry {
        API::FName name;
        std::int64_t value;
    };
    ArrayHeader names{};
    if (!read(reinterpret_cast<const std::byte*>(type) + kEnumNames, &names) || names.count < 0 || names.count > 512) return {};
    for (int i = 0; i < names.count; ++i) {
        Entry entry;
        if (!read(names.data + i * sizeof(Entry), &entry)) return {};
        if (entry.value == value) return " " + narrow(entry.name.to_string());
    }
    return {};
}

// The type as a person would write it: "Array<Object Mesh>".
std::string describe_type(const Property* property) {
    const std::string type = type_of(property);
    std::string text = type.substr(0, type.size() - std::string_view("Property").size());
    if (type == "ArrayProperty") return text + "<" + describe_type(static_cast<const API::FArrayProperty*>(property)->get_inner()) + ">";
    if (type == "StructProperty") return text + " " + name_of(static_cast<const API::FStructProperty*>(property)->get_struct());
    if (const auto* const values = enum_of(property, type)) return text + " " + name_of(values);
    return text;
}

struct Sizes {
    std::int32_t count, bytes; // of a fixed array, and of each element
};

Sizes sizes_of(const Property* property) {
    Sizes sizes{};
    const bool valid = read(reinterpret_cast<const std::byte*>(property) + kSizes, &sizes) && sizes.count > 0 && sizes.count <= 1024 && sizes.bytes > 0 && sizes.bytes <= 65536;
    return valid ? sizes : Sizes{1, 0};
}

std::string value_text(const Property* property, const std::byte* address, int depth);

// One value, or all those of a fixed array.
std::string member_text(const Property* property, const std::byte* owner, int depth) {
    const Sizes sizes = sizes_of(property);
    const std::byte* const address = owner + property->get_offset();
    if (sizes.count == 1) return value_text(property, address, depth);
    std::string text;
    for (int i = 0; i < std::min(sizes.count, kMaximumElements); ++i) text += std::format("{}[{}] {}", i ? " " : "", i, value_text(property, address + i * sizes.bytes, depth + 1));
    return text;
}

std::string struct_text(const API::UStruct* type, const std::byte* address, int depth) {
    if (depth >= kMaximumDepth) return "{...}";
    std::string text;
    for (const auto* level = type; level; level = level->get_super_struct()) {
        for (const auto* property : own_properties(level)) {
            text += (text.empty() ? "" : ", ") + name_of(property) + "=" + member_text(property, address, depth + 1);
        }
    }
    return "{" + text + "}";
}

template <typename T> std::string number_text(const std::byte* address) {
    T value{};
    return read(address, &value) ? std::format("{}", value) : "?";
}

// A text as the game shows it, in the language it is in. Only the game can read
// one. The copy it makes is not given back: this is for exploring.
std::string text_of(const std::byte* address) {
    struct {
        std::array<std::byte, 24> text;
        ArrayHeader result;
    } call{};
    auto* const type = API::get()->find_uobject<API::UClass>(L"Class /Script/Engine.KismetTextLibrary");
    auto* const function = type ? type->find_function(L"Conv_TextToString") : nullptr;
    void* data{};
    if (!function || !read(address, &data) || !data || !read(address, call.text.data(), call.text.size())) return "?";
    type->get_class_default_object()->process_event(function, &call);
    if (call.result.count < 0 || call.result.count > 16384) return "?";
    std::wstring text(call.result.count, L'\0');
    if (call.result.count > 0 && !read(call.result.data, text.data(), text.size())) return "?";
    return "\"" + narrow(text.substr(0, text.find(L'\0'))) + "\"";
}

std::string value_text(const Property* property, const std::byte* address, int depth) {
    const std::string type = type_of(property);
    if (type == "BoolProperty") {
        return static_cast<const API::FBoolProperty*>(property)->get_value_from_propbase(const_cast<std::byte*>(address)) ? "true" : "false";
    }
    if (type == "FloatProperty") return number_text<float>(address);
    if (type == "IntProperty") return number_text<std::int32_t>(address);
    if (type == "UInt32Property") return number_text<std::uint32_t>(address);
    if (type == "ByteProperty" || type == "EnumProperty") {
        std::uint8_t value{};
        if (!read(address, &value)) return "?";
        const auto* const names = enum_of(property, type);
        return std::to_string(value) + (names ? enum_text(names, value) : "");
    }
    if (type == "NameProperty") {
        API::FName value;
        return read(address, &value) ? narrow(value.to_string()) : "?";
    }
    if (type == "StrProperty") {
        ArrayHeader value{};
        if (!read(address, &value) || value.count < 0 || value.count > 4096) return "?";
        std::wstring text(value.count, L'\0');
        if (value.count > 0 && !read(value.data, text.data(), text.size())) return "?";
        return "\"" + narrow(text.substr(0, text.find(L'\0'))) + "\"";
    }
    if (type == "TextProperty") return text_of(address);
    if (type == "ObjectProperty" || type == "ClassProperty" || type == "InterfaceProperty") {
        Object* value{};
        return read(address, &value) ? full_name(value) : "?";
    }
    if (type == "WeakObjectProperty") {
        struct {
            std::int32_t index, serial;
        } value{};
        if (!read(address, &value)) return "?";
        const auto* const item = value.serial ? API::FUObjectArray::get()->get_item(value.index) : nullptr;
        return item && item->serial_number == value.serial ? full_name(item->object) : "null";
    }
    if (type == "StructProperty") return struct_text(static_cast<const API::FStructProperty*>(property)->get_struct(), address, depth);
    if (type == "ArrayProperty") {
        const auto* const inner = static_cast<const API::FArrayProperty*>(property)->get_inner();
        ArrayHeader value{};
        if (!read(address, &value)) return "?";
        std::string text = std::format("{} items", value.count);
        const std::int32_t size = sizes_of(inner).bytes;
        if (size == 0 || depth > 0) return text;
        for (int i = 0; i < std::min(value.count, kMaximumElements); ++i) text += std::format("\n      [{}] {}", i, value_text(inner, value.data + i * size, depth + 1));
        return text;
    }
    return "(" + type + ")";
}

// The object that a function without arguments returns, or null.
Object* follow_call(Object* from, std::string_view name) {
    auto* const function = from->get_class()->find_function(widen(name));
    if (!function) return nullptr;
    const auto properties = own_properties(function);
    if (properties.size() != 1 || !properties[0]->is_return_param() || type_of(properties[0]) != "ObjectProperty") return nullptr;
    Object* result{};
    from->process_event(function, &result);
    return result;
}

// The object that the property holds, or null.
Object* follow(Object* from, const PathStep& step) {
    if (step.name.ends_with("()")) return follow_call(from, step.name.substr(0, step.name.size() - 2));
    const auto* const property = from->get_class()->find_property(widen(step.name));
    if (!property) return nullptr;
    const std::byte* address = reinterpret_cast<const std::byte*>(from) + property->get_offset();
    std::string type = type_of(property);
    if (type == "ArrayProperty" && step.index) {
        ArrayHeader value{};
        if (!read(address, &value) || *step.index >= value.count) return nullptr;
        type = type_of(static_cast<const API::FArrayProperty*>(property)->get_inner());
        address = value.data + *step.index * sizeof(void*);
    }
    Object* result{};
    return type == "ObjectProperty" && read(address, &result) ? result : nullptr;
}

std::vector<Object*> instances(API::UClass* type) {
    std::vector<Object*> result;
    if (type) each_object([&](Object* object) { if (object->is_a(type)) result.push_back(object); });
    return result;
}

// Starts at the pawn, the controller, the engine or an object of a class.
Object* find_object(const std::string& path) {
    const auto steps = parse_path(path);
    if (steps.empty()) return nullptr;
    Object* object;
    if (steps[0].name == "pawn") object = API::get()->get_local_pawn(0);
    else if (steps[0].name == "controller") object = API::get()->get_player_controller(0);
    else if (steps[0].name == "engine") object = API::get()->get_engine();
    else if (steps[0].name.starts_with('@')) {
        object = nullptr;
        each_object([&](Object* each) {
            if (!object && matches(steps[0].name.substr(1), name_of(each)) && each->get_class()->find_function(L"K2_GetActorLocation")) object = each;
        });
    }
    else if (steps[0].name.starts_with('%')) {
        object = nullptr;
        each_object([&](Object* each) {
            if (!object && matches(steps[0].name.substr(1), name_of(each->get_outer()) + "/" + name_of(each))) object = each;
        });
    }
    else {
        auto* const type = find_class(steps[0].name);
        const auto found = instances(type);
        const std::size_t index = steps[0].index.value_or(0);
        object = index < found.size() ? found[index] : nullptr;
        // The libraries of functions have no other object than the template.
        if (type && found.empty()) object = type->get_class_default_object();
    }
    for (std::size_t i = 1; object && i < steps.size(); ++i) object = follow(object, steps[i]);
    return object;
}

using Lines = std::vector<std::string>;

void list_classes(const Request& request, Lines& out) {
    auto* const type = API::UClass::static_class();
    each_object([&](Object* object) {
        if (!object->is_a(type) || !matches(request.subject, name_of(object))) return;
        std::string line = full_name(object) + " <";
        for (auto* base = static_cast<API::UClass*>(object)->get_super(); base; base = base->get_super()) line += " " + name_of(base);
        out.push_back(line);
    });
}

void describe_class(const Request& request, Lines& out) {
    const API::UStruct* type = find_class(request.subject);
    if (!type) return;
    for (; type; type = type->get_super()) {
        out.push_back(full_name(type));
        for (const auto* property : own_properties(type)) {
            if (matches(request.filter, name_of(property))) out.push_back(std::format("  {:#x} {}: {}", property->get_offset(), name_of(property), describe_type(property)));
        }
        for (const auto* function : own_functions(type)) {
            if (!matches(request.filter, name_of(function))) continue;
            std::string arguments;
            for (const auto* argument : own_properties(function)) {
                if (!argument->is_param()) continue;
                arguments += (arguments.empty() ? "" : ", ") + std::string(argument->is_return_param() ? "return " : argument->is_out_param() ? "out " : "") + name_of(argument) + ": " + describe_type(argument);
            }
            out.push_back("  " + name_of(function) + "(" + arguments + ")");
        }
    }
}

void list_objects(const Request& request, Lines& out) {
    for (const auto* object : instances(find_class(request.subject))) {
        const std::string name = full_name(object);
        if (matches(request.filter, name)) out.push_back(name);
    }
}

void list_values(const Request& request, Lines& out) {
    const auto* const object = find_object(request.subject);
    if (!object) return;
    out.push_back(full_name(object));
    for (const API::UStruct* type = object->get_class(); type; type = type->get_super()) {
        for (const auto* property : own_properties(type)) {
            if (!matches(request.filter, name_of(property))) continue;
            out.push_back("  " + name_of(type) + "." + name_of(property) + " = " + member_text(property, reinterpret_cast<const std::byte*>(object), 0));
        }
    }
}

void list_components(const Request& request, Lines& out) {
    const auto* const owner = find_object(request.subject);
    if (!owner) return;
    out.push_back(full_name(owner));
    for (const auto* component : instances(find_class("ActorComponent"))) {
        if (component->get_outer() != owner || !matches(request.filter, name_of(component))) continue;
        std::string line = "  " + name_of(component->get_class()) + " " + name_of(component);
        for (const wchar_t* name : {L"AttachParent", L"AttachSocketName", L"bVisible", L"bHiddenInGame", L"RelativeLocation", L"SkeletalMesh", L"StaticMesh", L"Intensity"}) {
            const auto* const property = component->get_class()->find_property(name);
            if (property) line += ", " + narrow(name) + "=" + value_text(property, reinterpret_cast<const std::byte*>(component) + property->get_offset(), 0);
        }
        out.push_back(line);
    }
}

// The variables of the console. A command has no value.
void list_variables(const Request& request, Lines& out) {
    auto* const console = API::get()->get_console_manager();
    if (!console) return;
    for (const auto& element : console->get_console_objects()) {
        if (!element.key || !element.value) continue;
        const std::string name = narrow(element.key);
        if (!matches(request.subject, name)) continue;
        if (element.value->as_command()) {
            out.push_back("  " + name + " (command)");
            continue;
        }
        const auto* const variable = static_cast<const API::IConsoleVariable*>(element.value);
        out.push_back(std::format("  {} = {} ({})", name, variable->get_float(), variable->get_int()));
    }
}

template <typename T> bool write_number(std::byte* address, const std::string& text) {
    T value{};
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc{} || end != text.data() + text.size()) return false;
    std::memcpy(address, &value, sizeof(value));
    return true;
}

// Returns false if this text cannot be given to such an argument. The strings
// live in "texts", because the function gets their address.
bool write_argument(const Property* property, std::byte* address, const std::string& text, std::list<std::wstring>& texts) {
    const std::string type = type_of(property);
    if (type == "BoolProperty") {
        static_cast<const API::FBoolProperty*>(property)->set_value_in_propbase(address, text == "true");
        return text == "true" || text == "false";
    }
    if (type == "IntProperty") return write_number<std::int32_t>(address, text);
    if (type == "FloatProperty") return write_number<float>(address, text);
    if (type == "ByteProperty" || type == "EnumProperty") return write_number<std::uint8_t>(address, text);
    if (type == "NameProperty") {
        const API::FName name(widen(text));
        std::memcpy(address, &name, sizeof(name));
        return true;
    }
    if (type == "StrProperty") {
        std::wstring& kept = texts.emplace_back(widen(text));
        const auto size = static_cast<std::int32_t>(kept.size() + 1);
        const ArrayHeader header{reinterpret_cast<std::byte*>(kept.data()), size, size};
        std::memcpy(address, &header, sizeof(header));
        return true;
    }
    if (type == "ClassProperty" || type == "ObjectProperty") {
        Object* const object = type == "ClassProperty" ? find_class(text) : find_object(text);
        std::memcpy(address, &object, sizeof(object));
        return object || text == "null";
    }
    if (type == "StructProperty") {
        if (text == "zero") return true; // the memory already is
        const std::string name = narrow(static_cast<const API::FStructProperty*>(property)->get_struct()->get_fname()->to_string());
        if (name != "Vector" && name != "Rotator") return false;
        std::size_t start = 0;
        for (int i = 0; i < 3; ++i) {
            const std::size_t comma = i < 2 ? text.find(',', start) : text.size();
            if (comma == std::string::npos || !write_number<float>(address + i * sizeof(float), text.substr(start, comma - start))) return false;
            start = comma + 1;
        }
        return true;
    }
    return false;
}

// To reach a state of the game that would take hours to play to.
void call_function(const Request& request, Lines& out) {
    auto* const object = find_object(request.subject);
    auto* const function = object ? object->get_class()->find_function(widen(request.filter)) : nullptr;
    if (!function) return;
    std::vector<std::byte> values(std::max(function->get_properties_size(), 0) + sizeof(void*));
    std::list<std::wstring> texts;
    std::size_t given = 0;
    for (const auto* property : own_properties(function)) {
        if (!property->is_param() || property->is_return_param()) continue;
        // Unreal marks what is passed by reference as an answer too, so those are
        // only given when asked to.
        const bool marked = given < request.arguments.size() && request.arguments[given].starts_with('&');
        if (property->is_out_param() && !marked) continue;
        if (given == request.arguments.size() || !write_argument(property, values.data() + property->get_offset(), request.arguments[given++].substr(marked), texts)) {
            out.push_back("not called: argument " + name_of(property) + " must be " + describe_type(property));
            return;
        }
    }
    if (given != request.arguments.size()) {
        out.push_back("not called: too many arguments");
        return;
    }
    object->process_event(function, values.data());
    out.push_back("called " + full_name(object));
    for (const auto* property : own_properties(function)) {
        if (property->is_return_param() || property->is_out_param()) out.push_back("  " + name_of(property) + " = " + value_text(property, values.data() + property->get_offset(), 0));
    }
}

// The bones of a mesh, in the space of its component, and where in the component
// there are lists with as many elements as it has bones.
void list_bones(const Request& request, Lines& out) {
    auto* const mesh = find_object(request.subject);
    if (!mesh || !mesh->get_class()->find_function(L"GetBoneName")) return;
    out.push_back(full_name(mesh));
    int count = 0;
    std::vector<std::array<float, 12>> places;
    for (; count < 1024; ++count) {
        struct {
            std::int64_t index; // 4 bytes, and the name aligned to 8
            API::FName name;
        } bone{count, {}};
        mesh->call_function(L"GetBoneName", &bone);
        const std::string name = narrow(bone.name.to_string());
        if (name == "None") break;
        struct {
            API::FName child, parent;
        } family{bone.name, {}};
        mesh->call_function(L"GetParentBone", &family);
        struct alignas(16) {
            API::FName name;
            std::uint64_t space; // a byte, and the transform aligned to 16
            std::array<float, 12> transform;
        } place{bone.name, 2, {}}; // RTS_Component
        mesh->call_function(L"GetSocketTransform", &place);
        places.push_back(place.transform);
        if (!matches(request.filter, name)) continue;
        const auto& t = place.transform;
        out.push_back(std::format("  {} {} < {}: Q={:.4f},{:.4f},{:.4f},{:.4f} T={:.3f},{:.3f},{:.3f} S={:.3f},{:.3f},{:.3f}", count, name, narrow(family.parent.to_string()),
                                  t[0], t[1], t[2], t[3], t[4], t[5], t[6], t[8], t[9], t[10]));
    }
    // Which of its lists have the pose, by comparing them with what was asked above.
    const auto* const base = reinterpret_cast<const std::byte*>(mesh);
    for (int offset = 0; offset < mesh->get_class()->get_properties_size(); offset += 8) {
        ArrayHeader list{};
        if (!read(base + offset, &list) || list.count != count || list.capacity < count || list.capacity > 4 * count) continue;
        std::vector<std::array<float, 12>> pose(count);
        int same = 0;
        if (read(list.data, pose.data(), pose.size())) {
            for (int i = 0; i < count; ++i) same += std::fabs(pose[i][4] - places[i][4]) + std::fabs(pose[i][5] - places[i][5]) + std::fabs(pose[i][6] - places[i][6]) < 0.1f;
        }
        std::array<std::int32_t, 24> around{};
        read(base + offset - 32, around.data(), around.size());
        std::string text;
        for (const auto word : around) text += std::format(" {:x}", static_cast<std::uint32_t>(word));
        out.push_back(std::format("  list at {:#x}: {} bones in the same place. From 32 bytes before:{}", offset, same, text));
    }
}

// Numbers that are not of single precision are not written.
void list_set(const Request& request, Lines& out) {
    Object* const object = find_object(request.subject);
    if (!object) return;
    const std::wstring name = widen(request.filter);
    const auto* const property = object->get_class()->find_property(name);
    const auto type = property ? property->get_class()->get_fname()->to_string() : std::wstring{};
    const std::string& value = request.arguments[0];
    if (type == L"BoolProperty" && (value == "on" || value == "off")) object->set_bool_property(name, value == "on");
    else if (type == L"FloatProperty" && value != "on" && value != "off") *object->get_property_data<float>(name) = std::stof(value);
    else return out.push_back("ERROR no such property for this value");
    out.push_back("done");
}

void answer(const Request& request, Lines& out) {
    switch (request.verb) {
    case Verb::classes: list_classes(request, out); break;
    case Verb::describe: describe_class(request, out); break;
    case Verb::objects: list_objects(request, out); break;
    case Verb::values: list_values(request, out); break;
    case Verb::components: list_components(request, out); break;
    case Verb::cvars: list_variables(request, out); break;
    case Verb::bones: list_bones(request, out); break;
    case Verb::set: list_set(request, out); break;
    case Verb::go:
    case Verb::touch:
    case Verb::view: break; // answered by the explorer itself
    case Verb::call: call_function(request, out); break;
    case Verb::run:
        API::get()->execute_command(widen(request.subject));
        out.push_back("done");
        break;
    case Verb::config: { // the last line wins, and the plugin rereads the file by itself
        std::ofstream file(API::get()->get_persistent_dir(kSettingsFile), std::ios::app);
        file << "\n" << request.subject << "\n";
        out.push_back(file.flush() ? "done" : "ERROR not written");
        break;
    }
    }
}

// The lists follow pointers of a game nobody has the source of. A mistake in one
// of them costs that list, not the game.
Object* find_guarded(const std::string& path) {
    Object* const object = find_object(path);
    return object && object->get_class()->find_function(L"K2_GetActorLocation") ? object : nullptr;
}

void walk_to(Vec3 place, float yaw) {
    Object* const cheats = find_object("controller.CheatManager");
    if (!cheats) return;
    std::array<float, 6> call{place.x, place.y, place.z, 0, yaw, 0};
    cheats->call_function(L"BugItGo", call.data());
}

bool answer_guarded(const Request& request, Lines& out) {
    __try {
        answer(request, out);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

const char* verb_name(Verb verb) {
    switch (verb) {
    case Verb::classes: return "classes";
    case Verb::describe: return "class";
    case Verb::objects: return "objects";
    case Verb::values: return "values";
    case Verb::components: return "components";
    case Verb::cvars: return "cvars";
    case Verb::view: return "view";
    case Verb::call: return "call";
    case Verb::run: return "run";
    case Verb::config: return "config";
    case Verb::bones: return "bones";
    case Verb::go: return "goto";
    case Verb::touch: return "touch";
    case Verb::set: return "set";
    }
    return "";
}

} // namespace

std::unique_ptr<Explorer> Explorer::from_environment() {
    const std::filesystem::path requests = environment(L"COC2018VR_EXPLORE");
    const std::filesystem::path out = environment(L"COC2018VR_EXPLORE_OUT");
    if (requests.empty() || out.empty()) return nullptr;

    const auto& api = API::get();
    std::ifstream stream(requests, std::ios::binary);
    const std::string text{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    ParsedRequests parsed = parse_requests(text);
    if (!stream.is_open()) parsed.errors.push_back("could not read the file of requests");
    std::FILE* const file = _wfsopen((out / L"explore.txt").c_str(), L"wb", _SH_DENYWR);
    if (!file) parsed.errors.push_back("could not write explore.txt");
    for (const auto& error : parsed.errors) api->log_error("[coc2018vr] explore: %s", error.c_str());
    if (!parsed.errors.empty()) {
        if (file) std::fclose(file);
        return nullptr;
    }
    api->log_info("[coc2018vr] explore: on, %d requests", static_cast<int>(parsed.requests.size()));
    return std::unique_ptr<Explorer>(new Explorer(std::move(parsed.requests), file));
}

bool Explorer::has_new_requests() {
    static const bool possible = !environment(L"COC2018VR_SIM_NEXT").empty();
    if (!possible) return false;
    static int last = 0;
    const HMODULE headset = GetModuleHandleW(L"coc2018vr_headset.dll");
    const auto number = headset ? reinterpret_cast<int (*)()>(GetProcAddress(headset, "coc2018vr_script_number")) : nullptr;
    if (!number) return false;
    const int current = number();
    return std::exchange(last, current) != current;
}

Explorer::Explorer(std::vector<Request> requests, std::FILE* out) : requests_(std::move(requests)), out_(out) {}
Explorer::~Explorer() { std::fclose(out_); }

// The time of the script of the simulated headset, if there is one, so that a
// request can be made in the middle of what the script does.
double Explorer::time() const {
    if (const HMODULE headset = GetModuleHandleW(L"coc2018vr_headset.dll")) {
        if (const auto function = reinterpret_cast<double (*)()>(GetProcAddress(headset, "coc2018vr_script_time"))) return function();
    }
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - started_).count();
}

void Explorer::see(int eye, Vec3 position, Rotator rotation) { eyes_[eye] = {position, rotation}; }

std::string Explorer::go(const Request& request) const {
    Object* const object = find_guarded(request.subject);
    if (!object) return "no such actor";
    Vec3 place;
    object->call_function(L"K2_GetActorLocation", &place);
    const float distance = std::stof(request.arguments[0]);
    float yaw;
    if (request.arguments[1] == "front") {
        Rotator facing;
        object->call_function(L"K2_GetActorRotation", &facing);
        yaw = shortest(facing.yaw + 180);
    } else {
        yaw = std::stof(request.arguments[1]);
    }
    place = place + rotate(quat_from_rotator({0, yaw, 0}), {-distance, 0, 0}) + Vec3{0, 0, 20};
    walk_to(place, yaw);
    return {};
}

// Moves a hand of the simulated headset to a point between the object and the
// eyes, this far from the object, and aims it at the object.
std::string Explorer::touch(const Request& request) const {
    using Move = void (*)(int, const float*, const float*);
    const HMODULE headset = GetModuleHandleW(L"coc2018vr_headset.dll");
    const auto move = headset ? reinterpret_cast<Move>(GetProcAddress(headset, "coc2018vr_move_hand")) : nullptr;
    if (!move) return "only with the simulated headset";
    Object* const object = find_guarded(request.subject);
    if (!object) return "no such actor";
    if (eyes_.size() != 2) return "no view yet";
    Vec3 place;
    object->call_function(L"K2_GetActorLocation", &place);
    const Eye &one = eyes_.begin()->second, &other = eyes_.rbegin()->second;
    const Vec3 thing = rotate(inverse(quat_from_rotator(one.rotation)), place - (one.position + other.position) * 0.5f);
    const float away = length(thing);
    if (away < 1) return "it is at the eyes";
    const Vec3 hand = position_to_openxr(thing * (1 - std::stof(request.arguments[1]) / away));
    const Quat turn = rotation_to_openxr(quat_from_rotator({std::asin(thing.z / away) * 57.2957795f, std::atan2(thing.y, thing.x) * 57.2957795f, 0}));
    move(request.arguments[0] == "left" ? 0 : 1, &hand.x, &turn.x);
    return {};
}

void Explorer::tick() {
    const double now = time();
    if (next_ == requests_.size()) return;
    while (next_ < requests_.size() && requests_[next_].time <= now) {
        const Request& request = requests_[next_++];
        Lines lines;
        if (request.verb == Verb::view) {
            for (const auto& [eye, seen] : eyes_) {
                lines.push_back(std::format("  eye {}: X={} Y={} Z={} Pitch={} Yaw={} Roll={}", eye, seen.position.x, seen.position.y, seen.position.z,
                                            seen.rotation.pitch, seen.rotation.yaw, seen.rotation.roll));
            }
        }
        if (request.verb == Verb::go || request.verb == Verb::touch) {
            const std::string problem = request.verb == Verb::go ? go(request) : touch(request);
            lines.push_back(problem.empty() ? "done" : "ERROR " + problem);
        }
        const bool complete = answer_guarded(request, lines);
        std::string asked = std::string(verb_name(request.verb)) + " " + request.subject;
        if (request.filter != "*") asked += " " + request.filter;
        for (const auto& argument : request.arguments) asked += " " + argument;
        std::fprintf(out_, "== %.1f s, line %d: %s\n", now, request.line, asked.c_str());
        for (const auto& line : lines) std::fprintf(out_, "%s\n", line.c_str());
        if (!complete) std::fputs("ERROR stopped here: invalid memory\n", out_);
        else if (lines.empty()) std::fputs("nothing found\n", out_);
        std::fflush(out_);
    }
}

} // namespace coc
