#include "tooie_eggs.h"

#include <string.h>

#include "tooie_fx.h"
#include "tooie_story_eggs.h"
#include "overlays/actors/ovl_Boss_Dodongo/z_boss_dodongo.h"

#define EGG_KEY "banjo_tooie_form.egg"
#define BLAST_KEY "banjo_tooie_form.blast"
#define MAX_EGGS 32
#define MAX_BLASTS 8
#define MAX_TARGETS 64
#define EVENT_BATCH 32
#define EGG_EVENT_KINDS (BT_EGG_EVENT_HATCHED + 1)
#define EGG_TYPE_KINDS (BT_EGG_TORPEDO + 1)
// What OoT's explosion checks (func_80033684) look for in an ACTORCAT_EXPLOSIVE actor: an exploding bomb.
#define BLAST_PARAMS 1
// func_80033684 reaches shape.rot.z * 10 + 80 units from the explosive.
#define BLAST_BASE_REACH 80.0f
#define BLAST_REACH_STEP 10.0f
// A shot crosses several times its own size a frame: spheres along the whole move hit the thin things it passes.
#define EGG_SWEEP_SPHERES 8
#define EGG_DAMAGE 1
#define ELEMENT_EGG_DAMAGE 2
#define ARROW_DAMAGE 2
#define BLAST_DAMAGE 8
#define DETONATION_SECONDS 0.5f
#define MOUTH_REACH 80.0f
#define MOUTH_BLAST_RADIUS 50.0f

typedef struct TooieEgg {
    Actor actor;
    ColliderJntSph collider;
    ColliderJntSphElement elements[EGG_SWEEP_SPHERES];
    BtEgg egg;
    bool isBurning;
} TooieEgg;

typedef struct TooieBlast {
    Actor actor;
    ColliderJntSph collider;
    ColliderJntSphElement element;
    BtExplosion blast;
} TooieBlast;

// A blast the form itself sets off (the detonator), which libbt's explosion list does not carry.
typedef struct Detonation {
    TooieBlast* actor;
    float secondsLeft;
} Detonation;

static int16_t sEggActorId = -1;
static int16_t sBlastActorId = -1;
static TooieEgg* sEggActors[MAX_EGGS];
static TooieBlast* sBlastActors[MAX_BLASTS];
static uint32_t sEventCounts[EGG_EVENT_KINDS][EGG_TYPE_KINDS];
static uint32_t sReportedHits;
static Detonation sDetonation;

static ColliderJntSphElementInit sEggElementInit[EGG_SWEEP_SPHERES];

static ColliderJntSphInit sEggColliderInit = {
    { COLTYPE_NONE, AT_ON | AT_TYPE_PLAYER, AC_NONE, OC1_NONE, OC2_NONE, COLSHAPE_JNTSPH },
    ARRAY_COUNT(sEggElementInit),
    sEggElementInit,
};

static ColliderJntSphElementInit sBlastElementInit[1] = {
    {
        { ELEMTYPE_UNK0,
          { DMG_EXPLOSIVE, 0, BLAST_DAMAGE },
          { 0, 0, 0 },
          TOUCH_ON | TOUCH_SFX_NONE,
          BUMP_NONE,
          OCELEM_NONE },
        { 0, { { 0, 0, 0 }, 0 }, 100 },
    },
};

static ColliderJntSphInit sBlastColliderInit = {
    { COLTYPE_HIT0, AT_ON | AT_TYPE_PLAYER, AC_NONE, OC1_NONE, OC2_NONE, COLSHAPE_JNTSPH },
    ARRAY_COUNT(sBlastElementInit),
    sBlastElementInit,
};

static Vec3f ToGameUnits(const float position[3]) {
    const Vec3f game = { position[0] * TOOIE_GAME_UNITS_PER_BT_UNIT, position[1] * TOOIE_GAME_UNITS_PER_BT_UNIT,
                         position[2] * TOOIE_GAME_UNITS_PER_BT_UNIT };

    return game;
}

