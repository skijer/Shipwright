// What the senses show in the world: dig spots (d_a_obj_digplace), the Poe's scent trail (d_a_kytag03 and
// dKyr_odour_*) and Poes that cannot hide. The trail follows the Haunted Wasteland's Poe, which only OoT has.
#include "wolf_senses_internal.h"
#include "wolf_poe.h"
#include "overlays/actors/ovl_Door_Ana/z_door_ana.h"
#include "overlays/actors/ovl_Obj_Makekinsuta/z_obj_makekinsuta.h"
#include "overlays/actors/ovl_En_Po_Sisters/z_en_po_sisters.h"
#include "overlays/actors/ovl_En_Poh/z_en_poh.h"
#ifndef S2H_MOD
#include "overlays/actors/ovl_En_Po_Desert/z_en_po_desert.h"
#include "overlays/actors/ovl_En_Po_Field/z_en_po_field.h"
#endif

#define DIG_SPOT_RANGE 1000.0f
// Both dig spot emitters sit 20 under the spot (their BEM1 translation); neither tests depth.
#define DIG_EMITTER_DROP 20.0f
#define JPA_SIZE_UNIT 25.0f

#define SMUDGE_COUNT 48
#define SMUDGE_PERIOD 5
#define SMUDGE_LIFE 30.0f
#define SMUDGE_SPREAD 10.0f
#define SMUDGE_SIZE 6.0f
#define SMUDGE_SCALE 0.75f
#define SMUDGE_ALPHA_START 170.0f
#define SMUDGE_ALPHA_END 120.0f
#define SMUDGE_ALPHA_FRAMES 50.0f

#define STAR_COUNT 48
#define STAR_RATE 0.1f
#define STAR_LIFE 30.0f
#define STAR_LIFE_RANDOM 0.15f
#define STAR_RADIUS 50.0f
#define STAR_MIN_RADIUS 0.25f
#define STAR_SPEED 0.25f
#define STAR_SIZE_X 0.5f
#define STAR_SIZE_Y 0.65f
#define STAR_GROW_END 0.1f
#define STAR_GROW_FROM_X 0.5f
#define STAR_FADE_START 0.5f
#define STAR_FLICK_AMP 0.625f
#define STAR_FLICK_STEP (16384.0f * (1.0f - 0.3f))
#define STAR_FLICK_RANDOM 0.25f
#define STAR_ANGLE 8192

#define SCENT_COUNT 1024
#define SCENT_PATH_MAX 64
#define SCENT_SPACING 55.0f
#define SCENT_PERIOD_MASK 15
#define SCENT_RANGE 4000.0f
#define SCENT_WAIT_CHANCE 0.1f
#define SCENT_SWAY_SCALE 0.3f
#define SCENT_FADE_NEAR 150.0f
#define SCENT_FADE_FAR 250.0f
#define SCENT_SPIN_DEGREES 2.0f
#define BINANG_TO_RADIANS (M_PI / 32768.0f)

#define FORCED_POES_MAX 8
#define POE_HOLD_TIMER 2
#define SISTER_FIGHT_FLAG 4
#define SISTER_TARGET_GRACE 20

typedef enum {
    SCENT_FREE,
    SCENT_WAITING,
    SCENT_FADING_IN,
    SCENT_FADING_OUT,
} ScentStatus;

typedef struct {
    bool isAlive;
    f32 age;
    Vec3f pos;
    s16 yaw;
} Smudge;

typedef struct {
    bool isAlive;
    f32 age;
    f32 life;
    Vec3f pos;
    Vec3f velocity;
    s16 angle;
    f32 flickRandom;
} Star;

// EF_ODOUR_EFF; lengths in TP units, positions in OoT ones.
typedef struct {
    ScentStatus status;
    Vec3f basePos;
    Vec3f sway;
    s16 pitch;
    s16 yaw;
    f32 speed;
    f32 fade;
    f32 strength;
    f32 size;
} ScentPuff;

typedef struct {
    Vec3f points[SCENT_PATH_MAX];
    s32 count;
} ScentPath;

static const Color_RGBA8 kStarPrim = { 200, 255, 200, 255 };
static const Color_RGBA8 kStarEnv = { 180, 180, 100, 255 };
// dKyr_odour_draw's dItemNo_SMELL_POH_e registers: C0 times the screen behind, plus C1.
static const Color_RGB8 kPoeScentAdd = { 0x44, 0x1A, 0x6B };
static const Color_RGB8 kPoeScentShimmer = { 0xFF, 0xC8, 0xFF };
// Stand-in for the refraction Fast3D cannot draw: a share of C0 lights the puff so the trail stays readable.
#define SCENT_SHIMMER_SHARE 0.3f

