#include "generated/entrypoints.h"

#include <stddef.h>

#include "port.h"
#include "../decomp/include/ba/data.h"
#include "../decomp/include/core2/1E76CC0.h"

/*
 * The player's sound helpers that the decomp leaves in assembly (core2/1E76CC0): channel setup and
 * teardown, scripted sounds, the Long Legs loop, swim strokes and the flap and spin sequences.
 */
#define LONG_LEGS_LOOP_SOUND 0x410
#define LONG_LEGS_END_SOUND 0x411
#define LONG_LEGS_VOLUME 0x6D60
#define LONG_LEGS_PITCH_STEP 0.1f
#define LONG_LEGS_PITCH_LOWEST 0.9f
#define LONG_LEGS_PITCH_HIGHEST 1.5f
#define SQUAWK_SOUND_A 0x585
#define SQUAWK_SOUND_B 0x586
#define SWIM_STROKE_COUNT 4
#define DEFAULT_VOLUME 0x55F0
#define CHANNEL_PLAY_KEPT 3
#define CHANNEL_PLAY_WHILE_RESTARTED 2

/* PlayerState.unk104 as func_8009D4D8 lays it out; the decomp's BaSfx types 0x4..0x10 as floats. */
typedef struct PlayerSoundState {
    u8 strokeChannel;
    u8 longLegsChannel;
    u8 bodyChannel;
    u8 voiceChannel;
    u8 extraChannel;
    u32 swimStrokeIndex;
    s32 sequenceIndex;
    s32 unused;
    f32 longLegsPitch;
    s32 hurtVoiceIndex;
    u8 isPositioned;
} PlayerSoundState;

_Static_assert(offsetof(PlayerSoundState, swimStrokeIndex) == 0x8, "matches func_8009D89C");
_Static_assert(offsetof(PlayerSoundState, longLegsPitch) == 0x14, "matches func_8009D658");
_Static_assert(offsetof(PlayerSoundState, isPositioned) == 0x1C, "matches func_8009E0AC");

u8 func_800C2E04(void);
s32 func_800C2FDC(u8 id);
void func_800C301C(u8 id, s32 soundId);
void func_800C3058(u8 id, s32 volume);
void func_800C31DC(u8 id, f32 pitch);
void func_800C330C(u8 id, s32 playType);
void func_800C3394(u8 id, void (*onStop)(u8, s32), s32 argument);
void func_800C35E8(u8 id, f32* position);
void func_800C3BDC(u8 id);
void func_800C431C(u8 id, s32 isAttenuated);
u8 func_800C4350(u8 id, f32* position, s16* script);
PlayerState* character_getPlayerState(s32 index);
s32 func_80800AA4_badata(PlayerState* self, BaData_5* table, s32 index, s32* soundId, f32* pitch, s32* volume);
f32 rand_f(void);
void func_8009DAAC(s32* soundId, f32* pitch);

/* D_80119210: op 6 (play type) 1, op 7 (repeat count) 0. */
static const u32 kOneShotChannelScript[] = { 0x01060007, 0 };
/* D_80119200 */
static const s16 kSwimStrokeSounds[SWIM_STROKE_COUNT] = { 0x578, 0x579, 0x57A, 0x57B };

static PlayerSoundState* GetSoundState(PlayerState* self)
{
    return (PlayerSoundState*)self->unk104;
}

s32 func_8009D454(PlayerState* self, s32 channel, s32* script)
{
    f32 position[3];
    player_getCoords(self, position);
    u8 id = (u8)channel;
    if (id == 0) {
        id = func_800C4350(0, position, (s16*)kOneShotChannelScript);
    }
    return func_800C4350(id, position, (s16*)script);
}

void func_8009D4D8(PlayerState* self)
{
    PlayerSoundState* sound = GetSoundState(self);
    sound->hurtVoiceIndex = 0;
    sound->isPositioned = 1;
    sound->swimStrokeIndex = 0;
    sound->sequenceIndex = 0;
    sound->unused = 0;
    sound->strokeChannel = func_800C2E04();
    func_800C330C(sound->strokeChannel, CHANNEL_PLAY_KEPT);
    func_800C431C(sound->strokeChannel, false);
    sound->longLegsPitch = 1.0f;
    sound->longLegsChannel = 0;
    sound->bodyChannel = func_800C2E04();
    func_800C431C(sound->bodyChannel, false);
    sound->voiceChannel = func_800C2E04();
    func_800C431C(sound->voiceChannel, false);
    sound->extraChannel = 0;
}

