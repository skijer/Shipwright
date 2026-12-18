#include "rayman_fist.h"

#include <math.h>

#include "rayman_audio.h"
#include "rayman_enemy_trace.h"
#include "rayman_fist_tier.h"
#include "rayman_model.h"

#define FIST_KEY "rayman_form.fist"
// Measured in Rayman 2 N64 (rayman2-spike/out/enemies/charged_fist.md, section 3).
#define FIST_SPEED 25.0f
#define FIST_LIFE_MS 1500.0f
#define FIST_FADE_MS 470.0f
#define FIST_BOUNCES 2
#define FIST_RADIUS_METRES 1.2f
#define FIST_TURN_STEP 0x0C00
#define WALL_CLEARANCE 1.0f
#define GLOW_HALF_EXTENT 50.0f
#define HIT_MARK_WHITE 0
// fist_upgrades.md, section 2: the looks are fix objects tables of one sprite each; from power 3 the fist trails
// particle 71 of game material 80C6, size power x 1.5. A size unit is drawn 0.4 m wide, matched to the m6 sheets.
#define LOOK_BASIC 0x8007
#define LOOK_AMBER 0x8005
#define LOOK_BRIGHT 0x8008
#define TRAIL_MATERIAL 0x80C6
#define TRAIL_MIN_POWER 3
#define TRAIL_SIZE_PER_POWER 1.5f
#define PARTICLE_METRES_PER_SIZE 0.4f
// The charge's particles as the N64 spawner (func_800C11D4) and updater (func_800BD548, func_800BCBB8) make them.
// Each 33 ms AI tick spawns a glow, 80C6 of half-size 0.3 x the charge's size; at full charge every other tick spawns
// three 80C5 streaks instead, each from the fist to a random point within 1.5 m, drawn as two crossed quads 0.3 m in
// half-width. Glows start at alpha 500 and streaks at 255, both losing 2500 a second; overlapping glows add up.
#define CHARGE_TICK_MS 33.3f
#define CHARGE_FULL_MS 2000.0f
#define CHARGE_GLOW_MATERIAL 0x80C6
#define CHARGE_GLOW_MIN_SIZE 0.1f
#define CHARGE_GLOW_GROWTH 2.9f
#define CHARGE_GLOW_HALF_METRES_PER_SIZE 0.3f
#define CHARGE_GLOW_START_ALPHA 500.0f
#define CHARGE_FADE_PER_MS 2.5f
#define STREAK_MATERIAL 0x80C5
#define STREAKS_PER_TICK 3
#define STREAK_REACH_METRES 1.5f
#define STREAK_HALF_WIDTH_METRES 0.3f
#define STREAK_START_ALPHA 255.0f
// The N64 skips a streak whose horizontal reach squared is under this (m²).
#define STREAK_MIN_FLAT_REACH 0.05f
#define TRAIL_SAMPLES 4
#define TRAIL_PUFFS_PER_SAMPLE 3
// fist_upgrades.md, section 3: sound-bank indices by power.
#define SOUND_BOUNCE 49
#define MAX_SPAWN_SOUNDS 4

typedef struct FistSounds {
    uint8_t power;
    uint16_t spawns[MAX_SPAWN_SOUNDS];
    uint8_t spawnCount;
    uint16_t trail;
    uint16_t impact;
} FistSounds;

typedef struct Billboard {
    const RaymanGlow* glow;
    Vec3f position;
    float metres;
    Color_RGBA8 color;
} Billboard;

// What a fist does to a vanilla actor: a tap strikes like its tier's sword, a charged fist like its jump slash,
// which vanilla damage tables count double (they count a spin the same as a slash).
typedef struct FistStrike {
    uint32_t tapFlags;
    uint8_t tapDamage;
    uint32_t chargedFlags;
    uint8_t chargedDamage;
} FistStrike;

typedef struct RaymanFist {
    Actor actor;
    ColliderCylinder collider;
    Actor* target;
    float speedMetresPerSecond;
    float lifeMs;
    float ageMs;
    uint8_t bouncesLeft;
    RaymanFistTier tier;
    Vec3f trail[TRAIL_SAMPLES];
} RaymanFist;

