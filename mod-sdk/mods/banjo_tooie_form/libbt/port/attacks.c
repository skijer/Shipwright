#include "generated/entrypoints.h"
#undef _bstrexlarge_entrypoint_7
#define bstrexlarge_entrypoint_7 bstrexlarge_entrypoint_7_shared

#include <math.h>
#include <string.h>

#include "port.h"
#include "../bk/bk.h"
#include "fx.h"
#include "../decomp/include/transformations.h"
#include "../decomp/include/ba/flag.h"
#include "../decomp/include/ba/physics.h"
#include "../decomp/include/bs/state.h"
#include "../decomp/include/core2/1E66990.h"
#include "../decomp/include/core2/1E77A20.h"

/*
 * What the player's moves do to what they touch: func_8008EF3C, the hit type the game's actors read from the
 * player, the areas its moves swing (func_8008EEC4) and the submarine's sonar ring (overlays/ch/ping).
 */
#define BODY_SPHERE_COUNT 3
#define SWING_CAPACITY 8
#define STATE_BEAK_BARGE 0x13
#define STATE_BEAK_BOMB 0x2A
#define STATE_UNDERWATER_ATTACK 0x31
#define STATE_TAXI_PACK 0x124
#define STATE_FLAMETHROWER 0x18A
#define STATE_MUMBO_ZAP 0xF7
#define STATE_GOLIATH_KICK 0xFC
#define STATE_GOLIATH_STOMP 0xFB
#define STATE_DETONATE 0x10E
#define STATE_BABY_T_REX_ROAR 0x143
#define STATE_DADDY_T_REX_ROAR 0x14F
#define HIT_TYPE_UNDERWATER_ATTACK 0x7
#define HIT_TYPE_FIRST_PERSON 0x16
#define HURTING_FALL_SPEED (-1400.0f)
/* bstrexsmall/bstrexlarge_entrypoint_7: a T-Rex hits anything this near, and what it faces this far off. */
#define BABY_T_REX_REACH 200.0f
#define BABY_T_REX_ROAR_REACH 500.0f
#define DADDY_T_REX_REACH 400.0f
#define DADDY_T_REX_ROAR_REACH 1500.0f
/* func_8008EEC4's second argument: who swung the area hit. */
#define SWING_SOURCE_FLAME 0x26D
#define SWING_SOURCE_WAND 0x27D
/* chping: three rings, 0.4 s apart, grow from 0.5 to 30 times the ring model over three seconds. */
#define PING_RING_MODEL 0x6DF
#define PING_RING_COUNT 3
#define PING_RING_SPACING_SECONDS 0.4f
#define PING_GROW_SECONDS 3.0f
#define PING_LIFETIME_SECONDS 4.2f
#define PING_SMALLEST_RING 0.5f
#define PING_LARGEST_RING 30.0f
#define PING_SMALLEST_RADIUS 14.0f
#define PING_LARGEST_RADIUS 840.0f
#define PING_LIFT 60.0f
#define PING_RING_ALPHA 0.35f
/* chwandglow: model 0x6B6 on the wand's tip (attachment point 6), fading in over 0.4 s and flickering. */
#define WAND_TIP_POINT 6
#define WAND_GLOW_MODEL 0x6B6
#define WAND_GLOW_FADE_IN_SECONDS 0.4f
#define WAND_GLOW_FLICKER_SCALE 0.75f
#define WAND_GLOW_FRAME_SECONDS (1.0f / 30.0f)

typedef struct PlayerHits {
    BtHitSphere swings[SWING_CAPACITY];
    u32 swingCount;
    bool isPinging;
    f32 pingSeconds;
    bool isWandGlowing;
    f32 wandGlowSeconds;
} PlayerHits;

static PlayerHits hitsByController[LIBBT_MAX_CONTROLLERS];

PlayerState* character_getPlayerState(s32 index);
void player_getCoords(PlayerState* self, f32* position);
TransformationId player_getTransformation(PlayerState* self);
BanjoStateId bs_getCurrentState(PlayerState* self);
f32 yaw_get(PlayerState* self);

