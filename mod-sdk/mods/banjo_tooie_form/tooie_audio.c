#include "tooie_audio.h"

#include "tooie_jiggy_morph.h"
#include "tooie_music.h"
#include "tooie_ocarina_voice.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define VOICE_MAX 24
#define COMMAND_RING 256
#define EVENT_BATCH 64
#define MAX_CHAINED_SOUNDS 8
#define HOST_OUTPUT_RATE 32000.0f
#define MIX_LEVEL 0.8f
#define QUARTER_TURN 0.78539816f
#define RADIANS_TO_DEGREES (180.0f / 3.14159265f)
// func_800C1AA4: the pan moves 0.7 steps of 64 per degree off the camera's line of sight.
#define PAN_PER_DEGREE (0.7f / 64.0f)
#define RIGHT_ANGLE 90.0f
#define HALF_TURN 180.0f
#define MIN_PAN_DISTANCE 3.0f
#define NO_SCENE (-1)
#define PLAY_LOG_SIZE 64

_Static_assert((COMMAND_RING & (COMMAND_RING - 1)) == 0, "the ring is indexed with a mask");

typedef enum CommandKind {
    COMMAND_START,
    COMMAND_STEER,
    COMMAND_RELEASE,
    COMMAND_SILENCE,
} CommandKind;

typedef struct Command {
    CommandKind kind;
    uint8_t slot;
    BtSound sound;
    float delaySeconds;
    float step;
    float gainLeft;
    float gainRight;
} Command;

// The audio thread's side of a slot.
typedef struct Voice {
    bool isActive;
    BtSound sound;
    double position;
    float step;
    float gainLeft;
    float gainRight;
    float targetLeft;
    float targetRight;
    uint32_t delayFrames;
    uint32_t ageFrames;
    bool isReleasing;
    float releaseStartLevel;
    uint32_t releaseFrame;
} Voice;

// The game thread's side of a slot: what it plays, for steering and for choosing a voice to steal.
typedef struct Slot {
    uint32_t voiceId;
    BtSound sound;
    float pitch;
    float volume;
    bool isPositioned;
    bool isAttenuated;
    Vec3f position;
    float innerRadius;
    float outerRadius;
    float remainingSeconds;
} Slot;

static const SOHModApi* sApi;
static Command sCommands[COMMAND_RING];
// One writer per cursor: the game thread moves the head, the audio thread the tail.
static volatile uint32_t sCommandHead;
static volatile uint32_t sCommandTail;
static volatile bool sIsMenuPaused;
static volatile bool sIsHeldByGame;
static volatile int32_t sPeak;
static Voice sVoices[VOICE_MAX];
static Slot sSlots[VOICE_MAX];
static int16_t sSceneId = NO_SCENE;
// The plays since the debug service last read them, for in-game probes.
static BtSoundEvent sPlayLog[PLAY_LOG_SIZE];
static uint32_t sPlayLogCount;

static float GetLevelAt(const Voice* voice, float seconds) {
    const BtSound* sound = &voice->sound;

    if (seconds < sound->attackSeconds) {
        return sound->attackLevel * seconds / sound->attackSeconds;
    }
    if (sound->decaySeconds < 0.0f) {
        return sound->attackLevel;
    }

    const float decayed = (seconds - sound->attackSeconds) / fmaxf(sound->decaySeconds, 1e-6f);

    return (decayed >= 1.0f) ? sound->decayLevel
                             : sound->attackLevel + (sound->decayLevel - sound->attackLevel) * decayed;
}

static bool HasFadedOut(const Voice* voice, float seconds) {
    const BtSound* sound = &voice->sound;

    return sound->decaySeconds >= 0.0f && sound->decayLevel <= 0.0f &&
           seconds >= sound->attackSeconds + sound->decaySeconds;
}

// Audio thread: the envelope's level now, or a negative level once the voice is over.
static float AdvanceEnvelope(Voice* voice) {
    const float seconds = voice->ageFrames / HOST_OUTPUT_RATE;
    const uint32_t releaseFrames = (uint32_t)(voice->sound.releaseSeconds * HOST_OUTPUT_RATE);

    voice->ageFrames++;
    if (!voice->isReleasing) {
        return HasFadedOut(voice, seconds) ? -1.0f : GetLevelAt(voice, seconds);
    }
    if (voice->releaseFrame >= releaseFrames) {
        return -1.0f;
    }
    voice->releaseFrame++;
    return voice->releaseStartLevel * (1.0f - (float)voice->releaseFrame / (float)releaseFrames);
}

