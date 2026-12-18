// A thrown keg flies under 20 m/s² and blows up on whatever it meets; a resting or carried one never does. Its blast
// is the shell's OoT bomb blast, as the keg's own radius was not measured.
#include "rayman_powder_keg.h"

#include <math.h>

#include "z64items.h"

#include "rayman_audio.h"
#include "rayman_blast.h"
#include "rayman_body.h"
#include "rayman_carry.h"
#include "rayman_enemy_trace.h"
#include "rayman_model.h"
#include "rayman_rocket_ride.h"

#define KEG_ACTOR_KEY "rayman_form.powder_keg"
#define KEG_LEVEL "Cask_10"
#define KEG_FAMILY 0x2A
// Keg states (tools/m3_states.py Cask_10 2A): 0 rest, 1 carried, 2 fuse warning, 3 lit (anim 611 sparks).
#define STATE_REST 0
#define STATE_CARRIED 1
#define STATE_WARNING 2
#define STATE_LIT 3

// keg_carry.md §3: B throws 17.9 m/s forward and 13.6 m/s up, A 17.4 m/s straight up, both from 2.9 m over his feet;
// the engine gravity is about 20 m/s².
#define FORWARD_SPEED 17.9f
#define FORWARD_RISE 13.6f
#define UP_SPEED 17.4f
#define RELEASE_METRES 2.9f
#define GRAVITY 20.0f
#define MAX_FALL_SPEED 24.0f
// The keg's posed bounds (tools/m4_model_size.py Cask_10 2A): 1.29 x 1.43 x 1.17 m around its origin.
#define ORIGIN_METRES 0.59f
#define RADIUS_METRES 0.65f
#define HEIGHT_METRES 1.17f
// §4: the blast takes 2 HP (8 OoT units) off Rayman within about 1.5 m.
#define HURT_METRES 1.5f
#define HURT_DAMAGE_UNITS 8
#define RAYMAN_TALL_METRES 2.18f
#define GONE_SECONDS 0.5f
// A keg thrown at a Z target bursts on it even where the target's collider takes no explosive hit.
#define TARGET_MIN_RADIUS_METRES 0.5f
#define FORGOTTEN_METRES 30.0f

#define SOUND_EXPLODE 297
#define FULL_VOLUME_METRES 4.0f
#define SILENT_METRES 40.0f

#define BGCHECK_WALL_CEILING_FLOOR ((1 << 0) | (1 << 1) | (1 << 2))
#define DMG_EXPLOSIVE_HIT (1 << 3)
#define ITEM_FIGURE_SIZE 0.35f
#define ITEM_SPIN_PER_FRAME 0x300

typedef enum KegPhase {
    KEG_RESTING,
    KEG_HELD,
    KEG_THROWN,
    KEG_ROCKET,
    KEG_EXPLODED,
} KegPhase;

typedef struct PowderKeg {
    Actor actor;
    ColliderCylinder body;
    ColliderCylinder strike;
    const RaymanFigure* figure;
    RaymanPose pose;
    bool hasPose;
    uint32_t state;
    uint16_t anim;
    float frame;
    float framesPerTick;
    KegPhase phase;
    float phaseSeconds;
    // Metres per second, while it rests, falls or flies thrown.
    Vec3f velocity;
    // The Z target it was thrown at, or NULL.
    Actor* target;
    RaymanRocket rocket;
} PowderKeg;

static void HoldKeg(Actor* object, Vec3f origin, int16_t yaw);
static void ReleaseKeg(Actor* object, PlayState* play, Vec3f origin, Vec3f velocity);

static const RaymanCarryKind kKegKind = {
    .name = "keg",
    .forwardSpeed = FORWARD_SPEED,
    .forwardRise = FORWARD_RISE,
    .upSpeed = UP_SPEED,
    .releaseHeight = RELEASE_METRES,
    .aimGravity = GRAVITY,
    .hold = HoldKeg,
    .release = ReleaseKeg,
};

static const SOHModApi* sApi;
static int16_t sKegActorId = -1;
static PowderKeg* sKeg;
static const RaymanFigure* sItemFigure;
static const ALIGN_ASSET(2) char sIconTex[] = "__OTR__" RAYMAN_POWDER_KEG_ICON_RESOURCE;

