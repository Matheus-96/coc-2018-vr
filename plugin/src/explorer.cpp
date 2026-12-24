#include "explorer.hpp"

#include <uevr/API.hpp>

#include <windows.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <format>
#include <fstream>
#include <iterator>
#include <share.h>
#include <string>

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
// UByteProperty::Enum and UEnum::Names, in Unreal 4.15. UEVR does not give them.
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

std::string value_text(const Property* property, const std::byte* address, int depth);

std::string struct_text(const API::UStruct* type, const std::byte* address, int depth) {
    if (depth >= kMaximumDepth) return "{...}";
    std::string text;
    for (const auto* level = type; level; level = level->get_super_struct()) {
        for (const auto* property : own_properties(level)) {
            text += (text.empty() ? "" : ", ") + name_of(property) + "=" + value_text(property, address + property->get_offset(), depth + 1);
        }
    }
    return "{" + text + "}";
}

template <typename T> std::string number_text(const std::byte* address) {
    T value{};
    return read(address, &value) ? std::format("{}", value) : "?";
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
        // Only pointers have a size that is known here.
        if (type_of(inner) != "ObjectProperty" || depth > 0) return text;
        for (int i = 0; i < std::min(value.count, kMaximumElements); ++i) text += std::format("\n      [{}] {}", i, value_text(inner, value.data + i * sizeof(void*), depth + 1));
        return text;
    }
    return "(" + type + ")";
}

// The object that the property holds, or null.
Object* follow(const Object* from, const PathStep& step) {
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

// Starts at the pawn, the controller, the engine or the first object of a class.
Object* find_object(const std::string& path) {
    const auto steps = parse_path(path);
    if (steps.empty()) return nullptr;
    Object* object;
    if (steps[0].name == "pawn") object = API::get()->get_local_pawn(0);
    else if (steps[0].name == "controller") object = API::get()->get_player_controller(0);
    else if (steps[0].name == "engine") object = API::get()->get_engine();
    else {
        const auto found = instances(find_class(steps[0].name));
        const std::size_t index = steps[0].index.value_or(0);
        object = index < found.size() ? found[index] : nullptr;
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
            out.push_back("  " + name_of(type) + "." + name_of(property) + " = " + value_text(property, reinterpret_cast<const std::byte*>(object) + property->get_offset(), 0));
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

void answer(const Request& request, Lines& out) {
    switch (request.verb) {
    case Verb::classes: list_classes(request, out); break;
    case Verb::describe: describe_class(request, out); break;
    case Verb::objects: list_objects(request, out); break;
    case Verb::values: list_values(request, out); break;
    case Verb::components: list_components(request, out); break;
    case Verb::run:
        API::get()->execute_command(widen(request.subject));
        out.push_back("done");
        break;
    }
}

// The lists follow pointers of a game nobody has the source of. A mistake in one
// of them costs that list, not the game.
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
    case Verb::run: return "run";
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

void Explorer::tick() {
    if (next_ == requests_.size()) return;
    const double now = time();
    while (next_ < requests_.size() && requests_[next_].time <= now) {
        const Request& request = requests_[next_++];
        Lines lines;
        const bool complete = answer_guarded(request, lines);
        std::fprintf(out_, "== %.1f s, line %d: %s %s %s\n", now, request.line, verb_name(request.verb), request.subject.c_str(), request.filter.c_str());
        for (const auto& line : lines) std::fprintf(out_, "%s\n", line.c_str());
        if (!complete) std::fputs("ERROR stopped here: invalid memory\n", out_);
        else if (lines.empty()) std::fputs("nothing found\n", out_);
        std::fflush(out_);
    }
}

} // namespace coc
