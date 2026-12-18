#include "rayman_audio.h"

#include <stdlib.h>
#include <libultraship/bridge/consolevariablebridge.h>

#include "rayman_enemy_trace.h"

// The sound-effect bank (libultra ctl) and its VADPCM samples (tbl) in the USA cartridge.
#define SFX_CTL 0x20E62Cu
#define SFX_TBL 0x2E6428u
// All bank keymaps are equal, so rate and volume come from the game's table before the ctl (runs/snd).
#define SOUND_TABLE_START 0x1F0000u
#define SOUND_TABLE_MARKER 0x2Cu
#define SOUND_TABLE_MIN_RATE 4000u
#define SOUND_TABLE_MAX_RATE 48000u
#define DEFAULT_SAMPLE_RATE 11025.0f
#define MAX_VOLUME 127u
// R2 plays a sound at 0.79 * (volume / 127)^2, and 1.92 more puts its loudest at the loudness of Link's sword, roll
// and bomb in SoH (rayman2-spike/tools/snd2_scale.py, from BizHawk dumps and a probe run).
#define OUTPUT_SCALE (0.79f * 1.92f)
#define HOST_OUTPUT_RATE 32000.0f
#define VOICE_MAX 8
#define COMMAND_RING 64
#define MAX_ORDER 8
#define MAX_PREDICTORS 16
#define WAVE_TYPE_ADPCM 0
// A held loop keeps playing this long after the last hold, so one late game frame does not cut it.
#define LOOP_HOLD_FRAMES (uint32_t)(HOST_OUTPUT_RATE * 0.15f)
#define SFX_SLIDER_CVAR "gSettings.Volume.SFX"
// OoT mutes its music players at pause state 1 and lifts it at 0x12 (z_kaleido_setup.c, z_kaleido_scope_PAL.c).
#define PAUSE_STATE_OPENING 1
#define PAUSE_STATE_CLOSING 0x12
#define GAIN_RAMP_FRAMES (HOST_OUTPUT_RATE * 0.01f)
// R2 plays the floor's right step 3-4 VI frames after the helicopter landing sound (runs/snd3/snd3_land_*).
#define HELICOPTER_LAND_STEP_DELAY_FRAMES (uint32_t)(HOST_OUTPUT_RATE * 0.06f)

typedef struct Pcm {
    int16_t* samples;
    uint32_t count;
    float gain;
    float step;
} Pcm;

typedef struct SoundInfo {
    float sampleRate;
    float gain;
} SoundInfo;

typedef struct Voice {
    const Pcm* pcm;
    float position;
    float volume;
    uint16_t bankIndex;
    bool isLooping;
    uint32_t holdFrames;
    uint32_t delayFrames;
} Voice;

typedef struct VadpcmBook {
    const int16_t* coefficients;
    uint32_t order;
    uint32_t predictors;
} VadpcmBook;

typedef struct PlayCommand {
    uint16_t bankIndex;
    float volume;
    bool isLoopHold;
    uint32_t delayFrames;
} PlayCommand;

// One floor's sound set: R2 picks it by the floor's sound material.
typedef struct FloorSounds {
    uint16_t walkLeft;
    uint16_t walkRight;
    uint16_t runLeft;
    uint16_t runRight;
    uint16_t land;
} FloorSounds;

typedef enum RaymanFloor {
    FLOOR_GRASS,
    FLOOR_EARTH,
    FLOOR_MUD,
    FLOOR_WOOD,
    FLOOR_PLANKS,
    FLOOR_TILES,
    FLOOR_ROCK,
    FLOOR_SAND,
    FLOOR_ICE,
    FLOOR_COUNT,
} RaymanFloor;

// The bank stays in memory as the cartridge stores it; each sound is decoded the first time it is played.
typedef struct SoundBank {
    uint8_t* ctl;
    uint8_t* tbl;
    uint32_t tblSize;
    uint16_t soundCount;
    Pcm* pcm;
    bool* isDecoded;
    SoundInfo* info;
} SoundBank;