static ColliderCylinderInit sBodyInit = {
    { COLTYPE_NONE, AT_TYPE_PLAYER, AC_NONE, OC1_ON | OC1_TYPE_ALL, OC2_TYPE_2, COLSHAPE_CYLINDER },
    { ELEMTYPE_UNK0, { DMG_EXPLOSIVE_HIT, 0x00, 0x00 }, { 0, 0x00, 0x00 }, TOUCH_ON | TOUCH_SFX_NONE, BUMP_NONE,
      OCELEM_ON },
    { 0, 0, 0, { 0, 0, 0 } },
};

static float ToUnits(float metres) {
    return metres * RAYMAN_GAME_UNITS_PER_METRE;
}

static Vec3f GetOrigin(const PowderKeg* keg) {
    return (Vec3f){ keg->actor.world.pos.x, keg->actor.world.pos.y + ToUnits(ORIGIN_METRES), keg->actor.world.pos.z };
}

static float GetPlayerMetres(const PowderKeg* keg, PlayState* play) {
    Vec3f origin = GetOrigin(keg);

    return Math_Vec3f_DistXYZ(&origin, &GET_PLAYER(play)->actor.world.pos) / RAYMAN_GAME_UNITS_PER_METRE;
}

// From the keg to the nearest point of Rayman, feet to hair.
static float GetRaymanBodyMetres(const PowderKeg* keg, PlayState* play) {
    Vec3f origin = GetOrigin(keg);
    const Vec3f feet = GET_PLAYER(play)->actor.world.pos;
    const float above = CLAMP(origin.y - feet.y, 0.0f, ToUnits(RAYMAN_TALL_METRES));
    Vec3f nearest = { feet.x, feet.y + above, feet.z };

    return Math_Vec3f_DistXYZ(&origin, &nearest) / RAYMAN_GAME_UNITS_PER_METRE;
}

static void PlaySound(const PowderKeg* keg, PlayState* play, uint16_t bankIndex) {
    const float fade = (GetPlayerMetres(keg, play) - FULL_VOLUME_METRES) / (SILENT_METRES - FULL_VOLUME_METRES);

    RaymanAudio_PlayBankSound(bankIndex, 1.0f - CLAMP(fade, 0.0f, 1.0f));
}

static void EnterState(PowderKeg* keg, uint32_t state) {
    const RaymanFigureState* found = RaymanModel_GetState(keg->figure, state);

    if (found == NULL || keg->state == state) {
        return;
    }
    keg->state = state;
    keg->anim = found->anim;
    keg->frame = 0.0f;
    keg->framesPerTick = found->framesPerSecond / RAYMAN_GAME_FPS;
}

static void EnterPhase(PowderKeg* keg, PlayState* play, KegPhase phase) {
    keg->phase = phase;
    keg->phaseSeconds = 0.0f;
    keg->actor.bgCheckFlags = 0;
    RaymanEnemyTrace_Log(play, "KEG phase %d pos %.1f %.1f %.1f", phase, keg->actor.world.pos.x,
                         keg->actor.world.pos.y, keg->actor.world.pos.z);
}

static void HoldKeg(Actor* object, Vec3f origin, int16_t yaw) {
    PowderKeg* keg = (PowderKeg*)object;

    keg->phase = KEG_HELD;
    keg->velocity = (Vec3f){ 0.0f, 0.0f, 0.0f };
    object->world.pos = (Vec3f){ origin.x, origin.y - ToUnits(ORIGIN_METRES), origin.z };
    object->shape.rot.y = yaw;
    EnterState(keg, STATE_CARRIED);
}

static void ReleaseKeg(Actor* object, PlayState* play, Vec3f origin, Vec3f velocity) {
    PowderKeg* keg = (PowderKeg*)object;
    const bool isThrown = velocity.x != 0.0f || velocity.y != 0.0f || velocity.z != 0.0f;

    object->world.pos = (Vec3f){ origin.x, origin.y - ToUnits(ORIGIN_METRES), origin.z };
    keg->velocity = velocity;
    keg->target = isThrown ? GET_PLAYER(play)->focusActor : NULL;
    EnterState(keg, STATE_REST);
    EnterPhase(keg, play, isThrown ? KEG_THROWN : KEG_RESTING);
}