static Smudge sSmudges[SMUDGE_COUNT];
static Star sStars[STAR_COUNT];
static ScentPuff sPuffs[SCENT_COUNT];
static Vec3f sScentStart;
static s16 sScentPhaseA;
static s16 sScentPhaseB;
static f32 sScentSpin;
static u32 sFrame;
static Actor* sForcedPoes[FORCED_POES_MAX];
static Actor* sRevealedPoe;
static u8 sRevealedAlpha;

static f32 GetDistance(const Vec3f* a, const Vec3f* b) {
    f32 dx = b->x - a->x;
    f32 dy = b->y - a->y;
    f32 dz = b->z - a->z;
    return sqrtf(dx * dx + dy * dy + dz * dz);
}

static f32 ToTp(f32 length) {
    return length / RenderScale();
}

static f32 RandomCentered(f32 range) {
    return Rand_CenteredFloat(2.0f * range);
}

#ifdef S2H_MOD
// ObjMakekinsuta_Init marks soil whose Skulltula's token is already taken with -1.
static bool IsUncollectedSoil(Actor* actor) {
    return ((ObjMakekinsuta*)actor)->unk144 >= 0;
}
#else
static bool IsUncollectedSoil(Actor* actor) {
    ObjMakekinsuta* soil = (ObjMakekinsuta*)actor;
    s32 flag = (actor->params & 0x1F00) >> 8;
    return soil->unk_152 == 0 && !(GET_GS_FLAGS(flag) & (actor->params & 0xFF));
}
#endif

// The spots the wolf's dig opens: hidden grottos and unwoken gold skulltula soil.
static bool IsDigSpot(Actor* actor) {
    if (actor->update == NULL) {
        return false;
    }
    switch (actor->id) {
        case ACTOR_DOOR_ANA:
            return WOLF_IS_HIDDEN_GROTTO(actor);
        case ACTOR_OBJ_MAKEKINSUTA:
            return IsUncollectedSoil(actor);
        default:
            return false;
    }
}

static void SpawnSmudge(const Vec3f* spot) {
    for (s32 i = 0; i < SMUDGE_COUNT; i++) {
        Smudge* smudge = &sSmudges[i];
        if (smudge->isAlive) {
            continue;
        }
        s16 around = (s16)Rand_Next();
        f32 radius = TpLength(SMUDGE_SPREAD) * sqrtf(Rand_ZeroOne());
        smudge->isAlive = true;
        smudge->age = 0.0f;
        smudge->pos.x = spot->x + radius * Math_SinS(around);
        smudge->pos.y = spot->y - TpLength(DIG_EMITTER_DROP);
        smudge->pos.z = spot->z + radius * Math_CosS(around);
        smudge->yaw = (s16)Rand_Next();
        return;
    }
}

// 0x73D's circle volume: a ring between a quarter and all of 50, each star drifting out from the spot.
static void SpawnStar(const Vec3f* spot) {
    for (s32 i = 0; i < STAR_COUNT; i++) {
        Star* star = &sStars[i];
        if (star->isAlive) {
            continue;
        }
        s16 around = (s16)Rand_Next();
        f32 radius = STAR_RADIUS * (STAR_MIN_RADIUS + (1.0f - STAR_MIN_RADIUS) * Rand_ZeroOne());
        star->isAlive = true;
        star->age = 0.0f;
        star->life = STAR_LIFE * (1.0f - STAR_LIFE_RANDOM * Rand_ZeroOne());
        star->pos.x = spot->x + TpLength(radius) * Math_SinS(around);
        star->pos.y = spot->y - TpLength(DIG_EMITTER_DROP);
        star->pos.z = spot->z + TpLength(radius) * Math_CosS(around);
        star->velocity.x = TpLength(STAR_SPEED) * Math_SinS(around);
        star->velocity.y = 0.0f;
        star->velocity.z = TpLength(STAR_SPEED) * Math_CosS(around);
        star->angle = STAR_ANGLE + (s16)Rand_Next();
        star->flickRandom = 1.0f + RandomCentered(STAR_FLICK_RANDOM);
        return;
    }
}