static PlayerHits* FindHits(const PlayerState* player)
{
    BtBanjo* banjo = FindBanjo(player);
    return banjo != NULL ? &hitsByController[banjo->controllerIndex] : NULL;
}

/* func_8008EE04: a move hurts only while its flag says the blow is out. */
static s32 PickWhileFlagged(PlayerState* self, s32 flag, s32 hitType)
{
    return baflag_isTrue(self, flag) ? hitType : BT_HIT_NONE;
}

static bool IsHurtingFall(PlayerState* self)
{
    return baphysics_get_vertical_velocity(self) < HURTING_FALL_SPEED && !player_isStable(self);
}

static s32 PickPairHitType(PlayerState* self, BanjoStateId state)
{
    s32* barge = (s32*)self->unk18;
    if (barge != NULL && *barge != 0) {
        return BT_HIT_BEAK_BOMB;
    }
    switch (state) {
        case 0x189:
            return PickWhileFlagged(self, 0x3E, BT_HIT_BREEGULL_BASH);
        case BS_STATE_E4_PACK_WHACK:
            return PickWhileFlagged(self, BA_FLAG_28, BT_HIT_PACK_WHACK);
        case BS_STATE_A9_GRIP_GRAB_ATTACK:
            return BT_HIT_RAT_A_TAT_RAP;
        case BS_STATE_B6_BILL_DRILL:
            return PickWhileFlagged(self, 0x22, BT_HIT_BILL_DRILL);
        case BS_STATE_F_BBUSTER:
            return PickWhileFlagged(self, BA_FLAG_21, BT_HIT_BEAK_BUSTER);
        case STATE_BEAK_BARGE:
        case BS_STATE_B4_STONY_ATTACK:
            return PickWhileFlagged(self, 0x20, BT_HIT_BARGE);
        case STATE_BEAK_BOMB:
            return PickWhileFlagged(self, BA_FLAG_1C, BT_HIT_BEAK_BOMB);
        case BS_STATE_6_PECK: {
            s32 peck = PickWhileFlagged(self, 0x1F, BT_HIT_PECK);
            return peck != BT_HIT_NONE ? peck : BT_HIT_LIGHT_PECK;
        }
        case BS_STATE_11_RATATAP:
            return PickWhileFlagged(self, 0x2A, BT_HIT_RAT_A_TAT_RAP);
        case BS_STATE_1A_WONDERWING_START:
        case BS_STATE_1B_WONDERWING_IDLE:
        case BS_STATE_1C_WONDERWING_WALK:
        case BS_STATE_1D_WONDERWING_JUMP:
        case BS_STATE_1E_WONDERWING_EXIT:
        case 0xA4:
        case 0xA5:
            return BT_HIT_WONDERWING;
        case STATE_UNDERWATER_ATTACK:
            return PickWhileFlagged(self, 0x29, HIT_TYPE_UNDERWATER_ATTACK);
        case BS_STATE_5_JUMP:
        case BS_STATE_3D_FALL_TUMBLING:
            if (baphysics_get_vertical_velocity(self) < 0.0f && !player_isStable(self)) {
                return BT_HIT_FALLING;
            }
            return PickWhileFlagged(self, 0x33, BT_HIT_TAXI_PACK);
        case BS_STATE_2F_FALL:
            if (IsHurtingFall(self)) {
                return BT_HIT_FALLING;
            }
            return PickWhileFlagged(self, 0x33, BT_HIT_TAXI_PACK);
        case STATE_TAXI_PACK:
            return PickWhileFlagged(self, 0x33, BT_HIT_TAXI_PACK);
        case STATE_FLAMETHROWER:
            return BT_HIT_FLAME;
        default:
            return BT_HIT_NONE;
    }
}

