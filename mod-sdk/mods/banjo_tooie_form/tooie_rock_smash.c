#include "tooie_rock_smash.h"

#include <math.h>

#include "tooie_transform.h"
#include "overlays/actors/ovl_En_Ishi/z_en_ishi.h"
#include "overlays/actors/ovl_Obj_Bombiwa/z_obj_bombiwa.h"
#include "overlays/actors/ovl_Obj_Hamishi/z_obj_hamishi.h"

#define TRANSFORM_DADDY_TREX 0x13
// Game units past the body a rock still breaks at: the game's push keeps the two from ever overlapping.
#define TOUCH_MARGIN 14.0f
#define ROLLING_BOULDER_RADIUS 58.0f
#define ROLLING_BOULDER_HEIGHT 118.0f
#define SILVER_ROCK_PARAM 1
// ObjHamishi_Update shakes on the first blow and breaks on the second.
#define HITS_BEFORE_BREAKING 1

// The actor's own function address, to compare with an actor's: a plain declaration gives the mod's jump to it.
#ifdef _WIN32
#define GAME_FUNCTION __declspec(dllimport)
#else
#define GAME_FUNCTION
#endif

GAME_FUNCTION void EnIshi_Wait(EnIshi* rock, PlayState* play);
void EnIshi_DropCollectible(EnIshi* rock, PlayState* play);
void EnIshi_SpawnFragmentsLarge(EnIshi* rock, PlayState* play);
void EnIshi_SpawnDustLarge(EnIshi* rock, PlayState* play);

static ColliderInfo sHammerBlow = { .toucher = { DMG_HAMMER_SWING, 0, 1 } };

typedef struct Body {
    Vec3f feet;
    float reach;
    float height;
} Body;

static bool IsTouching(const Body* body, Vec3f bottom, float radius, float height) {
    const float distance = hypotf(bottom.x - body->feet.x, bottom.z - body->feet.z);

    return distance < body->reach + radius && bottom.y < body->feet.y + body->height &&
           bottom.y + height > body->feet.y;
}

static bool IsTouchingCylinder(const Body* body, const Actor* rock, const ColliderCylinder* collider) {
    return IsTouching(body, rock->world.pos, collider->dim.radius, collider->dim.height);
}

// The rock's own update answers the hammer, so its switch, its drop and any randomizer check stay the game's.
static void StrikeWithHammer(ColliderCylinder* collider) {
    collider->base.acFlags |= AC_HIT;
    collider->info.acHitInfo = &sHammerBlow;
}

static void SpawnShatter(PlayState* play, Actor* rock) {
    func_80033480(play, &rock->world.pos, 140.0f, 6, 180, 90, 1);
    func_80033480(play, &rock->world.pos, 140.0f, 12, 80, 90, 1);
    SoundSource_PlaySfxAtFixedWorldPos(play, &rock->world.pos, 40, NA_SE_EV_WALL_BROKEN);
}

// The game only lets Link lift these; this is what EnIshi_LiftedUp and EnIshi_Fly do once one is thrown.
static void ShatterSilverRock(PlayState* play, EnIshi* rock) {
    EnIshi_DropCollectible(rock, play);
    Flags_SetSwitch(play, ((rock->actor.params >> 0xA) & 0x3C) | ((rock->actor.params >> 6) & 3));
    EnIshi_SpawnFragmentsLarge(rock, play);
    EnIshi_SpawnDustLarge(rock, play);
    SoundSource_PlaySfxAtFixedWorldPos(play, &rock->actor.world.pos, 40, NA_SE_EV_WALL_BROKEN);
    Actor_Kill(&rock->actor);
}

static void SmashStone(PlayState* play, const Body* body, EnIshi* rock) {
    if (rock->actionFunc != EnIshi_Wait || rock->actor.parent != NULL ||
        !IsTouchingCylinder(body, &rock->actor, &rock->collider)) {
        return;
    }
    if ((rock->actor.params & 1) == SILVER_ROCK_PARAM) {
        ShatterSilverRock(play, rock);
        return;
    }
    StrikeWithHammer(&rock->collider);
}

static void SmashBoulder(const Body* body, ObjBombiwa* boulder) {
    if (IsTouchingCylinder(body, &boulder->actor, &boulder->collider)) {
        StrikeWithHammer(&boulder->collider);
    }
}

static void SmashBronzeBoulder(const Body* body, ObjHamishi* boulder) {
    if (IsTouchingCylinder(body, &boulder->actor, &boulder->collider)) {
        boulder->hitCount = MAX(boulder->hitCount, HITS_BEFORE_BREAKING);
        StrikeWithHammer(&boulder->collider);
    }
}

static void SmashRollingBoulder(PlayState* play, const Body* body, Actor* boulder) {
    Vec3f bottom = boulder->world.pos;

    bottom.y -= ROLLING_BOULDER_HEIGHT * 0.5f;
    if (IsTouching(body, bottom, ROLLING_BOULDER_RADIUS, ROLLING_BOULDER_HEIGHT)) {
        SpawnShatter(play, boulder);
        Actor_Kill(boulder);
    }
}

static void Smash(PlayState* play, const Body* body, Actor* actor) {
    switch (actor->id) {
        case ACTOR_OBJ_BOMBIWA:
            SmashBoulder(body, (ObjBombiwa*)actor);
            break;
        case ACTOR_OBJ_HAMISHI:
            SmashBronzeBoulder(body, (ObjHamishi*)actor);
            break;
        case ACTOR_EN_ISHI:
            SmashStone(play, body, (EnIshi*)actor);
            break;
        case ACTOR_EN_GOROIWA:
            SmashRollingBoulder(play, body, actor);
            break;
        default:
            break;
    }
}

void TooieRockSmash_Follow(PlayState* play, const BtPlayerState* state) {
    if (state->transformation != TRANSFORM_DADDY_TREX || TooieTransform_IsTransforming()) {
        return;
    }

    const Body body = {
        .feet = Tooie_ToGameUnits(state->position),
        .reach = TooieTransform_GetBodyRadius() + TOUCH_MARGIN,
        .height = TooieTransform_GetBodyHeight(),
    };

    for (Actor* actor = play->actorCtx.actorLists[ACTORCAT_PROP].head; actor != NULL; actor = actor->next) {
        if (actor->update != NULL) {
            Smash(play, &body, actor);
        }
    }
}