// daObjDigpl_c::execute: while the player is a wolf, each spot within 1000 smudges and sparkles every frame.
static void EmitDigSpots(PlayState* play) {
    Player* player = GET_PLAYER(play);
    if (player == NULL || !gIsWolf) {
        return;
    }
    for (Actor* actor = WOLF_FIRST_ACTOR(play, ACTORCAT_ITEMACTION); actor != NULL; actor = actor->next) {
        bool isNear = GetDistance(&player->actor.world.pos, &actor->world.pos) < TpLength(DIG_SPOT_RANGE);
        if (!isNear || !IsDigSpot(actor)) {
            continue;
        }
        if (sFrame % SMUDGE_PERIOD == 0) {
            SpawnSmudge(&actor->world.pos);
        }
        if (Rand_ZeroOne() < STAR_RATE) {
            SpawnStar(&actor->world.pos);
        }
    }
}

static void StepDigParticles(void) {
    for (s32 i = 0; i < SMUDGE_COUNT; i++) {
        Smudge* smudge = &sSmudges[i];
        smudge->age += 1.0f;
        smudge->isAlive = smudge->isAlive && smudge->age < SMUDGE_LIFE;
    }
    for (s32 i = 0; i < STAR_COUNT; i++) {
        Star* star = &sStars[i];
        star->age += 1.0f;
        star->isAlive = star->isAlive && star->age < star->life;
        Math_Vec3f_Sum(&star->pos, &star->velocity, &star->pos);
    }
}

#ifdef S2H_MOD
static bool BuildPoeScentPath(PlayState* play, ScentPath* path) {
    return false;
}
#else
// The scent's way: from the Poe, through the point it flies to, along the rest of its path.
static bool BuildPoeScentPath(PlayState* play, ScentPath* path) {
    Actor* actor = play->actorCtx.actorLists[ACTORCAT_BG].head;
    while (actor != NULL && (actor->id != ACTOR_EN_PO_DESERT || actor->update == NULL)) {
        actor = actor->next;
    }
    if (actor == NULL) {
        return false;
    }
    EnPoDesert* poe = (EnPoDesert*)actor;
    Path* route = &play->setupPathList[actor->params];
    const Vec3f* points = SEGMENTED_TO_VIRTUAL(route->points);
    path->points[0] = actor->world.pos;
    path->points[1] = actor->home.pos;
    path->count = 2;
    for (s32 i = poe->currentPathPoint; i > 0 && i < route->count && path->count < SCENT_PATH_MAX; i++) {
        path->points[path->count++] = points[i];
    }
    return true;
}
#endif

static Vec3f LerpPoint(const Vec3f* a, const Vec3f* b, f32 t) {
    Vec3f out = { a->x + (b->x - a->x) * t, a->y + (b->y - a->y) * t, a->z + (b->z - a->z) * t };
    return out;
}

static f32 Clamp01(f32 value) {
    return CLAMP(value, 0.0f, 1.0f);
}

typedef struct {
    Vec3f pos;
    s16 pitch;
    s16 yaw;
    f32 strength;
} ScentEmission;

static void SpawnPuff(const ScentEmission* emission) {
    for (s32 i = 0; i < SCENT_COUNT; i++) {
        ScentPuff* puff = &sPuffs[i];
        if (puff->status != SCENT_FREE) {
            continue;
        }
        f32 nearEnd = (1.0f - emission->strength) * (1.0f - emission->strength);
        f32 spread = nearEnd * 3000.0f + 2000.0f;
        puff->status = SCENT_WAITING;
        puff->basePos = emission->pos;
        puff->basePos.x += TpLength(nearEnd * RandomCentered(50.0f));
        puff->basePos.y += TpLength(nearEnd * 200.0f + Rand_ZeroFloat(40.0f));
        puff->basePos.z += TpLength(nearEnd * RandomCentered(50.0f));
        puff->speed = Rand_ZeroFloat(1.0f) + 0.8f + nearEnd * (Rand_ZeroFloat(2.0f) + 2.0f);
        puff->pitch = emission->pitch + (s16)RandomCentered(spread);
        puff->yaw = emission->yaw + (s16)RandomCentered(spread);
        puff->size = Rand_ZeroFloat(20.0f) + 45.0f + nearEnd * (Rand_ZeroFloat(20.0f) + 100.0f);
        puff->strength = emission->strength;
        puff->fade = 0.0f;
        puff->sway = (Vec3f){ 0.0f, 0.0f, 0.0f };
        return;
    }
}