static const uint16_t kBankIndices[RAYMAN_SOUND_COUNT] = { 70, 140, 160, 79, 9,  64, 27, 68, 125, 16, 46, 23,
                                                           25, 49,  175, 118, 103, 93, 139, 20, 134, 14, 75, 74,
                                                           184, 15, 19,  20,  21,  22, 200, 76, 153 };

// Measured per level floor (runs/snd3/snd3_floor_*); the charge loop and helicopter landing use the walk steps.
static const FloorSounds kFloorSounds[FLOOR_COUNT] = {
    [FLOOR_GRASS] = { 103, 93, 175, 118, 9 },   // learn_31, bast_20
    [FLOOR_EARTH] = { 102, 91, 174, 117, 9 },   // glob_10
    [FLOOR_MUD] = { 108, 95, 180, 123, 13 },    // chase_10, the bayou
    [FLOOR_WOOD] = { 52, 84, 169, 112, 3 },     // whale_00 planks
    [FLOOR_PLANKS] = { 98, 85, 170, 113, 5 },   // ski_10 walkway
    [FLOOR_TILES] = { 106, 94, 178, 121, 12 },  // morb_00, morb_10, water_20
    [FLOOR_ROCK] = { 109, 96, 181, 124, 14 },   // vulca_10, astro_00, ile_10, rodeo_40, seat_11
    [FLOOR_SAND] = { 105, 90, 179, 122, 11 },   // cask_10
    [FLOOR_ICE] = { 99, 86, 171, 114, 6 },      // water_10
};
// By OoT's floor material, in the order of D_80119E10 in z_bgcheck.c: dirt, sand, stone, Jabu, shallow and deep
// water, tall grass, lava, grass, bridge, wood, soft dirt, ice, and the one OoT walks on with its iron step.
static const RaymanFloor kFloorByMaterial[] = {
    FLOOR_EARTH, FLOOR_SAND, FLOOR_TILES, FLOOR_MUD,  FLOOR_MUD,   FLOOR_MUD, FLOOR_GRASS,
    FLOOR_ROCK,  FLOOR_GRASS, FLOOR_PLANKS, FLOOR_WOOD, FLOOR_EARTH, FLOOR_ICE, FLOOR_ROCK,
};

static SoundBank sBank;
static RaymanGainRamp sOutputGain = RAYMAN_GAIN_RAMP_UNITY;
static Voice sVoices[VOICE_MAX];
// The game thread only writes the head, the audio thread only the tail.
static PlayCommand sCommands[COMMAND_RING];
static volatile uint32_t sCommandHead;
static volatile uint32_t sCommandTail;

static int16_t ClampSample(int32_t value) {
    return (int16_t)CLAMP(value, -32768, 32767);
}

static void DecodeFrame(const uint8_t* frame, const VadpcmBook* book, int16_t* history, int16_t* out) {
    const int32_t scale = 1 << (frame[0] >> 4);
    const uint32_t predictor = MIN(frame[0] & 0xFu, book->predictors - 1);
    const int16_t* table = book->coefficients + predictor * book->order * 8;
    int32_t inputs[16];

    for (int32_t index = 0; index < 16; index++) {
        const int32_t nibble = (index & 1) ? (frame[1 + index / 2] & 0xF) : (frame[1 + index / 2] >> 4);

        inputs[index] = ((nibble >= 8) ? nibble - 16 : nibble) * scale;
    }
    for (int32_t half = 0; half < 2; half++) {
        const int32_t* block = &inputs[half * 8];

        for (int32_t sample = 0; sample < 8; sample++) {
            int32_t total = block[sample] << 11;

            for (uint32_t tap = 0; tap < book->order; tap++) {
                total += table[tap * 8 + sample] * history[8 - book->order + tap];
            }
            for (int32_t earlier = 0; earlier < sample; earlier++) {
                total += table[(book->order - 1) * 8 + sample - earlier - 1] * block[earlier];
            }
            out[half * 8 + sample] = ClampSample(total >> 11);
        }
        memcpy(history, &out[half * 8], 8 * sizeof(int16_t));
    }
}

