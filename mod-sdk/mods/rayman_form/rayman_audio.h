#ifndef RAYMAN_AUDIO_H
#define RAYMAN_AUDIO_H

#include "rayman_host.h"

// Rayman 2's sound-effect bank entries, matched to his moves by tracing the sound requests the game makes for each of
// them (BizHawk, rayman2-spike/bizhawk/runs/ray). Steps and landings follow the floor under Rayman (runs/snd3).
typedef enum RaymanSound {
    RAYMAN_SOUND_JUMP,
    RAYMAN_SOUND_JUMP_VOICE_HUP,
    RAYMAN_SOUND_JUMP_VOICE_HA,
    RAYMAN_SOUND_RUNNING_JUMP_TURN,
    RAYMAN_SOUND_LAND,
    RAYMAN_SOUND_LAND_RUNNING,
    RAYMAN_SOUND_HELICOPTER,
    RAYMAN_SOUND_HELICOPTER_LAND,
    RAYMAN_SOUND_FIST_THROW,
    RAYMAN_SOUND_FIST_WHOOSH,
    RAYMAN_SOUND_FIST_TRAIL,
    RAYMAN_SOUND_FIST_SWISH_LOW,
    RAYMAN_SOUND_FIST_SWISH_HIGH,
    RAYMAN_SOUND_FIST_BURST,
    RAYMAN_SOUND_STEP_LEFT,
    RAYMAN_SOUND_STEP_RIGHT,
    RAYMAN_SOUND_WALK_STEP_LEFT,
    RAYMAN_SOUND_WALK_STEP_RIGHT,
    RAYMAN_SOUND_LEDGE_GRAB,
    RAYMAN_SOUND_CLIMB_PULL,
    RAYMAN_SOUND_CLIMB_GRUNT,
    RAYMAN_SOUND_CLIMB_STEP,
    RAYMAN_SOUND_HURT,
    RAYMAN_SOUND_HURT_AIRBORNE,
    RAYMAN_SOUND_LONG_FALL,
    RAYMAN_SOUND_LONG_FALL_SCREAM,
    RAYMAN_SOUND_CHARGE_FULL,
    RAYMAN_SOUND_CHARGED_FIST_LOW,
    RAYMAN_SOUND_CHARGED_FIST_MID,
    RAYMAN_SOUND_CHARGED_FIST_HIGH,
    RAYMAN_SOUND_CHARGED_FIST_TRAIL,
    RAYMAN_SOUND_HURT_YELL,
    RAYMAN_SOUND_HURT_TUMBLE,
    RAYMAN_SOUND_COUNT,
} RaymanSound;

// A gain the game thread sets and the mix thread follows frame by frame, ramping so that no change clicks.
typedef struct RaymanGainRamp {
    volatile uint32_t targetBits;
    float current;
} RaymanGainRamp;

#define RAYMAN_GAIN_RAMP_UNITY { 0x3F800000u, 1.0f }

// A libultra bank as the cartridge stores it: the ctl (instruments, envelopes, wave tables) and the tbl it points into.
typedef struct RaymanBankData {
    const uint8_t* ctl;
    const uint8_t* tbl;
    uint32_t tblSize;
} RaymanBankData;

void RaymanAudio_Register(const SOHModApi* api);
// Decodes one VADPCM ALWaveTable of the bank into a new malloc'd buffer; NULL if the wave is malformed.
int16_t* RaymanAudio_DecodeWave(const RaymanBankData* bank, uint32_t waveOffset, uint32_t* sampleCount);
// Keeps the sound bank out of the whole (big-endian) ROM and decodes Rayman's sounds; the rest decode when first played.
void RaymanAudio_DecodeFromRom(const uint8_t* rom);
void RaymanAudio_Play(RaymanSound sound);
// Loops the sound while this is called every game frame; it stops by itself soon after the calls stop.
void RaymanAudio_HoldLoop(RaymanSound sound);
// Any entry of the sound-effect bank by its index there, as tools/trace_sounds.py reports it; volume 0..1.
void RaymanAudio_PlayBankSound(uint16_t bankIndex, float volume);
// Game thread only.
bool RaymanAudio_IsPauseMenuOpen(void);
// OoT squares a channel's volume, so its sliders act squared; the host applies the slider once, so this is the
// second factor. Game thread only.
float RaymanAudio_GetSliderGain(const char* sliderCvar);
void RaymanGainRamp_Set(RaymanGainRamp* ramp, float gain);
// Mix thread only: the gain for the next output frame.
float RaymanGainRamp_Step(RaymanGainRamp* ramp);

#endif