static float ReadSample(const Voice* voice) {
    const uint32_t at = (uint32_t)voice->position;
    const float blend = (float)(voice->position - at);
    const BtSound* sound = &voice->sound;
    const uint32_t end = sound->isLooping ? sound->loopEnd : sound->sampleCount;
    uint32_t next = at + 1;

    if (next >= end) {
        next = sound->isLooping ? sound->loopStart : at;
    }
    return sound->samples[at] + (sound->samples[next] - sound->samples[at]) * blend;
}

// Audio thread: false once the samples run out.
static bool AdvancePosition(Voice* voice) {
    const BtSound* sound = &voice->sound;

    voice->position += voice->step;
    if (sound->isLooping) {
        const double loopLength = (double)sound->loopEnd - sound->loopStart;

        while (voice->position >= sound->loopEnd && loopLength > 0.0) {
            voice->position -= loopLength;
        }
        return true;
    }
    return voice->position < sound->sampleCount;
}

static void MixVoice(Voice* voice, float* left, float* right, uint32_t frameCount) {
    const float startLeft = voice->gainLeft;
    const float startRight = voice->gainRight;
    uint32_t frame = 0;

    if (voice->delayFrames >= frameCount) {
        voice->delayFrames -= frameCount;
        return;
    }
    frame = voice->delayFrames;
    voice->delayFrames = 0;
    for (; frame < frameCount; frame++) {
        const float ramp = (float)(frame + 1) / frameCount;
        const float level = AdvanceEnvelope(voice);

        if (level < 0.0f) {
            voice->isActive = false;
            return;
        }

        const float sample = ReadSample(voice) * level;

        left[frame] += sample * (startLeft + (voice->targetLeft - startLeft) * ramp);
        right[frame] += sample * (startRight + (voice->targetRight - startRight) * ramp);
        if (!AdvancePosition(voice)) {
            voice->isActive = false;
            return;
        }
    }
    voice->gainLeft = voice->targetLeft;
    voice->gainRight = voice->targetRight;
}

static void StartVoice(Voice* voice, const Command* command) {
    memset(voice, 0, sizeof(*voice));
    voice->isActive = true;
    voice->sound = command->sound;
    voice->step = command->step;
    voice->gainLeft = command->gainLeft;
    voice->gainRight = command->gainRight;
    voice->targetLeft = command->gainLeft;
    voice->targetRight = command->gainRight;
    voice->delayFrames = (uint32_t)(command->delaySeconds * HOST_OUTPUT_RATE);
}

static void ReleaseVoice(Voice* voice) {
    if (!voice->isActive || voice->isReleasing) {
        return;
    }
    voice->releaseStartLevel = GetLevelAt(voice, voice->ageFrames / HOST_OUTPUT_RATE);
    voice->isReleasing = true;
    voice->releaseFrame = 0;
    if (voice->delayFrames > 0) {
        voice->isActive = false;
    }
}

static void RunCommand(const Command* command) {
    Voice* voice = &sVoices[command->slot];

    switch (command->kind) {
        case COMMAND_START:
            StartVoice(voice, command);
            break;
        case COMMAND_STEER:
            voice->step = command->step;
            voice->targetLeft = command->gainLeft;
            voice->targetRight = command->gainRight;
            break;
        case COMMAND_RELEASE:
            ReleaseVoice(voice);
            break;
        case COMMAND_SILENCE:
            voice->isActive = false;
            break;
        default:
            break;
    }
}

static int16_t Saturate(float value) {
    return (int16_t)fmaxf(-32768.0f, fminf(32767.0f, value));
}

static void MixVoices(float* left, float* right, uint32_t frameCount) {
    for (int32_t index = 0; index < VOICE_MAX; index++) {
        if (sVoices[index].isActive) {
            MixVoice(&sVoices[index], left, right, frameCount);
        }
    }
}

