#include "wolf_effects.h"
#ifdef S2H_MOD
#include "overlays/effects/ovl_Effect_Ss_Hitmark/z_eff_ss_hitmark.h"
#else
#include "overlays/effects/ovl_Effect_Ss_HitMark/z_eff_ss_hitmark.h"
#endif

#define SFX_SAND 1
#define SFX_WATER_SHALLOW 4
#define SFX_WATER_DEEP 5
#define SFX_TALL_GRASS 6
#define SFX_GRASS 8
#define SFX_ICE 12
#define SFX_SNOW 14
#define DUST_DRAW_UNLIT_UNFOGGED 2

typedef enum {
    FLOOR_DIRT,
    FLOOR_GRASS,
    FLOOR_WATER,
    FLOOR_SAND,
    FLOOR_SNOW,
} FloorKind;

typedef struct {
    Color_RGBA8 prim;
    Color_RGBA8 env;
} DustColor;

// TP tints its dust per stage from pol_effcol; these stand in for OoT's matching surfaces.
static const DustColor kDustColors[] = {
    [FLOOR_DIRT] = { { 170, 130, 90, 255 }, { 100, 60, 20, 255 } },
    [FLOOR_GRASS] = { { 120, 170, 70, 255 }, { 60, 90, 30, 255 } },
    [FLOOR_WATER] = { { 255, 255, 255, 255 }, { 150, 200, 255, 255 } },
    [FLOOR_SAND] = { { 200, 180, 130, 255 }, { 130, 110, 70, 255 } },
    [FLOOR_SNOW] = { { 255, 255, 255, 255 }, { 200, 210, 230, 255 } },
};

static const EffectBlureInit2 kTrailInit = {
    0, 8, 0, { 210, 230, 255, 200 }, { 210, 230, 255, 40 }, { 210, 230, 255, 0 }, { 210, 230, 255, 0 }, 4,
    0, 2, 0, { 255, 255, 255, 255 }, { 255, 255, 255, 64 },
};

static s32 sTrailIndex = -1;
static bool sIsTrailExtended;

static FloorKind GetFloorKind(PlayState* play, Actor* actor) {
    if (actor->yDistToWater > 0.0f) {
        return FLOOR_WATER;
    }
    if (actor->floorPoly == NULL) {
        return FLOOR_DIRT;
    }
    switch (WOLF_FLOOR_MATERIAL(&play->colCtx, actor->floorPoly, actor->floorBgId)) {
        case SFX_SAND:
            return FLOOR_SAND;
        case SFX_GRASS:
        case SFX_TALL_GRASS:
            return FLOOR_GRASS;
        case SFX_WATER_SHALLOW:
        case SFX_WATER_DEEP:
            return FLOOR_WATER;
        case SFX_ICE:
        case SFX_SNOW:
            return FLOOR_SNOW;
        default:
            return FLOOR_DIRT;
    }
}

static void SpawnSplash(PlayState* play, Actor* actor, const Vec3f* pos, bool isRing, f32 scale) {
    Vec3f surface = *pos;
    surface.y = actor->world.pos.y + actor->yDistToWater;
    EffectSsGSplash_Spawn(play, &surface, NULL, NULL, 0, (s16)((isRing ? 200 : 100) * scale));
    EffectSsGRipple_Spawn(play, &surface, (s16)(100 * scale), (s16)(500 * scale), 0);
}

// TP's dPaPoF_c::setEffectFour: a puff per strike when running, a stream while sliding, a ring on landing.
void WolfEffects_SpawnFoot(PlayState* play, Actor* actor, const Vec3f* pos, WolfFootEffect effect, f32 scale) {
    FloorKind floor = GetFloorKind(play, actor);
    bool isLanding = effect == WOLF_FOOT_LAND || effect == WOLF_FOOT_SMALL_LAND;
    f32 size = effect == WOLF_FOOT_SMALL_LAND || effect == WOLF_FOOT_SLIP ? scale * 0.7f : scale;
    if (floor == FLOOR_WATER) {
        SpawnSplash(play, actor, pos, isLanding, size);
        return;
    }
    DustColor color = kDustColors[floor];
    if (isLanding) {
        Actor_SpawnFloorDustRing(play, actor, (Vec3f*)pos, 25.0f * size, 8, 1.0f, (s16)(300 * size), 10, true);
        return;
    }
    Vec3f velocity = { 0.0f, effect == WOLF_FOOT_SLIP ? 0.5f : 1.0f, 0.0f };
    Vec3f accel = { 0.0f, 0.0f, 0.0f };
    Vec3f at = *pos;
    s16 dustScale = (s16)((effect == WOLF_FOOT_SLIP ? 50 : 120) * size);
    s16 dustGrowth = effect == WOLF_FOOT_SLIP ? 30 : 15;
    s16 life = effect == WOLF_FOOT_SLIP ? 10 : 20;
    EffectSsDust_Spawn(play, DUST_DRAW_UNLIT_UNFOGGED, &at, &velocity, &accel, &color.prim, &color.env, dustScale,
                       dustGrowth, life, 0);
}

