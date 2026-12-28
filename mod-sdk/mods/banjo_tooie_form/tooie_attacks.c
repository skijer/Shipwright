#include "tooie_attacks.h"

#include <math.h>

#include "tooie_best_hit.h"
#include "tooie_eggs.h"
#include "tooie_intangible.h"
#include "tooie_mumbo_pads.h"
#include "tooie_story_gates.h"
#include "tooie_transform.h"
#include "overlays/actors/ovl_Bg_Hidan_Dalm/z_bg_hidan_dalm.h"

#define HIT_KEY "banjo_tooie_form.hit"
#define MAX_HIT_ELEMENTS 8
#define STONY_TRANSFORMATION 0x8
#define NO_DAMAGE 0
#define TOTEM_REACH 65.0f
#define TOTEM_HEIGHT 30.0f
#define SMALLEST_SNOWBALL 1
// Game units a second: the van tops out at 360 and rolls to a stop below this.
#define GOLIATH_TRANSFORMATION 0xE
#define GOLIATH_STRIKE_FRAMES 4
#define KICK_SWEEP_RADIUS 70.0f
#define RAMMING_SPEED 110.0f
// libbt's own hit types (from BT_HIT_SONAR) take the bits after the game's 0x00-0x1F.
#define LIBBT_HIT_BIT_BASE 0x20
// Golden Goliath hits as the Fierce Deity's sword does (nei.fierce_deity swings Biggoron's flags with the player's
// sword quad damage), so every enemy's damage table reacts to it as to the Deity.
#define FIERCE_DEITY_SLASH_FLAGS DMG_SLASH_GIANT
#define FIERCE_DEITY_JUMP_FLAGS DMG_JUMP_GIANT
#define FIERCE_DEITY_SWORD_DAMAGE 1
// Game units past Banjo's body that a contact hit still reaches: about an enemy's own reach.
#define CONTACT_MARGIN 12.0f
#define MOUTH_REACH 60.0f
#define MOUTH_HEIGHT 140.0f

// What a hit type does to Hyrule: the damage flags OoT's actors read and how hard it lands.
typedef struct HitEffect {
    uint32_t damageFlags;
    uint8_t damage;
} HitEffect;

typedef struct TooieHit {
    Actor actor;
    ColliderJntSph collider;
    ColliderJntSphElement elements[MAX_HIT_ELEMENTS];
} TooieHit;

static ColliderJntSphElementInit sHitElementInit[MAX_HIT_ELEMENTS];

static ColliderJntSphInit sHitColliderInit = {
    { COLTYPE_NONE, AT_ON | AT_TYPE_PLAYER, AC_NONE, OC1_NONE, OC2_NONE, COLSHAPE_JNTSPH },
    MAX_HIT_ELEMENTS,
    sHitElementInit,
};

static int16_t sHitActorId = -1;
static TooieHit* sHitActor;
static int32_t sElementHitTypes[MAX_HIT_ELEMENTS];
static uint64_t sLandedHitTypes;
static int32_t sTransformation;
static int32_t sHealth;
static int32_t sMaxHealth;
static float sSpeed;
static int32_t sGoliathStrikeFrames;

static Vec3f ToGameUnits(const float position[3]) {
    const Vec3f game = { position[0] * TOOIE_GAME_UNITS_PER_BT_UNIT, position[1] * TOOIE_GAME_UNITS_PER_BT_UNIT,
                         position[2] * TOOIE_GAME_UNITS_PER_BT_UNIT };

    return game;
}

static HitEffect MakeEffect(uint32_t damageFlags, uint8_t damage) {
    const HitEffect effect = { damageFlags, damage };

    return effect;
}

// The snowball hits as hard as it is big: rolled up to full size, it smashes boulders as the hammer does.
static HitEffect FindSnowballEffect(void) {
    if (sHealth >= sMaxHealth) {
        return MakeEffect(DMG_HAMMER_SWING, 4);
    }
    if (sHealth > SMALLEST_SNOWBALL) {
        return MakeEffect(DMG_HAMMER_SWING, 2);
    }
    return MakeEffect(DMG_SLASH_KOKIRI, 1);
}

