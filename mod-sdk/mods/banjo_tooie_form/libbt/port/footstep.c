#include "generated/entrypoints.h"

#include "port.h"
#include "../decomp/include/transformations.h"
#include "../decomp/include/core2/1E75920.h"
#include "../decomp/include/core2/1E76360.h"
#include "../decomp/include/core2/1E93440.h"

#if defined(_MSC_VER)

#endif

/*
 * Footstep and landing sounds: core2/1E7BFA0 hands each step to the fxstep overlay, which picks the sound
 * by the surface under the player (func_800C84B0's material classes) and alternates feet. Tables are the
 * overlay's D_80800830 and D_80800AA0. After the sound fxstep calls the player's step and landing hooks
 * (func_800A2848, func_800A2A00): splashes in shallow water and the heavy transformations' stomps.
 */
#define WADING_DEPTH 60.0f
#define SURFACE_NONE 0
#define SURFACE_WADING 4
#define SURFACE_UNLISTED 1
#define MATERIAL_CLASS_MASK 0x1F00
#define MATERIAL_WATER_FLAG 0x20000
#define HEAVY_STATE_CLASS 8
#define HEAVY_STATE_FLAG 0x40
#define HEAVY_PITCH_OFFSET 0.2f
#define INNER_RADIUS 250.0f
#define OUTER_RADIUS 1200.0f
#define SURFACE_SHALLOW_WATER 11
#define SURFACE_STOMP 20
#define SURFACE_DEEP_WADING 21
#define STEP_STATE_FLAG_SHOES 0x80
#define SHOE_TURBO_TRAINERS 4
#define SHOE_WADING_BOOTS 5
/* fxstep's pseudo surfaces: the sounds of the heavy transformations and the shoes. */
#define SURFACE_DETONATOR_SPLASH 14
#define SURFACE_GOLIATH 19
#define SURFACE_TREX 22
#define SURFACE_TURBO_TRAINERS 23
#define SURFACE_WADING_BOOTS 26
#define STEP_SPLASH_HALF_WIDTH 8.0f
#define STEP_SPLASH_DROPS 5
#define LANDING_SPLASH_HALF_WIDTH 25.0f
#define STEP_RIPPLE_SIZE 2
#define LANDING_RIPPLE_SIZE 1

typedef struct FootstepSound {
    s16 surface;
    s16 soundIds[2];
    f32 pitches[2];
    f32 pitchRange;
    s16 volume;
} FootstepSound;

typedef struct LandingSound {
    s16 surface;
    s16 soundId;
    f32 pitch;
    f32 pitchRange;
    s16 volume;
} LandingSound;

typedef struct MaterialClass {
    s32 material;
    s32 surface;
} MaterialClass;

/* PlayerState.unk124 here: the game's fxstep handle slot keeps which foot steps next. */
typedef struct StepState {
    s32 isOtherFoot;
    s32 foot;
    f32 volumeScale;
} StepState;

f32 player_getWaterHeight(PlayerState* self);
s32 func_80096628(PlayerState* self);
s32 bs_getCurrentState(PlayerState* self);
s32 func_8009E674(PlayerState* self, s32 flag);
f32 rand_fBounded(f32 lowerBound, f32 upperBound);
void func_800C4208(s32 soundId, f32 pitch, s32 volume, f32* position, f32 innerRadius, f32 outerRadius);
s32 player_inWater(PlayerState* self);
TransformationId player_getTransformation(PlayerState* self);
void player_getCoords(PlayerState* self, f32* position);
void func_80095870(PlayerState* self, f32* bottom, f32* height);
void func_800F3BD0(PlayerState* self, s32 point, f32 position[3]);
void func_8009DB04(PlayerState* self, s32 soundId, f32 pitch, s32 volume);
void func_8009DBF0(PlayerState* self, s32 soundId, f32 pitch);
void func_8009DC98(PlayerState* self, s32 soundId, f32 lowestPitch, f32 highestPitch);
f32 baphysics_get_horizontal_velocity(PlayerState* self);
f32 ml_map_f(f32 value, f32 fromLow, f32 fromHigh, f32 toLow, f32 toHigh);
void _bashake_entrypoint_0(PlayerState* self, s32 strength, s32 duration);
s32 _bashoes_entrypoint_1(PlayerState* self);
void _bsvan_entrypoint_2(PlayerState* self);
void _bswasher_entrypoint_0(PlayerState* self);
f32 _basnowball_entrypoint_5(PlayerState* self);
void _basnowball_entrypoint_10(PlayerState* self);
unkStruct800BA198* _fxsplash_entrypoint_2(f32 position[3], f32 halfWidth);
void _fxripple_entrypoint_0(s32 size, f32 position[3]);

