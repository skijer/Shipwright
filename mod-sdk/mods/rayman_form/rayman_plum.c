// The carry, the throws and the ride down Plum_10's lava are measured (plum.md §1-3); a riderless plum's push and
// leash are its AI's.
#include "rayman_plum.h"

#include <math.h>

#include "z64items.h"

#include "rayman_audio.h"
#include "rayman_body.h"
#include "rayman_carry.h"
#include "rayman_enemy_trace.h"
#include "rayman_model.h"
#include "rayman_moves.h"
#include "rayman_shell_icon.h"

#define PLUM_ACTOR_KEY "rayman_form.plum"
#define FIST_ACTOR_KEY "rayman_form.fist"
#define PLUM_LEVEL "Plum_10"
#define PLUM_FAMILY 0x22
// plum.md §1: state 2 free, flying or floating (anim 509); 4 carried (anim 510).
#define STATE_FREE 2
#define STATE_CARRIED 4

// plum.md §1: B throws 30.4 m/s forward and 12.9 m/s up, A 18.2 m/s up, under a 20.9 m/s² gravity fit; m10_p2 lets
// go 2.4 m over his feet.
#define FORWARD_SPEED 30.4f
#define FORWARD_RISE 12.9f
#define UP_SPEED 18.2f
#define RELEASE_METRES 2.4f
#define GRAVITY 20.9f
#define MAX_FALL_SPEED 24.0f
// plum.md §3: Rayman rides 0.9 m over the plum's origin; anim 509's leaves span 2.0 x 2.3 m.
#define RADIUS_METRES 1.0f
#define ORIGIN_METRES 0.9f
#define STAND_METRES 0.9f
#define HEIGHT_METRES (ORIGIN_METRES + STAND_METRES)
// §3 (pwr4_d1, d2): each fist thrown while riding adds 20.7 m/s against Rayman's facing over 0.16 s; otherwise a
// floating plum keeps its speed. On it the stick only turns Rayman, within ~0.08 s and at up to 560 deg/s.
#define RIDE_PUSH_SPEED 20.7f
#define RIDE_PUSH_SECONDS 0.16f
#define RIDE_TURN_SECONDS 0.08f
#define RIDE_TURN_MAX_DEGREES 560.0f
// A fist hit adds dsgVar_6 (3 m/s) along it (AI); one landing afloat over 25 m from Rayman is gone 0.395 s later (§2-3).
#define FIST_PUSH_SPEED 3.0f
#define LEASH_METRES 25.0f
#define LEASH_SECONDS 0.395f
// Unmeasured: how a plum lying on the ground rolls out, and when one left far behind is taken back.
#define GROUND_DRAG_PER_MS 0.999f
#define FORGOTTEN_METRES 60.0f
#define FORGOTTEN_SECONDS 1.0f
// OoT's lava floors: 2 and 3 burn Link (func_80838144), 9 burns and voids him out (Death Mountain Crater).
#define FLOOR_TYPE_HOT_A 2
#define FLOOR_TYPE_HOT_B 3
#define FLOOR_TYPE_LAVA_VOID 9

#define SOUND_SIZZLE_A 382
#define SOUND_SIZZLE_B 383

#define RING_SIDES 8
#define VERTEX_COUNT (RING_SIDES * 2 + 1)
#define POLY_COUNT (RING_SIDES * 3)
#define BGCHECK_WALL_CEILING_FLOOR ((1 << 0) | (1 << 1) | (1 << 2))
#define ANY_DAMAGE 0xFFCFFFFF
#define ITEM_FIGURE_SIZE 0.3f
#define ITEM_SPIN_PER_FRAME 0x300
#define DEGREES_TO_BINANG (65536.0f / 360.0f)

typedef enum PlumPhase {
    PLUM_RESTING,
    PLUM_HELD,
    PLUM_THROWN,
    PLUM_ON_LAVA,
    PLUM_ON_WATER,
    PLUM_GONE,
} PlumPhase;