// Audio thread.
static void Mix(int16_t* samples, uint32_t frameCount) {
    static float sLeft[4096];
    static float sRight[4096];
    uint32_t tail = sCommandTail;

    while (tail != sCommandHead) {
        RunCommand(&sCommands[tail & (COMMAND_RING - 1)]);
        tail++;
    }
    sCommandTail = tail;
    TooieMusic_TakeCommands();
    // Sounds hold while paused; the tunes stand in for the BGM and play on as it does.
    const bool isPaused = sIsMenuPaused;
    const bool isHeldByGame = sIsHeldByGame;
    for (uint32_t done = 0; done < frameCount;) {
        const uint32_t chunk = MIN(frameCount - done, ARRAY_COUNT(sLeft));

        memset(sLeft, 0, sizeof(float) * chunk);
        memset(sRight, 0, sizeof(float) * chunk);
        if (!isPaused && !isHeldByGame) {
            MixVoices(sLeft, sRight, chunk);
        }
        TooieMusic_Mix(sLeft, sRight, chunk, MIX_LEVEL);
        for (uint32_t frame = 0; frame < chunk; frame++) {
            samples[(done + frame) * 2] = Saturate(sLeft[frame]);
            samples[(done + frame) * 2 + 1] = Saturate(sRight[frame]);
            sPeak = MAX(sPeak, MAX(abs(samples[(done + frame) * 2]), abs(samples[(done + frame) * 2 + 1])));
        }
        done += chunk;
    }
}

static bool QueueCommand(const Command* command) {
    const uint32_t head = sCommandHead;

    if (head - sCommandTail >= COMMAND_RING) {
        return false;
    }
    sCommands[head & (COMMAND_RING - 1)] = *command;
    sCommandHead = head + 1;
    return true;
}

static Vec3f ToGameUnits(const float position[3]) {
    const Vec3f game = { position[0] * TOOIE_GAME_UNITS_PER_BT_UNIT, position[1] * TOOIE_GAME_UNITS_PER_BT_UNIT,
                         position[2] * TOOIE_GAME_UNITS_PER_BT_UNIT };

    return game;
}

static float CalculatePlayRate(const Slot* slot) {
    return slot->sound.sampleRate * slot->sound.pitchRatio * fmaxf(slot->pitch, 0.01f);
}

// The game's 0.7 pan steps per degree off the line of sight; sounds behind mirror to the front.
static float CalculateCameraPan(const Camera* camera, Vec3f offset) {
    Vec3f forward = { camera->at.x - camera->eye.x, 0.0f, camera->at.z - camera->eye.z };
    const float forwardLength = sqrtf(forward.x * forward.x + forward.z * forward.z);

    if (forwardLength <= 0.0f || offset.x * offset.x + offset.z * offset.z < MIN_PAN_DISTANCE * MIN_PAN_DISTANCE) {
        return 0.0f;
    }
    forward.x /= forwardLength;
    forward.z /= forwardLength;

    const float side = offset.x * -forward.z + offset.z * forward.x;
    const float ahead = offset.x * forward.x + offset.z * forward.z;
    float degrees = atan2f(side, ahead) * RADIANS_TO_DEGREES;

    if (degrees > RIGHT_ANGLE) {
        degrees = HALF_TURN - degrees;
    } else if (degrees < -RIGHT_ANGLE) {
        degrees = -HALF_TURN - degrees;
    }
    return degrees * PAN_PER_DEGREE;
}

// func_800C19E4 fades between the radii by squared distance.
static float CalculateDistanceFade(const Slot* slot, Vec3f offset) {
    const float distanceSquared = offset.x * offset.x + offset.y * offset.y + offset.z * offset.z;
    const float innerSquared = slot->innerRadius * slot->innerRadius;
    const float outerSquared = slot->outerRadius * slot->outerRadius;

    if (distanceSquared <= innerSquared) {
        return 1.0f;
    }
    if (distanceSquared >= outerSquared || outerSquared <= innerSquared) {
        return 0.0f;
    }
    return (outerSquared - distanceSquared) / (outerSquared - innerSquared);
}

static void CalculateGains(PlayState* play, const Slot* slot, float* outLeft, float* outRight) {
    float gain = slot->volume * slot->sound.gain * MIX_LEVEL;
    float pan = slot->sound.pan;

    if (slot->isPositioned) {
        const Camera* camera = GET_ACTIVE_CAM(play);
        const Vec3f offset = { slot->position.x - camera->eye.x, slot->position.y - camera->eye.y,
                               slot->position.z - camera->eye.z };

        pan += CalculateCameraPan(camera, offset);
        if (slot->isAttenuated) {
            gain *= CalculateDistanceFade(slot, offset);
        }
    }

    const float angle = (CLAMP(pan, -1.0f, 1.0f) + 1.0f) * QUARTER_TURN;

    *outLeft = cosf(angle) * gain;
    *outRight = sinf(angle) * gain;
}