/* D_8011A930 and D_8011A938. */
static const MaterialClass kMaterialClasses[] = {
    { 0x100, 1 },   { 0x200, 10 },  { 0x300, 9 },   { 0x400, 6 },   { 0x500, 5 },   { 0x600, 3 },
    { 0x700, 7 },   { 0x800, 8 },   { 0x900, 2 },   { 0xA00, 11 },  { 0xB00, 16 },  { 0xC00, 17 },
    { 0xD00, 18 },  { 0xE00, 20 },  { 0xF00, 21 },  { 0x1000, 24 }, { 0x1100, 25 },
};

static const FootstepSound kFootstepSounds[] = {
    { 1, { 0x404, 0x404 }, { 1.0f, 1.2f }, 0.05f, 9000 },   { 2, { 0x403, 0x403 }, { 1.0f, 1.2f }, 0.05f, 3000 },
    { 3, { 0x405, 0x405 }, { 1.0f, 1.2f }, 0.05f, 11000 },  { 4, { 0x40A, 0x40A }, { 1.0f, 1.2f }, 0.05f, 13000 },
    { 5, { 0x419, 0x419 }, { 1.0f, 1.2f }, 0.05f, 9000 },   { 6, { 0x402, 0x402 }, { 1.0f, 1.2f }, 0.05f, 7000 },
    { 7, { 0x41B, 0x41B }, { 1.0f, 1.0f }, 0.05f, 10000 },  { 8, { 0x401, 0x401 }, { 0.7f, 0.8f }, 0.05f, 17000 },
    { 11, { 0x40A, 0x40A }, { 0.5f, 0.55f }, 0.01f, 16000 }, { 9, { 0x459, 0x459 }, { 1.0f, 1.1f }, 0.05f, 21000 },
    { 10, { 0x45A, 0x45A }, { 1.0f, 1.1f }, 0.05f, 21000 }, { 12, { 0x482, 0x482 }, { 0.85f, 0.89f }, 0.05f, 21000 },
    { 13, { 0x3F0, 0x3F0 }, { 0.96f, 1.04f }, 0.02f, 10000 }, { 14, { 0x40A, 0x40A }, { 1.2f, 1.35f }, 0.05f, 13000 },
    { 15, { 0x46F, 0x46F }, { 0.95f, 1.1f }, 0.05f, 16000 }, { 16, { 0x41B, 0x41B }, { 1.0f, 1.0f }, 0.05f, 9000 },
    { 17, { 0x4AE, 0x4AE }, { 1.0f, 1.0f }, 0.05f, 9000 },  { 18, { 0x4BC, 0x4BC }, { 1.0f, 1.0f }, 0.05f, 9000 },
    { 19, { 0x56E, 0x56E }, { 1.0f, 1.1f }, 0.05f, 11000 }, { 21, { 0x40A, 0x40A }, { 1.0f, 1.2f }, 0.05f, 13000 },
    { 22, { 0x56E, 0x56E }, { 1.0f, 1.1f }, 0.05f, 13000 }, { 23, { 0x5C2, 0x5C2 }, { 1.4f, 1.5f }, 0.05f, 25000 },
    { 26, { 0x4D5, 0x4D5 }, { 1.0f, 1.5f }, 0.05f, 25000 }, { 20, { 0x60F, 0x60F }, { 1.0f, 1.2f }, 0.05f, 11000 },
    { 24, { 0x402, 0x402 }, { 1.0f, 1.2f }, 0.05f, 7000 },
};