typedef struct Plum {
    DynaPolyActor dyna;
    ColliderCylinder body;
    const RaymanFigure* figure;
    RaymanPose pose;
    bool hasPose;
    uint32_t state;
    uint16_t anim;
    float frame;
    float framesPerTick;
    PlumPhase phase;
    float phaseSeconds;
    float pushSeconds;
    int16_t pushYaw;
    bool isSolid;
    // Metres per second.
    Vec3f velocity;
    Actor* lastFist;
} Plum;

static void HoldPlum(Actor* object, Vec3f origin, int16_t yaw);
static void ReleasePlum(Actor* object, PlayState* play, Vec3f origin, Vec3f velocity);
static void UpdateRider(PlayState* play, Player* player, float stickMagnitude, int16_t stickYaw);

static const RaymanBodyMode kRideMode = { "plum", UpdateRider, NULL, true, RAYMAN_ACTION_JUMP };

static const RaymanCarryKind kPlumKind = {
    .name = "plum",
    .forwardSpeed = FORWARD_SPEED,
    .forwardRise = FORWARD_RISE,
    .upSpeed = UP_SPEED,
    .releaseHeight = RELEASE_METRES,
    .hold = HoldPlum,
    .release = ReleasePlum,
};

static const SOHModApi* sApi;
static int16_t sPlumActorId = -1;
static Plum* sPlum;
static const RaymanFigure* sItemFigure;
static const ALIGN_ASSET(2) char sIconTex[] = "__OTR__" RAYMAN_PLUM_ICON_RESOURCE;

static Vec3i sVertices[VERTEX_COUNT];
static CollisionPoly sPolys[POLY_COUNT];
static SurfaceType sSurfaceTypes[1];
static CollisionHeader sCollision;

static ColliderCylinderInit sBodyInit = {
    { COLTYPE_NONE, AT_NONE, AC_ON | AC_TYPE_PLAYER, OC1_NONE, OC2_NONE, COLSHAPE_CYLINDER },
    { ELEMTYPE_UNK0, { 0, 0x00, 0x00 }, { ANY_DAMAGE, 0x00, 0x00 }, TOUCH_NONE, BUMP_ON, OCELEM_NONE },
    { 0, 0, 0, { 0, 0, 0 } },
};

static float ToUnits(float metres) {
    return metres * RAYMAN_GAME_UNITS_PER_METRE;
}

static void SetPoly(int32_t index, int32_t a, int32_t b, int32_t c) {
    sPolys[index] = (CollisionPoly){ .type = 0, .flags_vIA = (u32)a, .flags_vIB = (u32)b, .vIC = (u32)c };
}

// An upright octagonal drum, its bottom at the actor's position; DynaPoly works out the normals from the winding.
static void BuildCollision(void) {
    const int32_t radius = (int32_t)ToUnits(RADIUS_METRES);
    const int32_t height = (int32_t)ToUnits(HEIGHT_METRES);
    const int32_t top = RING_SIDES * 2;

    for (int32_t side = 0; side < RING_SIDES; side++) {
        const float angle = side * (2.0f * RAYMAN_PI / RING_SIDES);
        const int32_t x = (int32_t)(sinf(angle) * radius);
        const int32_t z = (int32_t)(cosf(angle) * radius);

        sVertices[side] = (Vec3i){ x, 0, z };
        sVertices[RING_SIDES + side] = (Vec3i){ x, height, z };
    }
    sVertices[top] = (Vec3i){ 0, height, 0 };
    for (int32_t side = 0; side < RING_SIDES; side++) {
        const int32_t next = (side + 1) % RING_SIDES;

        SetPoly(side, top, RING_SIDES + side, RING_SIDES + next);
        SetPoly(RING_SIDES + side * 2, side, next, RING_SIDES + next);
        SetPoly(RING_SIDES + side * 2 + 1, side, RING_SIDES + next, RING_SIDES + side);
    }
    sCollision = (CollisionHeader){
        .minBounds = { -radius, 0, -radius },
        .maxBounds = { radius, height, radius },
        .numVertices = VERTEX_COUNT,
        .vtxList = sVertices,
        .numPolygons = POLY_COUNT,
        .polyList = sPolys,
        .surfaceTypeList = sSurfaceTypes,
    };
}