static void Explode(PowderKeg* keg, PlayState* play, const char* cause) {
    const Vec3f origin = GetOrigin(keg);
    const float bodyMetres = GetRaymanBodyMetres(keg, play);
    const bool wasRidden = keg->phase == KEG_ROCKET && keg->rocket.hasRider;
    const bool isRaymanHit = (wasRidden || bodyMetres < HURT_METRES) && sApi->IsFormActive(RAYMAN_FORM_KEY);

    PlaySound(keg, play, SOUND_EXPLODE);
    RaymanBlast_Spawn(play, origin);
    if (keg->phase == KEG_ROCKET) {
        RaymanRocketRide_Detach(play, &keg->rocket);
    }
    if (isRaymanHit) {
        const Vec3f rayman = GET_PLAYER(play)->actor.world.pos;

        RaymanBlast_Strike(play, &keg->strike, (Vec3f){ rayman.x, rayman.y + ToUnits(1.0f), rayman.z }, HURT_METRES,
                           HURT_DAMAGE_UNITS);
    }
    RaymanEnemyTrace_Log(play, "KEG explodes (%s) at %.1f %.1f %.1f rayman %.2f m ridden %d hurt %d", cause, origin.x,
                         origin.y, origin.z, bodyMetres, wasRidden, isRaymanHit);
    EnterPhase(keg, play, KEG_EXPLODED);
}

static void Fall(PowderKeg* keg, PlayState* play, float deltaSeconds) {
    Actor* actor = &keg->actor;
    const float step = RAYMAN_GAME_UNITS_PER_METRE * deltaSeconds;

    const float startY = keg->velocity.y;

    keg->velocity.y = fmaxf(keg->velocity.y - GRAVITY * deltaSeconds, -MAX_FALL_SPEED);
    actor->world.pos.x += keg->velocity.x * step;
    actor->world.pos.y += (startY + keg->velocity.y) * 0.5f * step;
    actor->world.pos.z += keg->velocity.z * step;
    Actor_UpdateBgCheckInfo(play, actor, ToUnits(HEIGHT_METRES * 0.5f), ToUnits(RADIUS_METRES),
                            ToUnits(HEIGHT_METRES), BGCHECK_WALL_CEILING_FLOOR);
}

static bool HasMetSomething(const PowderKeg* keg) {
    const uint16_t contacts = BGCHECKFLAG_WALL | BGCHECKFLAG_CEILING | BGCHECKFLAG_GROUND;

    return (keg->actor.bgCheckFlags & contacts) || (keg->body.base.atFlags & AT_HIT);
}

static bool IsListed(PlayState* play, const Actor* wanted) {
    for (Actor* actor = play->actorCtx.actorLists[wanted->category].head; actor != NULL; actor = actor->next) {
        if (actor == wanted && actor->update != NULL) {
            return true;
        }
    }
    return false;
}

// Touching the target's upright span, from its feet to its focus.
static bool HasReachedTarget(PowderKeg* keg, PlayState* play) {
    const Actor* target = keg->target;

    if (target == NULL || !IsListed(play, target)) {
        keg->target = NULL;
        return false;
    }

    Vec3f origin = GetOrigin(keg);
    const float low = fminf(target->world.pos.y, target->focus.pos.y);
    const float high = fmaxf(target->world.pos.y, target->focus.pos.y);
    Vec3f nearest = { target->world.pos.x, CLAMP(origin.y, low, high), target->world.pos.z };
    const float reach = ToUnits(RADIUS_METRES) + fmaxf(target->colChkInfo.cylRadius, ToUnits(TARGET_MIN_RADIUS_METRES));

    return Math_Vec3f_DistXYZ(&origin, &nearest) <= reach;
}

