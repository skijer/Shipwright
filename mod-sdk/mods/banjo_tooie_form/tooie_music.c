#include "tooie_music.h"

#include <math.h>
#include <string.h>

#define TUNE_SLOTS 4
#define COMMAND_RING 32
#define EVENT_BATCH 16
#define HOST_OUTPUT_RATE 32000
#define RENDER_CHUNK 256
#define NO_TRACK (-1)
// D_801242DC: the level music's volume under the player's tunes, 0 for each category below.
#define LEVEL_MUSIC_UNDER_TUNE 0.0f

_Static_assert((COMMAND_RING & (COMMAND_RING - 1)) == 0, "the ring is indexed with a mask");

typedef enum CommandKind {
    COMMAND_START,
    COMMAND_FADE,
    COMMAND_STOP,
} CommandKind;

typedef struct Command {
    CommandKind kind;
    uint8_t slot;
    BtMusic* music;
    float volume;
    float fadeSeconds;
    uint32_t start;
} Command;

// The audio thread's side of a slot; it owns the tune once started and destroys it when it stops.
typedef struct Tune {
    BtMusic* music;
    float volume;
    float targetVolume;
    float volumePerFrame;
    uint32_t start;
} Tune;

// The level music fades under a tune's category and back as func_800FE914 moves it (D_80124314's fade times). A
// boot's category ends when func_800C77DC fades its tune out, Wonderwing's when the tune stops.
typedef struct PlayedTrack {
    int32_t trackId;
    const char* category;
    float duckSeconds;
    float restoreSeconds;
    bool restoresOnFadeOut;
} PlayedTrack;

// Wonderwing (category 0xD) and the boots (0xA, func_800C77DC): Turbo Trainers, Wading Boots, Springy Step Shoes,
// Claw Clamber Boots. libbt's egg picks, hurt jingles and Clockwork Kazooie's tune stay unheard until tried in game.
static const PlayedTrack kPlayedTracks[] = {
    { 0xD, "banjo_tooie_form.wonderwing", 0.0f, 0.05f, false },
    { 0x1F, "banjo_tooie_form.boots", 0.5f, 0.5f, true },
    { 0x20, "banjo_tooie_form.boots", 0.5f, 0.5f, true },
    { 0x65, "banjo_tooie_form.boots", 0.5f, 0.5f, true },
    { 0x66, "banjo_tooie_form.boots", 0.5f, 0.5f, true },
    { 0x60, "banjo_tooie_form.mumbo_spell", 0.5f, 0.5f, true },
};

static const SOHModApi* sApi;
static Command sCommands[COMMAND_RING];
// One writer per cursor: the game thread moves the head, the audio thread the tail.
static volatile uint32_t sCommandHead;
static volatile uint32_t sCommandTail;
static Tune sTunes[TUNE_SLOTS];
static int32_t sSlotTracks[TUNE_SLOTS] = { NO_TRACK, NO_TRACK, NO_TRACK, NO_TRACK };
// Each slot's latest start, and the start whose tune ran out by itself, which the audio thread writes.
static uint32_t sSlotStarts[TUNE_SLOTS];
static volatile uint32_t sEndedStarts[TUNE_SLOTS];
static bool sSlotDucks[TUNE_SLOTS];
// OoT's pause softening of its BGM, which the tunes follow as the music they stand in for.
static volatile float sSoftening = 1.0f;

static bool QueueCommand(const Command* command) {
    const uint32_t head = sCommandHead;

    if (head - sCommandTail >= COMMAND_RING) {
        return false;
    }
    sCommands[head & (COMMAND_RING - 1)] = *command;
    sCommandHead = head + 1;
    return true;
}

static const PlayedTrack* FindPlayedTrack(int32_t trackId) {
    for (size_t index = 0; index < ARRAY_COUNT(kPlayedTracks); index++) {
        if (kPlayedTracks[index].trackId == trackId) {
            return &kPlayedTracks[index];
        }
    }
    return NULL;
}