// TP's hit mark 3 (HITCR): a larger star with a burst behind it.
void WolfEffects_SpawnStrongHit(PlayState* play, const Vec3f* pos, f32 scale) {
    Vec3f at = *pos;
    Vec3f zero = { 0.0f, 0.0f, 0.0f };
    EffectSsHitMark_SpawnCustomScale(play, EFFECT_HITMARK_WHITE, (s16)(450 * scale), &at);
    EffectSsBlast_SpawnWhiteCustomScale(play, &at, &zero, &zero, (s16)(50 * scale), (s16)(100 * scale), 6);
}

// TP's hit mark 2 (HITNG) where a bite glances off a wall.
void WolfEffects_SpawnWallRebound(PlayState* play, const Vec3f* pos) {
    Vec3f at = *pos;
    CollisionCheck_SpawnShieldParticles(play, &at);
    EffectSsHitMark_SpawnFixedScale(play, EFFECT_HITMARK_METAL, &at);
}

// WL_ATTACKA_A/B: the glow around the neck of a lunge aimed at a lock-on target.
void WolfEffects_SpawnLungeAura(PlayState* play, const Vec3f* neck, f32 scale) {
    Vec3f at = *neck;
    Vec3f zero = { 0.0f, 0.0f, 0.0f };
    Color_RGBA8 prim = { 255, 255, 255, 255 };
    Color_RGBA8 env = { 100, 200, 255, 0 };
    EffectSsKiraKira_SpawnDispersed(play, &at, &zero, &zero, &prim, &env, (s16)(600 * scale), 8);
}

// WL_LOCKATDASH_A: the twilight burst each leap of Midna's lock attack starts with.
void WolfEffects_SpawnLockDash(PlayState* play, const Vec3f* pos, f32 scale) {
    Vec3f at = *pos;
    Vec3f zero = { 0.0f, 0.0f, 0.0f };
    Color_RGBA8 blastPrim = { 40, 0, 60, 255 };
    Color_RGBA8 blastEnv = { 120, 60, 160, 0 };
    Color_RGBA8 sparkPrim = { 230, 200, 255, 255 };
    Color_RGBA8 sparkEnv = { 120, 40, 200, 0 };
    EffectSsBlast_Spawn(play, &at, &zero, &zero, &blastPrim, &blastEnv, (s16)(30 * scale), (s16)(120 * scale), 35, 8);
    for (s32 i = 0; i < 4; i++) {
        Vec3f velocity = { Rand_CenteredFloat(4.0f), Rand_ZeroFloat(3.0f), Rand_CenteredFloat(4.0f) };
        EffectSsKiraKira_SpawnFocused(play, &at, &velocity, &zero, &sparkPrim, &sparkEnv, (s16)(800 * scale), 10);
    }
}

void WolfEffects_ExtendTrail(PlayState* play, const Vec3f* from, const Vec3f* to) {
    if (sTrailIndex < 0) {
        Effect_Add(play, &sTrailIndex, EFFECT_BLURE2, 0, 0, (void*)&kTrailInit);
    }
    EffectBlure* trail = Effect_GetByIndex(sTrailIndex);
    if (trail == NULL) {
        return;
    }
    EffectBlure_AddVertex(trail, (Vec3f*)from, (Vec3f*)to);
    sIsTrailExtended = true;
}

void WolfEffects_CutTrail(void) {
    if (!sIsTrailExtended || sTrailIndex < 0) {
        return;
    }
    EffectBlure* trail = Effect_GetByIndex(sTrailIndex);
    if (trail != NULL) {
        EffectBlure_AddSpace(trail);
    }
    sIsTrailExtended = false;
}

// A scene change frees every effect, so the index is stale afterwards.
void WolfEffects_ForgetTrail(void) {
    sTrailIndex = -1;
    sIsTrailExtended = false;
}
