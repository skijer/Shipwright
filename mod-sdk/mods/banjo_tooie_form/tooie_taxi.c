#include "tooie_taxi.h"

#include <math.h>

#include "overlays/actors/ovl_En_Ru1/z_en_ru1.h"

#include "tooie_body.h"

#define TRANSFORM_BANJO 0xA
#define BS_TAXI_ENTER 0x122
#define BS_TAXI_HOLD_OUT 0x129
#define BS_SACK_ENTER 0x163
#define BS_SNOOZE_EXIT 0x172
#define SCOOP_AHEAD 34.0f
#define SCOOP_REACH 34.0f
#define SCOOP_HEIGHT 45.0f
// The passenger keeps clear of the room it came from: a room change clears away its actors, not those of every room.
#define EVERY_ROOM (-1)
#define FLOOR_PROBE_RISE 40.0f
// EnRu1's actions: sitting where Link may lift her, and squirming in his arms at the sight of the Sapphire.
#define RUTO_ACTION_LIFTABLE 27
#define RUTO_ACTION_SEES_SAPPHIRE 34
#define RUTO_RIDE_HEIGHT 50.0f

typedef struct Passenger {
    Actor* actor;
    Vec3f start;
    Vec3f scale;
    uint32_t attentionFlag;
    s8 room;
    bool isStowed;
} Passenger;

static const int16_t kPassengerIds[] = {
    ACTOR_EN_NIW,    ACTOR_OBJ_TSUBO, ACTOR_EN_TUBO_TRAP, ACTOR_EN_ISHI,    ACTOR_OBJ_KIBAKO, ACTOR_EN_BOM,
    ACTOR_EN_BOMBF,  ACTOR_EN_FISH,   ACTOR_EN_INSECT,    ACTOR_EN_FIREFLY, ACTOR_EN_TITE,    ACTOR_EN_SKB,
    ACTOR_EN_DODOJR, ACTOR_EN_BILI,   ACTOR_EN_GOMA,      ACTOR_EN_REEBA,   ACTOR_EN_CROW,
};
static const uint8_t kPassengerCategories[] = { ACTORCAT_PROP, ACTORCAT_ENEMY, ACTORCAT_EXPLOSIVE, ACTORCAT_BG,
                                                ACTORCAT_ITEMACTION, ACTORCAT_NPC };

static Passenger sPassenger;
static bool sIsHeldForSwitch;

static bool IsRuto(const Actor* actor) {
    return actor != NULL && actor->id == ACTOR_EN_RU1;
}

static bool IsPassengerKind(const Actor* actor) {
    if (IsRuto(actor)) {
        return ((const EnRu1*)actor)->action == RUTO_ACTION_LIFTABLE;
    }
    for (int32_t index = 0; index < ARRAY_COUNT(kPassengerIds); index++) {
        if (actor->id == kPassengerIds[index]) {
            // A field rock is small with an even type, a boulder with an odd one.
            return actor->id != ACTOR_EN_ISHI || (actor->params & 1) == 0;
        }
    }
    return false;
}

static float MeasureDistanceTo(const Actor* actor, Vec3f point) {
    const float dx = actor->world.pos.x - point.x;
    const float dz = actor->world.pos.z - point.z;

    return sqrtf(dx * dx + dz * dz);
}

static Actor* FindPassenger(PlayState* play, const BtPlayerState* state) {
    const float yaw = state->facingYaw * TOOIE_RADIANS_PER_DEGREE;
    const Vec3f feet = Tooie_ToGameUnits(state->position);
    const Vec3f scoop = { feet.x + sinf(yaw) * SCOOP_AHEAD, feet.y, feet.z + cosf(yaw) * SCOOP_AHEAD };
    Actor* nearest = NULL;
    float nearestDistance = SCOOP_REACH;

    for (int32_t index = 0; index < ARRAY_COUNT(kPassengerCategories); index++) {
        for (Actor* actor = play->actorCtx.actorLists[kPassengerCategories[index]].head; actor != NULL;
             actor = actor->next) {
            const float distance = MeasureDistanceTo(actor, scoop);

            if (actor->update == NULL || actor->parent != NULL || !IsPassengerKind(actor) ||
                distance >= nearestDistance || fabsf(actor->world.pos.y - feet.y) > SCOOP_HEIGHT) {
                continue;
            }
            nearest = actor;
            nearestDistance = distance;
        }
    }
    return nearest;
}

