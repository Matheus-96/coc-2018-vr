// Stands in for the game: opens a window of the same class, writes over a save
// and stays open. FAKE_GAME says what goes wrong.
#include <windows.h>

#include <cstdlib>
#include <fstream>
#include <string>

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
    type.lpfnWndProc = DefWindowProcW;
    type.hInstance = instance;
    type.lpszClassName = L"UnrealWindow";
    RegisterClassW(&type);
    if (environment("FAKE_GAME") == "no window") Sleep(INFINITE);
    CreateWindowW(L"UnrealWindow", L"game", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 200, 200, nullptr, nullptr, instance, nullptr);
    if (environment("FAKE_GAME") == "crash") {
        Sleep(500);
        return 3;
    }
    MSG message;
    while (GetMessageW(&message, nullptr, 0, 0) > 0) DispatchMessageW(&message);
    return 0;
}