static const FistSounds kSoundsByPower[] = {
    { RAYMAN_FIST_POWER_NORMAL, { 23, 25 }, 2, 46, 49 },
    { RAYMAN_FIST_POWER_CHARGED, { 20, 21, 22, 23 }, 4, 200, 49 },
    { RAYMAN_FIST_POWER_GOLDEN_CHARGED, { 22 }, 1, 47, 48 },
};

// Indexed by tier; actors without a damage table take the sword's own damage, the jump slash twice it.
static const FistStrike kStrikesByTier[] = {
    [RAYMAN_FIST_TIER_NORMAL] = { DMG_SLASH_KOKIRI, 1, DMG_SLASH_KOKIRI, 1 },
    [RAYMAN_FIST_TIER_CHARGE] = { DMG_SLASH_MASTER, 2, DMG_JUMP_MASTER, 4 },
    [RAYMAN_FIST_TIER_GOLDEN] = { DMG_SLASH_GIANT, 4, DMG_JUMP_GIANT, 8 },
};

static ColliderCylinderInit sFistCollider = {
    { COLTYPE_NONE, AT_ON | AT_TYPE_PLAYER, AC_NONE, OC1_NONE, OC2_NONE, COLSHAPE_CYLINDER },
    { ELEMTYPE_UNK2, { DMG_SLASH_KOKIRI, 0x00, 1 }, { 0, 0x00, 0 }, TOUCH_ON | TOUCH_SFX_NORMAL,
      BUMP_NONE, OCELEM_NONE },
    { 0, 0, 0, { 0, 0, 0 } },
};

static int16_t sFistActorId = -1;

static const FistSounds* GetSounds(uint8_t power) {
    for (uint32_t index = ARRAY_COUNT(kSoundsByPower) - 1; index > 0; index--) {
        if (power >= kSoundsByPower[index].power) {
            return &kSoundsByPower[index];
        }
    }
    return &kSoundsByPower[0];
}

// fist_upgrades.md, section 1: a power-1 fist is white until the charge is learnt, amber after; power 3 is amber and
// power 6 bright yellow.
static uint16_t GetLookTable(uint8_t power, RaymanFistTier tier) {
    if (power > RAYMAN_FIST_POWER_CHARGED) {
        return LOOK_BRIGHT;
    }
    if (power == RAYMAN_FIST_POWER_CHARGED || tier >= RAYMAN_FIST_TIER_CHARGE) {
        return LOOK_AMBER;
    }
    return LOOK_BASIC;
}

static uint8_t GetFistPower(const RaymanFist* fist) {
    return (uint8_t)fist->actor.params;
}

static bool IsFading(const RaymanFist* fist) {
    return fist->ageMs >= fist->lifeMs;
}

// The collider is a cylinder around the measured sphere.
static void InitFist(Actor* actor, PlayState* play) {
    RaymanFist* fist = (RaymanFist*)actor;
    Cylinder16* dim = &fist->collider.dim;

    actor->flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED;
    Collider_InitCylinder(play, &fist->collider);
    Collider_SetCylinder(play, &fist->collider, actor, &sFistCollider);
    dim->radius = (int16_t)(FIST_RADIUS_METRES * RAYMAN_GAME_UNITS_PER_METRE);
    dim->height = (int16_t)(dim->radius * 2);
    dim->yShift = (int16_t)-dim->radius;
    fist->bouncesLeft = FIST_BOUNCES;
    for (int32_t sample = 0; sample < TRAIL_SAMPLES; sample++) {
        fist->trail[sample] = actor->world.pos;
    }
}

static void ArmFist(RaymanFist* fist, RaymanFistTier tier, bool isCharged) {
    const FistStrike* strike = &kStrikesByTier[tier];

    fist->tier = tier;
    fist->collider.info.toucher.dmgFlags = isCharged ? strike->chargedFlags : strike->tapFlags;
    fist->collider.info.toucher.damage = isCharged ? strike->chargedDamage : strike->tapDamage;
}