int16_t* RaymanAudio_DecodeWave(const RaymanBankData* bank, uint32_t waveOffset, uint32_t* sampleCount) {
    const uint8_t* wave = bank->ctl + waveOffset;
    const uint32_t base = Rayman_ReadU32(wave);
    const uint32_t frames = Rayman_ReadU32(wave + 4) / 9;
    const uint32_t bookOffset = Rayman_ReadU32(wave + 16);
    int16_t coefficients[MAX_ORDER * MAX_PREDICTORS * 8];
    const VadpcmBook book = { coefficients, Rayman_ReadU32(bank->ctl + bookOffset),
                              Rayman_ReadU32(bank->ctl + bookOffset + 4) };
    int16_t history[8] = { 0 };

    if (wave[8] != WAVE_TYPE_ADPCM || book.order == 0 || book.order > MAX_ORDER || book.predictors == 0 ||
        book.predictors > MAX_PREDICTORS || base + frames * 9 > bank->tblSize) {
        return NULL;
    }
    for (uint32_t index = 0; index < book.order * book.predictors * 8; index++) {
        coefficients[index] = Rayman_ReadS16(bank->ctl + bookOffset + 8 + index * 2);
    }

    int16_t* samples = malloc(frames * 16 * sizeof(int16_t));

    if (samples == NULL) {
        return NULL;
    }
    for (uint32_t frame = 0; frame < frames; frame++) {
        DecodeFrame(bank->tbl + base + frame * 9, &book, history, &samples[frame * 16]);
    }
    *sampleCount = frames * 16;
    return samples;
}

static uint32_t ReadCtl(uint32_t offset) {
    return Rayman_ReadU32(sBank.ctl + offset);
}

static uint32_t GetInstrument(void) {
    return ReadCtl(ReadCtl(4) + 12);
}

static void DecodeSound(uint16_t bankIndex, Pcm* pcm) {
    const RaymanBankData data = { sBank.ctl, sBank.tbl, sBank.tblSize };
    const uint32_t sound = ReadCtl(GetInstrument() + 16 + bankIndex * 4u);

    pcm->samples = RaymanAudio_DecodeWave(&data, ReadCtl(sound + 8), &pcm->count);
    pcm->gain = sBank.info[bankIndex].gain;
    pcm->step = sBank.info[bankIndex].sampleRate / HOST_OUTPUT_RATE;
}

static float GetGain(uint32_t volume) {
    const float fraction = (float)MIN(volume, MAX_VOLUME) / MAX_VOLUME;

    return OUTPUT_SCALE * fraction * fraction;
}

static void SetDefaultSoundInfo(void) {
    for (uint16_t index = 0; index < sBank.soundCount; index++) {
        sBank.info[index] = (SoundInfo){ DEFAULT_SAMPLE_RATE, GetGain(MAX_VOLUME) };
    }
}

// An entry: marker 0x2C, +4 volume byte, +0x18 rate, and at -0x1C its id = bank index - 1 (0 when it has none).
static void ReadSoundTable(const uint8_t* rom) {
    int32_t previousIndex = -1;

    SetDefaultSoundInfo();
    for (uint32_t offset = SOUND_TABLE_START; offset < SFX_CTL; offset += 4) {
        const uint8_t* entry = rom + offset;
        const uint32_t sampleRate = Rayman_ReadU32(entry + 0x18);

        if (Rayman_ReadU32(entry) != SOUND_TABLE_MARKER || sampleRate < SOUND_TABLE_MIN_RATE ||
            sampleRate > SOUND_TABLE_MAX_RATE) {
            continue;
        }

        const uint32_t id = Rayman_ReadU32(entry - 0x1C);
        const int32_t index = (id != 0) ? (int32_t)id + 1 : previousIndex + 1;

        previousIndex = index;
        if (index < sBank.soundCount) {
            sBank.info[index] = (SoundInfo){ (float)sampleRate, GetGain(entry[4]) };
        }
    }
}