static s32 PickKazooieHitType(PlayerState* self, BanjoStateId state)
{
    switch (state) {
        case BS_STATE_C2:
        case BS_STATE_C4:
            return PickWhileFlagged(self, BA_FLAG_36, BT_HIT_WING_WHACK);
        case STATE_FLAMETHROWER:
        case BS_STATE_18B:
            return BT_HIT_FLAME;
        default:
            return PickWhileFlagged(self, 0x35, BT_HIT_TALON_TORPEDO);
    }
}

/*
 * func_8008EF3C without a target actor: the T-Rexes, which hit by distance to the target, answer through their
 * reach spheres instead (AppendTRexReach).
 */
s32 func_8008EF3C(PlayerState* self, s32 target)
{
    BanjoStateId state = bs_getCurrentState(self);
    switch (player_getTransformation(self)) {
        case TRANSFORM_2_SNOWBALL:
            return PickWhileFlagged(self, 0x3C, BT_HIT_SNOWBALL);
        case TRANSFORM_D_MUMBO:
            return state == STATE_MUMBO_ZAP ? PickWhileFlagged(self, BA_FLAG_2C, BT_HIT_MUMBO_WAND) : BT_HIT_NONE;
        case TRANSFORM_E_GOLDENGOLIATH:
            if (state == STATE_GOLIATH_KICK) {
                return PickWhileFlagged(self, 0x2B, BT_HIT_GOLIATH_KICK);
            }
            return state == STATE_GOLIATH_STOMP ? PickWhileFlagged(self, 0x2D, BT_HIT_GOLIATH_STOMP) : BT_HIT_NONE;
        case TRANSFORM_F_DETONATOR:
            return state == STATE_DETONATE ? PickWhileFlagged(self, 0x32, BT_HIT_DETONATOR) : BT_HIT_NONE;
        case TRANSFORM_10_VAN:
            return BT_HIT_VAN;
        case TRANSFORM_B_KAZOOIE:
            return PickKazooieHitType(self, state);
        case TRANSFORM_9_FIRSTPERSON:
            return PickWhileFlagged(self, 0x3B, HIT_TYPE_FIRST_PERSON);
        case TRANSFORM_12_TREXSMALL:
        case TRANSFORM_13_TREXLARGE:
            return BT_HIT_NONE;
        default:
            return PickPairHitType(self, state);
    }
}

static void QueueSwing(PlayerState* player, const f32 position[3], f32 radius, s32 hitType)
{
    PlayerHits* hits = FindHits(player);
    if (hits == NULL || hits->swingCount >= SWING_CAPACITY) {
        return;
    }
    BtHitSphere* swing = &hits->swings[hits->swingCount++];
    swing->hitType = hitType;
    memcpy(swing->position, position, sizeof(swing->position));
    swing->radius = radius;
}

static s32 PickSwingHitType(PlayerState* self, s32 source)
{
    s32 hitType = func_8008EF3C(self, 0);
    if (hitType != BT_HIT_NONE) {
        return hitType;
    }
    switch (source) {
        case SWING_SOURCE_FLAME:
            return BT_HIT_FLAME;
        case SWING_SOURCE_WAND:
            return BT_HIT_MUMBO_WAND;
        default:
            return BT_HIT_BARGE;
    }
}

void func_800F3BD0(PlayerState* self, s32 point, f32 position[3]);

/* The wand's tip (the character's point 6, func_800F5A2C), where chwandglow sits and the zap lands. */
static void FindWandTip(PlayerState* self, f32 out[3])
{
    func_800F3BD0(self, WAND_TIP_POINT, out);
}

/*
 * func_8008EEC4: hurts what stands within radius of position (func_80109C4C), as the moving player's blow. The
 * wand's position comes from its glow actor, which libbt does not spawn (_chwandglow_entrypoint_0 returns none).
 */
void func_8008EEC4(PlayerState* self, f32 position[3], f32 radius, s32 source)
{
    f32 center[3];
    memcpy(center, position, sizeof(center));
    if (source == SWING_SOURCE_WAND) {
        FindWandTip(self, center);
    }
    QueueSwing(self, center, radius, PickSwingHitType(self, source));
}