static bool IsCategoryDucking(const char* category) {
    for (int32_t slot = 0; slot < TUNE_SLOTS; slot++) {
        if (sSlotDucks[slot] && strcmp(FindPlayedTrack(sSlotTracks[slot])->category, category) == 0) {
            return true;
        }
    }
    return false;
}

// A category holds the level music down while any of its tunes does, so swapping boots never lets it up.
static void SetSlotDucking(int32_t slot, bool isDucking) {
    const PlayedTrack* track = FindPlayedTrack(sSlotTracks[slot]);

    sSlotDucks[slot] = isDucking;
    if (track == NULL || !SOH_MOD_API_HAS(sApi, RequestMusicDuck)) {
        return;
    }
    if (IsCategoryDucking(track->category)) {
        sApi->RequestMusicDuck(track->category, LEVEL_MUSIC_UNDER_TUNE, track->duckSeconds);
    } else {
        sApi->ReleaseMusicDuck(track->category, track->restoreSeconds);
    }
}

static int32_t FindSlot(int32_t trackId) {
    for (int32_t index = 0; index < TUNE_SLOTS; index++) {
        if (sSlotTracks[index] == trackId) {
            return index;
        }
    }
    return -1;
}

static void FreeSlot(int32_t slot) {
    SetSlotDucking(slot, false);
    sSlotTracks[slot] = NO_TRACK;
}

static void StopSlot(int32_t slot) {
    const Command command = { COMMAND_STOP, (uint8_t)slot };

    FreeSlot(slot);
    QueueCommand(&command);
}

// A replayed track starts over in its own slot, as the game restarts it.
static void StartTune(int32_t trackId, bool isDucking) {
    const int32_t playingSlot = FindSlot(trackId);
    const int32_t slot = (playingSlot >= 0) ? playingSlot : FindSlot(NO_TRACK);
    BtMusic* music = (slot >= 0) ? bt_music_create(trackId) : NULL;

    if (music == NULL) {
        return;
    }
    const Command command = { COMMAND_START, (uint8_t)slot, music, 1.0f, 0.0f, sSlotStarts[slot] + 1 };

    if (!QueueCommand(&command)) {
        bt_music_destroy(music);
        return;
    }
    sSlotStarts[slot] = command.start;
    sSlotTracks[slot] = trackId;
    SetSlotDucking(slot, isDucking);
}

static void FadeTune(const BtMusicEvent* event) {
    const int32_t slot = FindSlot(event->trackId);
    const Command command = { COMMAND_FADE, (uint8_t)slot, NULL, event->volume, event->fadeSeconds };

    if (slot < 0) {
        return;
    }
    QueueCommand(&command);
    if (event->volume > 0.0f) {
        SetSlotDucking(slot, true);
    } else if (FindPlayedTrack(event->trackId)->restoresOnFadeOut) {
        SetSlotDucking(slot, false);
    }
}

static void StopTune(int32_t trackId) {
    const int32_t slot = FindSlot(trackId);

    if (slot >= 0) {
        StopSlot(slot);
    }
}

static void ApplyEvent(const BtMusicEvent* event) {
    if (FindPlayedTrack(event->trackId) == NULL) {
        return;
    }
    switch (event->type) {
        case BT_MUSIC_EVENT_PLAY:
            StartTune(event->trackId, true);
            break;
        case BT_MUSIC_EVENT_FADE:
            FadeTune(event);
            break;
        case BT_MUSIC_EVENT_STOP:
            StopTune(event->trackId);
            break;
        default:
            break;
    }
}

void TooieMusic_Register(const SOHModApi* api) {
    sApi = api;
}

void TooieMusic_PlayQueued(void) {
    BtMusicEvent events[EVENT_BATCH];
    uint32_t count;

    while ((count = bt_take_music_events(events, EVENT_BATCH)) > 0) {
        for (uint32_t index = 0; index < count; index++) {
            ApplyEvent(&events[index]);
        }
    }
}