// get_rail_ratio_pos's angles: pitch from straight up, yaw about Y.
static void GetSegmentAngles(const Vec3f* a, const Vec3f* b, s16* pitch, s16* yaw) {
    f32 dx = b->x - a->x;
    f32 dy = b->y - a->y;
    f32 dz = b->z - a->z;
    *pitch = (s16)(atan2f(sqrtf(dx * dx + dz * dz), dy) / BINANG_TO_RADIANS);
    *yaw = (s16)(atan2f(dx, dz) / BINANG_TO_RADIANS);
}

// odour_move: a puff every 55 along each segment, each point puffing once every 16 frames, staggered.
static void EmitScent(PlayState* play, const ScentPath* path) {
    const Vec3f* start = &path->points[0];
    const Vec3f* end = &path->points[path->count - 1];
    f32 trailLength = GetDistance(start, end);
    sScentStart = *start;
    for (s32 i = 0; i + 1 < path->count; i++) {
        const Vec3f* a = &path->points[i];
        const Vec3f* b = &path->points[i + 1];
        f32 length = ToTp(GetDistance(a, b));
        if (length <= 0.0f) {
            continue;
        }
        f32 step = SCENT_SPACING / length;
        ScentEmission emission;
        GetSegmentAngles(a, b, &emission.pitch, &emission.yaw);
        for (f32 t = 0.0f; t <= 1.0f - step * 1.5f; t += step) {
            if ((sFrame & SCENT_PERIOD_MASK) != ((s32)(t * 16.0f) & SCENT_PERIOD_MASK)) {
                continue;
            }
            emission.pos = LerpPoint(a, b, t);
            f32 fromStart = GetDistance(start, &emission.pos);
            emission.strength = trailLength > 0.0f ? Clamp01(1.0f - fromStart / trailLength) : 1.0f;
            bool isInRange = ToTp(GetDistance(&play->view.eye, &emission.pos)) < SCENT_RANGE;
            if (emission.strength > 0.0f && isInRange) {
                SpawnPuff(&emission);
            }
        }
    }
}

// dKyr_odour_move's sway: a cosine and a sine wave travelling along the trail.
static void SwayPuff(ScentPuff* puff) {
    s16 along = (s16)ToTp(GetDistance(&sScentStart, &puff->basePos));
    f32 wave = Math_CosS(sScentPhaseA + 38 * along);
    puff->sway.x = TpLength(60.0f * wave * SCENT_SWAY_SCALE);
    puff->sway.z = puff->sway.x;
    f32 rise = 90.0f * (0.8f + Math_CosS(sScentPhaseA + along * 160)) * SCENT_SWAY_SCALE;
    rise += 110.0f * (0.8f + Math_SinS(sScentPhaseB + along * 45)) * SCENT_SWAY_SCALE;
    puff->sway.y = TpLength(rise);
}

static void DriftPuff(ScentPuff* puff) {
    f32 sinPitch = Math_SinS(puff->pitch);
    f32 distance = TpLength(puff->speed);
    puff->basePos.x += sinPitch * Math_SinS(puff->yaw) * distance;
    puff->basePos.y += Math_CosS(puff->pitch) * distance;
    puff->basePos.z += sinPitch * Math_CosS(puff->yaw) * distance;
}

static void StepPuff(ScentPuff* puff) {
    switch (puff->status) {
        case SCENT_FREE:
            return;
        case SCENT_WAITING:
            if (Rand_ZeroOne() < SCENT_WAIT_CHANCE) {
                puff->fade = 0.0f;
                puff->status = SCENT_FADING_IN;
            }
            return;
        case SCENT_FADING_IN:
            SwayPuff(puff);
            DriftPuff(puff);
            StepAddCalc(&puff->fade, 1.0f, 0.1f, 0.2f, 0.001f);
            if (puff->fade >= 1.0f) {
                puff->status = SCENT_FADING_OUT;
            }
            return;
        case SCENT_FADING_OUT:
            SwayPuff(puff);
            DriftPuff(puff);
            StepAddCalc(&puff->fade, 0.0f, 0.1f, 0.06f, 0.001f);
            if (puff->fade <= 0.1f) {
                puff->fade = 0.0f;
                puff->status = SCENT_FREE;
            }
            return;
        default:
            puff->status = SCENT_FREE;
            return;
    }
}