// Only the Master Sword finishes Ganon off, and Banjo leaves his sheathed: there his own blows strike as it does.
static bool IsStrikingForMasterSword(void) {
    return gPlayState->sceneNum == SCENE_GANON_BOSS && CHECK_OWNED_EQUIP(EQUIP_TYPE_SWORD, EQUIP_INV_SWORD_MASTER);
}

static HitEffect FindSwordEffect(void) {
    return MakeEffect(IsStrikingForMasterSword() ? DMG_SLASH_MASTER : DMG_SLASH_KOKIRI, 1);
}

// The van runs over what it drives into; parked or creeping along it only nudges.
static HitEffect FindVanEffect(void) {
    return sSpeed > RAMMING_SPEED ? MakeEffect(DMG_SLASH_MASTER, 2) : MakeEffect(0, NO_DAMAGE);
}

// Golden Goliath lands like the Fierce Deity; sonar and roars stun as a Deku Nut does, StrikeInWonderwing picks each
// target's own type. The T-Rexes' bodies and a plain jump's landing hurt nothing.
static HitEffect FindHitEffect(int32_t hitType) {
    switch (hitType) {
        case BT_HIT_BEAK_BUSTER:
            return MakeEffect(DMG_HAMMER_JUMP, 2);
        // The Fire Temple's totem only knows the hammer's swing.
        case BT_HIT_BILL_DRILL:
            return MakeEffect(DMG_HAMMER_JUMP | DMG_HAMMER_SWING, 2);
        case BT_HIT_BARGE:
            return sTransformation == STONY_TRANSFORMATION ? MakeEffect(DMG_HAMMER_SWING, 2)
                                                           : MakeEffect(DMG_SLASH_KOKIRI, 1);
        case BT_HIT_BEAK_BOMB:
            return MakeEffect(DMG_HAMMER_SWING, 4);
        case BT_HIT_PECK:
        case BT_HIT_LIGHT_PECK:
        case BT_HIT_RAT_A_TAT_RAP:
        case BT_HIT_WING_WHACK:
        case BT_HIT_PACK_WHACK:
        case BT_HIT_CROC_BITE:
            return FindSwordEffect();
        case BT_HIT_BREEGULL_BASH:
        case BT_HIT_TAXI_PACK:
            return MakeEffect(DMG_SLASH_MASTER, 2);
        case BT_HIT_TALON_TORPEDO:
            return MakeEffect(DMG_EXPLOSIVE | DMG_SLASH_MASTER | TooieStoryGates_GetTorpedoFlags(), 8);
        case BT_HIT_WONDERWING:
            return MakeEffect(TOOIE_BEST_HIT_ALL_FLAGS, NO_DAMAGE);
        case BT_HIT_SNOWBALL:
            return FindSnowballEffect();
        case BT_HIT_VAN:
            return FindVanEffect();
        case BT_HIT_GOLIATH_KICK:
            return MakeEffect(FIERCE_DEITY_SLASH_FLAGS, FIERCE_DEITY_SWORD_DAMAGE);
        case BT_HIT_GOLIATH_STOMP:
            return MakeEffect(FIERCE_DEITY_JUMP_FLAGS, FIERCE_DEITY_SWORD_DAMAGE);
        case BT_HIT_MUMBO_WAND:
            return MakeEffect(DMG_SLASH_MASTER, 2);
        case BT_HIT_DETONATOR:
            return MakeEffect(DMG_EXPLOSIVE, 8);
        case BT_HIT_FLAME:
            return MakeEffect(DMG_ARROW_FIRE, 2);
        case BT_HIT_SONAR:
        case BT_HIT_ROAR:
            return MakeEffect(DMG_DEKU_NUT, NO_DAMAGE);
        case BT_HIT_NONE:
        case BT_HIT_FALLING:
        case BT_HIT_BABY_T_REX:
        case BT_HIT_DADDY_T_REX:
        default:
            return MakeEffect(0, NO_DAMAGE);
    }
}

static void InitHit(Actor* actor, PlayState* play) {
    TooieHit* hit = (TooieHit*)actor;

    actor->flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED;
    Collider_InitJntSph(play, &hit->collider);
    Collider_SetJntSph(play, &hit->collider, actor, &sHitColliderInit, hit->elements);
    hit->collider.count = 0;
}