// Ruto follows her own story in the pack as in Link's arms: she tells both by her parent.
static void TakeAboard(PlayState* play, Actor* actor) {
    sPassenger.actor = actor;
    sPassenger.start = actor->world.pos;
    sPassenger.scale = actor->scale;
    sPassenger.attentionFlag = actor->flags & ACTOR_FLAG_ATTENTION_ENABLED;
    sPassenger.room = actor->room;
    sPassenger.isStowed = false;
    actor->flags &= ~ACTOR_FLAG_ATTENTION_ENABLED;
    actor->room = EVERY_ROOM;
    if (IsRuto(actor)) {
        actor->parent = &GET_PLAYER(play)->actor;
    }
}

static void MoveIntoPack(const BtTaxiLift* lift) {
    const Vec3f pack = Tooie_ToGameUnits(lift->packPosition);
    Actor* actor = sPassenger.actor;

    actor->world.pos.x = sPassenger.start.x + (pack.x - sPassenger.start.x) * lift->toPack;
    actor->world.pos.y = sPassenger.start.y + (pack.y - sPassenger.start.y) * lift->toPack;
    actor->world.pos.z = sPassenger.start.z + (pack.z - sPassenger.start.z) * lift->toPack;
    actor->scale.x = sPassenger.scale.x * lift->scale;
    actor->scale.y = sPassenger.scale.y * lift->scale;
    actor->scale.z = sPassenger.scale.z * lift->scale;
}

static void PutDownAt(PlayState* play, Vec3f position, s16 yaw) {
    Actor* actor = sPassenger.actor;
    CollisionPoly* poly;
    Vec3f probe = { position.x, position.y + FLOOR_PROBE_RISE, position.z };
    const float floor = BgCheck_EntityRaycastFloor1(&play->colCtx, &poly, &probe);

    position.y = (floor > BGCHECK_Y_MIN) ? floor : position.y;
    actor->world.pos = position;
    actor->prevPos = position;
    actor->home.pos = position;
    actor->world.rot.y = yaw;
    actor->shape.rot.y = yaw;
    actor->velocity = (Vec3f){ 0.0f, 0.0f, 0.0f };
    actor->speedXZ = 0.0f;
    actor->scale = sPassenger.scale;
    actor->flags |= sPassenger.attentionFlag;
    actor->room = (sPassenger.room == EVERY_ROOM) ? EVERY_ROOM : play->roomCtx.curRoom.num;
    if (IsRuto(actor)) {
        actor->parent = NULL;
    }
    sPassenger = (Passenger){ 0 };
}

void TooieTaxi_PutDown(PlayState* play) {
    const Player* player = GET_PLAYER(play);

    if (sPassenger.actor != NULL) {
        PutDownAt(play, player->actor.world.pos, player->actor.shape.rot.y);
    }
}

void TooieTaxi_Follow(PlayState* play, BtBanjo* banjo, const BtPlayerState* state) {
    BtTaxiRelease release;
    BtTaxiLift lift;

    if (sPassenger.actor == NULL) {
        Actor* found = bt_banjo_is_taxi_scooping(banjo) ? FindPassenger(play, state) : NULL;

        if (found != NULL && bt_banjo_load_taxi(banjo)) {
            TakeAboard(play, found);
        } else if (bt_banjo_is_taxi_loaded(banjo)) {
            bt_banjo_empty_taxi(banjo);
        }
        return;
    }
    if (bt_take_taxi_release(&release)) {
        PutDownAt(play, Tooie_ToGameUnits(release.position), (s16)(release.yaw * TOOIE_BINANG_PER_DEGREE));
        return;
    }
    if (state->transformation != TRANSFORM_BANJO || !bt_banjo_is_taxi_loaded(banjo)) {
        TooieTaxi_PutDown(play);
        bt_banjo_empty_taxi(banjo);
        return;
    }
    if (bt_banjo_get_taxi_lift(banjo, &lift)) {
        MoveIntoPack(&lift);
        return;
    }
    sPassenger.isStowed = true;
    sPassenger.actor->world.pos = Tooie_ToGameUnits(state->position);
    if (IsRuto(sPassenger.actor)) {
        sPassenger.actor->world.pos.y += RUTO_RIDE_HEIGHT;
        sPassenger.actor->shape.rot.y = GET_PLAYER(play)->actor.shape.rot.y;
    }
}