static const LandingSound kLandingSounds[] = {
    { 1, 0x44A, 1.0f, 0.05f, 12000 },  { 2, 0x44E, 1.0f, 0.05f, 3000 },   { 3, 0x405, 1.0f, 0.05f, 14000 },
    { 4, 0x40A, 1.0f, 0.05f, 13000 },  { 5, 0x450, 1.0f, 0.05f, 11000 },  { 6, 0x44C, 1.0f, 0.05f, 10000 },
    { 7, 0x41B, 1.0f, 0.05f, 17000 },  { 8, 0x401, 0.7f, 0.05f, 17000 },  { 11, 0x40A, 0.5f, 0.03f, 17000 },
    { 9, 0x459, 1.0f, 0.05f, 22000 },  { 10, 0x45A, 1.0f, 0.05f, 22000 }, { 12, 0x482, 0.9f, 0.05f, 22000 },
    { 16, 0x41B, 1.0f, 0.05f, 22000 }, { 17, 0x4AE, 1.0f, 0.05f, 22000 }, { 18, 0x4BC, 1.0f, 0.05f, 22000 },
    { 19, 0x56E, 1.0f, 0.05f, 32767 }, { 21, 0x40A, 1.0f, 0.05f, 13000 }, { 22, 0x56E, 0.85f, 0.05f, 28000 },
    { 23, 0x5C2, 1.4f, 0.05f, 32000 }, { 26, 0x4D5, 1.0f, 0.05f, 32000 }, { 20, 0x60F, 1.0f, 0.05f, 14000 },
    { 24, 0x44C, 1.0f, 0.05f, 10000 },
};

/* D_80119320: the landing splash throws ten drops up and out. */
static const u32 kLandingSplashCommands[] = { 0x002CFEA2, 0x012CFEA2, 0x015E01F4, 0x015E0A1A, 0x00000000 };

s32 func_800C84B0(s32 material)
{
    if (material & MATERIAL_WATER_FLAG) {
        return SURFACE_WADING;
    }
    s32 materialClass = material & MATERIAL_CLASS_MASK;
    if (materialClass == 0) {
        return SURFACE_NONE;
    }
    for (s32 index = 0; index < ARRLEN(kMaterialClasses); index++) {
        if (kMaterialClasses[index].material == materialClass) {
            return kMaterialClasses[index].surface;
        }
    }
    return SURFACE_UNLISTED;
}

static StepState* GetStepState(PlayerState* self)
{
    return (StepState*)self->unk124;
}

/* func_80800000_fxstep */
static s32 FindSurfaceUnderfoot(PlayerState* self, const f32 position[3])
{
    f32 depth = player_getWaterHeight(self) - position[1];
    if (depth > 0.0f && depth < WADING_DEPTH) {
        return SURFACE_WADING;
    }
    s32 material = func_80096628(self);
    return material != 0 ? func_800C84B0(material) : SURFACE_NONE;
}

static f32 CalculateStepPitchOffset(PlayerState* self)
{
    s32 state = bs_getCurrentState(self);
    bool isHeavy = func_8009CBDC(self, state) == HEAVY_STATE_CLASS || func_8009CA70(self, state, HEAVY_STATE_FLAG) != 0;
    return isHeavy ? HEAVY_PITCH_OFFSET : 0.0f;
}

static void PlayStepSound(PlayerState* self, s32 soundId, f32 pitch, f32 pitchRange, s32 volume)
{
    StepState* step = GetStepState(self);
    f32 position[3];
    player_getCoords(self, position);
    f32 variedPitch = rand_fBounded(pitch - pitchRange * 0.5f, pitch + pitchRange * 0.5f);
    func_800C4208(soundId, variedPitch, (s32)(volume * step->volumeScale), position, INNER_RADIUS, OUTER_RADIUS);
    step->isOtherFoot ^= 1;
}

void func_800A2D94(PlayerState* self)
{
    StepState* step = GetStepState(self);
    step->isOtherFoot = 0;
    step->foot = 0;
    step->volumeScale = 1.0f;
}