static void ReadEvent(Slot* slot, const BtSoundEvent* event) {
    slot->pitch = event->pitch;
    slot->volume = event->volume;
    slot->isPositioned = event->isPositioned;
    slot->isAttenuated = event->isAttenuated;
    slot->position = ToGameUnits(event->position);
    slot->innerRadius = event->innerRadius * TOOIE_GAME_UNITS_PER_BT_UNIT;
    slot->outerRadius = event->outerRadius * TOOIE_GAME_UNITS_PER_BT_UNIT;
}

static int32_t RankForStealing(const Slot* slot) {
    if (slot->voiceId == 0) {
        return 0;
    }
    return slot->sound.isLooping ? 2 : 1;
}

// A free slot, else the one that loses least: finishing sounds before loops, the closest to its end first.
static int32_t TakeSlot(void) {
    int32_t chosen = 0;

    for (int32_t index = 0; index < VOICE_MAX; index++) {
        const Slot* slot = &sSlots[index];

        if (slot->remainingSeconds <= 0.0f) {
            return index;
        }

        const int32_t rank = RankForStealing(slot);
        const int32_t chosenRank = RankForStealing(&sSlots[chosen]);

        if (rank < chosenRank || (rank == chosenRank && slot->remainingSeconds < sSlots[chosen].remainingSeconds)) {
            chosen = index;
        }
    }
    return chosen;
}

static void StartSound(PlayState* play, const BtSoundEvent* event, const BtSound* sound) {
    const int32_t index = TakeSlot();
    Slot* slot = &sSlots[index];
    Command command = { COMMAND_START, (uint8_t)index };

    slot->voiceId = event->voiceId;
    slot->sound = *sound;
    ReadEvent(slot, event);
    slot->remainingSeconds =
        sound->isLooping ? INFINITY
                         : sound->delaySeconds + sound->sampleCount / CalculatePlayRate(slot) + sound->releaseSeconds;
    command.sound = *sound;
    command.delaySeconds = sound->delaySeconds;
    command.step = CalculatePlayRate(slot) / HOST_OUTPUT_RATE;
    CalculateGains(play, slot, &command.gainLeft, &command.gainRight);
    QueueCommand(&command);
}

static void PlaySoundChain(PlayState* play, const BtSoundEvent* event) {
    BtSound sound;
    int32_t soundId = event->soundId;

    for (int32_t chained = 0; chained < MAX_CHAINED_SOUNDS && soundId != 0; chained++) {
        if (!bt_get_sound(soundId, &sound)) {
            return;
        }
        StartSound(play, event, &sound);
        soundId = sound.nextSoundId;
    }
}

static void SteerSlot(PlayState* play, int32_t index) {
    Command command = { COMMAND_STEER, (uint8_t)index };

    command.step = CalculatePlayRate(&sSlots[index]) / HOST_OUTPUT_RATE;
    CalculateGains(play, &sSlots[index], &command.gainLeft, &command.gainRight);
    QueueCommand(&command);
}

static void ReleaseSlot(int32_t index) {
    const Command command = { COMMAND_RELEASE, (uint8_t)index };
    Slot* slot = &sSlots[index];

    slot->voiceId = 0;
    slot->remainingSeconds = slot->sound.releaseSeconds;
    QueueCommand(&command);
}

static void LogPlay(const BtSoundEvent* event) {
    if (sPlayLogCount < PLAY_LOG_SIZE) {
        sPlayLog[sPlayLogCount++] = *event;
    }
}

static void ApplyEvent(PlayState* play, const BtSoundEvent* event) {
    if (event->type == BT_SOUND_EVENT_PLAY) {
        LogPlay(event);
        PlaySoundChain(play, event);
        return;
    }
    for (int32_t index = 0; index < VOICE_MAX; index++) {
        if (sSlots[index].voiceId != event->voiceId) {
            continue;
        }
        if (event->type == BT_SOUND_EVENT_STOP) {
            ReleaseSlot(index);
            continue;
        }
        ReadEvent(&sSlots[index], event);
    }
}

static void DropSoundEvents(void) {
    BtSoundEvent events[EVENT_BATCH];

    while (bt_take_sound_events(events, EVENT_BATCH) > 0) {}
    TooieMusic_StopAll();
}