// Eggs hurt like the item they match: blue ones a seed and an arrow, fire and ice ones their arrows (torches, webs and
// freezing answer them the same), the bee's stinger an arrow, the underpants a seed, the torpedo a bomb and golden eggs the story's Light Arrows.
static uint32_t GetEggDamage(BtEggType eggType) {
    switch (eggType) {
        case BT_EGG_FIRE:
            return DMG_ARROW_FIRE;
        case BT_EGG_ICE:
            return DMG_ARROW_ICE;
        case BT_EGG_STINGER:
            return DMG_ARROW_NORMAL;
        case BT_EGG_TORPEDO:
            return DMG_EXPLOSIVE;
        case BT_EGG_GOLDEN:
            return DMG_ARROW_LIGHT;
        case BT_EGG_BLUE:
            return TOOIE_BLUE_EGG_DAMAGE;
        case BT_EGG_UNDERPANTS:
        case BT_EGG_GRENADE:
        case BT_EGG_CLOCKWORK_KAZOOIE:
        case BT_EGG_PROXIMITY:
            return DMG_SLINGSHOT;
        default:
            return DMG_SLINGSHOT;
    }
}

static uint8_t GetEggStrength(BtEggType eggType) {
    switch (eggType) {
        case BT_EGG_FIRE:
        case BT_EGG_ICE:
        case BT_EGG_GOLDEN:
            return ELEMENT_EGG_DAMAGE;
        case BT_EGG_BLUE:
        case BT_EGG_STINGER:
            return ARROW_DAMAGE;
        default:
            return EGG_DAMAGE;
    }
}

static void InitEgg(Actor* actor, PlayState* play) {
    TooieEgg* egg = (TooieEgg*)actor;
    const BtEggType eggType = (BtEggType)actor->params;

    actor->flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED;
    Collider_InitJntSph(play, &egg->collider);
    Collider_SetJntSph(play, &egg->collider, actor, &sEggColliderInit, egg->elements);
    for (int32_t index = 0; index < EGG_SWEEP_SPHERES; index++) {
        egg->elements[index].info.toucher.dmgFlags = GetEggDamage(eggType);
        egg->elements[index].info.toucher.damage = GetEggStrength(eggType);
    }
}

static void ForgetEggActor(const TooieEgg* egg) {
    for (int32_t index = 0; index < MAX_EGGS; index++) {
        if (sEggActors[index] == egg) {
            sEggActors[index] = NULL;
        }
    }
}

static void DestroyEgg(Actor* actor, PlayState* play) {
    TooieEgg* egg = (TooieEgg*)actor;

    Collider_DestroyJntSph(play, &egg->collider);
    ForgetEggActor(egg);
}

// A proximity mine sits still; only what it hits on the way there gets hurt.
static bool CanEggHurt(const BtEgg* egg) {
    return egg->phase == BT_EGG_PHASE_FLYING || egg->phase == BT_EGG_PHASE_BOUNCING;
}

static void SweepCollider(TooieEgg* egg) {
    const Vec3f from = ToGameUnits(egg->egg.previousPosition);
    const Vec3f to = ToGameUnits(egg->egg.position);
    const int16_t radius = (int16_t)(egg->egg.hitRadius * TOOIE_GAME_UNITS_PER_BT_UNIT);

    for (int32_t index = 0; index < EGG_SWEEP_SPHERES; index++) {
        const float share = (index + 1) / (float)EGG_SWEEP_SPHERES;
        Sphere16* sphere = &egg->elements[index].dim.worldSphere;

        sphere->center.x = (int16_t)(from.x + (to.x - from.x) * share);
        sphere->center.y = (int16_t)(from.y + (to.y - from.y) * share);
        sphere->center.z = (int16_t)(from.z + (to.z - from.z) * share);
        sphere->radius = radius;
    }
}

static void SetDamageFlags(TooieEgg* egg, uint32_t flags) {
    for (int32_t index = 0; index < EGG_SWEEP_SPHERES; index++) {
        egg->elements[index].info.toucher.dmgFlags = flags;
    }
}