static void DestroyFist(Actor* actor, PlayState* play) {
    RaymanFist* fist = (RaymanFist*)actor;

    Collider_DestroyCylinder(play, &fist->collider);
}

static bool IsTargetAlive(const RaymanFist* fist) {
    return fist->target != NULL && fist->target->update != NULL;
}

// A locked-on fist curves into its target the way Rayman 2's does.
static void HomeOnTarget(RaymanFist* fist) {
    Actor* actor = &fist->actor;

    if (!IsTargetAlive(fist)) {
        return;
    }
    Math_ScaledStepToS(&actor->world.rot.y, Actor_WorldYawTowardPoint(actor, &fist->target->focus.pos),
                       FIST_TURN_STEP);
    Math_ScaledStepToS(&actor->world.rot.x, Actor_WorldPitchTowardPoint(actor, &fist->target->focus.pos),
                       FIST_TURN_STEP);
}

static Vec3f GetDirection(const Actor* actor) {
    const float pitch = actor->world.rot.x * (RAYMAN_PI / 32768.0f);
    const float yaw = actor->world.rot.y * (RAYMAN_PI / 32768.0f);

    return (Vec3f){ sinf(yaw) * cosf(pitch), -sinf(pitch), cosf(yaw) * cosf(pitch) };
}

static void PointAlong(Actor* actor, Vec3f direction) {
    actor->world.rot.y = (int16_t)(atan2f(direction.x, direction.z) * RAYMAN_BINANG_PER_RADIAN);
    actor->world.rot.x =
        (int16_t)(atan2f(-direction.y, sqrtf(SQ(direction.x) + SQ(direction.z))) * RAYMAN_BINANG_PER_RADIAN);
}

// The fist carries Rayman's velocity but never flies forward slower than its own speed; its life shrinks so that its
// range stays 37.5 m.
static void Launch(RaymanFist* fist, const RaymanFistThrow* fistThrow) {
    const float yaw = fistThrow->yaw * (RAYMAN_PI / 32768.0f);
    const Vec3f forward = { sinf(yaw), 0.0f, cosf(yaw) };
    const Vec3f carried = fistThrow->throwerVelocity;
    const float carriedForward = carried.x * forward.x + carried.z * forward.z;
    const float forwardSpeed = MAX(FIST_SPEED + carriedForward, FIST_SPEED);
    const Vec3f velocity = { forward.x * forwardSpeed + carried.x - forward.x * carriedForward, 0.0f,
                             forward.z * forwardSpeed + carried.z - forward.z * carriedForward };

    fist->speedMetresPerSecond = sqrtf(SQ(velocity.x) + SQ(velocity.z));
    fist->lifeMs = FIST_LIFE_MS * FIST_SPEED / fist->speedMetresPerSecond;
    PointAlong(&fist->actor, velocity);
    if (fistThrow->target != NULL) {
        fist->actor.world.rot.x = Actor_WorldPitchTowardPoint(&fist->actor, &fistThrow->target->focus.pos);
    }
}

static uint16_t PickSound(const uint16_t* sounds, int32_t count) {
    return sounds[MIN((int32_t)(Rand_ZeroOne() * count), count - 1)];
}

// Rayman 2 picks the spawn sound at random from its power's set on each throw.
static void PlaySpawnSounds(const RaymanFist* fist) {
    const FistSounds* sounds = GetSounds(GetFistPower(fist));

    RaymanAudio_PlayBankSound(PickSound(sounds->spawns, sounds->spawnCount), 1.0f);
    RaymanAudio_PlayBankSound(sounds->trail, 1.0f);
}

static void Burst(RaymanFist* fist, PlayState* play) {
    EffectSsHitMark_SpawnFixedScale(play, HIT_MARK_WHITE, &fist->actor.world.pos);
    RaymanAudio_PlayBankSound(GetSounds(GetFistPower(fist))->impact, 1.0f);
    Actor_Kill(&fist->actor);
}