static Vec3f GetOrigin(const Plum* plum) {
    const Vec3f pos = plum->dyna.actor.world.pos;

    return (Vec3f){ pos.x, pos.y + ToUnits(ORIGIN_METRES), pos.z };
}

static float GetPlayerMetres(Plum* plum, PlayState* play) {
    return Math_Vec3f_DistXYZ(&plum->dyna.actor.world.pos, &GET_PLAYER(play)->actor.world.pos) /
           RAYMAN_GAME_UNITS_PER_METRE;
}

static void EnterState(Plum* plum, uint32_t state) {
    const RaymanFigureState* found = RaymanModel_GetState(plum->figure, state);

    if (found == NULL || plum->state == state) {
        return;
    }
    plum->state = state;
    plum->anim = found->anim;
    plum->frame = 0.0f;
    plum->framesPerTick = found->framesPerSecond / RAYMAN_GAME_FPS;
}

// Rayman stands on it only where it lies or floats, never while it is in his hands or in the air.
static void SetSolid(Plum* plum, PlayState* play, bool isSolid) {
    if (plum->isSolid == isSolid) {
        return;
    }
    plum->isSolid = isSolid;
    if (isSolid) {
        func_8003EC50(play, &play->colCtx.dyna, plum->dyna.bgId);
    } else {
        func_8003EBF8(play, &play->colCtx.dyna, plum->dyna.bgId);
    }
}

static void EnterPhase(Plum* plum, PlayState* play, PlumPhase phase) {
    plum->phase = phase;
    plum->phaseSeconds = 0.0f;
    SetSolid(plum, play, phase == PLUM_RESTING || phase == PLUM_ON_LAVA || phase == PLUM_ON_WATER);
    RaymanEnemyTrace_Log(play, "PLUM phase %d pos %.1f %.1f %.1f", phase, plum->dyna.actor.world.pos.x,
                         plum->dyna.actor.world.pos.y, plum->dyna.actor.world.pos.z);
}

static void HoldPlum(Actor* object, Vec3f origin, int16_t yaw) {
    Plum* plum = (Plum*)object;

    plum->phase = PLUM_HELD;
    plum->velocity = (Vec3f){ 0.0f, 0.0f, 0.0f };
    object->world.pos = (Vec3f){ origin.x, origin.y - ToUnits(ORIGIN_METRES), origin.z };
    object->shape.rot.y = yaw;
    EnterState(plum, STATE_CARRIED);
}

static void ReleasePlum(Actor* object, PlayState* play, Vec3f origin, Vec3f velocity) {
    Plum* plum = (Plum*)object;
    const bool isThrown = velocity.x != 0.0f || velocity.y != 0.0f || velocity.z != 0.0f;

    object->world.pos = (Vec3f){ origin.x, origin.y - ToUnits(ORIGIN_METRES), origin.z };
    plum->velocity = velocity;
    EnterState(plum, STATE_FREE);
    EnterPhase(plum, play, isThrown ? PLUM_THROWN : PLUM_RESTING);
}

static void Vanish(Plum* plum, PlayState* play, const char* cause) {
    RaymanEnemyTrace_Log(play, "PLUM gone (%s) after %.3f s", cause, plum->phaseSeconds);
    EnterPhase(plum, play, PLUM_GONE);
    Actor_Kill(&plum->dyna.actor);
}

// A wall takes away only the speed into it, so the plum slides along it (pwr4_d1 f169-172).
static void SlideAlongWall(Plum* plum) {
    const int16_t wallYaw = plum->dyna.actor.wallYaw;
    const float into = plum->velocity.x * Math_SinS(wallYaw) + plum->velocity.z * Math_CosS(wallYaw);

    if (into >= 0.0f) {
        return;
    }
    plum->velocity.x -= into * Math_SinS(wallYaw);
    plum->velocity.z -= into * Math_CosS(wallYaw);
}