static void DestroyHit(Actor* actor, PlayState* play) {
    TooieHit* hit = (TooieHit*)actor;

    Collider_DestroyJntSph(play, &hit->collider);
    if (sHitActor == hit) {
        sHitActor = NULL;
    }
}

// Banjo's step fills the collider; the update only has to exist, as the game deletes actors without one.
static void UpdateHit(Actor* actor, PlayState* play) {
}

static bool EnsureHitActor(PlayState* play, Vec3f position) {
    if (sHitActor != NULL) {
        return true;
    }
    if (sHitActorId < 0) {
        return false;
    }
    sHitActor =
        (TooieHit*)Actor_Spawn(&play->actorCtx, play, sHitActorId, position.x, position.y, position.z, 0, 0, 0, 0);
    return sHitActor != NULL;
}

static void SetElement(ColliderJntSphElement* element, const BtHitSphere* sphere, HitEffect effect) {
    const Vec3f center = ToGameUnits(sphere->position);
    Sphere16* world = &element->dim.worldSphere;

    element->info.toucher.dmgFlags = effect.damageFlags;
    element->info.toucher.damage = effect.damage;
    element->info.toucherFlags = TOUCH_ON | TOUCH_SFX_NORMAL;
    element->info.atHitInfo = NULL;
    world->center.x = (int16_t)center.x;
    world->center.y = (int16_t)center.y;
    world->center.z = (int16_t)center.z;
    world->radius = (int16_t)(sphere->radius * TOOIE_GAME_UNITS_PER_BT_UNIT);
}

static bool IsWonderwingOut(void) {
    return sHitActor != NULL && sHitActor->collider.count > 0 && sElementHitTypes[0] == BT_HIT_WONDERWING;
}

// King Dodongo only opens up once he swallows something that explodes, and he holds his mouth high above Banjo.
static void FeedKingDodongo(PlayState* play, const BtPlayerState* state) {
    const Vec3f banjo = Tooie_ToGameUnits(state->position);
    Vec3f mouth;

    if (TooieEggs_FindDodongoMouth(play, &mouth) && hypotf(mouth.x - banjo.x, mouth.z - banjo.z) < MOUTH_REACH &&
        mouth.y - banjo.y < MOUTH_HEIGHT) {
        TooieEggs_DetonateInMouth(play, mouth);
    }
}

// Wonderwing's sphere only finds targets: each one takes a hit of its own instead of the sphere's.
static void StrikeInWonderwing(bool* shouldHit, va_list args) {
    const Collider* attack = va_arg(args, const Collider*);
    Collider* target = va_arg(args, Collider*);

    if (!IsWonderwingOut() || attack != &sHitActor->collider.base) {
        return;
    }
    *shouldHit = false;

    ColliderJntSphElement* element = &sHitActor->elements[0];

    if (TooieBestHit_Strike(gPlayState, &sHitActor->actor, &element->dim.worldSphere, target)) {
        element->info.toucherFlags |= TOUCH_HIT;
    }
}

static void NoteLandedHits(const TooieHit* hit) {
    for (int32_t index = 0; index < hit->collider.count; index++) {
        if (hit->elements[index].info.toucherFlags & TOUCH_HIT) {
            sLandedHitTypes |= TooieAttacks_GetHitBit(sElementHitTypes[index]);
        }
    }
}

// Detonations also go off as an explosive actor, which bomb walls that look for nearby bombs find.
static void DetonateBlasts(PlayState* play, const BtHitSphere* spheres, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if (spheres[index].hitType == BT_HIT_DETONATOR) {
            TooieEggs_Detonate(play, spheres[index].position, spheres[index].radius);
        }
    }
}

static bool HasHitType(const BtHitSphere* spheres, uint32_t count, int32_t hitType) {
    for (uint32_t index = 0; index < count; index++) {
        if (spheres[index].hitType == hitType) {
            return true;
        }
    }
    return false;
}

static void TrackGoliathStrike(const BtHitSphere* spheres, uint32_t count) {
    if (HasHitType(spheres, count, BT_HIT_GOLIATH_KICK) || HasHitType(spheres, count, BT_HIT_GOLIATH_STOMP)) {
        sGoliathStrikeFrames = GOLIATH_STRIKE_FRAMES;
    } else if (sGoliathStrikeFrames > 0) {
        sGoliathStrikeFrames--;
    }
}