void func_8009D5E0(PlayerState* self)
{
    PlayerSoundState* sound = GetSoundState(self);
    if (sound->longLegsChannel != 0) {
        func_800C2FDC(sound->longLegsChannel);
    }
    func_800C2FDC(sound->strokeChannel);
    func_800C2FDC(sound->voiceChannel);
    func_800C2FDC(sound->bodyChannel);
    if (sound->extraChannel != 0) {
        func_800C2FDC(sound->extraChannel);
    }
}

/* Stop callback of the Long Legs loop: the closing step, then the channel goes. */
static void EndLongLegsLoop(u8 channel, s32 playerId)
{
    PlayerState* self = character_getPlayerState(playerId);
    if (self == NULL) {
        return;
    }
    PlayerSoundState* sound = GetSoundState(self);
    func_8009DB04(self, LONG_LEGS_END_SOUND, sound->longLegsPitch, DEFAULT_VOLUME);
    u8 longLegsChannel = sound->longLegsChannel;
    sound->longLegsChannel = 0;
    func_800C2FDC(longLegsChannel);
}

static f32 ClampLongLegsPitch(f32 pitch)
{
    if (pitch < LONG_LEGS_PITCH_LOWEST) {
        return LONG_LEGS_PITCH_LOWEST;
    }
    if (pitch > LONG_LEGS_PITCH_HIGHEST) {
        return LONG_LEGS_PITCH_HIGHEST;
    }
    return pitch;
}

/* Called every frame Long Legs walks: the loop stops itself the first frame it is not. */
void func_8009D658(PlayerState* self)
{
    PlayerSoundState* sound = GetSoundState(self);
    if (sound->longLegsChannel == 0) {
        sound->longLegsChannel = func_800C2E04();
        func_800C301C(sound->longLegsChannel, LONG_LEGS_LOOP_SOUND);
        func_800C3394(sound->longLegsChannel, EndLongLegsLoop, self->unk184);
        func_800C3058(sound->longLegsChannel, LONG_LEGS_VOLUME);
        func_800C330C(sound->longLegsChannel, CHANNEL_PLAY_WHILE_RESTARTED);
        func_800C431C(sound->longLegsChannel, false);
    }
    f32 position[3];
    player_getCoords(self, position);
    f32 wobble = rand_f() * LONG_LEGS_PITCH_STEP - LONG_LEGS_PITCH_STEP / 2.0f;
    sound->longLegsPitch = ClampLongLegsPitch(sound->longLegsPitch + wobble);
    func_800C35E8(sound->longLegsChannel, position);
    func_800C31DC(sound->longLegsChannel, sound->longLegsPitch);
    func_800C3BDC(sound->longLegsChannel);
}

void func_8009D820(PlayerState* self, f32 pitch)
{
    s32 squawk = rand_f() < 0.5f ? SQUAWK_SOUND_A : SQUAWK_SOUND_B;
    func_8009DE38(self, squawk, pitch);
}

void func_8009D89C(PlayerState* self, f32 pitch)
{
    PlayerSoundState* sound = GetSoundState(self);
    f32 position[3];
    player_getCoords(self, position);
    func_800C35E8(sound->strokeChannel, position);
    func_800C301C(sound->strokeChannel, kSwimStrokeSounds[sound->swimStrokeIndex]);
    func_800C31DC(sound->strokeChannel, pitch);
    func_800C3BDC(sound->strokeChannel);
    sound->swimStrokeIndex = (sound->swimStrokeIndex + 1) % SWIM_STROKE_COUNT;
}

static void PlayStrokeSound(PlayerState* self, s32 soundId, f32 pitch, s32 volume)
{
    PlayerSoundState* sound = GetSoundState(self);
    f32 position[3];
    func_8009DAAC(&soundId, &pitch);
    player_getCoords(self, position);
    func_800C35E8(sound->strokeChannel, position);
    func_800C301C(sound->strokeChannel, soundId);
    func_800C31DC(sound->strokeChannel, pitch);
    func_800C3058(sound->strokeChannel, volume);
    func_800C3BDC(sound->strokeChannel);
}

/* The character's flap or spin sounds in turn; past the last one the table plays its first and starts over. */
static void PlayNextInSequence(PlayerState* self, BaData_5* table)
{
    PlayerSoundState* sound = GetSoundState(self);
    s32 soundId;
    f32 pitch;
    s32 volume;
    bool isInTable = func_80800AA4_badata(self, table, sound->sequenceIndex, &soundId, &pitch, &volume) != 0;
    sound->sequenceIndex = isInTable ? sound->sequenceIndex + 1 : 0;
    PlayStrokeSound(self, soundId, pitch, volume);
}

void func_8009D9D4(PlayerState* self)
{
    PlayNextInSequence(self, D_808010C8_badata);
}

void func_8009DA40(PlayerState* self)
{
    PlayNextInSequence(self, D_80801298_badata);
}