static void Move(Plum* plum, PlayState* play, float deltaSeconds) {
    Actor* actor = &plum->dyna.actor;
    const float step = RAYMAN_GAME_UNITS_PER_METRE * deltaSeconds;
    const float startY = plum->velocity.y;

    plum->velocity.y = fmaxf(plum->velocity.y - GRAVITY * deltaSeconds, -MAX_FALL_SPEED);
    actor->world.pos.x += plum->velocity.x * step;
    actor->world.pos.y += (startY + plum->velocity.y) * 0.5f * step;
    actor->world.pos.z += plum->velocity.z * step;
    Actor_UpdateBgCheckInfo(play, actor, ToUnits(HEIGHT_METRES * 0.5f), ToUnits(RADIUS_METRES),
                            ToUnits(HEIGHT_METRES), BGCHECK_WALL_CEILING_FLOOR);
    if (actor->bgCheckFlags & BGCHECKFLAG_WALL) {
        SlideAlongWall(plum);
    }
    if (actor->bgCheckFlags & BGCHECKFLAG_GROUND) {
        plum->velocity.y = 0.0f;
    }
}

static bool IsOnLava(const Plum* plum, PlayState* play) {
    const Actor* actor = &plum->dyna.actor;
    const uint32_t floorType = SurfaceType_GetFloorType(&play->colCtx, actor->floorPoly, actor->floorBgId);

    return (actor->bgCheckFlags & BGCHECKFLAG_GROUND) && actor->floorPoly != NULL &&
           (floorType == FLOOR_TYPE_HOT_A || floorType == FLOOR_TYPE_HOT_B || floorType == FLOOR_TYPE_LAVA_VOID);
}

static bool IsInWater(const Plum* plum) {
    const Actor* actor = &plum->dyna.actor;

    return (actor->bgCheckFlags & BGCHECKFLAG_WATER) && actor->yDistToWater > ToUnits(ORIGIN_METRES);
}

static bool IsFloating(const Plum* plum) {
    return plum->phase == PLUM_ON_LAVA || plum->phase == PLUM_ON_WATER;
}

// Where it comes to rest decides what it does next: float, or lie on the ground as a step.
static void Settle(Plum* plum, PlayState* play) {
    if (IsInWater(plum)) {
        EnterPhase(plum, play, PLUM_ON_WATER);
        return;
    }
    if (!(plum->dyna.actor.bgCheckFlags & BGCHECKFLAG_GROUND)) {
        return;
    }
    if (IsOnLava(plum, play)) {
        RaymanAudio_PlayBankSound(SOUND_SIZZLE_A, 1.0f);
        RaymanAudio_PlayBankSound(SOUND_SIZZLE_B, 1.0f);
        EnterPhase(plum, play, PLUM_ON_LAVA);
        return;
    }
    plum->velocity = (Vec3f){ 0.0f, 0.0f, 0.0f };
    EnterPhase(plum, play, PLUM_RESTING);
}

static void FloatOnWater(Plum* plum) {
    Actor* actor = &plum->dyna.actor;

    if (actor->bgCheckFlags & BGCHECKFLAG_WATER) {
        actor->world.pos.y += actor->yDistToWater - ToUnits(ORIGIN_METRES);
        plum->velocity.y = 0.0f;
    }
}

static void RollOut(Plum* plum, float deltaSeconds) {
    const float keep = powf(GROUND_DRAG_PER_MS, deltaSeconds * 1000.0f);

    plum->velocity.x *= keep;
    plum->velocity.z *= keep;
}

static void Push(Plum* plum, PlayState* play, int16_t yaw, float speed) {
    plum->velocity.x += Math_SinS(yaw) * speed;
    plum->velocity.z += Math_CosS(yaw) * speed;
    RaymanEnemyTrace_Log(play, "PLUM pushed yaw %.1f by %.2f vel %.2f %.2f", yaw * (360.0f / 65536.0f), speed,
                         plum->velocity.x, plum->velocity.z);
}

static bool IsRidden(void) {
    return RaymanBody_IsInMode(&kRideMode);
}

static bool IsStoodOn(const Plum* plum, PlayState* play) {
    const Player* player = GET_PLAYER(play);

    return (player->actor.bgCheckFlags & BGCHECKFLAG_GROUND) && player->actor.floorBgId == plum->dyna.bgId;
}

