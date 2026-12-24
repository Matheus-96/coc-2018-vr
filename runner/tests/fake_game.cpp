// Stands in for the game: opens a window of the same class, writes over a save
// and stays open. FAKE_GAME says what it does instead.
#include <windows.h>

#include <cstdlib>
#include <fstream>
#include <string>

namespace {

LRESULT CALLBACK handle(HWND window, UINT message, WPARAM first, LPARAM second) {
    static bool up = false;
    if (message == WM_KEYDOWN && first == VK_UP) up = true;
    if (message == WM_KEYDOWN && first == VK_RETURN && up) PostQuitMessage(0);
    return DefWindowProcW(window, message, first, second);
}

} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR, int) {
    const auto environment = [](const char* name) {
        char value[1024]{};
        GetEnvironmentVariableA(name, value, sizeof(value));
        return std::string(value);
    };
    const std::string saves = environment("FAKE_SAVED") + "\\SaveGames\\";
    std::ofstream(saves + "slot0.sav") << "tested";
    std::ofstream(saves + "slot1.sav") << "new";

    WNDCLASSW type{};
    type.lpfnWndProc = handle;
    type.hInstance = instance;
    type.lpszClassName = L"UnrealWindow";
    RegisterClassW(&type);
    if (environment("FAKE_GAME") == "no window") Sleep(INFINITE);
    CreateWindowW(L"UnrealWindow", L"game", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 200, 200, nullptr, nullptr, instance, nullptr);
    if (environment("FAKE_GAME") == "crash") {
        Sleep(500);
        return 3;
    }
    if (environment("FAKE_GAME").starts_with("quits")) {
        while (GetFileAttributesA((environment("COC2018VR_SIM_OUT") + "\\headset.log").c_str()) == INVALID_FILE_ATTRIBUTES) Sleep(50);
        Sleep(1000);
        if (environment("FAKE_GAME") == "quits") return 0;
        const std::string report = environment("FAKE_SAVED") + "\\Logs\\UE4CC-new";
        CreateDirectoryA((environment("FAKE_SAVED") + "\\Logs").c_str(), nullptr);
        CreateDirectoryA(report.c_str(), nullptr);
        std::ofstream(report + "\\CrashContext.runtime-xml") << "error";
        return 0;
    }
    MSG message;
    while (GetMessageW(&message, nullptr, 0, 0) > 0) DispatchMessageW(&message);
    return 0;
}