static void Fly(RaymanFist* fist) {
    const Vec3f direction = GetDirection(&fist->actor);
    const float speed = METRES_PER_SECOND(fist->speedMetresPerSecond);

    fist->actor.velocity = (Vec3f){ direction.x * speed, direction.y * speed, direction.z * speed };
    Actor_UpdatePos(&fist->actor);
}

static void Bounce(RaymanFist* fist, const CollisionPoly* poly, Vec3f hit) {
    const Vec3f normal = { COLPOLY_GET_NORMAL(poly->normal.x), COLPOLY_GET_NORMAL(poly->normal.y),
                           COLPOLY_GET_NORMAL(poly->normal.z) };
    const Vec3f direction = GetDirection(&fist->actor);
    const float along = direction.x * normal.x + direction.y * normal.y + direction.z * normal.z;

    fist->actor.world.pos = (Vec3f){ hit.x + normal.x * WALL_CLEARANCE, hit.y + normal.y * WALL_CLEARANCE,
                                     hit.z + normal.z * WALL_CLEARANCE };
    PointAlong(&fist->actor, (Vec3f){ direction.x - 2.0f * along * normal.x, direction.y - 2.0f * along * normal.y,
                                      direction.z - 2.0f * along * normal.z });
    fist->bouncesLeft--;
    RaymanAudio_PlayBankSound(SOUND_BOUNCE, 1.0f);
}

// Returns whether the fist burst on the wall instead of bouncing off it.
static bool StrikeWalls(RaymanFist* fist, PlayState* play, Vec3f from) {
    CollisionPoly* poly;
    Vec3f hit;
    int32_t bgId;

    if (!BgCheck_EntityLineTest1(&play->colCtx, &from, &fist->actor.world.pos, &hit, &poly, true, true, true, true,
                                 &bgId)) {
        return false;
    }
    if (fist->bouncesLeft == 0) {
        fist->actor.world.pos = hit;
        Burst(fist, play);
        return true;
    }
    Bounce(fist, poly, hit);
    return false;
}

// Past its life the fist vanishes for 0.47 s as it keeps flying; it no longer hits then, so its reach is the measured
// 37.5 m.
static void UpdateFist(Actor* actor, PlayState* play) {
    RaymanFist* fist = (RaymanFist*)actor;
    const Vec3f from = actor->world.pos;

    if (fist->collider.base.atFlags & (AT_HIT | AT_BOUNCED)) {
        Burst(fist, play);
        return;
    }
    fist->ageMs += Rayman_GetDeltaSeconds() * 1000.0f;
    if (fist->ageMs >= fist->lifeMs + FIST_FADE_MS) {
        Actor_Kill(actor);
        return;
    }
    HomeOnTarget(fist);
    memmove(&fist->trail[1], &fist->trail[0], (TRAIL_SAMPLES - 1) * sizeof(Vec3f));
    fist->trail[0] = actor->world.pos;
    Fly(fist);
    if (StrikeWalls(fist, play, from) || IsFading(fist)) {
        return;
    }
    Collider_UpdateCylinder(actor, &fist->collider);
    CollisionCheck_SetAT(play, &play->colChkCtx, &fist->collider.base);
}

static void DrawBillboard(PlayState* play, const Billboard* billboard) {
    const float scale = billboard->metres * RAYMAN_GAME_UNITS_PER_METRE * 0.5f / GLOW_HALF_EXTENT;
    const Vec3f position = billboard->position;
    const Color_RGBA8 color = billboard->color;

    OPEN_DISPS(play->state.gfxCtx);

    Gfx_SetupDL_25Xlu(play->state.gfxCtx);
    Matrix_Push();
    Matrix_Translate(position.x, position.y, position.z, MTXMODE_NEW);
    Matrix_ReplaceRotation(&play->billboardMtxF);
    Matrix_Scale(scale, scale, scale, MTXMODE_APPLY);
    gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gDPSetPrimColor(POLY_XLU_DISP++, 0, 0, color.r, color.g, color.b, color.a);
    gSPDisplayList(POLY_XLU_DISP++, billboard->glow->displayList);
    Matrix_Pop();

    CLOSE_DISPS(play->state.gfxCtx);
}