// The newest fist heads its category's list. One thrown from the plum starts its recoil; a fist hitting it nudges it.
static void PushByFists(Plum* plum, PlayState* play) {
    const int16_t fistId = sApi->GetActorId(FIST_ACTOR_KEY);
    Actor* newest = NULL;

    for (Actor* actor = play->actorCtx.actorLists[ACTORCAT_MISC].head; actor != NULL; actor = actor->next) {
        if (actor->id == fistId && actor->update != NULL) {
            newest = actor;
            break;
        }
    }
    if (newest != NULL && newest != plum->lastFist && IsRidden()) {
        plum->pushSeconds = RIDE_PUSH_SECONDS;
        plum->pushYaw = (int16_t)(RaymanBody_GetFacing() + 0x8000);
    }
    plum->lastFist = newest;
    if (plum->body.base.acFlags & AC_HIT) {
        plum->body.base.acFlags &= ~AC_HIT;
        Push(plum, play, Actor_WorldYawTowardActor(&GET_PLAYER(play)->actor, &plum->dyna.actor), FIST_PUSH_SPEED);
    }
}

static void ApplyRecoil(Plum* plum, PlayState* play, float deltaSeconds) {
    const float seconds = fminf(deltaSeconds, plum->pushSeconds);

    if (seconds <= 0.0f) {
        return;
    }
    plum->pushSeconds -= seconds;
    Push(plum, play, plum->pushYaw, RIDE_PUSH_SPEED * seconds / RIDE_PUSH_SECONDS);
}

// Rayman 2 sends a plum that lands afloat far from Rayman back to its tree; one landing near him floats on (pwr4_a2).
static bool IsLeashBroken(const Plum* plum, PlayState* play, float deltaSeconds) {
    const bool isLeashTime = plum->phaseSeconds >= LEASH_SECONDS && plum->phaseSeconds - deltaSeconds < LEASH_SECONDS;

    return isLeashTime && !IsRidden() && GetPlayerMetres(plum, play) > LEASH_METRES;
}

static bool HasLeftLiquid(const Plum* plum, PlayState* play) {
    const Actor* actor = &plum->dyna.actor;

    if (plum->phase == PLUM_ON_LAVA) {
        return (actor->bgCheckFlags & BGCHECKFLAG_GROUND) && !IsOnLava(plum, play);
    }
    return !(actor->bgCheckFlags & BGCHECKFLAG_WATER);
}

static void UpdateFloating(Plum* plum, PlayState* play, float deltaSeconds) {
    PushByFists(plum, play);
    ApplyRecoil(plum, play, deltaSeconds);
    Move(plum, play, deltaSeconds);
    if (plum->phase == PLUM_ON_WATER) {
        FloatOnWater(plum);
    }
    if (IsLeashBroken(plum, play, deltaSeconds)) {
        Vanish(plum, play, "landed afloat far from Rayman");
        return;
    }
    if (HasLeftLiquid(plum, play)) {
        EnterPhase(plum, play, PLUM_RESTING);
        return;
    }
    RaymanEnemyTrace_Log(play, "PLUM float %s t %.3f ridden %d pos %.1f %.1f %.1f vel %.2f %.2f",
                         (plum->phase == PLUM_ON_LAVA) ? "lava" : "water", plum->phaseSeconds, IsRidden(),
                         plum->dyna.actor.world.pos.x, plum->dyna.actor.world.pos.y, plum->dyna.actor.world.pos.z,
                         plum->velocity.x, plum->velocity.z);
}

static void UpdateThrown(Plum* plum, PlayState* play, float deltaSeconds) {
    Move(plum, play, deltaSeconds);
    RaymanEnemyTrace_Log(play, "PLUM flight t %.3f pos %.1f %.1f %.1f vel %.2f %.2f %.2f", plum->phaseSeconds,
                         plum->dyna.actor.world.pos.x, plum->dyna.actor.world.pos.y, plum->dyna.actor.world.pos.z,
                         plum->velocity.x, plum->velocity.y, plum->velocity.z);
    Settle(plum, play);
}