// OoT softens a muted BGM channel by its player's mute scale before it squares the channel volume (audio_effects.c).
static float GetBgmSoftening(void) {
    const SequencePlayer* bgm = &gAudioContext.seqPlayers[SEQ_PLAYER_BGM_MAIN];

    return bgm->muted ? bgm->muteVolumeScale * bgm->muteVolumeScale : 1.0f;
}

void TooieMusic_FollowGameMusic(void) {
    sSoftening = GetBgmSoftening();
    for (int32_t slot = 0; slot < TUNE_SLOTS; slot++) {
        if (sSlotTracks[slot] != NO_TRACK && sEndedStarts[slot] == sSlotStarts[slot]) {
            FreeSlot(slot);
        }
    }
}

void TooieMusic_PlayJingle(int32_t trackId) {
    StartTune(trackId, false);
}

bool TooieMusic_IsPlaying(int32_t trackId) {
    return FindSlot(trackId) >= 0;
}

void TooieMusic_StopAll(void) {
    BtMusicEvent events[EVENT_BATCH];

    while (bt_take_music_events(events, EVENT_BATCH) > 0) {}
    for (int32_t slot = 0; slot < TUNE_SLOTS; slot++) {
        if (sSlotTracks[slot] != NO_TRACK) {
            StopSlot(slot);
        }
    }
}

static void EndTune(Tune* tune) {
    bt_music_destroy(tune->music);
    memset(tune, 0, sizeof(*tune));
}

static void RunCommand(const Command* command) {
    Tune* tune = &sTunes[command->slot];

    switch (command->kind) {
        case COMMAND_START:
            EndTune(tune);
            tune->music = command->music;
            tune->volume = command->volume;
            tune->targetVolume = command->volume;
            tune->start = command->start;
            break;
        case COMMAND_FADE:
            tune->targetVolume = command->volume;
            tune->volumePerFrame = (command->fadeSeconds > 0.0f) ? fabsf(command->volume - tune->volume) /
                                                                       (command->fadeSeconds * HOST_OUTPUT_RATE)
                                                                 : INFINITY;
            break;
        case COMMAND_STOP:
            EndTune(tune);
            break;
        default:
            break;
    }
}

void TooieMusic_TakeCommands(void) {
    uint32_t tail = sCommandTail;

    while (tail != sCommandHead) {
        RunCommand(&sCommands[tail & (COMMAND_RING - 1)]);
        tail++;
    }
    sCommandTail = tail;
}

static void StepFade(Tune* tune, uint32_t frameCount) {
    const float step = tune->volumePerFrame * frameCount;

    if (tune->volume < tune->targetVolume) {
        tune->volume = fminf(tune->volume + step, tune->targetVolume);
    } else {
        tune->volume = fmaxf(tune->volume - step, tune->targetVolume);
    }
}

static void MixTune(int32_t slot, float* left, float* right, uint32_t frameCount, float gain) {
    static float sStereo[RENDER_CHUNK * 2];
    Tune* tune = &sTunes[slot];

    for (uint32_t done = 0; done < frameCount && tune->music != NULL;) {
        const uint32_t chunk = MIN(frameCount - done, RENDER_CHUNK);

        memset(sStereo, 0, sizeof(float) * chunk * 2);
        if (!bt_music_render(tune->music, sStereo, chunk, HOST_OUTPUT_RATE, gain * tune->volume)) {
            sEndedStarts[slot] = tune->start;
            EndTune(tune);
        }
        for (uint32_t frame = 0; frame < chunk; frame++) {
            left[done + frame] += sStereo[frame * 2];
            right[done + frame] += sStereo[frame * 2 + 1];
        }
        StepFade(tune, chunk);
        done += chunk;
    }
}

void TooieMusic_Mix(float* left, float* right, uint32_t frameCount, float gain) {
    for (int32_t slot = 0; slot < TUNE_SLOTS; slot++) {
        if (sTunes[slot].music != NULL) {
            MixTune(slot, left, right, frameCount, gain * sSoftening);
        }
    }
}
