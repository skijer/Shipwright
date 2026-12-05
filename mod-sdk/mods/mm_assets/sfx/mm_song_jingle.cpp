#include "mm_song_jingle.h"
#include "mm_sfx_service.h"

extern "C" {
#include "macros.h"
#include "variables.h"
}

namespace {

#include "mm_song_jingles.inc.h"

constexpr uint8_t PitchRelease = 0xFF;
constexpr f32 TicksPerQuarter = 48.0f;

struct JinglePlayback {
    const Jingle* jingle = nullptr;
    uint16_t index = 0;
    uint8_t instrument = 0;
    f32 ticksToNext = 0.0f;
    f32 ticksToRelease = 0.0f;
    f32 ticksPerUpdate = 0.0f;
    bool isSounding = false;
};

JinglePlayback sPlayback;
// The synthesizer reads both while the note sounds.
f32 sBend = 1.0f;
f32 sVolume = 1.0f;

// A sequence at `tempo` quarter notes a minute runs tempo * 48 / 60 ticks a second; one update covers
// R_UPDATE_RATE sixtieths of one.
f32 TicksPerUpdate(uint8_t tempo) {
    return (tempo * TicksPerQuarter / 60.0f) * (R_UPDATE_RATE / 60.0f);
}

void ReleaseNote() {
    if (sPlayback.isSounding) {
        MmSfxService_PlayOcarinaNote(sPlayback.instrument, PitchRelease, &sBend, &sVolume);
        sPlayback.isSounding = false;
    }
}

void Stop() {
    ReleaseNote();
    sPlayback = {};
}

void StrikeNote(const JingleNote& note) {
    sVolume = note.velocity / 127.0f;
    sPlayback.isSounding =
        MmSfxService_PlayOcarinaNote(sPlayback.instrument, static_cast<uint8_t>(note.semitone), &sBend, &sVolume);
    sPlayback.ticksToRelease = note.delay - ((static_cast<uint32_t>(note.gate) * note.delay) >> 8);
}

void AdvanceToNextEvent() {
    while (sPlayback.ticksToNext <= 0.0f) {
        if (sPlayback.index >= sPlayback.jingle->count) {
            Stop();
            return;
        }
        const JingleNote& note = sPlayback.jingle->notes[sPlayback.index++];
        sPlayback.ticksToNext += note.delay;
        if (note.semitone == JINGLE_REST) {
            ReleaseNote();
        } else {
            StrikeNote(note);
        }
    }
}

void UpdateJingle() {
    if (sPlayback.jingle == nullptr) {
        return;
    }
    if (sPlayback.isSounding) {
        sPlayback.ticksToRelease -= sPlayback.ticksPerUpdate;
        if (sPlayback.ticksToRelease <= 0.0f) {
            ReleaseNote();
        }
    }
    sPlayback.ticksToNext -= sPlayback.ticksPerUpdate;
    AdvanceToNextEvent();
}

bool SingJingle(uint8_t instrumentId, int32_t songId) {
    if (instrumentId == 0 || songId < 0 || songId >= static_cast<int32_t>(ARRAY_COUNT(sJingles)) ||
        sJingles[songId].notes == nullptr) {
        return false;
    }
    Stop();
    sPlayback.jingle = &sJingles[songId];
    sPlayback.instrument = instrumentId;
    sPlayback.ticksPerUpdate = TicksPerUpdate(sJingles[songId].tempo);
    AdvanceToNextEvent();
    if (!sPlayback.isSounding) {
        Stop();
        return false;
    }
    return true;
}

} // namespace

void MmSongJingle_Init(const SOHModApi* api) {
    api->PublishService(MM_SONG_JINGLE_SERVICE, reinterpret_cast<void*>(&SingJingle));
    SOH_REGISTER_HOOK(api, OnGameFrameUpdate, UpdateJingle);
    SOH_REGISTER_HOOK(api, OnPlayDestroy, Stop);
}