static void UpdateThrown(PowderKeg* keg, PlayState* play, float deltaSeconds) {
    keg->body.base.atFlags &= ~AT_HIT;
    Fall(keg, play, deltaSeconds);
    RaymanEnemyTrace_Log(play, "KEG flight t %.3f pos %.1f %.1f %.1f vel %.2f %.2f %.2f", keg->phaseSeconds,
                         keg->actor.world.pos.x, keg->actor.world.pos.y, keg->actor.world.pos.z, keg->velocity.x,
                         keg->velocity.y, keg->velocity.z);
    if (HasReachedTarget(keg, play)) {
        Explode(keg, play, "target");
        return;
    }
    if (HasMetSomething(keg)) {
        Explode(keg, play, (keg->actor.bgCheckFlags & BGCHECKFLAG_GROUND) ? "ground" : "wall or actor");
    }
}

static void UpdateResting(PowderKeg* keg, PlayState* play, float deltaSeconds) {
    keg->velocity.x = 0.0f;
    keg->velocity.z = 0.0f;
    Fall(keg, play, deltaSeconds);
    if (keg->actor.bgCheckFlags & BGCHECKFLAG_GROUND) {
        keg->velocity.y = 0.0f;
    }
    if (!sApi->IsFormActive(RAYMAN_FORM_KEY) || GetPlayerMetres(keg, play) > FORGOTTEN_METRES) {
        Actor_Kill(&keg->actor);
    }
}

static void UpdateRocket(PowderKeg* keg, PlayState* play) {
    keg->body.base.atFlags &= ~AT_HIT;
    EnterState(keg, keg->rocket.isWarning ? STATE_WARNING : STATE_LIT);
    if (RaymanRocketRide_Fly(play, &keg->rocket) || (keg->body.base.atFlags & AT_HIT)) {
        Explode(keg, play, (keg->rocket.fuseSeconds <= 0.0f) ? "fuse" : "crash");
    }
}

static void StepPhase(PowderKeg* keg, PlayState* play, float deltaSeconds) {
    switch (keg->phase) {
        case KEG_RESTING:
            UpdateResting(keg, play, deltaSeconds);
            break;
        case KEG_HELD:
            if (!RaymanCarry_IsHolding(&keg->actor)) {
                EnterPhase(keg, play, KEG_RESTING);
            }
            break;
        case KEG_THROWN:
            UpdateThrown(keg, play, deltaSeconds);
            break;
        case KEG_ROCKET:
            UpdateRocket(keg, play);
            break;
        case KEG_EXPLODED:
            if (keg->phaseSeconds >= GONE_SECONDS) {
                Actor_Kill(&keg->actor);
            }
            break;
        default:
            Explode(keg, play, "unexpected phase");
            break;
    }
}

static void SetCollision(PowderKeg* keg, PlayState* play) {
    const bool isFlying = keg->phase == KEG_THROWN || keg->phase == KEG_ROCKET;

    Collider_UpdateCylinder(&keg->actor, &keg->body);
    if (keg->phase == KEG_RESTING) {
        CollisionCheck_SetOC(play, &play->colChkCtx, &keg->body.base);
    }
    if (isFlying) {
        keg->body.base.atFlags |= AT_ON;
        CollisionCheck_SetAT(play, &play->colChkCtx, &keg->body.base);
    }
}

static void UpdateKeg(Actor* actor, PlayState* play) {
    PowderKeg* keg = (PowderKeg*)actor;
    const float deltaSeconds = Rayman_GetDeltaSeconds();

    keg->phaseSeconds += deltaSeconds;
    StepPhase(keg, play, deltaSeconds);
    if (actor->update == NULL) {
        return;
    }
    keg->frame += keg->framesPerTick;
    keg->hasPose = keg->anim != RAYMAN_NO_INDEX && RaymanAnim_EvaluatePose(keg->anim, keg->frame, &keg->pose);
    SetCollision(keg, play);
}

static void DrawKeg(Actor* actor, PlayState* play) {
    PowderKeg* keg = (PowderKeg*)actor;

    if (!keg->hasPose || keg->phase == KEG_EXPLODED) {
        return;
    }
    RaymanModel_DrawFigure(play, keg->figure, &keg->pose, GetOrigin(keg), actor->shape.rot.y, 1.0f, 1.0f);
}