// What an egg hit reads its flags after the hit, so they stay as they were then.
static void FitToTargets(TooieEgg* egg, PlayState* play) {
    if (egg->egg.type != BT_EGG_BLUE || (egg->collider.base.atFlags & AT_HIT)) {
        return;
    }

    const Vec3f from = ToGameUnits(egg->egg.previousPosition);
    const Vec3f to = ToGameUnits(egg->egg.position);
    const bool isInFlame = TooieStoryEggs_IsInFlame(play, from, to);

    // Fire inside the flame would land on the torch it came from.
    SetDamageFlags(egg, (egg->isBurning && !isInFlame) ? DMG_ARROW_FIRE : TooieStoryEggs_FindDamage(play, from, to));
    egg->isBurning |= isInFlame;
}

bool TooieEggs_FindDodongoMouth(PlayState* play, Vec3f* outMouth) {
    for (const Actor* actor = play->actorCtx.actorLists[ACTORCAT_BOSS].head; actor != NULL; actor = actor->next) {
        if (actor->id == ACTOR_BOSS_DODONGO) {
            *outMouth = ((const BossDodongo*)actor)->mouthPos;
            return true;
        }
    }
    return false;
}

// He swallows bombs, which a grenade only is once it blows, and a seed's touch makes him shut the mouth.
static void FeedToKingDodongo(TooieEgg* egg, PlayState* play) {
    Vec3f mouth;

    if (egg->egg.type != BT_EGG_GRENADE || !TooieEggs_FindDodongoMouth(play, &mouth)) {
        return;
    }
    SetDamageFlags(egg, DMG_EXPLOSIVE);
    if (Math_Vec3f_DistXYZ(&mouth, &egg->actor.world.pos) < MOUTH_REACH) {
        TooieEggs_DetonateInMouth(play, mouth);
    }
}

static bool HasFetched(const TooieEgg* egg, PlayState* play) {
    return egg->egg.type == BT_EGG_BLUE && CanEggHurt(&egg->egg) &&
           TooieStoryEggs_Fetch(play, ToGameUnits(egg->egg.previousPosition), ToGameUnits(egg->egg.position));
}

static void UpdateEgg(Actor* actor, PlayState* play) {
    TooieEgg* egg = (TooieEgg*)actor;

    if (HasFetched(egg, play)) {
        egg->collider.base.atFlags |= AT_HIT;
        return;
    }
    FitToTargets(egg, play);
    FeedToKingDodongo(egg, play);
    SweepCollider(egg);
    if (CanEggHurt(&egg->egg)) {
        CollisionCheck_SetAT(play, &play->colChkCtx, &egg->collider.base);
    }
}

static void DrawEgg(Actor* actor, PlayState* play) {
    const BtEgg* egg = &((TooieEgg*)actor)->egg;

    if (egg->modelId != 0) {
        TooieFx_DrawModel(play, egg->modelId, egg->position, egg->rotation, egg->scale, egg->alpha);
        return;
    }
    TooieFx_DrawBillboard(play, egg->spriteId, egg->frame, egg->position, egg->scale, egg->alpha);
}

static void InitBlast(Actor* actor, PlayState* play) {
    TooieBlast* blast = (TooieBlast*)actor;

    actor->flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED;
    Collider_InitJntSph(play, &blast->collider);
    Collider_SetJntSph(play, &blast->collider, actor, &sBlastColliderInit, &blast->element);
}

static void ForgetBlastActor(const TooieBlast* blast) {
    for (int32_t index = 0; index < MAX_BLASTS; index++) {
        if (sBlastActors[index] == blast) {
            sBlastActors[index] = NULL;
        }
    }
    if (sDetonation.actor == blast) {
        sDetonation.actor = NULL;
    }
}

static void DestroyBlast(Actor* actor, PlayState* play) {
    TooieBlast* blast = (TooieBlast*)actor;

    Collider_DestroyJntSph(play, &blast->collider);
    ForgetBlastActor(blast);
}

