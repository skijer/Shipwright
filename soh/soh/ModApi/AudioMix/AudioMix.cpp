#include "AudioMix.h"

#include <algorithm>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <vector>

#include <libultraship/bridge/consolevariablebridge.h>

#include "soh/cvar_prefixes.h"
#include "soh/Enhancements/audio/AudioSettings.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"

namespace {

struct Registration {
    SOHAudioMixFunc callback;
    std::string volumeCvar;
    const char* groupCvar;
    float gain;
};

const char* GroupCvar(uint8_t group) {
    switch (group) {
        case SOH_AUDIO_GROUP_MUSIC:
            return CVAR_SETTING("Volume.MainMusic");
        case SOH_AUDIO_GROUP_SUB_MUSIC:
            return CVAR_SETTING("Volume.SubMusic");
        case SOH_AUDIO_GROUP_FANFARE:
            return CVAR_SETTING("Volume.Fanfare");
        default:
            return CVAR_SETTING("Volume.SFX");
    }
}

// The game thread registers and refreshes gains while the audio thread mixes, so both hold this lock.
std::mutex sRegistrationsLock;
std::deque<Registration> sRegistrations;
std::vector<int16_t> sScratch;

float ReadVolume(const char* cvar) {
    return static_cast<float>(CVarGetInteger(cvar, 100)) / 100.0f;
}

void RefreshGains() {
    const float master = AudioSettings_GetMasterVolume();
    const std::lock_guard<std::mutex> lock(sRegistrationsLock);

    for (Registration& registration : sRegistrations) {
        float gain = master * ReadVolume(registration.groupCvar);
        if (!registration.volumeCvar.empty()) {
            gain *= ReadVolume(registration.volumeCvar.c_str());
        }
        registration.gain = gain;
    }
}

int16_t AddSaturating(int16_t mixed, int32_t addition) {
    const int32_t sum = mixed + addition;
    if (sum > INT16_MAX) {
        return INT16_MAX;
    }
    if (sum < INT16_MIN) {
        return INT16_MIN;
    }
    return static_cast<int16_t>(sum);
}

} // namespace

bool AudioMix_RegisterInGroup(SOHAudioMixFunc callback, uint8_t group, const char* volumeCvar) {
    if (callback == nullptr || group >= SOH_AUDIO_GROUP_MAX) {
        return false;
    }
    {
        const std::lock_guard<std::mutex> lock(sRegistrationsLock);
        sRegistrations.push_back(
            Registration{ callback, volumeCvar != nullptr ? volumeCvar : "", GroupCvar(group), 1.0f });
    }
    RefreshGains();
    return true;
}

bool AudioMix_Register(SOHAudioMixFunc callback) {
    return AudioMix_RegisterInGroup(callback, SOH_AUDIO_GROUP_SFX, nullptr);
}

void AudioMix_Run(int16_t* samples, uint32_t frameCount) {
    const std::lock_guard<std::mutex> lock(sRegistrationsLock);
    if (sRegistrations.empty() || frameCount == 0) {
        return;
    }

    const size_t needed = static_cast<size_t>(frameCount) * 2;
    if (sScratch.size() < needed) {
        sScratch.resize(needed);
    }

    for (const Registration& registration : sRegistrations) {
        if (registration.gain <= 0.0f) {
            continue;
        }

        std::fill_n(sScratch.begin(), needed, static_cast<int16_t>(0));
        registration.callback(sScratch.data(), frameCount);

        for (size_t sample = 0; sample < needed; ++sample) {
            if (sScratch[sample] != 0) {
                samples[sample] =
                    AddSaturating(samples[sample], static_cast<int32_t>(sScratch[sample] * registration.gain));
            }
        }
    }
}

void AudioMix_Init(void) {
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnGameFrameUpdate>(RefreshGains);
}