static void InitKeg(Actor* actor, PlayState* play) {
    PowderKeg* keg = (PowderKeg*)actor;

    keg->figure = RaymanModel_LoadFigure(KEG_LEVEL, KEG_FAMILY);
    if (keg->figure == NULL || sKeg != NULL) {
        keg->figure = NULL;
        Actor_Kill(actor);
        return;
    }
    sKeg = keg;
    actor->room = -1;
    actor->flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED;
    actor->colChkInfo.mass = MASS_HEAVY;
    Collider_InitCylinder(play, &keg->body);
    Collider_SetCylinder(play, &keg->body, actor, &sBodyInit);
    keg->body.dim.radius = (int16_t)ToUnits(RADIUS_METRES);
    keg->body.dim.height = (int16_t)ToUnits(HEIGHT_METRES);
    Collider_InitCylinder(play, &keg->strike);
    Collider_SetCylinder(play, &keg->strike, actor, RaymanBlast_GetStrikeInit());
    ActorShape_Init(&actor->shape, 0.0f, ActorShadow_DrawCircle, keg->body.dim.radius * 1.6f);
    keg->state = UINT32_MAX;
    EnterState(keg, STATE_REST);
    EnterPhase(keg, play, KEG_RESTING);
}

static void DestroyKeg(Actor* actor, PlayState* play) {
    PowderKeg* keg = (PowderKeg*)actor;

    if (keg->figure == NULL) {
        return;
    }
    if (keg->phase == KEG_ROCKET) {
        RaymanRocketRide_Detach(play, &keg->rocket);
    }
    if (RaymanCarry_IsHolding(actor)) {
        RaymanCarry_Forget();
    }
    if (sKeg == keg) {
        sKeg = NULL;
    }
    Collider_DestroyCylinder(play, &keg->body);
    Collider_DestroyCylinder(play, &keg->strike);
    RaymanModel_ReleaseFigure(keg->figure);
}

static bool Ignite(PowderKeg* keg, PlayState* play) {
    RaymanCarry_Forget();
    EnterState(keg, STATE_LIT);
    EnterPhase(keg, play, KEG_ROCKET);
    RaymanRocketRide_Ignite(play, &keg->rocket, &keg->actor, ToUnits(ORIGIN_METRES));
    return true;
}

static bool IsBusy(const PowderKeg* keg) {
    return keg->phase == KEG_THROWN || keg->phase == KEG_ROCKET || keg->phase == KEG_EXPLODED ||
           RaymanCarry_IsHolding(&keg->actor);
}

static bool CanIgnite(void) {
    return sKeg != NULL && RaymanCarry_IsStandingWith(&sKeg->actor);
}

static bool CanSummon(const RaymanPowerupContext* context) {
    return sKegActorId >= 0 && context->isOnGround && (sKeg == NULL || !IsBusy(sKeg));
}

bool RaymanPowderKeg_CanUse(const RaymanPowerupContext* context) {
    return CanIgnite() || CanSummon(context);
}

// While Rayman stands holding the keg D-Left lights it; otherwise it brings a keg into his hands, taking back one he
// left lying about.
bool RaymanPowderKeg_Use(const RaymanPowerupContext* context) {
    PlayState* play = context->play;
    const Vec3f feet = context->player->actor.world.pos;

    if (CanIgnite()) {
        return Ignite(sKeg, play);
    }
    if (!CanSummon(context)) {
        return false;
    }
    if (sKeg != NULL) {
        Actor_Kill(&sKeg->actor);
        sKeg = NULL;
    }

    Actor* keg = Actor_Spawn(&play->actorCtx, play, sKegActorId, feet.x, feet.y, feet.z, 0,
                             RaymanBody_GetFacing(), 0, 0);

    if (keg == NULL) {
        return false;
    }
    if (!RaymanCarry_Hold(context, keg, &kKegKind)) {
        Actor_Kill(keg);
        return false;
    }
    RaymanEnemyTrace_Log(play, "KEG summoned in hands");
    return true;
}