static void StepScent(PlayState* play) {
    sScentPhaseA -= (s16)(Rand_ZeroFloat(150.0f) + 430.0f);
    sScentPhaseB -= (s16)(Rand_ZeroFloat(50.0f) + 200.0f);
    sScentSpin += SCENT_SPIN_DEGREES;
    ScentPath path;
    if (gIsWolf && BuildPoeScentPath(play, &path)) {
        EmitScent(play, &path);
    }
    for (s32 i = 0; i < SCENT_COUNT; i++) {
        StepPuff(&sPuffs[i]);
    }
}

// A Poe that is alive, spawned (a waiting field Poe has no size) and faded out of sight.
static bool IsHidingPoe(Actor* actor) {
    u8* alpha = GetPoeAlpha(actor);
    return alpha != NULL && *alpha < 255 && actor->colChkInfo.health > 0 && actor->scale.x > 0.0f;
}

static bool IsForcedPoe(Actor* actor) {
    for (s32 i = 0; i < FORCED_POES_MAX; i++) {
        if (sForcedPoes[i] == actor) {
            return true;
        }
    }
    return false;
}

static void ForcePoeTarget(Actor* actor) {
    if ((actor->flags & ACTOR_FLAG_ATTENTION_ENABLED) || IsForcedPoe(actor)) {
        return;
    }
    for (s32 i = 0; i < FORCED_POES_MAX; i++) {
        if (sForcedPoes[i] == NULL) {
            sForcedPoes[i] = actor;
            actor->flags |= ACTOR_FLAG_ATTENTION_ENABLED;
            return;
        }
    }
}

// The user's rules on top of TP's: no Poe hides from open senses, nor from the wolf targeting it or hanging from it,
// so a hidden one stays targetable and bitable.
static bool IsPoeHeldInSight(PlayState* play, Actor* actor) {
    if (AreWolfSensesOpen()) {
        return true;
    }
    return gIsWolf && (actor == GET_PLAYER(play)->focusActor || actor == GetWolfHungEnemy());
}

static void ReleaseLostPoes(PlayState* play) {
    for (s32 i = 0; i < FORCED_POES_MAX; i++) {
        Actor* actor = sForcedPoes[i];
        if (actor == NULL) {
            continue;
        }
        if (!IsLiveActor(play, actor)) {
            sForcedPoes[i] = NULL;
            continue;
        }
        if (IsPoeHeldInSight(play, actor)) {
            continue;
        }
        sForcedPoes[i] = NULL;
        if (IsHidingPoe(actor)) {
            actor->flags &= ~ACTOR_FLAG_ATTENTION_ENABLED;
        }
    }
}

#ifdef S2H_MOD
// EnPoSisters_CheckZTarget runs only under POE_SISTERS_FLAG_CHECK_Z_TARGET; Meg's clones are left be.
static void StopSisterHiding(EnPoSisters* sister) {
    if (!(sister->poSisterFlags & SISTER_FIGHT_FLAG) || sister->megCloneId != POE_SISTERS_MEG_REAL) {
        return;
    }
    if (sister->color.a == 255) {
        sister->zTargetTimer = SISTER_TARGET_GRACE;
    } else if (sister->color.a == 0) {
        sister->invisibleTimer = 0;
    }
}

// MM's EnPoh hides as OoT's does, its timers under their decomp names: unk_197 alpha, unk_190 the visibility timer,
// unk_18C the lock-on count.
static void StopPoeHiding(Actor* actor) {
    if (actor->id == ACTOR_EN_POH) {
        EnPoh* poe = (EnPoh*)actor;
        if (poe->unk_197 == 255) {
            poe->unk_18C = 0;
            poe->unk_190 = MAX(poe->unk_190, POE_HOLD_TIMER);
        } else if (poe->unk_197 == 0) {
            poe->unk_190 = 0;
        }
    } else if (actor->id == ACTOR_EN_PO_SISTERS) {
        StopSisterHiding((EnPoSisters*)actor);
    }
}
#else
// A sister's hide timers only run while her fight flag (bit 2) is up; Meg's clone dance reuses them, so it is left be.
static void StopSisterHiding(EnPoSisters* sister) {
    if (!(sister->unk_199 & SISTER_FIGHT_FLAG) || sister->unk_195 != 0) {
        return;
    }
    if (sister->unk_22E.a == 255) {
        sister->unk_197 = SISTER_TARGET_GRACE;
    } else if (sister->unk_22E.a == 0) {
        sister->unk_19C = 0;
    }
}