// Bomb walls and rocks that test their own collider see the explosive damage; the ones that look for a bomb
// going off nearby (func_80033684) find this actor, an exploding explosive, within shape.rot.z of reach.
static void UpdateBlast(Actor* actor, PlayState* play) {
    TooieBlast* blast = (TooieBlast*)actor;
    const float radius = blast->blast.radius * TOOIE_GAME_UNITS_PER_BT_UNIT;
    Sphere16* sphere = &blast->element.dim.worldSphere;

    actor->shape.rot.z = (int16_t)MAX((radius - BLAST_BASE_REACH) / BLAST_REACH_STEP, 0.0f);
    sphere->center.x = (int16_t)actor->world.pos.x;
    sphere->center.y = (int16_t)actor->world.pos.y;
    sphere->center.z = (int16_t)actor->world.pos.z;
    sphere->radius = (int16_t)radius;
    CollisionCheck_SetAT(play, &play->colChkCtx, &blast->collider.base);
}

static int32_t FindEggSlot(uint32_t eggId) {
    for (int32_t index = 0; index < MAX_EGGS; index++) {
        if (sEggActors[index] != NULL && sEggActors[index]->egg.id == eggId) {
            return index;
        }
    }
    return -1;
}

static int32_t FindBlastSlot(uint32_t blastId) {
    for (int32_t index = 0; index < MAX_BLASTS; index++) {
        if (sBlastActors[index] != NULL && sBlastActors[index]->blast.id == blastId) {
            return index;
        }
    }
    return -1;
}

// The hit lands before libbt moves the egg on, so it breaks where it struck.
static void ReportHits(void) {
    for (int32_t index = 0; index < MAX_EGGS; index++) {
        TooieEgg* egg = sEggActors[index];

        if (egg == NULL || !(egg->collider.base.atFlags & AT_HIT)) {
            continue;
        }
        egg->collider.base.atFlags &= ~AT_HIT;
        if (bt_egg_hit(egg->egg.id)) {
            sReportedHits++;
        }
    }
}

static void AddTargets(PlayState* play, int32_t category, float (*targets)[3], uint32_t* count) {
    for (Actor* actor = play->actorCtx.actorLists[category].head; actor != NULL && *count < MAX_TARGETS;
         actor = actor->next) {
        if (actor->update == NULL || actor->colChkInfo.health == 0) {
            continue;
        }
        targets[*count][0] = actor->world.pos.x * TOOIE_BT_UNITS_PER_GAME_UNIT;
        targets[*count][1] = actor->world.pos.y * TOOIE_BT_UNITS_PER_GAME_UNIT;
        targets[*count][2] = actor->world.pos.z * TOOIE_BT_UNITS_PER_GAME_UNIT;
        (*count)++;
    }
}

// Proximity mines watch the enemies, as Banjo-Tooie's watch the other players.
static void ShowTargets(PlayState* play) {
    float targets[MAX_TARGETS][3];
    uint32_t count = 0;

    AddTargets(play, ACTORCAT_ENEMY, targets, &count);
    AddTargets(play, ACTORCAT_BOSS, targets, &count);
    bt_set_egg_targets((const float(*)[3])targets, count);
}

static void CountEvents(void) {
    BtEggEvent events[EVENT_BATCH];
    uint32_t count;

    while ((count = bt_take_egg_events(events, EVENT_BATCH)) > 0) {
        for (uint32_t index = 0; index < count; index++) {
            const BtEggEvent* event = &events[index];

            if ((uint32_t)event->type < EGG_EVENT_KINDS && (uint32_t)event->eggType < EGG_TYPE_KINDS) {
                sEventCounts[event->type][event->eggType]++;
            }
        }
    }
}

static void PlaceEggActor(TooieEgg* egg, const BtEgg* source) {
    egg->egg = *source;
    egg->actor.world.pos = ToGameUnits(source->position);
    egg->actor.prevPos = ToGameUnits(source->previousPosition);
}