static uint8_t* CopyRange(const uint8_t* rom, uint32_t start, uint32_t size) {
    uint8_t* copy = malloc(size);

    if (copy != NULL) {
        memcpy(copy, rom + start, size);
    }
    return copy;
}

static uint32_t MeasureTbl(const uint8_t* rom) {
    const uint32_t instrument = Rayman_ReadU32(rom + SFX_CTL + Rayman_ReadU32(rom + SFX_CTL + 4) + 12);
    const uint16_t soundCount = Rayman_ReadU16(rom + SFX_CTL + instrument + 14);
    uint32_t end = 0;

    for (uint16_t index = 0; index < soundCount; index++) {
        const uint32_t sound = Rayman_ReadU32(rom + SFX_CTL + instrument + 16 + index * 4u);
        const uint32_t wave = Rayman_ReadU32(rom + SFX_CTL + sound + 8);

        end = MAX(end, Rayman_ReadU32(rom + SFX_CTL + wave) + Rayman_ReadU32(rom + SFX_CTL + wave + 4));
    }
    return end;
}

static bool DecodeOnce(uint16_t bankIndex) {
    if (bankIndex >= sBank.soundCount) {
        return false;
    }
    if (!sBank.isDecoded[bankIndex]) {
        sBank.isDecoded[bankIndex] = true;
        DecodeSound(bankIndex, &sBank.pcm[bankIndex]);
    }
    return sBank.pcm[bankIndex].samples != NULL;
}

void RaymanAudio_DecodeFromRom(const uint8_t* rom) {
    const uint32_t ctlSize = SFX_TBL - SFX_CTL;

    sBank.tblSize = MeasureTbl(rom);
    sBank.ctl = CopyRange(rom, SFX_CTL, ctlSize);
    sBank.tbl = CopyRange(rom, SFX_TBL, sBank.tblSize);
    if (sBank.ctl == NULL || sBank.tbl == NULL) {
        return;
    }
    sBank.soundCount = Rayman_ReadU16(sBank.ctl + GetInstrument() + 14);
    sBank.pcm = calloc(sBank.soundCount, sizeof(Pcm));
    sBank.isDecoded = calloc(sBank.soundCount, sizeof(bool));
    sBank.info = calloc(sBank.soundCount, sizeof(SoundInfo));
    if (sBank.pcm == NULL || sBank.isDecoded == NULL || sBank.info == NULL) {
        sBank.soundCount = 0;
        return;
    }
    ReadSoundTable(rom);
    for (int32_t sound = 0; sound < RAYMAN_SOUND_COUNT; sound++) {
        DecodeOnce(kBankIndices[sound]);
    }
}

static Voice* FindHeldLoop(uint16_t bankIndex) {
    for (int32_t index = 0; index < VOICE_MAX; index++) {
        if (sVoices[index].pcm != NULL && sVoices[index].isLooping && sVoices[index].bankIndex == bankIndex) {
            return &sVoices[index];
        }
    }
    return NULL;
}

// A free voice, else the one furthest into its sound; held loops are taken last.
static Voice* PickVoice(void) {
    Voice* oldest = NULL;

    for (int32_t index = 0; index < VOICE_MAX; index++) {
        Voice* voice = &sVoices[index];

        if (voice->pcm == NULL) {
            return voice;
        }
        if (oldest == NULL || (oldest->isLooping && !voice->isLooping) ||
            (oldest->isLooping == voice->isLooping && voice->position > oldest->position)) {
            oldest = voice;
        }
    }
    return oldest;
}