// The oldest samples fade most, so the trail tapers behind the fist.
static void DrawTrail(PlayState* play, const RaymanFist* fist, uint8_t alpha) {
    const uint8_t power = GetFistPower(fist);
    const RaymanGlow* particle = RaymanModel_GetMaterialGlow(TRAIL_MATERIAL);

    if (power < TRAIL_MIN_POWER || particle == NULL) {
        return;
    }

    const float metres = power * TRAIL_SIZE_PER_POWER * PARTICLE_METRES_PER_SIZE;
    const int32_t puffCount = (TRAIL_SAMPLES - 1) * TRAIL_PUFFS_PER_SAMPLE;

    for (int32_t puff = puffCount; puff >= 0; puff--) {
        const int32_t sample = MIN(puff / TRAIL_PUFFS_PER_SAMPLE, TRAIL_SAMPLES - 2);
        const float along = (float)(puff - sample * TRAIL_PUFFS_PER_SAMPLE) / TRAIL_PUFFS_PER_SAMPLE;
        const float strength = 1.0f - (float)puff / (puffCount + 1);
        const Vec3f from = fist->trail[sample];
        const Vec3f to = fist->trail[sample + 1];
        const Vec3f position = { from.x + (to.x - from.x) * along, from.y + (to.y - from.y) * along,
                                 from.z + (to.z - from.z) * along };

        const Billboard billboard = { particle, position, metres * strength,
                                      { 255, 255, 255, (uint8_t)(alpha * strength) } };

        DrawBillboard(play, &billboard);
    }
}

static void DrawFist(Actor* actor, PlayState* play) {
    const RaymanFist* fist = (const RaymanFist*)actor;
    const float fade = CLAMP((fist->ageMs - fist->lifeMs) / FIST_FADE_MS, 0.0f, 1.0f);
    const uint8_t alpha = (uint8_t)(255.0f * (1.0f - fade));
    const uint16_t lookTable = GetLookTable(GetFistPower(fist), fist->tier);
    const RaymanGlow* look = RaymanModel_GetSpriteLook(lookTable);

    DrawTrail(play, fist, alpha);
    if (look == NULL) {
        return;
    }

    const Billboard sprite = { look, actor->world.pos, look->size, { 255, 255, 255, alpha } };

    DrawBillboard(play, &sprite);
}

void RaymanFist_Register(const SOHModApi* api) {
    SOHActorDefinition definition = { 0 };

    if (!SOH_MOD_API_HAS(api, RegisterActor)) {
        return;
    }
    definition.structSize = sizeof(definition);
    definition.key = FIST_KEY;
    definition.description = "Rayman's flying fist";
    definition.category = ACTORCAT_MISC;
    definition.objectId = OBJECT_GAMEPLAY_KEEP;
    definition.instanceSize = sizeof(RaymanFist);
    definition.init = InitFist;
    definition.destroy = DestroyFist;
    definition.update = UpdateFist;
    definition.draw = DrawFist;
    sFistActorId = api->RegisterActor(&definition);
}

// The power rides in the actor's params, so InitFist can set the collider from it.
bool RaymanFist_Throw(PlayState* play, const RaymanFistThrow* fistThrow) {
    if (sFistActorId < 0) {
        return false;
    }

    const Vec3f origin = fistThrow->origin;
    RaymanFist* fist = (RaymanFist*)Actor_Spawn(&play->actorCtx, play, sFistActorId, origin.x, origin.y, origin.z, 0,
                                                fistThrow->yaw, 0, fistThrow->power);

    if (fist == NULL) {
        return false;
    }
    fist->target = fistThrow->target;
    ArmFist(fist, RaymanFistTier_Get(), fistThrow->isCharged);
    RaymanEnemyTrace_Log(play, "FIST arm tier %d power %u flags %08X damage %u", fist->tier, fistThrow->power,
                         fist->collider.info.toucher.dmgFlags, fist->collider.info.toucher.damage);
    Launch(fist, fistThrow);
    PlaySpawnSounds(fist);
    return true;
}