// OoT's Poes hide on timers, EnPoh and the Sisters also once targeted for 20 frames: a held Poe's countdowns never
// run out, and one already gone comes back.
static void StopPoeHiding(Actor* actor) {
    if (actor->id == ACTOR_EN_POH) {
        EnPoh* poe = (EnPoh*)actor;
        if (poe->lightColor.a == 255) {
            poe->unk_194 = 0;
            poe->visibilityTimer = MAX(poe->visibilityTimer, POE_HOLD_TIMER);
        } else if (poe->lightColor.a == 0) {
            poe->visibilityTimer = 0;
        }
    } else if (actor->id == ACTOR_EN_PO_FIELD) {
        EnPoField* poe = (EnPoField*)actor;
        if (poe->lightColor.a == 255) {
            poe->actionTimer = MAX(poe->actionTimer, POE_HOLD_TIMER);
        }
    } else if (actor->id == ACTOR_EN_PO_SISTERS) {
        StopSisterHiding((EnPoSisters*)actor);
    }
}
#endif

static void KeepPoesInSight(PlayState* play) {
    for (Actor* actor = WOLF_FIRST_ACTOR(play, ACTORCAT_ENEMY); actor != NULL; actor = actor->next) {
        if (GetPoeAlpha(actor) == NULL || actor->colChkInfo.health == 0 || !IsPoeHeldInSight(play, actor)) {
            continue;
        }
        StopPoeHiding(actor);
        if (IsHidingPoe(actor)) {
            ForcePoeTarget(actor);
        }
    }
    ReleaseLostPoes(play);
}

void ReleaseWolfSensesWorld(PlayState* play) {
    ReleaseLostPoes(play);
}

static void RevealPoe(Actor* actor, PlayState* play) {
    if (!IsHidingPoe(actor) || !IsPoeHeldInSight(play, actor)) {
        return;
    }
    u8* alpha = GetPoeAlpha(actor);
    sRevealedPoe = actor;
    sRevealedAlpha = *alpha;
    *alpha = 255;
}

#ifndef S2H_MOD
static void RevealPoeBeforeDraw(Actor* actor, PlayState* play, bool* shouldDraw) {
    RevealPoe(actor, play);
}
#endif

static void HidePoeAgain(Actor* actor, PlayState* play) {
    if (sRevealedPoe != actor) {
        return;
    }
    *GetPoeAlpha(actor) = sRevealedAlpha;
    sRevealedPoe = NULL;
}

void StepWolfSensesWorld(PlayState* play) {
    sFrame++;
    EmitDigSpots(play);
    StepDigParticles();
    StepScent(play);
    KeepPoesInSight(play);
}

typedef struct {
    Vec3f right;
    Vec3f up;
} Billboard;

static Billboard GetBillboard(PlayState* play) {
    Vec3f forward;
    Math_Vec3f_Diff(&WOLF_VIEW_AT(play->view), &play->view.eye, &forward);
    Billboard out;
    Math3D_Vec3f_Cross(&forward, &play->view.up, &out.right);
    Math3D_Vec3f_Cross(&out.right, &forward, &out.up);
    f32 rightLength = Math3D_Vec3fMagnitude(&out.right);
    f32 upLength = Math3D_Vec3fMagnitude(&out.up);
    if (rightLength > 0.0f && upLength > 0.0f) {
        Math_Vec3f_Scale(&out.right, 1.0f / rightLength);
        Math_Vec3f_Scale(&out.up, 1.0f / upLength);
    }
    return out;
}

static void PlaceBillboard(SenseQuad* quad, const Billboard* board, const Vec3f* center, f32 halfX, f32 halfY,
                           s16 angle) {
    static const f32 kSigns[4][2] = { { -1.0f, 1.0f }, { 1.0f, 1.0f }, { 1.0f, -1.0f }, { -1.0f, -1.0f } };
    f32 c = Math_CosS(angle);
    f32 s = Math_SinS(angle);
    for (s32 i = 0; i < 4; i++) {
        f32 x = kSigns[i][0] * halfX;
        f32 y = kSigns[i][1] * halfY;
        f32 alongRight = x * c - y * s;
        f32 alongUp = x * s + y * c;
        quad->corners[i].x = center->x + board->right.x * alongRight + board->up.x * alongUp;
        quad->corners[i].y = center->y + board->right.y * alongRight + board->up.y * alongUp;
        quad->corners[i].z = center->z + board->right.z * alongRight + board->up.z * alongUp;
    }
}

