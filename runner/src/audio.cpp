#include "audio.hpp"

#include <mmdeviceapi.h>

#include <algorithm>
#include <fstream>

using Microsoft::WRL::ComPtr;

namespace coc::run {

int Silence::update() {
    int found = 0;
    ComPtr<IMMDeviceEnumerator> devices;
    ComPtr<IMMDeviceCollection> outputs;
    UINT output_count{};
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&devices))) ||
        FAILED(devices->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &outputs)) || FAILED(outputs->GetCount(&output_count))) {
        return 0;
    }
    for (UINT i = 0; i < output_count; ++i) {
        ComPtr<IMMDevice> output;
        ComPtr<IAudioSessionManager2> manager;
        ComPtr<IAudioSessionEnumerator> list;
        int count{};
        if (FAILED(outputs->Item(i, &output)) ||
            FAILED(output->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr, &manager)) ||
            FAILED(manager->GetSessionEnumerator(&list)) || FAILED(list->GetCount(&count))) {
            continue;
        }
        for (int j = 0; j < count; ++j) {
            ComPtr<IAudioSessionControl> control;
            ComPtr<IAudioSessionControl2> details;
            DWORD owner{};
            if (FAILED(list->GetSession(j, &control)) || FAILED(control.As(&details)) || FAILED(details->GetProcessId(&owner)) ||
                owner != process_) {
                continue;
            }
            LPWSTR text{};
            if (FAILED(details->GetSessionInstanceIdentifier(&text))) continue;
            Session session{text};
            CoTaskMemFree(text);
            if (std::ranges::find(sessions_, session.id, &Session::id) != sessions_.end()) continue;
            if (FAILED(control.As(&session.volume)) || FAILED(session.volume->GetMute(&session.was_muted))) continue;
            if (std::filesystem::exists(note_)) session.was_muted = FALSE;
            if (!session.was_muted) std::ofstream(note_) << "The game was muted by a test. See docs/testes-no-jogo.md.\n";
            if (FAILED(session.volume->SetMute(TRUE, nullptr))) continue; // tried again at the next call
            sessions_.push_back(std::move(session));
            ++found;
        }
    }
    return found;
}

bool Silence::found_muted() const {
    return std::ranges::any_of(sessions_, [](const Session& session) { return session.was_muted != FALSE; });
}

bool Silence::undo() {
    bool undone = true;
    for (const Session& session : sessions_) {
        BOOL muted{};
        undone &= SUCCEEDED(session.volume->SetMute(session.was_muted, nullptr)) && SUCCEEDED(session.volume->GetMute(&muted)) &&
                  muted == session.was_muted;
    }
    std::error_code ignored;
    if (undone && has_session()) std::filesystem::remove(note_, ignored);
    sessions_.clear();
    return undone;
}

} // namespace coc::run