uint8_t RaymanFist_GetPower(const Actor* actor) {
    if (actor == NULL || sFistActorId < 0 || actor->id != sFistActorId) {
        return 0;
    }
    return (uint8_t)actor->params;
}

// The fist each tier throws first: white, amber, then the golden charged shot.
bool RaymanFist_PaintTierIcon(RaymanFistTier tier, uint8_t* icon) {
    static const uint16_t kTierLooks[] = {
        [RAYMAN_FIST_TIER_NORMAL] = LOOK_BASIC,
        [RAYMAN_FIST_TIER_CHARGE] = LOOK_AMBER,
        [RAYMAN_FIST_TIER_GOLDEN] = LOOK_BRIGHT,
    };

    if (tier < RAYMAN_FIST_TIER_NORMAL || tier > RAYMAN_FIST_TIER_GOLDEN) {
        return false;
    }
    return RaymanModel_PaintLookIcon(kTierLooks[tier], icon);
}

void RaymanFist_DrawPickup(PlayState* play, uint8_t power, float scale) {
    const RaymanGlow* look =
        RaymanRom_LoadOnce() ? RaymanModel_GetSpriteLook(GetLookTable(power, RAYMAN_FIST_TIER_GOLDEN)) : NULL;

    if (look == NULL) {
        return;
    }

    OPEN_DISPS(play->state.gfxCtx);

    Gfx_SetupDL_25Xlu(play->state.gfxCtx);
    Matrix_Push();
    Matrix_ReplaceRotation(&play->billboardMtxF);
    Matrix_Scale(scale, scale, scale, MTXMODE_APPLY);
    gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gDPSetPrimColor(POLY_XLU_DISP++, 0, 0, 255, 255, 255, 255);
    gSPDisplayList(POLY_XLU_DISP++, look->displayList);
    Matrix_Pop();

    CLOSE_DISPS(play->state.gfxCtx);
}

static float HashToUnit(uint32_t value) {
    value ^= value >> 16;
    value *= 0x7FEB352Du;
    value ^= value >> 15;
    value *= 0x846CA68Bu;
    value ^= value >> 16;
    return (value & 0xFFFF) / 65536.0f;
}

static float GetChargeSize(float chargeMs) {
    return CHARGE_GLOW_MIN_SIZE + CHARGE_GLOW_GROWTH * MIN(chargeMs, CHARGE_FULL_MS) / CHARGE_FULL_MS;
}

static bool IsStreakTick(int32_t tick) {
    return tick * CHARGE_TICK_MS >= CHARGE_FULL_MS && tick % 2 == 0;
}

static void DrawStreakQuad(PlayState* play, const RaymanGlow* star, const MtxF* placement, uint8_t alpha) {
    OPEN_DISPS(play->state.gfxCtx);

    Matrix_Push();
    Matrix_Put((MtxF*)placement);
    gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gDPSetPrimColor(POLY_XLU_DISP++, 0, 0, 255, 255, 255, alpha);
    gSPDisplayList(POLY_XLU_DISP++, star->displayList);
    Matrix_Pop();

    CLOSE_DISPS(play->state.gfxCtx);
}

static MtxF GetStreakPlacement(Vec3f centre, Vec3f along, Vec3f across, float halfLength) {
    const float unit = RAYMAN_GAME_UNITS_PER_METRE / GLOW_HALF_EXTENT;
    const float halfWidth = STREAK_HALF_WIDTH_METRES * unit;
    const Vec3f normal = { along.y * across.z - along.z * across.y, along.z * across.x - along.x * across.z,
                           along.x * across.y - along.y * across.x };
    MtxF placement = { 0 };

    placement.xx = along.x * halfLength * unit;
    placement.yx = along.y * halfLength * unit;
    placement.zx = along.z * halfLength * unit;
    placement.xy = across.x * halfWidth;
    placement.yy = across.y * halfWidth;
    placement.zy = across.z * halfWidth;
    placement.xz = normal.x * unit;
    placement.yz = normal.y * unit;
    placement.zz = normal.z * unit;
    placement.xw = centre.x;
    placement.yw = centre.y;
    placement.zw = centre.z;
    placement.ww = 1.0f;
    return placement;
}