/* chwandglow_entrypoint_0: the glow lights while Mumbo charges; no actor, so bawandglow never asks for its place. */
Unk80132ED0* _chwandglow_entrypoint_0(s32 characterIndex, void (*onFree)(s32, s32))
{
    PlayerState* player = character_getPlayerState(characterIndex);
    PlayerHits* hits = player != NULL ? FindHits(player) : NULL;
    if (hits != NULL) {
        hits->isWandGlowing = true;
        hits->wandGlowSeconds = 0.0f;
    }
    return NULL;
}

static void EmitWandGlow(PlayerState* player, PlayerHits* hits, f32 deltaSeconds)
{
    if (!hits->isWandGlowing) {
        return;
    }
    if (bs_getCurrentState(player) != STATE_MUMBO_ZAP) {
        hits->isWandGlowing = false;
        return;
    }
    hits->wandGlowSeconds += deltaSeconds;
    BtParticle particle;
    memset(&particle, 0, sizeof(particle));
    particle.kind = BT_EFFECT_SPARKLE;
    particle.modelId = WAND_GLOW_MODEL;
    FindWandTip(player, particle.position);
    particle.lifetimeSeconds = WAND_GLOW_FRAME_SECONDS;
    bool isFlickerFrame = ((s32)(hits->wandGlowSeconds / WAND_GLOW_FRAME_SECONDS) & 1) != 0;
    particle.startScale = isFlickerFrame ? WAND_GLOW_FLICKER_SCALE : 1.0f;
    particle.endScale = particle.startScale;
    particle.color[0] = 1.0f;
    particle.color[1] = 1.0f;
    particle.color[2] = 1.0f;
    particle.color[3] = fminf(hits->wandGlowSeconds / WAND_GLOW_FADE_IN_SECONDS, 1.0f);
    particle.fadeInEnd = 0.0f;
    particle.fadeOutStart = 1.0f;
    particle.dragPerFrame = 1.0f;
    EmitParticle(&particle);
}

static void EmitPingRings(const f32 position[3], const f32 velocity[3])
{
    for (s32 ring = 0; ring < PING_RING_COUNT; ring++) {
        BtParticle particle;
        memset(&particle, 0, sizeof(particle));
        particle.kind = BT_EFFECT_RIPPLE;
        particle.flags = BT_PARTICLE_MODEL_FACES_CAMERA;
        particle.modelId = PING_RING_MODEL;
        particle.delaySeconds = ring * PING_RING_SPACING_SECONDS;
        memcpy(particle.position, position, sizeof(particle.position));
        memcpy(particle.velocity, velocity, sizeof(particle.velocity));
        particle.lifetimeSeconds = PING_GROW_SECONDS;
        particle.startScale = PING_SMALLEST_RING;
        particle.endScale = PING_LARGEST_RING;
        particle.color[0] = 1.0f;
        particle.color[1] = 1.0f;
        particle.color[2] = 1.0f;
        particle.color[3] = PING_RING_ALPHA;
        particle.fadeOutStart = 0.3f;
        particle.dragPerFrame = 1.0f;
        EmitParticle(&particle);
    }
}

/* chping_entrypoint_0: the sonar starts from the submarine. */
s32 _chping_entrypoint_0(s32 characterIndex)
{
    PlayerState* player = character_getPlayerState(characterIndex);
    PlayerHits* hits = player != NULL ? FindHits(player) : NULL;
    if (hits == NULL) {
        return 0;
    }
    hits->isPinging = true;
    hits->pingSeconds = 0.0f;
    f32 position[3];
    player_getCoords(player, position);
    position[1] += PING_LIFT;
    EmitPingRings(position, player->unkC8->unk10);
    return 0;
}

void BeginPlayerHits(PlayerState* player, f32 deltaSeconds)
{
    PlayerHits* hits = FindHits(player);
    if (hits == NULL) {
        return;
    }
    hits->swingCount = 0;
    EmitWandGlow(player, hits, deltaSeconds);
    if (!hits->isPinging) {
        return;
    }
    hits->pingSeconds += deltaSeconds;
    if (hits->pingSeconds > PING_LIFETIME_SECONDS) {
        hits->isPinging = false;
    }
}