static void StartVoice(const PlayCommand* command) {
    Voice* voice = command->isLoopHold ? FindHeldLoop(command->bankIndex) : NULL;

    if (voice == NULL) {
        voice = PickVoice();
        voice->pcm = &sBank.pcm[command->bankIndex];
        voice->position = 0.0f;
        voice->bankIndex = command->bankIndex;
        voice->isLooping = command->isLoopHold;
    }
    voice->volume = command->volume;
    voice->holdFrames = LOOP_HOLD_FRAMES;
    voice->delayFrames = command->delayFrames;
}

static void TakeCommands(void) {
    while (sCommandTail != sCommandHead) {
        StartVoice(&sCommands[sCommandTail % COMMAND_RING]);
        sCommandTail++;
    }
}

static float ReadInterpolated(const Pcm* pcm, float position) {
    const uint32_t at = (uint32_t)position;
    const float next = (at + 1 < pcm->count) ? pcm->samples[at + 1] : 0.0f;
    const float fraction = position - (float)at;

    return pcm->samples[at] + (next - pcm->samples[at]) * fraction;
}

// Rayman 2 loops a looping sound over the whole wave, restarting the decoder with an empty history.
static bool AdvanceVoice(Voice* voice) {
    voice->position += voice->pcm->step;
    if (voice->isLooping && --voice->holdFrames == 0) {
        return false;
    }
    if (voice->position < voice->pcm->count) {
        return true;
    }
    voice->position -= voice->pcm->count;
    return voice->isLooping;
}

static float MixVoice(Voice* voice) {
    if (voice->delayFrames > 0) {
        voice->delayFrames--;
        return 0.0f;
    }

    const float value = ReadInterpolated(voice->pcm, voice->position) * voice->pcm->gain * voice->volume;

    if (!AdvanceVoice(voice)) {
        voice->pcm = NULL;
    }
    return value;
}

static void Mix(int16_t* samples, uint32_t frameCount) {
    TakeCommands();
    for (uint32_t frame = 0; frame < frameCount; frame++) {
        const float gain = RaymanGainRamp_Step(&sOutputGain);
        float mixed = 0.0f;

        for (int32_t index = 0; index < VOICE_MAX; index++) {
            if (sVoices[index].pcm != NULL) {
                mixed += MixVoice(&sVoices[index]);
            }
        }

        const int32_t value = (int32_t)(mixed * gain);

        samples[frame * 2] = ClampSample(samples[frame * 2] + value);
        samples[frame * 2 + 1] = ClampSample(samples[frame * 2 + 1] + value);
    }
}

bool RaymanAudio_IsPauseMenuOpen(void) {
    if (gPlayState == NULL) {
        return false;
    }

    const int16_t state = gPlayState->pauseCtx.state;

    return state >= PAUSE_STATE_OPENING && state < PAUSE_STATE_CLOSING;
}

float RaymanAudio_GetSliderGain(const char* sliderCvar) {
    return CLAMP(CVarGetInteger(sliderCvar, 100), 0, 100) / 100.0f;
}

void RaymanGainRamp_Set(RaymanGainRamp* ramp, float gain) {
    uint32_t bits;

    memcpy(&bits, &gain, sizeof(bits));
    ramp->targetBits = bits;
}

float RaymanGainRamp_Step(RaymanGainRamp* ramp) {
    const uint32_t bits = ramp->targetBits;
    float target;

    memcpy(&target, &bits, sizeof(target));
    Math_StepToF(&ramp->current, target, 1.0f / GAIN_RAMP_FRAMES);
    return ramp->current;
}

static void PublishOutputGain(void) {
    static float sPublishedGain = 1.0f;
    const float gain = RaymanAudio_IsPauseMenuOpen() ? 0.0f : RaymanAudio_GetSliderGain(SFX_SLIDER_CVAR);

    if (gain != sPublishedGain && gPlayState != NULL) {
        RaymanEnemyTrace_Log(gPlayState, "SOUND gain %.3f", gain);
    }
    sPublishedGain = gain;
    RaymanGainRamp_Set(&sOutputGain, gain);
}