static void SetPlainUvs(SenseQuad* quad) {
    static const f32 kCorners[4][2] = { { 0.0f, 0.0f }, { 1.0f, 0.0f }, { 1.0f, 1.0f }, { 0.0f, 1.0f } };
    memcpy(quad->uvs, kCorners, sizeof(kCorners));
}

static f32 GetTriangleFade(f32 progress) {
    return progress < 0.5f ? progress / 0.5f : (1.0f - progress) / 0.5f;
}

// 0x70F: a black smudge flat on the ground at any turn, alpha keyed 170 to 120 over 50 frames, in and out.
static void DrawSmudges(PlayState* play, f32 strength) {
    SenseQuads quads;
    if (!BeginSenseQuads(play, &quads, GetBakedSenseTexture(SENSE_BAKE_SMUDGE), SMUDGE_COUNT)) {
        return;
    }
    f32 half = TpLength(JPA_SIZE_UNIT * SMUDGE_SIZE * SMUDGE_SCALE);
    static const f32 kSigns[4][2] = { { -1.0f, 1.0f }, { 1.0f, 1.0f }, { 1.0f, -1.0f }, { -1.0f, -1.0f } };
    for (s32 i = 0; i < SMUDGE_COUNT; i++) {
        const Smudge* smudge = &sSmudges[i];
        if (!smudge->isAlive) {
            continue;
        }
        SenseQuad quad;
        f32 c = Math_CosS(smudge->yaw);
        f32 s = Math_SinS(smudge->yaw);
        for (s32 corner = 0; corner < 4; corner++) {
            f32 x = kSigns[corner][0] * half;
            f32 z = kSigns[corner][1] * half;
            quad.corners[corner] =
                (Vec3f){ smudge->pos.x + x * c + z * s, smudge->pos.y, smudge->pos.z - x * s + z * c };
        }
        SetPlainUvs(&quad);
        f32 keyed = SMUDGE_ALPHA_START + (SMUDGE_ALPHA_END - SMUDGE_ALPHA_START) * smudge->age / SMUDGE_ALPHA_FRAMES;
        f32 alpha = keyed * GetTriangleFade(smudge->age / SMUDGE_LIFE) * strength;
        quad.color = (Color_RGBA8){ 0, 0, 0, (u8)CLAMP(alpha, 0.0f, 255.0f) };
        AddSenseQuad(&quads, &quad);
    }
    SenseLook look = { SENSE_COMBINE_SHADE, false };
    DrawSenseQuads(play, &quads, &look);
}

// JPACalcScaleAnm with a 0.1 in-timing and the out-timing at the same point: grow, then shrink to nothing.
static f32 GetStarScale(f32 progress, f32 from) {
    if (progress < STAR_GROW_END) {
        return from + (1.0f - from) * progress / STAR_GROW_END;
    }
    return 1.0f - (progress - STAR_GROW_END) / (1.0f - STAR_GROW_END);
}

// 0x73D: lerp(env, prim, texel) stars, twinkling (JPACalcAlphaFlickAnm), fading out over their second half.
static void DrawStars(PlayState* play, f32 strength) {
    SenseQuads quads;
    if (!BeginSenseQuads(play, &quads, WolfDome_GetSenseTexture(WOLF_DOME_SENSE_STAR), STAR_COUNT)) {
        return;
    }
    Billboard board = GetBillboard(play);
    for (s32 i = 0; i < STAR_COUNT; i++) {
        const Star* star = &sStars[i];
        if (!star->isAlive) {
            continue;
        }
        f32 progress = star->age / star->life;
        SenseQuad quad;
        PlaceBillboard(&quad, &board, &star->pos,
                       TpLength(JPA_SIZE_UNIT * STAR_SIZE_X) * GetStarScale(progress, STAR_GROW_FROM_X),
                       TpLength(JPA_SIZE_UNIT * STAR_SIZE_Y) * GetStarScale(progress, 0.0f), star->angle);
        SetPlainUvs(&quad);
        f32 fade = progress < STAR_FADE_START ? 1.0f : 1.0f - (progress - STAR_FADE_START) / (1.0f - STAR_FADE_START);
        f32 wave = Math_SinS((s16)(star->flickRandom * star->age * STAR_FLICK_STEP));
        f32 flick = 1.0f + STAR_FLICK_AMP * (wave - 1.0f) * 0.5f;
        quad.color = (Color_RGBA8){ 255, 255, 255, (u8)CLAMP(255.0f * fade * flick * strength, 0.0f, 255.0f) };
        AddSenseQuad(&quads, &quad);
    }
    SenseLook look = { SENSE_COMBINE_PRIM_ENV, false, kStarPrim, kStarEnv };
    DrawSenseQuads(play, &quads, &look);
}