// A fist pushes a lying plum too, so Rayman can knock one off the shore into the lava.
static void UpdateResting(Plum* plum, PlayState* play, float deltaSeconds) {
    PushByFists(plum, play);
    RollOut(plum, deltaSeconds);
    Move(plum, play, deltaSeconds);
    if (IsInWater(plum) || IsOnLava(plum, play)) {
        Settle(plum, play);
        return;
    }
    if (!sApi->IsFormActive(RAYMAN_FORM_KEY) ||
        (plum->phaseSeconds >= FORGOTTEN_SECONDS && GetPlayerMetres(plum, play) > FORGOTTEN_METRES)) {
        Vanish(plum, play, "forgotten");
    }
}

static void StepPhase(Plum* plum, PlayState* play, float deltaSeconds) {
    switch (plum->phase) {
        case PLUM_RESTING:
            UpdateResting(plum, play, deltaSeconds);
            break;
        case PLUM_HELD:
            if (!RaymanCarry_IsHolding(&plum->dyna.actor)) {
                EnterPhase(plum, play, PLUM_RESTING);
            }
            break;
        case PLUM_THROWN:
            UpdateThrown(plum, play, deltaSeconds);
            break;
        case PLUM_ON_LAVA:
        case PLUM_ON_WATER:
            UpdateFloating(plum, play, deltaSeconds);
            break;
        case PLUM_GONE:
            break;
        default:
            Vanish(plum, play, "unexpected phase");
            break;
    }
}

static void UpdatePlum(Actor* actor, PlayState* play) {
    Plum* plum = (Plum*)actor;
    const float deltaSeconds = Rayman_GetDeltaSeconds();

    plum->phaseSeconds += deltaSeconds;
    StepPhase(plum, play, deltaSeconds);
    if (actor->update == NULL) {
        return;
    }
    plum->frame += plum->framesPerTick;
    plum->hasPose = plum->anim != RAYMAN_NO_INDEX && RaymanAnim_EvaluatePose(plum->anim, plum->frame, &plum->pose);
    Collider_UpdateCylinder(actor, &plum->body);
    if (plum->isSolid) {
        CollisionCheck_SetAC(play, &play->colChkCtx, &plum->body.base);
    }
}

static void DrawPlum(Actor* actor, PlayState* play) {
    Plum* plum = (Plum*)actor;
    Vec3f origin = GetOrigin(plum);

    if (!plum->hasPose || plum->phase == PLUM_GONE) {
        return;
    }
    origin.y += actor->shape.yOffset * actor->scale.y;
    RaymanModel_DrawFigure(play, plum->figure, &plum->pose, origin, actor->shape.rot.y, 1.0f, 1.0f);
}

static void InitPlum(Actor* actor, PlayState* play) {
    Plum* plum = (Plum*)actor;

    plum->figure = RaymanModel_LoadFigure(PLUM_LEVEL, PLUM_FAMILY);
    if (plum->figure == NULL || sPlum != NULL) {
        plum->figure = NULL;
        Actor_Kill(actor);
        return;
    }
    sPlum = plum;
    actor->room = -1;
    actor->flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED;
    Actor_SetScale(actor, 1.0f);
    DynaPolyActor_Init(&plum->dyna, DPM_PLAYER);
    plum->dyna.bgId = DynaPoly_SetBgActor(play, &play->colCtx.dyna, actor, &sCollision);
    plum->isSolid = true;
    Collider_InitCylinder(play, &plum->body);
    Collider_SetCylinder(play, &plum->body, actor, &sBodyInit);
    plum->body.dim.radius = (int16_t)ToUnits(RADIUS_METRES);
    plum->body.dim.height = (int16_t)ToUnits(HEIGHT_METRES);
    ActorShape_Init(&actor->shape, 0.0f, ActorShadow_DrawCircle, plum->body.dim.radius * 1.6f / actor->scale.x);
    plum->state = UINT32_MAX;
    EnterState(plum, STATE_FREE);
    EnterPhase(plum, play, PLUM_RESTING);
}