static int32_t SpawnEggActor(PlayState* play, const BtEgg* source) {
    for (int32_t slot = 0; slot < MAX_EGGS; slot++) {
        if (sEggActors[slot] != NULL) {
            continue;
        }

        const Vec3f position = ToGameUnits(source->position);
        TooieEgg* egg = (TooieEgg*)Actor_Spawn(&play->actorCtx, play, sEggActorId, position.x, position.y, position.z,
                                               0, 0, 0, (int16_t)source->type);

        if (egg == NULL) {
            return -1;
        }
        sEggActors[slot] = egg;
        TooieStoryEggs_PayForEgg(source->type);
        return slot;
    }
    return -1;
}

// Every libbt egg gets an actor that carries its collider and draws it; an egg libbt ended takes its actor along.
static void SyncEggActors(PlayState* play) {
    BtEgg eggs[MAX_EGGS];
    const uint32_t count = bt_get_eggs(eggs, MAX_EGGS);
    bool isListed[MAX_EGGS] = { false };

    for (uint32_t index = 0; index < count; index++) {
        int32_t slot = FindEggSlot(eggs[index].id);

        if (slot < 0) {
            slot = SpawnEggActor(play, &eggs[index]);
        }
        if (slot >= 0) {
            isListed[slot] = true;
            PlaceEggActor(sEggActors[slot], &eggs[index]);
        }
    }
    for (int32_t slot = 0; slot < MAX_EGGS; slot++) {
        if (sEggActors[slot] != NULL && !isListed[slot]) {
            Actor_Kill(&sEggActors[slot]->actor);
            sEggActors[slot] = NULL;
        }
    }
}

static int32_t SpawnBlastActor(PlayState* play, const BtExplosion* source) {
    for (int32_t slot = 0; slot < MAX_BLASTS; slot++) {
        if (sBlastActors[slot] != NULL) {
            continue;
        }

        const Vec3f position = ToGameUnits(source->position);
        TooieBlast* blast = (TooieBlast*)Actor_Spawn(&play->actorCtx, play, sBlastActorId, position.x, position.y,
                                                     position.z, 0, 0, 0, BLAST_PARAMS);

        if (blast == NULL) {
            return -1;
        }
        sBlastActors[slot] = blast;
        return slot;
    }
    return -1;
}

static void SyncBlastActors(PlayState* play) {
    BtExplosion blasts[MAX_BLASTS];
    const uint32_t count = bt_get_explosions(blasts, MAX_BLASTS);
    bool isListed[MAX_BLASTS] = { false };

    for (uint32_t index = 0; index < count; index++) {
        int32_t slot = FindBlastSlot(blasts[index].id);

        if (slot < 0) {
            slot = SpawnBlastActor(play, &blasts[index]);
        }
        if (slot >= 0) {
            isListed[slot] = true;
            sBlastActors[slot]->blast = blasts[index];
            sBlastActors[slot]->actor.world.pos = ToGameUnits(blasts[index].position);
        }
    }
    for (int32_t slot = 0; slot < MAX_BLASTS; slot++) {
        if (sBlastActors[slot] != NULL && !isListed[slot]) {
            Actor_Kill(&sBlastActors[slot]->actor);
            sBlastActors[slot] = NULL;
        }
    }
}

static void AgeDetonation(void) {
    if (sDetonation.actor == NULL) {
        return;
    }
    sDetonation.secondsLeft -= Tooie_GetDeltaSeconds();
    if (sDetonation.secondsLeft <= 0.0f) {
        Actor_Kill(&sDetonation.actor->actor);
        sDetonation.actor = NULL;
    }
}

void TooieEggs_Detonate(PlayState* play, const float position[3], float radius) {
    if (sBlastActorId < 0) {
        return;
    }
    if (sDetonation.actor == NULL) {
        const Vec3f center = ToGameUnits(position);

        sDetonation.actor = (TooieBlast*)Actor_Spawn(&play->actorCtx, play, sBlastActorId, center.x, center.y, center.z,
                                                     0, 0, 0, BLAST_PARAMS);
    }
    if (sDetonation.actor == NULL) {
        return;
    }
    sDetonation.secondsLeft = DETONATION_SECONDS;
    sDetonation.actor->actor.world.pos = ToGameUnits(position);
    sDetonation.actor->blast.radius = radius;
    memcpy(sDetonation.actor->blast.position, position, sizeof(sDetonation.actor->blast.position));
}