bool TooieAttacks_IsGoliath(void) {
    return sTransformation == GOLIATH_TRANSFORMATION;
}

bool TooieAttacks_IsGoliathStriking(void) {
    return TooieAttacks_IsGoliath() && sGoliathStrikeFrames > 0;
}

// Wonderwing's body spheres hug Banjo, while the game's enemies keep their colliders further off than Banjo-Tooie's
// do: one sphere around the whole body lets touching him land the blow, as in Banjo-Tooie.
static BtHitSphere MakeContactSphere(const BtPlayerState* state) {
    const float halfHeight = TooieTransform_GetBodyHeight() * 0.5f;
    const float reach = fmaxf(TooieTransform_GetBodyRadius(), halfHeight) + CONTACT_MARGIN;
    BtHitSphere contact = { BT_HIT_WONDERWING };

    contact.position[0] = state->position[0];
    contact.position[1] = state->position[1] + halfHeight * TOOIE_BT_UNITS_PER_GAME_UNIT;
    contact.position[2] = state->position[2];
    contact.radius = reach * TOOIE_BT_UNITS_PER_GAME_UNIT;
    return contact;
}

// The foot swings high over a boss lying down: the kick also sweeps the ground under it.
static BtHitSphere MakeKickSweep(const BtHitSphere* kick, const BtPlayerState* state) {
    BtHitSphere sweep = *kick;

    sweep.radius = KICK_SWEEP_RADIUS * TOOIE_BT_UNITS_PER_GAME_UNIT;
    sweep.position[1] = state->position[1] + sweep.radius * 0.5f;
    return sweep;
}

static int32_t AddElement(PlayState* play, int32_t elementCount, const BtHitSphere* sphere) {
    const HitEffect effect = FindHitEffect(sphere->hitType);

    if (elementCount >= MAX_HIT_ELEMENTS || effect.damageFlags == 0 ||
        !EnsureHitActor(play, ToGameUnits(sphere->position))) {
        return elementCount;
    }
    sElementHitTypes[elementCount] = sphere->hitType;
    SetElement(&sHitActor->elements[elementCount], sphere, effect);
    return elementCount + 1;
}

// The last blow looks for the sword swinging in Link's hand instead of a hit.
static void SwingMasterSword(PlayState* play, bool isStriking) {
    static bool sIsSwinging;
    static int8_t sHeldBefore;
    Player* player = GET_PLAYER(play);

    if (isStriking && !sIsSwinging) {
        sHeldBefore = player->heldItemAction;
        player->heldItemAction = PLAYER_IA_SWORD_MASTER;
    }
    if (!isStriking && sIsSwinging) {
        player->heldItemAction = sHeldBefore;
        player->meleeWeaponState = 0;
    }
    sIsSwinging = isStriking;
    if (isStriking) {
        player->meleeWeaponState = 1;
    }
}

void TooieAttacks_Update(PlayState* play, const BtHitSphere* spheres, uint32_t count, const BtPlayerState* state) {
    const bool isWonderwing = HasHitType(spheres, count, BT_HIT_WONDERWING);
    int32_t elementCount = 0;

    sTransformation = state->transformation;
    sHealth = state->health;
    sMaxHealth = state->maxHealth;
    sSpeed = hypotf(state->velocity[0], state->velocity[2]) * TOOIE_GAME_UNITS_PER_BT_UNIT;
    TrackGoliathStrike(spheres, count);
    if (sHitActor != NULL) {
        NoteLandedHits(sHitActor);
    }
    DetonateBlasts(play, spheres, count);
    if (isWonderwing) {
        const BtHitSphere contact = MakeContactSphere(state);

        elementCount = AddElement(play, elementCount, &contact);
        FeedKingDodongo(play, state);
    }
    TooieIntangible_Set(isWonderwing || TooieStoryGates_IsShielded() || TooieMumboPads_IsDancing());
    for (uint32_t index = 0; index < count && !isWonderwing; index++) {
        elementCount = AddElement(play, elementCount, &spheres[index]);
        if (spheres[index].hitType == BT_HIT_GOLIATH_KICK) {
            const BtHitSphere sweep = MakeKickSweep(&spheres[index], state);

            elementCount = AddElement(play, elementCount, &sweep);
        }
    }
    SwingMasterSword(play, elementCount > 0 && IsStrikingForMasterSword());
    if (sHitActor == NULL) {
        return;
    }
    sHitActor->collider.count = elementCount;
    sHitActor->actor.world.pos = ToGameUnits(state->position);
    if (elementCount > 0) {
        sHitActor->collider.base.atFlags &= ~AT_HIT;
        CollisionCheck_SetAT(play, &play->colChkCtx, &sHitActor->collider.base);
    }
}