// dKyr_odour_draw's fade: none within 150 of the eye, partly up to 250, full beyond.
static f32 GetEyeFade(f32 eyeDistance) {
    if (eyeDistance >= SCENT_FADE_FAR) {
        return 1.0f;
    }
    if (eyeDistance < SCENT_FADE_NEAR) {
        return 0.0f;
    }
    return Clamp01((eyeDistance - SCENT_FADE_NEAR) / SCENT_FADE_NEAR);
}

// The puffs refract the screen behind them (C0) and add C1 through moya.bti's alpha; Fast3D cannot read the
// screen, so what is drawn is C1 plus a share of C0 standing in for the shimmer.
static bool IsPuffShown(const ScentPuff* puff) {
    return puff->status == SCENT_FADING_IN || puff->status == SCENT_FADING_OUT;
}

static u32 CountShownPuffs(void) {
    u32 count = 0;
    for (s32 i = 0; i < SCENT_COUNT; i++) {
        count += IsPuffShown(&sPuffs[i]) ? 1 : 0;
    }
    return count;
}

static void DrawScent(PlayState* play, f32 strength) {
    SenseQuads quads;
    u32 shownCount = CountShownPuffs();
    if (shownCount == 0 ||
        !BeginSenseQuads(play, &quads, WolfDome_GetSenseTexture(WOLF_DOME_SENSE_SCENT), shownCount)) {
        return;
    }
    Billboard board = GetBillboard(play);
    s16 spin = (s16)(sScentSpin * 65536.0f / 360.0f);
    f32 shown = strength * strength * strength;
    for (s32 i = 0; i < SCENT_COUNT; i++) {
        const ScentPuff* puff = &sPuffs[i];
        if (!IsPuffShown(puff)) {
            continue;
        }
        Vec3f center = { puff->basePos.x + puff->sway.x, puff->basePos.y + puff->sway.y,
                         puff->basePos.z + puff->sway.z };
        f32 alpha = GetEyeFade(ToTp(GetDistance(&play->view.eye, &center))) * puff->strength * puff->fade * shown;
        if (alpha <= 0.000001f) {
            continue;
        }
        SenseQuad quad;
        PlaceBillboard(&quad, &board, &center, TpLength(puff->size), TpLength(puff->size), spin);
        SetPlainUvs(&quad);
        f32 shimmer = SCENT_SHIMMER_SHARE * alpha;
        quad.color = ToAdditiveBlend(kPoeScentAdd.r * alpha + kPoeScentShimmer.r * shimmer,
                                     kPoeScentAdd.g * alpha + kPoeScentShimmer.g * shimmer,
                                     kPoeScentAdd.b * alpha + kPoeScentShimmer.b * shimmer);
        AddSenseQuad(&quads, &quad);
    }
    SenseLook look = { SENSE_COMBINE_SHADE, true };
    DrawSenseQuads(play, &quads, &look);
}

void DrawWolfSensesWorld(PlayState* play) {
    f32 strength = GetWolfSensesStrength();
    if (strength <= 0.0f) {
        return;
    }
    DrawScent(play, strength);
    DrawSmudges(play, strength);
    DrawStars(play, strength);
}

void ForgetWolfSensesWorld(void) {
    memset(sSmudges, 0, sizeof(sSmudges));
    memset(sStars, 0, sizeof(sStars));
    memset(sPuffs, 0, sizeof(sPuffs));
    memset(sForcedPoes, 0, sizeof(sForcedPoes));
    sRevealedPoe = NULL;
}

void InitWolfSensesWorld(void) {
    ForgetWolfSensesWorld();
#ifdef S2H_MOD
    SOH_REGISTER_HOOK(gApi, OnActorDrawBegin, RevealPoe);
#else
    SOH_REGISTER_HOOK(gApi, OnActorDraw, RevealPoeBeforeDraw);
#endif
    SOH_REGISTER_HOOK(gApi, OnActorDrawEnd, HidePoeAgain);
}