// A streak is the star stretched from the fist to its end, once across the flat and once across that.
static void DrawStreak(PlayState* play, const RaymanGlow* star, Vec3f hand, Vec3f reach, uint8_t alpha) {
    const float flatReach = reach.x * reach.x + reach.z * reach.z;
    const float length = sqrtf(flatReach + reach.y * reach.y);

    if (flatReach < STREAK_MIN_FLAT_REACH) {
        return;
    }

    const float flatLength = sqrtf(flatReach);
    const Vec3f along = { reach.x / length, reach.y / length, reach.z / length };
    const Vec3f across = { -reach.z / flatLength, 0.0f, reach.x / flatLength };
    const Vec3f lifted = { along.y * across.z - along.z * across.y, along.z * across.x - along.x * across.z,
                           along.x * across.y - along.y * across.x };
    const Vec3f centre = { hand.x + reach.x * RAYMAN_GAME_UNITS_PER_METRE * 0.5f,
                           hand.y + reach.y * RAYMAN_GAME_UNITS_PER_METRE * 0.5f,
                           hand.z + reach.z * RAYMAN_GAME_UNITS_PER_METRE * 0.5f };
    MtxF flat = GetStreakPlacement(centre, along, across, length * 0.5f);
    MtxF upright = GetStreakPlacement(centre, along, lifted, length * 0.5f);

    DrawStreakQuad(play, star, &flat, alpha);
    DrawStreakQuad(play, star, &upright, alpha);
}

static Vec3f GetStreakReach(int32_t tick, int32_t streak) {
    const uint32_t seed = (uint32_t)tick * 16 + (uint32_t)streak * 4;

    return (Vec3f){ (HashToUnit(seed) * 2.0f - 1.0f) * STREAK_REACH_METRES,
                    (HashToUnit(seed + 1) * 2.0f - 1.0f) * STREAK_REACH_METRES,
                    (HashToUnit(seed + 2) * 2.0f - 1.0f) * STREAK_REACH_METRES };
}

static void DrawTickParticles(PlayState* play, Vec3f hand, int32_t tick, float ageMs) {
    if (IsStreakTick(tick)) {
        const RaymanGlow* star = RaymanModel_GetMaterialGlow(STREAK_MATERIAL);
        const float alpha = STREAK_START_ALPHA - CHARGE_FADE_PER_MS * ageMs;

        for (int32_t streak = 0; star != NULL && alpha > 0.0f && streak < STREAKS_PER_TICK; streak++) {
            DrawStreak(play, star, hand, GetStreakReach(tick, streak), (uint8_t)alpha);
        }
        return;
    }

    const RaymanGlow* glow = RaymanModel_GetMaterialGlow(CHARGE_GLOW_MATERIAL);
    const float alpha = MIN(CHARGE_GLOW_START_ALPHA - CHARGE_FADE_PER_MS * ageMs, 255.0f);

    if (glow != NULL && alpha > 0.0f) {
        const float size = GetChargeSize(tick * CHARGE_TICK_MS);
        const Billboard billboard = { glow, hand, 2.0f * size * CHARGE_GLOW_HALF_METRES_PER_SIZE,
                                      { 255, 255, 255, (uint8_t)alpha } };

        DrawBillboard(play, &billboard);
    }
}

// Every particle a tick of the charge spawned that has not faded yet, oldest first.
void RaymanFist_DrawChargeGlow(PlayState* play, Vec3f hand, float chargeMs) {
    const float longestLifeMs = CHARGE_GLOW_START_ALPHA / CHARGE_FADE_PER_MS;
    const int32_t newest = (int32_t)(chargeMs / CHARGE_TICK_MS);
    const int32_t oldest = MAX(0, (int32_t)((chargeMs - longestLifeMs) / CHARGE_TICK_MS));

    Gfx_SetupDL_25Xlu(play->state.gfxCtx);
    for (int32_t tick = oldest; tick <= newest; tick++) {
        DrawTickParticles(play, hand, tick, chargeMs - tick * CHARGE_TICK_MS);
    }
}
