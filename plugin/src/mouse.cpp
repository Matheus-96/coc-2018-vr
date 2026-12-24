#include "mouse.hpp"

#include <windows.h>
#include <atomic>

#include <cstring>

namespace coc {
namespace {

std::atomic<bool> g_ours = false;
std::atomic<std::uint64_t> g_cursor = 0; // on the screen
BOOL(WINAPI* g_real)(LPPOINT) = nullptr;

BOOL WINAPI cursor_of_the_game(LPPOINT point) {
    if (!g_ours || !point) return g_real(point);
    const std::uint64_t at = g_cursor;
    *point = {static_cast<LONG>(static_cast<std::int32_t>(at >> 32)), static_cast<LONG>(static_cast<std::int32_t>(at))};
    return TRUE;
}

// Only the executable of the game calls it, and not UEVR or anything else.
bool take_cursor_of_the_game() {
    auto* const base = reinterpret_cast<std::byte*>(GetModuleHandleW(nullptr));
    const auto* const dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    const auto* const headers = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    const auto& directory = headers->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!directory.VirtualAddress) return false;
    for (auto* library = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR*>(base + directory.VirtualAddress); library->Name; ++library) {
        if (_stricmp(reinterpret_cast<const char*>(base + library->Name), "user32.dll") != 0 || !library->OriginalFirstThunk) continue;
        auto* name = reinterpret_cast<const IMAGE_THUNK_DATA*>(base + library->OriginalFirstThunk);
        auto* address = reinterpret_cast<IMAGE_THUNK_DATA*>(base + library->FirstThunk);
        for (; name->u1.AddressOfData; ++name, ++address) {
            if (IMAGE_SNAP_BY_ORDINAL(name->u1.Ordinal)) continue;
            const auto* const imported = reinterpret_cast<const IMAGE_IMPORT_BY_NAME*>(base + name->u1.AddressOfData);
            if (std::strcmp(imported->Name, "GetCursorPos") != 0) continue;
            DWORD protection;
            if (!VirtualProtect(&address->u1.Function, sizeof(address->u1.Function), PAGE_READWRITE, &protection)) return false;
            g_real = reinterpret_cast<decltype(g_real)>(address->u1.Function);
            address->u1.Function = reinterpret_cast<ULONG_PTR>(&cursor_of_the_game);
            VirtualProtect(&address->u1.Function, sizeof(address->u1.Function), protection, &protection);
            return true;
        }
    }
    return false;
}

BOOL CALLBACK find_window(HWND window, LPARAM found) {
    DWORD process = 0;
    GetWindowThreadProcessId(window, &process);
    wchar_t type[32]{};
    if (process != GetCurrentProcessId() || !IsWindowVisible(window) || !GetClassNameW(window, type, 32) || std::wcscmp(type, L"UnrealWindow") != 0) return TRUE;
    *reinterpret_cast<HWND*>(found) = window;
    return FALSE;
}

} // namespace

std::optional<Pixel> Mouse::size() {
    if (!window_ || !IsWindow(static_cast<HWND>(window_))) {
        HWND found = nullptr;
        EnumWindows(find_window, reinterpret_cast<LPARAM>(&found));
        window_ = found;
    }
    RECT area{};
    if (!window_ || !GetClientRect(static_cast<HWND>(window_), &area) || area.right <= 0 || area.bottom <= 0) return std::nullopt;
    return Pixel{area.right, area.bottom};
}

void Mouse::send(unsigned message, std::uintptr_t held) {
    PostMessageW(static_cast<HWND>(window_), message, held, MAKELPARAM(at_.x, at_.y));
}

void Mouse::move(Pixel at) {
    if (!window_) return;
    if (!hooked_ && !g_real) hooked_ = take_cursor_of_the_game();
    at_ = at;
    POINT screen{at.x, at.y};
    ClientToScreen(static_cast<HWND>(window_), &screen);
    g_cursor = static_cast<std::uint64_t>(static_cast<std::uint32_t>(screen.x)) << 32 | static_cast<std::uint32_t>(screen.y);
    g_ours = g_real != nullptr;
    send(WM_MOUSEMOVE, down_ ? MK_LBUTTON : 0);
}

void Mouse::press(bool down) {
    if (!window_ || down == down_) return;
    down_ = down;
    send(down ? WM_LBUTTONDOWN : WM_LBUTTONUP, down ? MK_LBUTTON : 0);
}

void Mouse::wake() {
    if (!window_) return;
    send(WM_XBUTTONDOWN, MAKEWPARAM(MK_XBUTTON2, XBUTTON2));
    send(WM_XBUTTONUP, MAKEWPARAM(0, XBUTTON2));
}

void Mouse::leave() {
    press(false);
    g_ours = false;
}

} // namespace coc