bool RaymanPowderKeg_Watch(const RaymanPowerupContext* context) {
    RaymanCarry_Watch(context);
    if (sKeg == NULL) {
        return false;
    }
    if (sKeg->phase == KEG_RESTING) {
        return RaymanCarry_TryPickUp(context, &sKeg->actor, &kKegKind);
    }
    if (sKeg->phase == KEG_THROWN && RaymanCarry_TryCatch(context, &sKeg->actor, &kKegKind, GetOrigin(sKeg),
                                                          sKeg->velocity.y < 0.0f)) {
        EnterState(sKeg, STATE_CARRIED);
        sKeg->phase = KEG_HELD;
        return true;
    }
    return false;
}

static const RaymanFigure* GetItemFigure(void) {
    if (sItemFigure == NULL && RaymanRom_LoadOnce()) {
        sItemFigure = RaymanModel_LoadFigure(KEG_LEVEL, KEG_FAMILY);
    }
    return sItemFigure;
}

static void DrawItem(PlayState* play, GetItemEntry* getItemEntry) {
    Vec3f origin = { 0.0f, 0.0f, 0.0f };
    Vec3f position;
    RaymanPose pose;
    const RaymanFigure* figure = GetItemFigure();
    const uint16_t anim = (figure != NULL) ? RaymanModel_GetStateAnim(figure, STATE_REST) : RAYMAN_NO_INDEX;

    if (anim == RAYMAN_NO_INDEX || !RaymanAnim_EvaluatePose(anim, 0.0f, &pose)) {
        return;
    }
    Matrix_MultVec3f(&origin, &position);
    RaymanModel_DrawFigure(play, figure, &pose, position, (int16_t)(play->gameplayFrames * ITEM_SPIN_PER_FRAME),
                           ITEM_FIGURE_SIZE, 1.0f);
}

static void RegisterItem(const SOHModApi* api) {
    static SOHCustomItemRandomizer sLogic = {
        .structSize = sizeof(SOHCustomItemRandomizer),
        .type = SOH_CUSTOM_ITEM_TYPE_ITEM,
        .logicKey = RAYMAN_POWDER_KEG_ITEM_KEY,
        .hintKey = RAYMAN_POWDER_KEG_ITEM_KEY,
        .progressionGroup = "",
    };
    SOHCustomItemDefinition item = Z64Items_Define(RAYMAN_POWDER_KEG_ITEM_KEY, sIconTex, NULL);

    item.displayName = "Powder Keg";
    item.presentationFlags = SOH_ITEM_HIDE_FROM_KALEIDO;
    item.getItemEntry.drawFunc = DrawItem;
    Z64Items_SetTextbox(&item, RaymanPowerups_SetItemText(RAYMAN_POWERUP_POWDER_KEG,
                                                          "You got the %rPowder Keg%w!&As Rayman, {button} lifts "
                                                          "a&keg: \x9F throws it up, \xA0 ahead,&and it blows up "
                                                          "like a bomb.^Standing still with it, press&{button} again "
                                                          "to light it and&ride it as a rocket. \xAA steers,&\x9F "
                                                          "lets go."));
    RaymanPowerups_SetPoolGate(RAYMAN_POWERUP_POWDER_KEG, &sLogic);
    Z64Items_SetLogic(&item, &sLogic);
    if (!Z64Items_Register(api, &item)) {
        api->Log("Could not register " RAYMAN_POWDER_KEG_ITEM_KEY);
    }
}

void RaymanPowderKeg_Register(const SOHModApi* api) {
    SOHActorDefinition definition = { 0 };

    sApi = api;
    if (SOH_MOD_API_HAS(api, SetCustomItemOwned)) {
        RegisterItem(api);
    }
    if (!SOH_MOD_API_HAS(api, RegisterActor)) {
        return;
    }
    definition.structSize = sizeof(definition);
    definition.key = KEG_ACTOR_KEY;
    definition.description = "Rayman's powder keg";
    // It updates before the player, so Rayman hangs where the rocket is this very frame.
    definition.category = ACTORCAT_BG;
    definition.objectId = OBJECT_GAMEPLAY_KEEP;
    definition.instanceSize = sizeof(PowderKeg);
    definition.init = InitKeg;
    definition.destroy = DestroyKeg;
    definition.update = UpdateKeg;
    definition.draw = DrawKeg;
    sKegActorId = api->RegisterActor(&definition);
}