static void PlayFootstepSound(PlayerState* self, s32 surface, f32 pitchOffset)
{
    StepState* step = GetStepState(self);
    for (s32 index = 0; index < ARRLEN(kFootstepSounds); index++) {
        const FootstepSound* sound = &kFootstepSounds[index];
        if (sound->surface != surface) {
            continue;
        }
        s32 side = step->isOtherFoot ? 0 : 1;
        PlayStepSound(self, sound->soundIds[side], sound->pitches[side] + pitchOffset, sound->pitchRange, sound->volume);
        return;
    }
}

static void PlayLandingSound(PlayerState* self, s32 surface, f32 pitchOffset)
{
    for (s32 index = 0; index < ARRLEN(kLandingSounds); index++) {
        const LandingSound* sound = &kLandingSounds[index];
        if (sound->surface == surface) {
            PlayStepSound(self, sound->soundId, sound->pitch + pitchOffset, sound->pitchRange, sound->volume);
            return;
        }
    }
}

static s32 FindPlayerSurface(PlayerState* self)
{
    f32 position[3];
    player_getCoords(self, position);
    return FindSurfaceUnderfoot(self, position);
}

static bool IsSplashSurface(s32 surface)
{
    return surface == SURFACE_WADING || surface == SURFACE_SHALLOW_WATER || surface == SURFACE_DEEP_WADING;
}

/* func_8009FC34: a ripple on the water around the player. */
void func_8009FC34(PlayerState* self, s32 size)
{
    f32 position[3];
    player_getCoords(self, position);
    position[1] = player_getWaterHeight(self);
    _fxripple_entrypoint_0(size, position);
}

/* func_800A275C: drops from the stepping foot, thrown wider the faster the player runs. */
static void SplashFootstep(PlayerState* self, bool isDeepWading)
{
    f32 position[3];
    func_8009FC34(self, STEP_RIPPLE_SIZE);
    f32 spread = ml_map_f(baphysics_get_horizontal_velocity(self), 0.0f, 500.0f, 70.0f, 250.0f);
    func_800F3BD0(self, GetStepState(self)->foot, position);
    if (!isDeepWading) {
        position[1] = player_getWaterHeight(self);
    }
    unkStruct800BA198* emitter = _fxsplash_entrypoint_2(position, STEP_SPLASH_HALF_WIDTH);
    func_800BA930(emitter, (s16)-spread, 300, (s16)-spread, (s16)spread, 350, (s16)spread);
    func_800BA22C(emitter, STEP_SPLASH_DROPS);
}

/* func_800A26B8: a landing in water no deeper than the player splashes on the surface. */
static void SplashLanding(PlayerState* self)
{
    f32 position[3];
    f32 bottom = 0.0f;
    f32 height = 0.0f;
    player_getCoords(self, position);
    f32 waterHeight = player_getWaterHeight(self);
    func_80095870(self, &bottom, &height);
    if (bottom + height < waterHeight - position[1]) {
        return;
    }
    position[1] = waterHeight;
    func_8009FC34(self, LANDING_RIPPLE_SIZE);
    func_800BABB8(_fxsplash_entrypoint_2(position, LANDING_SPLASH_HALF_WIDTH), NULL, NULL, 1.0f, (void*)kLandingSplashCommands);
}

static s32 GetShoeSurface(PlayerState* self)
{
    if (!func_8009E674(self, STEP_STATE_FLAG_SHOES)) {
        return SURFACE_NONE;
    }
    switch (_bashoes_entrypoint_1(self)) {
        case SHOE_TURBO_TRAINERS:
            return SURFACE_TURBO_TRAINERS;
        case SHOE_WADING_BOOTS:
            return SURFACE_WADING_BOOTS;
        default:
            return SURFACE_NONE;
    }
}

