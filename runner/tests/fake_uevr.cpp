// Stands in for both libraries of UEVR. As the backend, it writes what the
// simulated headset would, and where the game is running.
#include <windows.h>

#include <fstream>
#include <string>

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID) {
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    char path[1024]{}, out[1024]{}, runtime[1024]{}, desktop[256]{}, explore[1024]{};
    GetModuleFileNameA(module, path, sizeof(path));
    if (!std::string(path).ends_with("UEVRBackend.dll")) return TRUE;
    GetEnvironmentVariableA("COC2018VR_SIM_OUT", out, sizeof(out));
    GetEnvironmentVariableA("XR_RUNTIME_JSON", runtime, sizeof(runtime));
    GetEnvironmentVariableA("COC2018VR_EXPLORE", explore, sizeof(explore));
    GetUserObjectInformationA(GetThreadDesktop(GetCurrentThreadId()), UOI_NAME, desktop, sizeof(desktop), nullptr);
    std::ofstream(std::string(out) + "\\seen.txt", std::ios::binary) << (GetModuleHandleA("openxr_loader.dll") ? "loader first\n" : "no loader\n")
                                                   << "desktop " << desktop << "\nruntime " << runtime << "\nexplore " << explore << "\n";
    char absent[1024]{};
    if (GetEnvironmentVariableA("FAKE_EXPECT_NO", absent, sizeof(absent)) && GetFileAttributesA(absent) == INVALID_FILE_ATTRIBUTES) {
        std::ofstream(std::string(out) + "\\seen.txt", std::ios::app) << "plugin absent\n";
    }
    std::ofstream log(std::string(out) + "\\headset.log");
    log << "00:00:00.000 script test.txt\n";
    char mode[64]{};
    GetEnvironmentVariableA("FAKE_GAME", mode, sizeof(mode));
    if (std::string(mode).empty() || std::string(mode).starts_with("quits")) log << "00:00:01.000 script finished\n";
    return TRUE;
}