bool TooieAttacks_IsInvulnerable(const BtBanjo* banjo, const BtPlayerState* state) {
    return state->maxHealth == 0 || bt_banjo_is_invulnerable(banjo);
}

uint64_t TooieAttacks_GetHitBit(int32_t hitType) {
    const int32_t bit = (hitType >= BT_HIT_SONAR) ? LIBBT_HIT_BIT_BASE + (hitType - BT_HIT_SONAR) : hitType;

    return (bit >= 0 && bit < 64) ? (1ull << bit) : 0;
}

uint64_t TooieAttacks_TakeLandedHitTypes(void) {
    const uint64_t landed = sLandedHitTypes;

    sLandedHitTypes = 0;
    return landed;
}

// The scene takes its actors along (DestroyHit forgets this one); leaving the form must not leave the collider behind.
void TooieAttacks_Clear(void) {
    sTransformation = 0;
    sGoliathStrikeFrames = 0;
    TooieIntangible_Set(false);
    if (sHitActor != NULL) {
        Actor_Kill(&sHitActor->actor);
        sHitActor = NULL;
    }
}

static bool IsHammering(void) {
    for (int32_t index = 0; sHitActor != NULL && index < sHitActor->collider.count; index++) {
        if (sHitActor->elements[index].info.toucher.dmgFlags & DMG_HAMMER_SWING) {
            return true;
        }
    }
    return false;
}

// The Fire Temple's totem also asks for Link's hammer animation, and Banjo's beak drills short of its sides.
static void BreakTotem(bool* shouldBreak, va_list args) {
    BgHidanDalm* totem = va_arg(args, BgHidanDalm*);
    const Player* player = GET_PLAYER(gPlayState);
    const Actor* actor = &totem->dyna.actor;
    const s16 side = Actor_WorldYawTowardActor(&totem->dyna.actor, (Actor*)&player->actor) - actor->shape.rot.y;

    if (!IsHammering() || !(player->actor.bgCheckFlags & BGCHECKFLAG_GROUND) || Player_InCsMode(gPlayState) ||
        actor->xzDistToPlayer > TOTEM_REACH || fabsf(actor->yDistToPlayer) > TOTEM_HEIGHT) {
        return;
    }
    // The totem flies off from the side that was hit.
    if (side > 0) {
        totem->collider.elements[0].info.bumperFlags |= BUMP_HIT;
    }
    *shouldBreak = true;
}

void TooieAttacks_Register(const SOHModApi* api) {
    SOHActorDefinition definition = { 0 };

    for (int32_t index = 0; index < MAX_HIT_ELEMENTS; index++) {
        sHitElementInit[index] = (ColliderJntSphElementInit){
            { ELEMTYPE_UNK0, { 0, 0, 0 }, { 0, 0, 0 }, TOUCH_ON | TOUCH_SFX_NORMAL, BUMP_NONE, OCELEM_NONE },
            { 0, { { 0, 0, 0 }, 0 }, 100 },
        };
    }
    TooieIntangible_Register(api);
    api->RegisterVB(VB_PERFORM_AC_COLLISION, StrikeInWonderwing);
    api->RegisterVB(VB_HAMMER_TOTEM_BREAK, BreakTotem);
    if (!SOH_MOD_API_HAS(api, RegisterActor)) {
        return;
    }
    definition.structSize = sizeof(definition);
    definition.key = HIT_KEY;
    definition.description = "Where a Banjo-Tooie move lands";
    definition.category = ACTORCAT_MISC;
    definition.objectId = OBJECT_GAMEPLAY_KEEP;
    definition.instanceSize = sizeof(TooieHit);
    definition.init = InitHit;
    definition.destroy = DestroyHit;
    definition.update = UpdateHit;
    sHitActorId = api->RegisterActor(&definition);
}