static void DestroyPlum(Actor* actor, PlayState* play) {
    Plum* plum = (Plum*)actor;

    if (plum->figure == NULL) {
        return;
    }
    if (RaymanCarry_IsHolding(actor)) {
        RaymanCarry_Forget();
    }
    if (sPlum == plum) {
        sPlum = NULL;
    }
    DynaPoly_DeleteBgActor(play, &play->colCtx.dyna, plum->dyna.bgId);
    Collider_DestroyCylinder(play, &plum->body);
    RaymanModel_ReleaseFigure(plum->figure);
}

static bool IsBusy(const Plum* plum) {
    return plum->phase == PLUM_THROWN || IsRidden() || RaymanCarry_IsHolding(&plum->dyna.actor);
}

bool RaymanPlum_CanSummon(const RaymanPowerupContext* context) {
    return sPlumActorId >= 0 && context->isOnGround && (sPlum == NULL || !IsBusy(sPlum));
}

// Its button brings a plum into his hands, taking back one he left lying or afloat.
bool RaymanPlum_Summon(const RaymanPowerupContext* context) {
    PlayState* play = context->play;
    const Vec3f feet = context->player->actor.world.pos;

    if (!RaymanPlum_CanSummon(context)) {
        return false;
    }
    if (sPlum != NULL) {
        Actor_Kill(&sPlum->dyna.actor);
        sPlum = NULL;
    }

    Actor* plum = Actor_Spawn(&play->actorCtx, play, sPlumActorId, feet.x, feet.y + ToUnits(3.0f), feet.z, 0,
                              RaymanBody_GetFacing(), 0, 0);

    if (plum == NULL) {
        return false;
    }
    if (!RaymanCarry_Hold(context, plum, &kPlumKind)) {
        Actor_Kill(plum);
        return false;
    }
    RaymanEnemyTrace_Log(play, "PLUM summoned in hands");
    return true;
}

static int16_t TurnRider(float stickMagnitude, int16_t stickYaw) {
    const int16_t facing = RaymanBody_GetFacing();
    const float deltaSeconds = Rayman_GetDeltaSeconds();
    const float maxStep = RIDE_TURN_MAX_DEGREES * DEGREES_TO_BINANG * deltaSeconds;
    const int16_t remaining = (int16_t)(stickYaw - facing);

    if (stickMagnitude <= 0.0f) {
        return facing;
    }
    return (int16_t)(facing + CLAMP(remaining * fminf(deltaSeconds / RIDE_TURN_SECONDS, 1.0f), -maxStep, maxStep));
}

// Rayman stands still on the floating plum: the stick turns him, B throws, A jumps off.
static void UpdateRider(PlayState* play, Player* player, float stickMagnitude, int16_t stickYaw) {
    if (sPlum == NULL || !IsFloating(sPlum)) {
        RaymanBody_Stand();
        return;
    }
    if (play->state.input[0].press.button & BTN_A) {
        RaymanBody_StartJump(0.0f);
        return;
    }

    const Vec3f origin = GetOrigin(sPlum);

    RaymanBody_Place(player, (Vec3f){ origin.x, origin.y + ToUnits(STAND_METRES), origin.z },
                     TurnRider(stickMagnitude, stickYaw));
    RaymanBody_PlayModeAnim(RAYMAN_ANIM_IDLE, true, 0.0f);
}

bool RaymanPlum_Watch(const RaymanPowerupContext* context) {
    RaymanCarry_Watch(context);
    if (sPlum == NULL) {
        return false;
    }
    if (IsFloating(sPlum) && !IsRidden() && IsStoodOn(sPlum, context->play)) {
        RaymanBody_EnterMode(&kRideMode);
        RaymanEnemyTrace_Log(context->play, "PLUM mounted");
        return true;
    }
    if (sPlum->phase == PLUM_RESTING) {
        return RaymanCarry_TryPickUp(context, &sPlum->dyna.actor, &kPlumKind);
    }
    if (sPlum->phase == PLUM_THROWN && RaymanCarry_TryCatch(context, &sPlum->dyna.actor, &kPlumKind,
                                                            GetOrigin(sPlum), sPlum->velocity.y < 0.0f)) {
        EnterState(sPlum, STATE_CARRIED);
        sPlum->phase = PLUM_HELD;
        return true;
    }
    return false;
}