/* func_800A2848, fxstep's step hook. */
static void ReactToFootstep(PlayerState* self, s32 surface)
{
    bool isSplash = IsSplashSurface(surface);
    bool isInWater = player_inWater(self) != 0;
    if (isSplash) {
        SplashFootstep(self, surface == SURFACE_DEEP_WADING);
    }
    switch (player_getTransformation(self)) {
        case TRANSFORM_F_DETONATOR:
            if (isSplash || isInWater) {
                PlayFootstepSound(self, SURFACE_DETONATOR_SPLASH, 0.0f);
                return;
            }
            func_8009DB04(self, 0x448, 1.0f, 5000);
            return;
        case TRANSFORM_E_GOLDENGOLIATH:
            _bashake_entrypoint_0(self, 0, 0);
            PlayFootstepSound(self, SURFACE_GOLIATH, 0.0f);
            if (surface == SURFACE_STOMP) {
                PlayFootstepSound(self, SURFACE_STOMP, 0.0f);
            }
            return;
        case TRANSFORM_13_TREXLARGE:
            _bashake_entrypoint_0(self, 0, 0);
            PlayFootstepSound(self, SURFACE_TREX, 0.0f);
            return;
        case TRANSFORM_1_BK:
        case TRANSFORM_B_KAZOOIE:
            PlayFootstepSound(self, GetShoeSurface(self), 0.0f);
            return;
        default:
            return;
    }
}

/* func_800A2A00, fxstep's landing hook. */
static void ReactToLanding(PlayerState* self, s32 surface)
{
    if (surface == SURFACE_WADING || surface == SURFACE_SHALLOW_WATER || player_inWater(self)) {
        SplashLanding(self);
    }
    switch (player_getTransformation(self)) {
        case TRANSFORM_2_SNOWBALL: {
            f32 size = _basnowball_entrypoint_5(self);
            _basnowball_entrypoint_10(self);
            func_8009DB04(self, 0x56E, ml_map_f(size, 0.0f, 1.0f, 1.5f, 0.85f), (s32)ml_map_f(size, 0.0f, 1.0f, 8000.0f, 32767.0f));
            if (size == 1.0f) {
                _bashake_entrypoint_0(self, 1, 2);
            }
            return;
        }
        case TRANSFORM_E_GOLDENGOLIATH:
            PlayLandingSound(self, SURFACE_GOLIATH, 0.0f);
            if (surface == SURFACE_STOMP) {
                PlayFootstepSound(self, SURFACE_STOMP, 0.0f);
            }
            _bashake_entrypoint_0(self, 3, 3);
            return;
        case TRANSFORM_13_TREXLARGE:
            PlayLandingSound(self, SURFACE_TREX, 0.0f);
            _bashake_entrypoint_0(self, 3, 3);
            return;
        case TRANSFORM_12_TREXSMALL:
            _bashake_entrypoint_0(self, 1, 2);
            return;
        case TRANSFORM_10_VAN:
            func_8009DBF0(self, 0x4C7, 1.3f);
            _bashake_entrypoint_0(self, 1, 2);
            _bsvan_entrypoint_2(self);
            return;
        case TRANSFORM_7_WASHINGMACHINE:
            func_8009DC98(self, 0x4C1, 0.9f, 0.92f);
            _bashake_entrypoint_0(self, 1, 2);
            _bswasher_entrypoint_0(self);
            return;
        case TRANSFORM_1_BK:
        case TRANSFORM_B_KAZOOIE:
            PlayLandingSound(self, GetShoeSurface(self), 0.0f);
            return;
        default:
            return;
    }
}

void func_800A2EEC(PlayerState* self, s32 foot)
{
    GetStepState(self)->foot = foot;
    s32 surface = FindPlayerSurface(self);
    PlayFootstepSound(self, surface, CalculateStepPitchOffset(self));
    ReactToFootstep(self, surface);
}

/* The step without its sound: only the hook runs (fxstep entry 12). */
void func_800A2FCC(PlayerState* self, s32 foot)
{
    GetStepState(self)->foot = foot;
    ReactToFootstep(self, FindPlayerSurface(self));
}

void func_800A2F90(PlayerState* self, s32 foot)
{
    GetStepState(self)->isOtherFoot = 0;
    func_800A2EEC(self, foot);
}

void func_800A2E18(PlayerState* self)
{
    s32 surface = FindPlayerSurface(self);
    PlayLandingSound(self, surface, CalculateStepPitchOffset(self));
    ReactToLanding(self, surface);
}

/* The landing without its sound (fxstep entry 9). */
void func_800A2EAC(PlayerState* self)
{
    ReactToLanding(self, FindPlayerSurface(self));
}
