// Silences one process in the volume mixer of Windows.
#pragma once

#include <audiopolicy.h>
#include <windows.h>
#include <wrl/client.h>

#include <filesystem>
#include <string>
#include <vector>

namespace coc::run {

class Silence {
public:
    // Windows remembers the mute for the next time the program opens. The note
    // is a file that exists while a mute is ours: if this program dies, the next
    // one knows that the player did not ask for it.
    Silence(DWORD process, std::filesystem::path note) : process_(process), note_(std::move(note)) {}

    // Mutes what the process opened since the last call and returns how many
    // sessions that was. A process has no session until it uses the sound.
    int update();
    bool has_session() const { return !sessions_.empty(); }
    // Whether the player had muted one of them.
    bool found_muted() const;
    // Returns false if one is not as it was.
    bool undo();

private:
    struct Session {
        std::wstring id;
        Microsoft::WRL::ComPtr<ISimpleAudioVolume> volume;
        BOOL was_muted{};
    };
    DWORD process_;
    std::filesystem::path note_;
    std::vector<Session> sessions_;
};

} // namespace coc::run