static const RaymanFigure* GetItemFigure(void) {
    if (sItemFigure == NULL && RaymanRom_LoadOnce()) {
        sItemFigure = RaymanModel_LoadFigure(PLUM_LEVEL, PLUM_FAMILY);
    }
    return sItemFigure;
}

static bool PoseItem(RaymanPose* pose) {
    const RaymanFigure* figure = GetItemFigure();
    const uint16_t anim = (figure != NULL) ? RaymanModel_GetStateAnim(figure, STATE_FREE) : RAYMAN_NO_INDEX;

    return anim != RAYMAN_NO_INDEX && RaymanAnim_EvaluatePose(anim, 0.0f, pose);
}

bool RaymanPlum_PaintIcon(uint8_t* icon) {
    RaymanPose pose;

    return PoseItem(&pose) && RaymanShellIcon_PaintFigure(sItemFigure, &pose, icon);
}

static void DrawItem(PlayState* play, GetItemEntry* getItemEntry) {
    Vec3f origin = { 0.0f, 0.0f, 0.0f };
    Vec3f position;
    RaymanPose pose;

    if (!PoseItem(&pose)) {
        return;
    }
    Matrix_MultVec3f(&origin, &position);
    RaymanModel_DrawFigure(play, sItemFigure, &pose, position, (int16_t)(play->gameplayFrames * ITEM_SPIN_PER_FRAME),
                           ITEM_FIGURE_SIZE, 1.0f);
}

static void RegisterItem(const SOHModApi* api) {
    static SOHCustomItemRandomizer sLogic = {
        .structSize = sizeof(SOHCustomItemRandomizer),
        .type = SOH_CUSTOM_ITEM_TYPE_ITEM,
        .logicKey = RAYMAN_PLUM_ITEM_KEY,
        .hintKey = RAYMAN_PLUM_ITEM_KEY,
        .progressionGroup = "",
    };
    SOHCustomItemDefinition item = Z64Items_Define(RAYMAN_PLUM_ITEM_KEY, sIconTex, NULL);

    item.displayName = "Plum";
    item.presentationFlags = SOH_ITEM_HIDE_FROM_KALEIDO;
    item.getItemEntry.drawFunc = DrawItem;
    Z64Items_SetTextbox(&item, RaymanPowerups_SetItemText(RAYMAN_POWERUP_PLUM,
                                                          "You got the %rPlum%w!&As Rayman, {button}&lifts a plum: "
                                                          "\x9F throws it up,&\xA0 ahead.^It floats on water and "
                                                          "lava.&Stand on it and throw your&fist backwards to sail "
                                                          "along."));
    RaymanPowerups_SetPoolGate(RAYMAN_POWERUP_PLUM, &sLogic);
    Z64Items_SetLogic(&item, &sLogic);
    if (!Z64Items_Register(api, &item)) {
        api->Log("Could not register " RAYMAN_PLUM_ITEM_KEY);
    }
}

void RaymanPlum_Register(const SOHModApi* api) {
    SOHActorDefinition definition = { 0 };

    sApi = api;
    BuildCollision();
    if (SOH_MOD_API_HAS(api, SetCustomItemOwned)) {
        RegisterItem(api);
    }
    if (!SOH_MOD_API_HAS(api, RegisterActor)) {
        return;
    }
    definition.structSize = sizeof(definition);
    definition.key = PLUM_ACTOR_KEY;
    definition.description = "Rayman's plum";
    // A platform: it moves before the player stands on it.
    definition.category = ACTORCAT_BG;
    definition.objectId = OBJECT_GAMEPLAY_KEEP;
    definition.instanceSize = sizeof(Plum);
    definition.init = InitPlum;
    definition.destroy = DestroyPlum;
    definition.update = UpdatePlum;
    definition.draw = DrawPlum;
    sPlumActorId = api->RegisterActor(&definition);
}