void TooieEggs_DetonateInMouth(PlayState* play, Vec3f mouth) {
    float position[3];

    Tooie_ToTooieUnits(mouth, position);
    TooieEggs_Detonate(play, position, MOUTH_BLAST_RADIUS);
}

void TooieEggs_Update(PlayState* play) {
    if (sEggActorId < 0 || sBlastActorId < 0) {
        return;
    }
    ReportHits();
    ShowTargets(play);
    bt_step_eggs(Tooie_GetDeltaSeconds());
    CountEvents();
    SyncEggActors(play);
    SyncBlastActors(play);
    AgeDetonation();
}

// The scene's actors are gone with it; libbt's eggs would otherwise respawn there in the next scene.
void TooieEggs_Clear(void) {
    bt_clear_eggs();
    for (int32_t index = 0; index < MAX_EGGS; index++) {
        sEggActors[index] = NULL;
    }
    for (int32_t index = 0; index < MAX_BLASTS; index++) {
        sBlastActors[index] = NULL;
    }
    sDetonation = (Detonation){ 0 };
}

uint32_t TooieEggs_CountFired(void) {
    uint32_t fired = 0;

    for (int32_t eggType = 0; eggType < EGG_TYPE_KINDS; eggType++) {
        fired += sEventCounts[BT_EGG_EVENT_FIRED][eggType];
    }
    return fired;
}

uint32_t TooieEggs_CountEvents(BtEggEventType type, BtEggType eggType) {
    if ((uint32_t)type >= EGG_EVENT_KINDS || (uint32_t)eggType >= EGG_TYPE_KINDS) {
        return 0;
    }
    return sEventCounts[type][eggType];
}

uint32_t TooieEggs_CountReportedHits(void) {
    return sReportedHits;
}

static void ForgetSceneEggs(int16_t sceneNum) {
    TooieEggs_Clear();
}

static int16_t RegisterActor(const SOHModApi* api, const char* key, const char* description, ActorCategory category,
                             size_t instanceSize, ActorFunc init, ActorFunc destroy, ActorFunc update, ActorFunc draw) {
    SOHActorDefinition definition = { 0 };

    definition.structSize = sizeof(definition);
    definition.key = key;
    definition.description = description;
    definition.category = category;
    definition.objectId = OBJECT_GAMEPLAY_KEEP;
    definition.instanceSize = instanceSize;
    definition.init = init;
    definition.destroy = destroy;
    definition.update = update;
    definition.draw = draw;
    return api->RegisterActor(&definition);
}

void TooieEggs_Register(const SOHModApi* api) {
    if (!SOH_MOD_API_HAS(api, RegisterActor)) {
        return;
    }
    for (int32_t index = 0; index < EGG_SWEEP_SPHERES; index++) {
        sEggElementInit[index] = (ColliderJntSphElementInit){
            { ELEMTYPE_UNK0,
              { DMG_SLINGSHOT, 0, EGG_DAMAGE },
              { 0, 0, 0 },
              TOUCH_ON | TOUCH_SFX_NORMAL,
              BUMP_NONE,
              OCELEM_NONE },
            { 0, { { 0, 0, 0 }, 0 }, 100 },
        };
    }
    sEggActorId = RegisterActor(api, EGG_KEY, "Kazooie's Banjo-Tooie egg", ACTORCAT_MISC, sizeof(TooieEgg), InitEgg,
                                DestroyEgg, UpdateEgg, DrawEgg);
    sBlastActorId = RegisterActor(api, BLAST_KEY, "A Banjo-Tooie egg explosion", ACTORCAT_EXPLOSIVE, sizeof(TooieBlast),
                                  InitBlast, DestroyBlast, UpdateBlast, NULL);
    SOH_REGISTER_HOOK(api, OnSceneInit, ForgetSceneEggs);
}