static void SilenceAll(void) {
    for (int32_t index = 0; index < VOICE_MAX; index++) {
        const Command command = { COMMAND_SILENCE, (uint8_t)index };

        if (sSlots[index].remainingSeconds > 0.0f || sSlots[index].voiceId != 0) {
            QueueCommand(&command);
        }
        memset(&sSlots[index], 0, sizeof(sSlots[index]));
    }
}

static void AgeAndSteerSlots(PlayState* play) {
    const float seconds = Tooie_GetDeltaSeconds();

    for (int32_t index = 0; index < VOICE_MAX; index++) {
        Slot* slot = &sSlots[index];

        if (slot->remainingSeconds <= 0.0f) {
            continue;
        }
        slot->remainingSeconds -= seconds;
        if (slot->remainingSeconds <= 0.0f) {
            slot->voiceId = 0;
            continue;
        }
        SteerSlot(play, index);
    }
}

static bool IsMenuPaused(PlayState* play) {
    return play->pauseCtx.state != 0 || play->pauseCtx.debugState != 0;
}

// The game driving Link holds Banjo's sounds, except for his death cry and the Jiggy's transformation, which the form
// plays itself.
static bool IsHeldByGame(PlayState* play) {
    const bool isDying = (GET_PLAYER(play)->stateFlags1 & PLAYER_STATE1_DEAD) != 0;

    return sApi->IsFormSuspended() && !isDying && !TooieJiggyMorph_IsPlaying();
}

uint32_t TooieAudio_TakePlays(BtSoundEvent* outEvents, uint32_t capacity) {
    const uint32_t count = MIN(capacity, sPlayLogCount);

    memcpy(outEvents, sPlayLog, count * sizeof(BtSoundEvent));
    sPlayLogCount = 0;
    return count;
}

void TooieAudio_PlaySound(PlayState* play, int32_t soundId, float pitch, float volume) {
    BtSoundEvent event = { 0 };

    event.type = BT_SOUND_EVENT_PLAY;
    event.soundId = soundId;
    event.pitch = pitch;
    event.volume = volume;
    ApplyEvent(play, &event);
}

int32_t TooieAudio_TakePeak(void) {
    const int32_t peak = sPeak;

    sPeak = 0;
    return peak;
}

void TooieAudio_PlayQueued(PlayState* play) {
    BtSoundEvent events[EVENT_BATCH];
    uint32_t count;

    while ((count = bt_take_sound_events(events, EVENT_BATCH)) > 0) {
        for (uint32_t index = 0; index < count; index++) {
            ApplyEvent(play, &events[index]);
        }
    }
    TooieMusic_PlayQueued();
}

static void FollowGameState(void) {
    PlayState* play = gPlayState;
    const bool isPlaying = play != NULL && sApi->IsFormActive(TOOIE_FORM_KEY);

    TooieMusic_FollowGameMusic();

    if (!isPlaying || play->sceneNum != sSceneId) {
        DropSoundEvents();
        SilenceAll();
        sSceneId = isPlaying ? play->sceneNum : NO_SCENE;
        sIsMenuPaused = false;
        sIsHeldByGame = false;
        return;
    }
    sIsMenuPaused = IsMenuPaused(play);
    sIsHeldByGame = IsHeldByGame(play);
    if (!sIsMenuPaused && !sIsHeldByGame) {
        AgeAndSteerSlots(play);
    }
}

// Link's steps, jumps and landings would sound under Banjo's own.
static void MuteLinkMoves(Actor* actor, int32_t kind, uint16_t* sfxId, bool* handled) {
    const bool isMoveSound = kind == SOH_ACTOR_SFX_STEP || kind == SOH_ACTOR_SFX_JUMP || kind == SOH_ACTOR_SFX_LAND;

    if (isMoveSound && sApi->IsFormActive(TOOIE_FORM_KEY)) {
        *handled = true;
    }
}

void TooieAudio_Register(const SOHModApi* api) {
    sApi = api;
    TooieMusic_Register(api);
    TooieOcarinaVoice_Register(api);
    api->RegisterAudioMixInGroup(Mix, SOH_AUDIO_GROUP_SFX, NULL);
    SOH_REGISTER_HOOK(api, OnGameFrameUpdate, FollowGameState);
    SOH_REGISTER_HOOK_FOR_ID(api, OnActorPlaySfx, ACTOR_PLAYER, MuteLinkMoves);
}