bool TooieTaxi_IsPackInUse(void) {
    BtPlayerState state;
    BtView view;

    if (!TooieBody_ReadState(&state, &view)) {
        return false;
    }
    return (state.stateId >= BS_TAXI_ENTER && state.stateId <= BS_TAXI_HOLD_OUT) ||
           (state.stateId >= BS_SACK_ENTER && state.stateId <= BS_SNOOZE_EXIT);
}

const Actor* TooieTaxi_GetPassenger(void) {
    return sPassenger.actor;
}

static void KeepAsleep(void* actor, bool* shouldUpdate) {
    if (actor == sPassenger.actor && !IsRuto(actor)) {
        *shouldUpdate = false;
    }
}

// Jabu-Jabu's heavy switch sinks only under a Link who holds Ruto.
static void HoldRutoForSwitch(void* actor, bool* shouldUpdate) {
    Player* player = GET_PLAYER(gPlayState);

    if (IsRuto(sPassenger.actor) && player->heldActor == NULL) {
        player->heldActor = sPassenger.actor;
        sIsHeldForSwitch = true;
    }
}

static void LetGoAfterSwitch(void* actor) {
    if (sIsHeldForSwitch) {
        GET_PLAYER(gPlayState)->heldActor = NULL;
        sIsHeldForSwitch = false;
    }
}

// The randomizer's own guard looks at Link's hands: a kidnapped Ruto must not go back into Bigocto's room.
static void KeepRutoFromBigocto(bool* should, va_list args) {
    va_list doorArgs;

    va_copy(doorArgs, args);
    (void)va_arg(doorArgs, Player*);
    const Actor* door = va_arg(doorArgs, Actor*);
    const int32_t doorIndex = GET_TRANSITION_ACTOR_INDEX(door);

    va_end(doorArgs);
    if (IS_RANDO && IsRuto(sPassenger.actor) && gPlayState->sceneNum == SCENE_JABU_JABU &&
        Flags_GetInfTable(INFTABLE_146) && (doorIndex == 21 || doorIndex == 3)) {
        *should = false;
    }
}

static void HideInPack(Actor* actor, PlayState* play, bool* shouldDraw) {
    if (actor != sPassenger.actor || !sPassenger.isStowed) {
        return;
    }
    if (IsRuto(actor) && ((EnRu1*)actor)->action == RUTO_ACTION_SEES_SAPPHIRE) {
        return;
    }
    *shouldDraw = false;
}

static void ForgetPassenger(void* actor) {
    if (actor == sPassenger.actor) {
        sPassenger = (Passenger){ 0 };
    }
}

static void ForgetOnSceneInit(int16_t sceneNum) {
    sPassenger = (Passenger){ 0 };
}

void TooieTaxi_Register(const SOHModApi* api) {
    SOH_REGISTER_HOOK(api, ShouldActorUpdate, KeepAsleep);
    SOH_REGISTER_HOOK_FOR_ID(api, ShouldActorUpdate, ACTOR_BG_BDAN_SWITCH, HoldRutoForSwitch);
    SOH_REGISTER_HOOK_FOR_ID(api, OnActorUpdate, ACTOR_BG_BDAN_SWITCH, LetGoAfterSwitch);
    api->RegisterVB(VB_JABU_PREVENT_RUTO_REENTER_BIGOCTO, KeepRutoFromBigocto);
    SOH_REGISTER_HOOK(api, OnActorDraw, HideInPack);
    SOH_REGISTER_HOOK(api, OnActorKill, ForgetPassenger);
    SOH_REGISTER_HOOK(api, OnActorDestroy, ForgetPassenger);
    SOH_REGISTER_HOOK(api, OnSceneInit, ForgetOnSceneInit);
}