void ForgetPlayerHits(PlayerState* player)
{
    PlayerHits* hits = FindHits(player);
    if (hits != NULL) {
        memset(hits, 0, sizeof(*hits));
    }
}

static bool AppendSphere(BtHitSphere* out, u32 capacity, u32* count, s32 hitType, const f32 position[3], f32 radius)
{
    if (*count >= capacity) {
        return false;
    }
    BtHitSphere* sphere = &out[(*count)++];
    sphere->hitType = hitType;
    memcpy(sphere->position, position, sizeof(sphere->position));
    sphere->radius = radius;
    return true;
}

static bool IsRoaring(PlayerState* player)
{
    BanjoStateId state = bs_getCurrentState(player);
    return state == STATE_BABY_T_REX_ROAR || state == STATE_DADDY_T_REX_ROAR;
}

static void AppendTRexReach(PlayerState* player, BtHitSphere* out, u32 capacity, u32* count)
{
    TransformationId transformation = player_getTransformation(player);
    if (transformation != TRANSFORM_12_TREXSMALL && transformation != TRANSFORM_13_TREXLARGE) {
        return;
    }
    bool isBaby = transformation == TRANSFORM_12_TREXSMALL;
    f32 position[3];
    player_getCoords(player, position);
    AppendSphere(out, capacity, count, isBaby ? BT_HIT_BABY_T_REX : BT_HIT_DADDY_T_REX, position,
        isBaby ? BABY_T_REX_REACH : DADDY_T_REX_REACH);
    if (IsRoaring(player)) {
        AppendSphere(out, capacity, count, BT_HIT_ROAR, position, isBaby ? BABY_T_REX_ROAR_REACH : DADDY_T_REX_ROAR_REACH);
    }
}

static void AppendPing(PlayerState* player, const PlayerHits* hits, BtHitSphere* out, u32 capacity, u32* count)
{
    if (!hits->isPinging || hits->pingSeconds >= PING_GROW_SECONDS) {
        return;
    }
    f32 position[3];
    player_getCoords(player, position);
    position[1] += PING_LIFT;
    f32 radius = ml_map_f(hits->pingSeconds, 0.0f, PING_GROW_SECONDS, PING_SMALLEST_RADIUS, PING_LARGEST_RADIUS);
    AppendSphere(out, capacity, count, BT_HIT_SONAR, position, radius);
}

uint32_t bt_banjo_get_hit_spheres(const BtBanjo* banjo, BtHitSphere* outSpheres, uint32_t capacity)
{
    if (banjo == NULL || outSpheres == NULL) {
        return 0;
    }
    if (IsInBkForm(banjo)) {
        return GetBkFormHitSpheres(banjo, outSpheres, capacity);
    }
    PlayerState* player = banjo->player;
    SetActiveCharacter(player);
    u32 count = 0;
    f32 bodyScale = GetPlayerBodyScale(player);
    s32 hitType = func_8008EF3C(player, 0);
    for (s32 index = 0; index < BODY_SPHERE_COUNT; index++) {
        f32 radius = func_8009E138(player, index) * bodyScale;
        if (radius <= 0.0f) {
            continue;
        }
        f32 position[3];
        func_8009E154(player, index, position);
        AppendSphere(outSpheres, capacity, &count, hitType, position, radius);
    }
    const PlayerHits* hits = &hitsByController[banjo->controllerIndex];
    for (u32 index = 0; index < hits->swingCount; index++) {
        const BtHitSphere* swing = &hits->swings[index];
        AppendSphere(outSpheres, capacity, &count, swing->hitType, swing->position, swing->radius * bodyScale);
    }
    AppendPing(player, hits, outSpheres, capacity, &count);
    AppendTRexReach(player, outSpheres, capacity, &count);
    return count;
}