void RaymanAudio_Register(const SOHModApi* api) {
    if (!SOH_MOD_API_HAS(api, RegisterAudioMixInGroup)) {
        return;
    }
    if (!api->RegisterAudioMixInGroup(Mix, SOH_AUDIO_GROUP_SFX, NULL)) {
        api->Log("Rayman Form: the host refused Rayman's sound mixer, his sounds are off");
        return;
    }
    SOH_REGISTER_HOOK(api, OnGameFrameUpdate, PublishOutputGain);
}

// Decoding happens here on the game thread, before the command that lets the audio thread read the samples.
static void SendCommand(uint16_t bankIndex, float volume, bool isLoopHold, uint32_t delayFrames) {
    if (volume <= 0.0f || sCommandHead - sCommandTail >= COMMAND_RING || !DecodeOnce(bankIndex)) {
        return;
    }
    sCommands[sCommandHead % COMMAND_RING] = (PlayCommand){ bankIndex, MIN(volume, 1.0f), isLoopHold, delayFrames };
    sCommandHead++;
}

static RaymanFloor GetPlayerFloor(void) {
    if (gPlayState == NULL) {
        return FLOOR_GRASS;
    }

    const Player* player = GET_PLAYER(gPlayState);

    if (player->actor.bgCheckFlags & BGCHECKFLAG_WATER) {
        return FLOOR_MUD;
    }
    if (player->actor.floorPoly == NULL) {
        return FLOOR_GRASS;
    }

    const uint32_t material = func_80041F10(&gPlayState->colCtx, player->actor.floorPoly, player->actor.floorBgId);

    return (material < ARRAY_COUNT(kFloorByMaterial)) ? kFloorByMaterial[material] : FLOOR_EARTH;
}

static uint16_t PickFloorSound(RaymanSound sound) {
    const RaymanFloor floor = GetPlayerFloor();
    const FloorSounds* sounds = &kFloorSounds[floor];
    uint16_t bankIndex;

    switch (sound) {
        case RAYMAN_SOUND_STEP_LEFT:
            bankIndex = sounds->runLeft;
            break;
        case RAYMAN_SOUND_STEP_RIGHT:
            bankIndex = sounds->runRight;
            break;
        case RAYMAN_SOUND_WALK_STEP_LEFT:
            bankIndex = sounds->walkLeft;
            break;
        case RAYMAN_SOUND_WALK_STEP_RIGHT:
        case RAYMAN_SOUND_HELICOPTER_LAND:
            bankIndex = sounds->walkRight;
            break;
        case RAYMAN_SOUND_LAND:
            bankIndex = sounds->land;
            break;
        default:
            return kBankIndices[sound];
    }
    if (gPlayState != NULL) {
        RaymanEnemyTrace_Log(gPlayState, "SOUND scene %d floor %d sound %d bank %u", gPlayState->sceneNum, floor, sound,
                             bankIndex);
    }
    return bankIndex;
}

void RaymanAudio_PlayBankSound(uint16_t bankIndex, float volume) {
    SendCommand(bankIndex, volume, false, 0);
}

void RaymanAudio_Play(RaymanSound sound) {
    if (sound == RAYMAN_SOUND_HELICOPTER_LAND) {
        SendCommand(kBankIndices[sound], 1.0f, false, 0);
        SendCommand(PickFloorSound(sound), 1.0f, false, HELICOPTER_LAND_STEP_DELAY_FRAMES);
        return;
    }
    SendCommand(PickFloorSound(sound), 1.0f, false, 0);
}

void RaymanAudio_HoldLoop(RaymanSound sound) {
    SendCommand(kBankIndices[sound], 1.0f, true, 0);
}
