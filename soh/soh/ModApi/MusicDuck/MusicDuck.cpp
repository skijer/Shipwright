#include "MusicDuck.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <map>
#include <string>

#include <libultraship/bridge/consolevariablebridge.h>

#include "soh/cvar_prefixes.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"

extern "C" {
#include "z64.h"
}

namespace {

constexpr float kFullVolume = 1.0f;
// A hitch longer than this finishes no fade in one step.
constexpr float kMaxStepSeconds = 0.1f;

struct Duck {
    float volume;
    float targetVolume;
    float fadeSecondsLeft;
    bool isReleased;
};

struct MusicPlayer {
    uint8_t seqPlayer;
    const char* sliderCvar;
};

const MusicPlayer kMusicPlayers[] = {
    { SEQ_PLAYER_BGM_MAIN, CVAR_SETTING("Volume.MainMusic") },
    { SEQ_PLAYER_BGM_SUB, CVAR_SETTING("Volume.SubMusic") },
};

std::map<std::string, Duck> sDucks;
bool sIsMusicLowered = false;
std::chrono::steady_clock::time_point sLastStep = std::chrono::steady_clock::now();

void FadeDuck(Duck& duck, float targetVolume, float fadeSeconds) {
    duck.targetVolume = targetVolume;
    duck.fadeSecondsLeft = std::max(fadeSeconds, 0.0f);
}

void StepDuck(Duck& duck, float seconds) {
    if (duck.fadeSecondsLeft <= seconds) {
        duck.volume = duck.targetVolume;
        duck.fadeSecondsLeft = 0.0f;
        return;
    }
    duck.volume += (duck.targetVolume - duck.volume) * seconds / duck.fadeSecondsLeft;
    duck.fadeSecondsLeft -= seconds;
}

float GetLoweredVolume() {
    float volume = kFullVolume;

    for (const auto& [owner, duck] : sDucks) {
        volume = std::min(volume, duck.volume);
    }
    return volume;
}

// OoT squares a channel's volume after the game volume scales it (audio_effects.c): the root keeps volume an amplitude.
// The music sliders set the same game volume, so it is rebuilt from them every step.
void ApplyToMusicPlayers(float volume) {
    const float scale = std::sqrt(volume);

    for (const MusicPlayer& player : kMusicPlayers) {
        const float gameVolume = (float)CVarGetInteger(player.sliderCvar, 100) / 100.0f * scale;

        if (Audio_GetGameVolume(player.seqPlayer) != gameVolume) {
            Audio_SetGameVolume(player.seqPlayer, gameVolume);
        }
    }
}

float TakeStepSeconds() {
    const auto now = std::chrono::steady_clock::now();
    const float seconds = std::chrono::duration<float>(now - sLastStep).count();

    sLastStep = now;
    return std::min(seconds, kMaxStepSeconds);
}

void StepDucks() {
    const float seconds = TakeStepSeconds();

    if (sDucks.empty() && !sIsMusicLowered) {
        return;
    }
    for (auto entry = sDucks.begin(); entry != sDucks.end();) {
        StepDuck(entry->second, seconds);
        const bool isOver = entry->second.isReleased && entry->second.volume >= kFullVolume;
        entry = isOver ? sDucks.erase(entry) : std::next(entry);
    }
    ApplyToMusicPlayers(GetLoweredVolume());
    sIsMusicLowered = !sDucks.empty();
}

} // namespace

extern "C" bool MusicDuck_Request(const char* owner, float volume, float fadeSeconds) {
    if (owner == nullptr || std::isnan(volume)) {
        return false;
    }
    Duck& duck = sDucks.try_emplace(owner, Duck{ kFullVolume, kFullVolume, 0.0f, false }).first->second;
    duck.isReleased = false;
    FadeDuck(duck, std::clamp(volume, 0.0f, kFullVolume), fadeSeconds);
    return true;
}

extern "C" void MusicDuck_Release(const char* owner, float fadeSeconds) {
    if (owner == nullptr) {
        return;
    }
    const auto entry = sDucks.find(owner);
    if (entry == sDucks.end()) {
        return;
    }
    entry->second.isReleased = true;
    FadeDuck(entry->second, kFullVolume, fadeSeconds);
}

void MusicDuck_Init() {
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnGameFrameUpdate>(StepDucks);
    // Mods load once per run; a file closing ends every duck, so an owner that went quiet can't keep the music down.
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnExitGame>([](int32_t fileNum) { sDucks.clear(); });
}
