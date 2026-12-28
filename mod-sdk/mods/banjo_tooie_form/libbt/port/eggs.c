#include "generated/entrypoints.h"

#include <math.h>
#include <string.h>

#include "port.h"
#include "fx.h"
#include "shots.h"
#include "../decomp/include/bs/babykaz.h"
#include "../decomp/include/ch/light/fader.h"
#include "../decomp/include/core2/1E75920.h"
#include "../decomp/include/core2/1E8DFA0.h"
#include "../decomp/include/core2/1E8F430.h"
#include "../decomp/include/core2/1E93440.h"
#include "../decomp/include/core2/1E9A960.h"
#include "../decomp/include/core2/1EA1DA0.h"
#include "../decomp/include/core2/1EAAD80.h"
#include "../decomp/include/core2/1EB45C0.h"
#include "../decomp/include/core2/1EB5980.h"
#include "../decomp/include/core2/1ECA640.h"
#include "../decomp/include/core2/1ECE0B0.h"
#include "../decomp/include/core2/1EE7080.h"
#include "../decomp/include/fx/dlsmoke.h"

/*
 * Kazooie's eggs: the game's egg actors (overlays/ch/egg, su/egg, su/eggmove, fx/egg) and the explosions
 * they leave (ch/egg/splode), stepped by bt_step_eggs against the static collision. Hosts draw them,
 * hurt their world with them and report the hits libbt cannot see (bt_egg_hit).
 */
#define EGG_CAPACITY 32
#define EXPLOSION_CAPACITY 8
#define EGG_EVENT_CAPACITY 64
#define EGG_TARGET_CAPACITY 64
#define FRAME_SECONDS (1.0f / 30.0f)
#define RADIANS_TO_DEGREES (180.0f / 3.14159265f)

/* sueggmove: the sphere the egg sweeps through the world, and the bounce it always keeps. */
#define SWEEP_RADIUS 15.0f
#define MIN_BOUNCE_SPEED 250.0f
#define BOUNCE_SOUND_COOLDOWN_SECONDS (8.0f * FRAME_SECONDS)
/* suegg_entrypoint_9: the radius the egg hits things with. */
#define HIT_RADIUS 38.0f
#define SPRITE_FRAMES_PER_SECOND 30.0f
#define EGG_SPRITE_FRAME_COUNT 10

#define SHOT_SCALE 0.25f
#define LAID_START_SCALE 0.134f
#define LAID_GROW_SECONDS 0.134f
#define LAID_SMALLEST_SCALE 0.1f
#define LAID_GRAVITY (-2200.0f)
#define LAID_TERMINAL_SPEED (-22000.0f)
#define CLOCKWORK_TERMINAL_SPEED (-100000.0f)
#define SHOT_TERMINAL_SPEED (-100000.0f)
/* suegg_entrypoint_14: a shot egg lasts twice the viewport's time factor (1 in one-player games). */
#define SHOT_LIFETIME_SECONDS 2.0f
/* suegg_entrypoint_13: a laid egg pops on a bounce after this, or anyway after the longer time. */
#define LAID_BOUNCE_POP_SECONDS 2.8f
#define LAID_LIFETIME_SECONDS 3.5f
/* suegg_entrypoint_12: Banjo walking over a laid egg picks it back up. */
#define PICKUP_MIN_AGE_SECONDS 0.6f
#define PICKUP_HEIGHT 100.0f
#define PICKUP_RADIUS_SQUARED 4900.0f
#define TRAIL_FAST_INTERVAL 0.0333f
#define TRAIL_SLOW_INTERVAL 0.1f
#define TRAIL_SLOWING_SECONDS 2.0f
#define GOLDEN_TRAIL_SLOWING_SECONDS 1.8f
#define FIRST_PERSON_TRAIL_SPEED_SHARE 0.125f
#define GOLDEN_TRAIL_SPEED_SHARE 0.5f
#define CLOCKWORK_HATCH_SECONDS 1.0f

/* cheggproximity: flight, the arming timers, the fade into a mine and its zones (horizontal squares). */
#define PROXIMITY_FALL_AFTER_SECONDS 0.2f
#define PROXIMITY_GRAVITY (-3000.0f)
#define PROXIMITY_OWNER_WAIT_SECONDS 1.0f
#define PROXIMITY_PICKUP_SECONDS 3.5f
#define PROXIMITY_FADE_PER_FRAME (8.0f / 255.0f)
#define PROXIMITY_ARMED_ALPHA (0x79 / 255.0f)
#define PROXIMITY_IGNORE_SQUARED 160000.0f
#define PROXIMITY_FAR_SQUARED 90000.0f
#define PROXIMITY_CLOSE_SQUARED 3600.0f
#define PROXIMITY_CLOSE_BELOW 175.0f
#define PROXIMITY_CLOSE_ABOVE 100.0f
#define PROXIMITY_NEAR_HEIGHT 300.0f
#define PROXIMITY_FAR_HEIGHT 400.0f

/* cheggsplode: the blast grows from its smallest radius over its lifetime; smoke follows a moment later. */
#define BLAST_SMALLEST_RADIUS 50.0f
#define BLAST_SECONDS 0.45f
#define BLAST_SMOKE_SECONDS 0.12f
#define BLAST_LIFT 60.0f
#define BLAST_RADIUS 190.0f
#define BLAST_FIRST_PERSON_RADIUS 250.0f
#define PROXIMITY_BLAST_RADIUS 350.0f
#define BLAST_SHAKE 20.0f
#define BLAST_LIGHT_INNER 1.5f
#define BLAST_LIGHT_OUTER 3.5f
#define FIRE_LIGHT_INNER 80.0f
#define FIRE_LIGHT_OUTER 450.0f
#define CLOCKWORK_BLAST_SOUND 0x5F3
#define CLOCKWORK_BLAST_VOLUME 0x4E20
#define CLOCKWORK_BLAST_INNER 250.0f
#define CLOCKWORK_BLAST_OUTER 5400.0f
#define EGG_BOUNCE_SOUND 0x418
#define GOLDEN_BOUNCE_VOLUME 0x2EE0
#define GOLDEN_BOUNCE_PITCH (1023.0f / 1024.0f)
#define GOLDEN_BOUNCE_INNER 250.0f
#define GOLDEN_BOUNCE_OUTER 1200.0f
#define SHARD_COUNT 5
#define BLAST_DEBRIS_COUNT 6
#define BLAST_DEBRIS_MODEL 0x9B1
#define PROXIMITY_DEBRIS_MODEL 0x875
#define MESSAGE_HATCH_CLOCKWORK 0x4C
#define MESSAGE_CLOCKWORK_EGG_GONE 0x4D
#define ITEM_PROXIMITY_EGGS 0x45

typedef enum EggMotion {
    EGG_MOTION_SHOT,
    EGG_MOTION_LAID
} EggMotion;

typedef enum ProximityState {
    PROXIMITY_FLYING = 1,
    PROXIMITY_FALLING,
    PROXIMITY_OWNER_WAIT,
    PROXIMITY_PICKUP_WAIT,
    PROXIMITY_FADING,
    PROXIMITY_ARMED
} ProximityState;

typedef enum ClockworkLanding {
    CLOCKWORK_FLYING,
    CLOCKWORK_HATCH,
    CLOCKWORK_EXPLODE,
    CLOCKWORK_BREAK
} ClockworkLanding;

typedef struct Egg {
    bool isLive;
    BtEgg view;
    EggMotion motion;
    s32 ownerIndex;
    f32 gravity;
    f32 terminalSpeed;
    bool doesBounce;
    bool hasBounced;
    f32 bounceCooldown;
    f32 trailTimer;
    f32 frame;
    bool hasFirstPersonTrail;
    bool isClockworkControlled;
    f32 history[3][3];
    ProximityState proximityState;
    f32 proximityTimer;
    s32 lightHandle;
} Egg;

typedef struct Explosion {
    bool isLive;
    BtExplosion view;
    bool hasSmoked;
    s32 lightHandle;
} Explosion;

typedef struct EggLook {
    BtEggType eggType;
    s32 spriteId;
    s32 shardModelId;
    s32 shardEmitterKind;
} EggLook;

/* ActorData.unk4 of each egg actor, and D_80800550_fxegg: the shell shards each breaks into. */
static const EggLook eggLooks[] = {
    { BT_EGG_BLUE, 0x9D7, 0x611, 0x05 },
    { BT_EGG_FIRE, 0x9C1, 0x71B, 0x26 },
    { BT_EGG_ICE, 0x9C0, 0x71E, 0x28 },
    { BT_EGG_GRENADE, 0x9C2, 0x611, 0x05 },
    { BT_EGG_CLOCKWORK_KAZOOIE, 0x9C4, 0x71A, 0x25 },
    { BT_EGG_PROXIMITY, 0x9C5, 0x611, 0x05 },
    { BT_EGG_GOLDEN, 0x9C3, 0x71C, 0x27 },
};

/* fxegg's emitter command lists, the words the game stores. */
static const u32 shardCommands[] = {
    0x00160400, 0x00220333, 0x04000033, 0x00330027, 0x01900190, 0x03200320, 0x002A0000, 0x00020180,
    0x0180002C, 0xFF3800C8, 0xFF3800C8, 0x019000C8, 0x000C0028, 0x001BFCE0, 0xFCE00000,
};
static const u32 sparkleCommands[] = {
    0x000C0020, 0x00150019, 0x00330022, 0x01000100, 0x00660066, 0x00270190, 0x01900320, 0x0320002B,
    0x00280028, 0x011A0000,
};
static const u32 flameCommands[] = {
    0x001D09CE, 0x00161200, 0x00320002, 0x00150000, 0x00990022, 0x01990200, 0x01330199, 0x002B00A6,
    0x00A6001B, 0x012C012C, 0x00180000, 0x00001900, 0x19000017, 0x0080011A, 0x00000000,
};
static const u32 smokeCommands[] = {
    0x00150000, 0x00330022, 0x01990200, 0x02CC0399, 0x002B0099, 0x00B3011A, 0x00000000,
};
static const u32 goldenSparkleCommands[] = {
    0x000C000C, 0x00150019, 0x00330022, 0x01000100, 0x00660066, 0x00270190, 0x01900320, 0x0320002B,
    0x004C004C, 0x011A0000,
};
static const u32 movingSparkleCommands[] = {
    0x000C0001, 0x00150019, 0x00330022, 0x01000100, 0x00660066, 0x00270190, 0x01900320, 0x0320002B,
    0x00280028, 0x011A0000,
};

/* cheggsplode's flash, fireball, sparks, smoke and debris lists. */
static const u32 blastFlashCommands[] = {
    0x0710001D, 0x09D60015, 0x00020099, 0x00161000, 0x001E0032, 0x0032000E, 0x006E0078, 0x00260000,
    0x0000FF9C, 0x00000000, 0x00640019, 0x00010001, 0x00220099, 0x00CC0199, 0x0200002A, 0x000A000A,
    0x0080008C, 0x000F0000,
};
static const u32 blastFireballCommands[] = {
    0x0510001D, 0x09D60015, 0x00020099, 0x00161000, 0x001E0032, 0x0032000E, 0x001E003C, 0x00260000,
    0x0000FF9C, 0x00000000, 0x00640019, 0x00000000, 0x00220099, 0x00CC0200, 0x02CC002A, 0x00080008,
    0x00660066, 0x000F0000,
};
static const u32 blastBurstCommands[] = {
    0x0110001D, 0x09D60015, 0x000200CC, 0x00161000, 0x001E0032, 0x00320019, 0x00000000, 0x002200CC,
    0x00CC0380, 0x0380002B, 0x00590059, 0x011A0000,
};
static const u32 blastSmokeCommands[] = {
    0x0410001D, 0x09DC002C, 0xFFD80032, 0xFFD80028, 0x00640028, 0x00150014, 0x00660020, 0xDEA7716E,
    0x00220100, 0x01800200, 0x03000016, 0x10000018, 0x00000003, 0x00000000, 0x002B02CC, 0x03CC0021,
    0x00000000, 0x0000000A, 0xFF9C0028, 0x0000FF9C, 0x00280000, 0x011A0021, 0x00000000, 0x005A000A,
    0x00640028, 0x00000064, 0x00280000, 0x011A0021, 0x00000000, 0x00B4000A, 0x00000028, 0xFF9C0000,
    0x0028FF9C, 0x011A0021, 0x00000000, 0x010E000A, 0x00000028, 0x00640000, 0x00280064, 0x011A0000,
};
static const u32 blastDebrisCommands[] = {
    0x01130016, 0x14000015, 0x000000CC, 0x000400CC, 0x00070001, 0x002B0099, 0x00CC0022, 0x01000100,
    0x00660099, 0x000E000A, 0x0014002D, 0x04B00578, 0x001BFC18, 0xFB500027, 0x00C800C8, 0x01900190,
    0x00000000, 0x00000000,
};
static const u32 blastLightColor[3] = { 0xFF, 0xC0, 0x40 };
static const u32 fireLightColor[3] = { 0xE0, 0xC0, 0x64 };

/* cheggclockwork_entrypoint_3: Clockwork Kazooie's springs, cogs and casing flying apart. */
static const u32 clockworkKeyCommands[] = {
    0x001D0834, 0x00160002, 0x00150019, 0x00B3001E, 0x001E001E, 0x002EFFB0, 0x00000258, 0xFFB00167,
    0x0258001B, 0xFA24FA24, 0x00040099, 0x00070003, 0x002B0280, 0x02800026, 0x038400C8, 0x00000384,
    0x00C80000, 0x00000000,
};
static const u32 clockworkCogCommands[] = {
    0x001D0833, 0x000B001E, 0x00320050, 0x001E0015, 0x001900B3, 0x002EFFC4, 0x000000C8, 0xFFD80167,
    0x0190001B, 0xFA24FA24, 0x00040099, 0x00070003, 0x002B0200, 0x02800026, 0xFF38FF38, 0xFF3800C8,
    0x00C800C8, 0x00000000,
};
static const u32 clockworkSpringCommands[] = {
    0x001D0835, 0x00160002, 0x00150019, 0x00B3001E, 0x001E001E, 0x002EFFD8, 0x0000012C, 0xFFE20167,
    0x0190001B, 0xFA24FA24, 0x00040099, 0x00070003, 0x002B0200, 0x02800026, 0x000A00C8, 0x0014000A,
    0x00C80014, 0x00000000,
};
static const u32 clockworkCasingCommands[] = {
    0x001D0836, 0x00160002, 0x00150019, 0x00B3001E, 0x001E001E, 0x002C0000, 0x01F40000, 0x000001F4,
    0x0000001B, 0xFA24FA24, 0x000400B3, 0x00070005, 0x002B0300, 0x03000027, 0x00320064, 0x00320064,
    0x00000000, 0x00000000, 0x00000000, 0x00000000,
};

/* Sound scripts: suegg's shell crack and bounce, cheggsplode's blast and cheggproximity's arming beep. */
static const u32 breakSound[] = { 0x00130407, 0x000D0199, 0x01B30016, 0x32C80000 };
static const u32 bounceSound[] = { 0x00130418, 0x000D00F3, 0x010C0016, 0x2EE00000 };
static const u32 blastSound[] = { 0x00130413, 0x0018000D, 0x00F3010C, 0x000103E8, 0x13880000 };
static const u32 armingSound[] = { 0x0013065E, 0x001636B0, 0x0001012C, 0x07D00000 };

static Egg eggs[EGG_CAPACITY];
static Explosion explosions[EXPLOSION_CAPACITY];
static BtEggEvent eventQueue[EGG_EVENT_CAPACITY];
static u32 queuedEventCount;
static f32 targets[EGG_TARGET_CAPACITY][3];
static u32 targetCount;
static u32 nextEggId = 1;


static const EggLook* FindLook(BtEggType eggType)
{
    for (size_t index = 0; index < sizeof(eggLooks) / sizeof(eggLooks[0]); index++) {
        if (eggLooks[index].eggType == eggType) {
            return &eggLooks[index];
        }
    }
    return &eggLooks[0];
}

void QueueEggEvent(BtEggEventType type, u32 eggId, BtEggType eggType, const f32 position[3], f32 radius)
{
    if (queuedEventCount >= EGG_EVENT_CAPACITY) {
        LogMessage(BT_LOG_WARNING, "egg event queue full: call bt_take_egg_events each frame");
        return;
    }
    BtEggEvent* event = &eventQueue[queuedEventCount++];
    event->type = type;
    event->eggId = eggId;
    event->eggType = eggType;
    memcpy(event->position, position, sizeof(event->position));
    event->radius = radius;
}

static bool IsZeroVector(const f32 vector[3])
{
    return vector[0] == 0.0f && vector[1] == 0.0f && vector[2] == 0.0f;
}

static f32 Dot(const f32 a[3], const f32 b[3])
{
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

static f32 MeasureHorizontalSquared(const f32 a[3], const f32 b[3])
{
    f32 x = a[0] - b[0];
    f32 z = a[2] - b[2];
    return x * x + z * z;
}

static bool GetCharacterPosition(s32 index, f32 out[3])
{
    PlayerState* player = character_getPlayerStateBounded(index);
    if (player == NULL) {
        return false;
    }
    player_getCoords(player, out);
    return true;
}

static void PlayScript(f32 position[3], const u32* script)
{
    func_8010D930(0, 0, position, (s32*)script);
}

/* fxegg_entrypoint_0. */
static void ScatterShards(const Egg* egg)
{
    const EggLook* look = FindLook(egg->view.type);
    f32 position[3];
    memcpy(position, egg->view.position, sizeof(position));
    unkStruct800BA198* emitter = func_800B5BE4(look->shardEmitterKind);
    func_800BA670(emitter, look->shardModelId);
    func_800BABB8(emitter, position, position, egg->view.scale, (void*)shardCommands);
    func_800BA75C(emitter, position);
    func_800BA22C(emitter, SHARD_COUNT);
}

void EmitSparkle(f32 position[3], s32 kind, s32 spriteId, f32 scale)
{
    unkStruct800BA198* emitter = func_800B5BE4(kind);
    func_800BA3FC(emitter, spriteId);
    func_800BABB8(emitter, position, NULL, scale, (void*)sparkleCommands);
}

/* fxegg_entrypoint_1 and 2, half and half. */
static void EmitBlueSparkle(f32 position[3], f32 scale)
{
    bool isDark = rand_f() < 0.5f;
    EmitSparkle(position, isDark ? 0xB : 0xC, isDark ? 0x9E0 : 0x9E5, scale);
}

static void EmitMovingSparkle(f32 position[3], const f32 velocity[3], s32 kind, s32 spriteId, f32 scale, const u32* commands)
{
    unkStruct800BA198* emitter = func_800B5BE4(kind);
    s16 x = (s16)velocity[0];
    s16 y = (s16)velocity[1];
    s16 z = (s16)velocity[2];
    func_800BA930(emitter, x, y, z, x, y, z);
    func_800BA3FC(emitter, spriteId);
    func_800BABB8(emitter, position, NULL, scale, (void*)commands);
}

/* fxegg_entrypoint_5: the smoke a grenade or proximity egg trails, rising off its flight. */
static void EmitSmoke(f32 position[3], const f32 velocity[3], f32 scale)
{
    unkStruct800BA198* emitter = _fxdlsmoke_entrypoint_0(position);
    s16 x = (s16)(velocity[0] * 0.15f);
    s16 y = (s16)(velocity[1] * 0.15f);
    s16 z = (s16)(velocity[2] * 0.15f);
    func_800BA930(emitter, x, (s16)(y + 60), z, x, (s16)(y + 100), z);
    func_800BABB8(emitter, position, position, scale, (void*)smokeCommands);
}

static void EmitTrailPuff(Egg* egg)
{
    f32* position = egg->view.position;
    f32 scale = egg->view.scale;
    switch (egg->view.type) {
        case BT_EGG_BLUE:
            if (egg->hasFirstPersonTrail) {
                f32 velocity[3];
                for (s32 axis = 0; axis < 3; axis++) {
                    velocity[axis] = egg->view.velocity[axis] * FIRST_PERSON_TRAIL_SPEED_SHARE;
                }
                bool isLight = rand_f() >= 0.5f;
                EmitMovingSparkle(position, velocity, isLight ? 0xC : 0xB, isLight ? 0x9E5 : 0x9E0, scale, movingSparkleCommands);
                return;
            }
            EmitBlueSparkle(position, scale);
            return;
        case BT_EGG_ICE:
            EmitBlueSparkle(position, scale);
            return;
        case BT_EGG_GRENADE:
        case BT_EGG_PROXIMITY:
            EmitSmoke(position, egg->view.velocity, scale);
            return;
        case BT_EGG_CLOCKWORK_KAZOOIE:
            EmitSparkle(position, 0x21, 0x9E4, scale);
            return;
        case BT_EGG_GOLDEN: {
            f32 velocity[3];
            for (s32 axis = 0; axis < 3; axis++) {
                velocity[axis] = egg->view.velocity[axis] * GOLDEN_TRAIL_SPEED_SHARE;
            }
            EmitMovingSparkle(position, velocity, 0x17, 0x9E2, scale, goldenSparkleCommands);
            return;
        }
        case BT_EGG_FIRE:
        default:
            return;
    }
}

/* The chegg* trail functions: puffs come faster while the egg is young; fire eggs burn every frame. */
static void EmitTrail(Egg* egg, f32 deltaSeconds)
{
    f32 slowingSeconds = egg->view.type == BT_EGG_GOLDEN ? GOLDEN_TRAIL_SLOWING_SECONDS : TRAIL_SLOWING_SECONDS;
    f32 interval = ml_map_f(egg->view.ageSeconds, 0.0f, slowingSeconds, TRAIL_FAST_INTERVAL, TRAIL_SLOW_INTERVAL);
    egg->trailTimer -= deltaSeconds;
    while (egg->trailTimer <= 0.0f) {
        egg->trailTimer += interval;
        if (egg->view.type != BT_EGG_FIRE) {
            EmitTrailPuff(egg);
        }
    }
    if (egg->view.type == BT_EGG_FIRE) {
        unkStruct800BA198* emitter = func_800B5BE4(0x13);
        func_800BABB8(emitter, egg->view.position, NULL, egg->view.scale, (void*)flameCommands);
    }
}

static void PlayBounce(Egg* egg)
{
    if (egg->view.type == BT_EGG_GOLDEN) {
        func_800C4208(EGG_BOUNCE_SOUND, GOLDEN_BOUNCE_PITCH, GOLDEN_BOUNCE_VOLUME, egg->view.position, GOLDEN_BOUNCE_INNER, GOLDEN_BOUNCE_OUTER);
    } else {
        PlayScript(egg->view.position, bounceSound);
    }
    QueueEggEvent(BT_EGG_EVENT_BOUNCED, egg->view.id, egg->view.type, egg->view.position, 0.0f);
}

/* func_800FAB50: the sweep runs a radius past the target and stops a radius short of what it hits. */
bool SweepSphere(const f32 from[3], f32 to[3], f32 radius, f32 normal[3])
{
    f32 direction[3] = { to[0] - from[0], to[1] - from[1], to[2] - from[2] };
    f32 length = sqrtf(Dot(direction, direction));
    if (length <= 0.0f) {
        return false;
    }
    f32 reach[3];
    for (s32 axis = 0; axis < 3; axis++) {
        direction[axis] *= radius / length;
        reach[axis] = to[axis] + direction[axis];
    }
    CollisionHit hit;
    if (!CastCollisionRay(from, reach, &hit)) {
        return false;
    }
    for (s32 axis = 0; axis < 3; axis++) {
        to[axis] = hit.position[axis] - direction[axis];
    }
    memcpy(normal, hit.normal, sizeof(hit.normal));
    return true;
}

/* A shot egg stops dead against the surface, turned to lie on it (func_800F1988). */
static void StickToSurface(Egg* egg, const f32 normal[3])
{
    memset(egg->view.velocity, 0, sizeof(egg->view.velocity));
    f32 horizontal = sqrtf(normal[0] * normal[0] + normal[2] * normal[2]);
    egg->view.rotation[0] = atan2f(normal[1], horizontal) * RADIANS_TO_DEGREES - 90.0f;
    egg->view.rotation[1] = atan2f(normal[0], normal[2]) * RADIANS_TO_DEGREES;
}

static void Bounce(Egg* egg, const f32 normal[3])
{
    f32* velocity = egg->view.velocity;
    f32 along = 2.0f * Dot(velocity, normal);
    for (s32 axis = 0; axis < 3; axis++) {
        velocity[axis] -= along * normal[axis];
    }
    velocity[1] = fmaxf(velocity[1], MIN_BOUNCE_SPEED);
    if (egg->bounceCooldown <= 0.0f) {
        egg->hasBounced = true;
        egg->bounceCooldown = BOUNCE_SOUND_COOLDOWN_SECONDS;
    }
}

/* sueggmove's func_8080012C: gravity with a per-frame floor on the fall, then the sweep. */
static void MoveEgg(Egg* egg, f32 deltaSeconds)
{
    f32* velocity = egg->view.velocity;
    f32* position = egg->view.position;
    egg->hasBounced = false;
    velocity[1] += egg->gravity * deltaSeconds;
    velocity[1] = fmaxf(velocity[1], egg->terminalSpeed * deltaSeconds);
    f32 next[3];
    for (s32 axis = 0; axis < 3; axis++) {
        next[axis] = position[axis] + velocity[axis] * deltaSeconds;
    }
    f32 normal[3];
    if (SweepSphere(position, next, SWEEP_RADIUS, normal)) {
        if (egg->doesBounce) {
            Bounce(egg, normal);
        } else {
            StickToSurface(egg, normal);
        }
    }
    memcpy(position, next, sizeof(next));
}

/* suegg_entrypoint_16: move, roll the sprite, keep the light on the egg and age it. */
static void TickEgg(Egg* egg, f32 deltaSeconds)
{
    egg->bounceCooldown -= deltaSeconds;
    memcpy(egg->view.previousPosition, egg->view.position, sizeof(egg->view.position));
    MoveEgg(egg, deltaSeconds);
    egg->frame = fmodf(egg->frame + deltaSeconds * SPRITE_FRAMES_PER_SECOND, (f32)EGG_SPRITE_FRAME_COUNT);
    egg->view.frame = (uint32_t)egg->frame;
    if (egg->lightHandle != 0) {
        func_800C8CB8(egg->lightHandle, egg->view.position);
    }
    egg->view.ageSeconds += deltaSeconds;
}

static void FreeEgg(Egg* egg)
{
    if (egg->lightHandle != 0) {
        egg->lightHandle = _chlightfader_entrypoint_1(egg->lightHandle, 1.0f, 2);
    }
    egg->isLive = false;
    /* func_80800000_cheggclockwork: firing it took the player's buttons and stick, which come back with its end. */
    if (egg->view.type == BT_EGG_CLOCKWORK_KAZOOIE && character_existsAtIndex(egg->ownerIndex)) {
        func_800F7B9C(egg->ownerIndex, MESSAGE_CLOCKWORK_EGG_GONE);
    }
}

/* suegg_entrypoint_4: the shell cracks, with or without its shards flying. */
static void BreakEgg(Egg* egg, bool hasShards)
{
    PlayScript(egg->view.position, breakSound);
    if (hasShards) {
        ScatterShards(egg);
    }
    QueueEggEvent(BT_EGG_EVENT_SHATTERED, egg->view.id, egg->view.type, egg->view.position, 0.0f);
    FreeEgg(egg);
}

static Explosion* TakeExplosionSlot(void)
{
    for (s32 index = 0; index < EXPLOSION_CAPACITY; index++) {
        if (!explosions[index].isLive) {
            memset(&explosions[index], 0, sizeof(explosions[index]));
            return &explosions[index];
        }
    }
    LogMessage(BT_LOG_WARNING, "egg explosions full; dropping one");
    return NULL;
}

/* func_80800548_cheggsplode: the Breegull Blaster's grenades blow wider. */
static f32 MeasureBlastRadius(s32 ownerIndex)
{
    if (character_existsAtIndex(ownerIndex) && func_800F693C(ownerIndex)) {
        return BLAST_FIRST_PERSON_RADIUS;
    }
    return BLAST_RADIUS;
}

void ShakeCamera(f32 amount)
{
    const BtHostCallbacks* callbacks = GetHostCallbacks();
    if (callbacks->hintCamera != NULL) {
        callbacks->hintCamera(callbacks->userData, BT_CAMERA_HINT_SHAKE, amount);
    }
}

/* func_800E1610: the camera shakes by amount for a moment around position. */
s32 func_800E1610(s32 kind, f32 amount, f32 seconds, f32* position)
{
    ShakeCamera(amount);
    return 0;
}

static void ScatterBlastDebris(f32 position[3], s32 modelId)
{
    unkStruct800BA198* emitter = func_800B53A4(BLAST_DEBRIS_COUNT);
    func_800BA670(emitter, modelId);
    func_800BABB8(emitter, position, position, 0.25f, (void*)blastDebrisCommands);
    func_800BA22C(emitter, BLAST_DEBRIS_COUNT);
}

/* cheggsplode's spawn (func_8080041C) with the light its spawn event adds. */
static void Explode(BtEggType eggType, const f32 position[3], f32 maxRadius)
{
    Explosion* explosion = TakeExplosionSlot();
    if (explosion == NULL) {
        return;
    }
    explosion->isLive = true;
    explosion->view.id = nextEggId++;
    explosion->view.eggType = eggType;
    explosion->view.maxRadius = maxRadius;
    explosion->view.radius = BLAST_SMALLEST_RADIUS;
    memcpy(explosion->view.position, position, sizeof(explosion->view.position));
    f32* center = explosion->view.position;
    ShakeCamera(BLAST_SHAKE);
    center[1] += BLAST_LIFT;
    func_800BABB8(NULL, center, NULL, 1.0f, (void*)blastBurstCommands);
    if (eggType != BT_EGG_CLOCKWORK_KAZOOIE) {
        ScatterBlastDebris(center, eggType == BT_EGG_PROXIMITY ? PROXIMITY_DEBRIS_MODEL : BLAST_DEBRIS_MODEL);
    }
    PlayScript(center, blastSound);
    explosion->lightHandle = func_800C8A98();
    func_800C8CB8(explosion->lightHandle, center);
    func_800C8E84(explosion->lightHandle, (u32*)blastLightColor);
    QueueEggEvent(BT_EGG_EVENT_EXPLODED, explosion->view.id, eggType, center, maxRadius);
}

/* cheggsplode's update (func_8080000C): the blast spreads while its smoke rolls out. */
static void StepExplosion(Explosion* explosion, f32 deltaSeconds)
{
    f32 before = explosion->view.ageSeconds;
    explosion->view.ageSeconds += deltaSeconds;
    f32* center = explosion->view.position;
    if (!explosion->hasSmoked && before < BLAST_SMOKE_SECONDS && explosion->view.ageSeconds >= BLAST_SMOKE_SECONDS) {
        explosion->hasSmoked = true;
        func_800BABB8(NULL, center, NULL, 1.0f, (void*)blastFlashCommands);
        func_800BABB8(NULL, center, NULL, 1.0f, (void*)blastFireballCommands);
        func_800BABB8(NULL, center, NULL, 1.0f, (void*)blastSmokeCommands);
    }
    f32 progress = fminf(explosion->view.ageSeconds / BLAST_SECONDS, 1.0f);
    explosion->view.radius = (explosion->view.maxRadius - BLAST_SMALLEST_RADIUS) * progress + BLAST_SMALLEST_RADIUS;
    func_800C8E54(explosion->lightHandle, BLAST_LIGHT_INNER * explosion->view.radius, BLAST_LIGHT_OUTER * explosion->view.radius);
    if (progress >= 1.0f) {
        _chlightfader_entrypoint_1(explosion->lightHandle, 1.0f, 2);
        explosion->isLive = false;
    }
}

/* A blast without the egg's fireball, debris or sound: the torpedo brings its own. */
void AddExplosion(BtEggType eggType, const f32 position[3], f32 maxRadius)
{
    Explosion* explosion = TakeExplosionSlot();
    if (explosion == NULL) {
        return;
    }
    explosion->isLive = true;
    explosion->view.id = nextEggId++;
    explosion->view.eggType = eggType;
    explosion->view.maxRadius = maxRadius;
    explosion->view.radius = BLAST_SMALLEST_RADIUS;
    memcpy(explosion->view.position, position, sizeof(explosion->view.position));
    explosion->lightHandle = func_800C8A98();
    func_800C8CB8(explosion->lightHandle, explosion->view.position);
    func_800C8E84(explosion->lightHandle, (u32*)blastLightColor);
    QueueEggEvent(BT_EGG_EVENT_EXPLODED, explosion->view.id, eggType, position, maxRadius);
}

u32 TakeEggId(void)
{
    return nextEggId++;
}

static void ExplodeEgg(Egg* egg, f32 maxRadius)
{
    PlayScript(egg->view.position, breakSound);
    Explode(egg->view.type, egg->view.position, maxRadius);
    FreeEgg(egg);
}

/* cheggclockwork_entrypoint_3: Clockwork Kazooie bursts, from the egg or when the player detonates it. */
void _cheggclockwork_entrypoint_3(f32* position, f32 yaw, s32 ownerIndex, Unk80132ED0* object)
{
    func_800C4208(CLOCKWORK_BLAST_SOUND, 1.0f, CLOCKWORK_BLAST_VOLUME, position, CLOCKWORK_BLAST_INNER, CLOCKWORK_BLAST_OUTER);
    func_800BBCB8(position, NULL, 1.0f, 1, (void*)clockworkKeyCommands);
    func_800BBCB8(position, NULL, 1.0f, 6, (void*)clockworkCogCommands);
    func_800BBCB8(position, NULL, 1.0f, 2, (void*)clockworkSpringCommands);
    func_800BBCB8(position, NULL, 1.0f, 1, (void*)clockworkCasingCommands);
    Explode(BT_EGG_CLOCKWORK_KAZOOIE, position, MeasureBlastRadius(ownerIndex));
}

static Egg* SpawnEgg(BtEggType eggType, const f32 position[3], const f32 velocity[3], s32 ownerIndex)
{
    Egg* egg = NULL;
    for (s32 index = 0; index < EGG_CAPACITY; index++) {
        if (!eggs[index].isLive) {
            egg = &eggs[index];
            break;
        }
    }
    if (egg == NULL) {
        LogMessage(BT_LOG_WARNING, "eggs full; dropping a type %d egg", eggType);
        return NULL;
    }
    memset(egg, 0, sizeof(*egg));
    egg->isLive = true;
    egg->ownerIndex = ownerIndex;
    egg->view.id = nextEggId++;
    egg->view.type = eggType;
    egg->view.spriteId = FindLook(eggType)->spriteId;
    egg->view.alpha = 1.0f;
    egg->view.hitRadius = HIT_RADIUS;
    memcpy(egg->view.position, position, sizeof(egg->view.position));
    memcpy(egg->view.previousPosition, position, sizeof(egg->view.position));
    memcpy(egg->view.velocity, velocity, sizeof(egg->view.velocity));
    for (s32 slot = 0; slot < 3; slot++) {
        memcpy(egg->history[slot], position, sizeof(egg->history[slot]));
    }
    if (eggType == BT_EGG_FIRE) {
        egg->lightHandle = func_800C8A98();
        func_800C8CB8(egg->lightHandle, egg->view.position);
        func_800C8E84(egg->lightHandle, (u32*)fireLightColor);
        func_800C8E54(egg->lightHandle, FIRE_LIGHT_INNER, FIRE_LIGHT_OUTER);
    }
    QueueEggEvent(BT_EGG_EVENT_FIRED, egg->view.id, eggType, position, 0.0f);
    const BtHostCallbacks* callbacks = GetHostCallbacks();
    if (callbacks->fireEgg != NULL) {
        callbacks->fireEgg(callbacks->userData, eggType, position, velocity);
    }
    return egg;
}

/* The chegg*_entrypoint_1 eggs Kazooie lays behind her: they grow out, fall and bounce. */
static Egg* SpawnLaidEgg(BtEggType eggType, const f32 position[3], const f32 velocity[3], s32 ownerIndex)
{
    Egg* egg = SpawnEgg(eggType, position, velocity, ownerIndex);
    if (egg == NULL) {
        return NULL;
    }
    egg->motion = EGG_MOTION_LAID;
    egg->view.phase = BT_EGG_PHASE_BOUNCING;
    egg->view.scale = LAID_START_SCALE;
    egg->doesBounce = true;
    egg->gravity = LAID_GRAVITY;
    egg->terminalSpeed = eggType == BT_EGG_CLOCKWORK_KAZOOIE ? CLOCKWORK_TERMINAL_SPEED : LAID_TERMINAL_SPEED;
    return egg;
}

/* The chegg*_entrypoint_2 eggs Kazooie shoots ahead or aims in first person: straight until they hit. */
static void SpawnShotEgg(BtEggType eggType, const f32 position[3], const f32 velocity[3], s32 ownerIndex)
{
    Egg* egg = SpawnEgg(eggType, position, velocity, ownerIndex);
    if (egg == NULL) {
        return;
    }
    egg->motion = EGG_MOTION_SHOT;
    egg->view.phase = BT_EGG_PHASE_FLYING;
    egg->view.scale = SHOT_SCALE;
    egg->terminalSpeed = SHOT_TERMINAL_SPEED;
    egg->hasFirstPersonTrail = eggType == BT_EGG_BLUE && func_800F693C(ownerIndex) != 0;
}

void _cheggnormal_entrypoint_1(f32 origin[3], f32 position[3], f32 velocity[3], s32 playerId)
{
    SpawnLaidEgg(BT_EGG_BLUE, position, velocity, playerId);
}

void _cheggnormal_entrypoint_2(f32 origin[3], f32 position[3], f32 velocity[3], s32 playerId)
{
    SpawnShotEgg(BT_EGG_BLUE, position, velocity, playerId);
}

void _cheggfire_entrypoint_1(f32 origin[3], f32 position[3], f32 velocity[3], s32 playerId)
{
    SpawnLaidEgg(BT_EGG_FIRE, position, velocity, playerId);
}

void _cheggfire_entrypoint_2(f32 origin[3], f32 position[3], f32 velocity[3], s32 playerId)
{
    SpawnShotEgg(BT_EGG_FIRE, position, velocity, playerId);
}

void _cheggice_entrypoint_1(f32 origin[3], f32 position[3], f32 velocity[3], s32 playerId)
{
    SpawnLaidEgg(BT_EGG_ICE, position, velocity, playerId);
}

void _cheggice_entrypoint_2(f32 origin[3], f32 position[3], f32 velocity[3], s32 playerId)
{
    SpawnShotEgg(BT_EGG_ICE, position, velocity, playerId);
}

void _chegggrenade_entrypoint_2(f32 origin[3], f32 position[3], f32 velocity[3], s32 playerId)
{
    SpawnLaidEgg(BT_EGG_GRENADE, position, velocity, playerId);
}

void _chegggrenade_entrypoint_3(f32 origin[3], f32 position[3], f32 velocity[3], s32 playerId)
{
    SpawnShotEgg(BT_EGG_GRENADE, position, velocity, playerId);
}

void _chegggolden_entrypoint_1(f32 origin[3], f32 position[3], f32 velocity[3], s32 playerId)
{
    SpawnLaidEgg(BT_EGG_GOLDEN, position, velocity, playerId);
}

void _chegggolden_entrypoint_2(f32 origin[3], f32 position[3], f32 velocity[3], s32 playerId)
{
    SpawnShotEgg(BT_EGG_GOLDEN, position, velocity, playerId);
}

/* cheggclockwork_entrypoint_1: laid like any egg; isControlled says whether it may hatch into the player. */
void _cheggclockwork_entrypoint_1(f32 origin[3], f32 position[3], f32 velocity[3], s32 playerId, s32 isControlled)
{
    Egg* egg = SpawnLaidEgg(BT_EGG_CLOCKWORK_KAZOOIE, position, velocity, playerId);
    if (egg != NULL) {
        egg->isClockworkControlled = isControlled != 0;
    }
}

/* cheggproximity_entrypoint_1: shot level, it starts falling after a moment and sticks where it lands. */
void _cheggproximity_entrypoint_1(f32 origin[3], f32 position[3], f32 velocity[3], s32 playerId)
{
    Egg* egg = SpawnEgg(BT_EGG_PROXIMITY, position, velocity, playerId);
    if (egg == NULL) {
        return;
    }
    egg->motion = EGG_MOTION_SHOT;
    egg->view.phase = BT_EGG_PHASE_FLYING;
    egg->view.scale = SHOT_SCALE;
    egg->view.rotation[1] = atan2f(velocity[0], velocity[2]) * RADIANS_TO_DEGREES;
    egg->terminalSpeed = LAID_TERMINAL_SPEED;
    egg->proximityState = PROXIMITY_FLYING;
}

static bool IsPickedUpByController(const Egg* egg)
{
    f32 player[3];
    if (egg->view.ageSeconds < PICKUP_MIN_AGE_SECONDS || !GetCharacterPosition((s32)character_getActiveIndex(), player)) {
        return false;
    }
    const f32* position = egg->view.position;
    bool isAboveFeet = player[1] < position[1] && position[1] < player[1] + PICKUP_HEIGHT;
    return isAboveFeet && MeasureHorizontalSquared(player, position) < PICKUP_RADIUS_SQUARED;
}

/* sueggmisc_entrypoint_1: back into the bag, with a sparkle. */
static void CollectEgg(Egg* egg, BtItem item)
{
    EmitSparkle(egg->view.position, 0xC, 0x9E5, SHOT_SCALE);
    inventory_incrementValue(item);
    QueueEggEvent(BT_EGG_EVENT_COLLECTED, egg->view.id, egg->view.type, egg->view.position, 0.0f);
    FreeEgg(egg);
}

static BtItem GetEggItem(BtEggType eggType)
{
    switch (eggType) {
        case BT_EGG_FIRE:
            return BT_ITEM_FIRE_EGGS;
        case BT_EGG_ICE:
            return BT_ITEM_ICE_EGGS;
        case BT_EGG_GRENADE:
            return BT_ITEM_GRENADE_EGGS;
        case BT_EGG_CLOCKWORK_KAZOOIE:
            return BT_ITEM_CLOCKWORK_KAZOOIE_EGGS;
        case BT_EGG_PROXIMITY:
            return ITEM_PROXIMITY_EGGS;
        case BT_EGG_BLUE:
        case BT_EGG_GOLDEN:
        default:
            return BT_ITEM_BLUE_EGGS;
    }
}

/* What ends an egg: grenades blow up, every other shell cracks. */
static void FinishEgg(Egg* egg)
{
    if (egg->view.type == BT_EGG_GRENADE) {
        ExplodeEgg(egg, MeasureBlastRadius(egg->ownerIndex));
        return;
    }
    BreakEgg(egg, true);
}

/* The chegg* update, mode 1. */
static void StepShotEgg(Egg* egg, f32 deltaSeconds)
{
    if (IsZeroVector(egg->view.velocity)) {
        FinishEgg(egg);
        return;
    }
    EmitTrail(egg, deltaSeconds);
    TickEgg(egg, deltaSeconds);
    if (egg->view.ageSeconds > SHOT_LIFETIME_SECONDS) {
        FinishEgg(egg);
    }
}

/* The chegg* update, mode 2. */
static void StepLaidEgg(Egg* egg, f32 deltaSeconds)
{
    egg->view.scale = ml_map_f(egg->view.ageSeconds, 0.0f, LAID_GROW_SECONDS, LAID_SMALLEST_SCALE, SHOT_SCALE);
    if (egg->hasBounced) {
        PlayBounce(egg);
    }
    bool isPopping = egg->view.ageSeconds > LAID_BOUNCE_POP_SECONDS && egg->hasBounced;
    if (isPopping || egg->view.ageSeconds > LAID_LIFETIME_SECONDS) {
        FinishEgg(egg);
        return;
    }
    if (IsPickedUpByController(egg)) {
        CollectEgg(egg, GetEggItem(egg->view.type));
        return;
    }
    EmitTrail(egg, deltaSeconds);
    TickEgg(egg, deltaSeconds);
}

/* func_80800270_cheggclockwork: nothing holds the player back from becoming Clockwork Kazooie. */
static bool CanHatch(const Egg* egg)
{
    return !func_800DB9B0() && character_existsAtIndex(egg->ownerIndex) && !func_800F6D24(egg->ownerIndex) && !func_800F8088(egg->ownerIndex);
}

/* func_808006E8_cheggclockwork: hatch where Kazooie last stood on the ground. */
static void PickHatchPosition(const Egg* egg, f32 out[3])
{
    CollisionHit floor;
    memcpy(out, egg->view.position, sizeof(egg->view.position));
    if (FindFloorBelow(out, PICKUP_HEIGHT, &floor)) {
        return;
    }
    for (s32 slot = 0; slot < 3; slot++) {
        if (FindFloorBelow(egg->history[slot], PICKUP_HEIGHT, &floor)) {
            memcpy(out, egg->history[slot], sizeof(egg->history[slot]));
            return;
        }
    }
    memcpy(out, egg->history[2], sizeof(egg->history[2]));
}

static void HatchClockwork(Egg* egg)
{
    f32 position[3];
    PickHatchPosition(egg, position);
    func_800F7CF4(egg->ownerIndex, MESSAGE_HATCH_CLOCKWORK, position);
    QueueEggEvent(BT_EGG_EVENT_HATCHED, egg->view.id, egg->view.type, position, 0.0f);
    BreakEgg(egg, true);
}

static void LandClockwork(Egg* egg, ClockworkLanding landing)
{
    if (landing == CLOCKWORK_HATCH && !egg->isClockworkControlled) {
        landing = CLOCKWORK_EXPLODE;
    }
    switch (landing) {
        case CLOCKWORK_HATCH:
            HatchClockwork(egg);
            return;
        case CLOCKWORK_EXPLODE:
            _cheggclockwork_entrypoint_3(egg->view.position, egg->view.rotation[1], egg->ownerIndex, NULL);
            FreeEgg(egg);
            return;
        case CLOCKWORK_BREAK:
            BreakEgg(egg, true);
            return;
        case CLOCKWORK_FLYING:
        default:
            return;
    }
}

/* func_80800124_cheggclockwork: the first touch down hatches it; a second in the air without one bursts it. */
static void StepClockworkEgg(Egg* egg, f32 deltaSeconds)
{
    egg->view.scale = ml_map_f(egg->view.ageSeconds, 0.0f, LAID_GROW_SECONDS, LAID_SMALLEST_SCALE, SHOT_SCALE);
    ClockworkLanding landing = CLOCKWORK_FLYING;
    if (egg->hasBounced) {
        PlayBounce(egg);
        landing = CLOCKWORK_HATCH;
    }
    if (IsZeroVector(egg->view.velocity)) {
        landing = CLOCKWORK_HATCH;
    }
    if (egg->view.ageSeconds > CLOCKWORK_HATCH_SECONDS) {
        landing = CLOCKWORK_EXPLODE;
    }
    if (landing != CLOCKWORK_FLYING && !CanHatch(egg)) {
        landing = CLOCKWORK_BREAK;
    }
    if (landing != CLOCKWORK_FLYING) {
        LandClockwork(egg, landing);
        return;
    }
    EmitTrail(egg, deltaSeconds);
    TickEgg(egg, deltaSeconds);
    memcpy(egg->history[2], egg->history[1], sizeof(egg->history[2]));
    memcpy(egg->history[1], egg->history[0], sizeof(egg->history[1]));
    memcpy(egg->history[0], egg->view.position, sizeof(egg->history[0]));
}

typedef enum ProximityZone {
    PROXIMITY_ZONE_NONE = -1,
    PROXIMITY_ZONE_FAR,
    PROXIMITY_ZONE_NEAR,
    PROXIMITY_ZONE_CLOSE
} ProximityZone;

/* func_80800874_cheggproximity: how near something is, by horizontal distance and height band. */
static ProximityZone ClassifyProximity(const Egg* egg, const f32 position[3])
{
    f32 distanceSquared = MeasureHorizontalSquared(position, egg->view.position);
    f32 height = position[1] - egg->view.position[1];
    if (distanceSquared > PROXIMITY_IGNORE_SQUARED) {
        return PROXIMITY_ZONE_NONE;
    }
    ProximityZone zone = PROXIMITY_ZONE_FAR;
    if (distanceSquared <= PROXIMITY_FAR_SQUARED) {
        zone = distanceSquared > PROXIMITY_CLOSE_SQUARED ? PROXIMITY_ZONE_NEAR : PROXIMITY_ZONE_CLOSE;
    }
    if (zone == PROXIMITY_ZONE_CLOSE && !(-height < PROXIMITY_CLOSE_BELOW && height < PROXIMITY_CLOSE_ABOVE)) {
        zone = PROXIMITY_ZONE_NEAR;
    }
    if (zone == PROXIMITY_ZONE_NEAR && !(fabsf(height) < PROXIMITY_NEAR_HEIGHT)) {
        zone = PROXIMITY_ZONE_FAR;
    }
    if (zone == PROXIMITY_ZONE_FAR && !(fabsf(height) < PROXIMITY_FAR_HEIGHT)) {
        zone = PROXIMITY_ZONE_NONE;
    }
    return zone;
}

static bool IsTargetNear(const Egg* egg)
{
    for (u32 index = 0; index < targetCount; index++) {
        ProximityZone zone = ClassifyProximity(egg, targets[index]);
        if (zone == PROXIMITY_ZONE_NEAR || zone == PROXIMITY_ZONE_CLOSE) {
            return true;
        }
    }
    return false;
}

/* func_80800BF4_cheggproximity: the owner standing on a landed egg takes it back. */
static bool IsProximityPickedUp(const Egg* egg)
{
    f32 player[3];
    if (egg->proximityState == PROXIMITY_OWNER_WAIT || !GetCharacterPosition(egg->ownerIndex, player)) {
        return false;
    }
    return ClassifyProximity(egg, player) == PROXIMITY_ZONE_CLOSE;
}

static void SetProximityState(Egg* egg, ProximityState state)
{
    egg->proximityState = state;
    switch (state) {
        case PROXIMITY_FALLING:
            egg->gravity = PROXIMITY_GRAVITY;
            return;
        case PROXIMITY_OWNER_WAIT:
            PlayBounce(egg);
            egg->view.phase = BT_EGG_PHASE_LANDED;
            egg->proximityTimer = PROXIMITY_OWNER_WAIT_SECONDS;
            return;
        case PROXIMITY_PICKUP_WAIT:
            egg->proximityTimer = PROXIMITY_PICKUP_SECONDS;
            return;
        case PROXIMITY_FADING:
            PlayScript(egg->view.position, armingSound);
            return;
        case PROXIMITY_ARMED:
            egg->view.phase = BT_EGG_PHASE_ARMED;
            QueueEggEvent(BT_EGG_EVENT_ARMED, egg->view.id, egg->view.type, egg->view.position, PROXIMITY_BLAST_RADIUS);
            return;
        case PROXIMITY_FLYING:
        default:
            return;
    }
}

static void StepFlyingProximity(Egg* egg, f32 deltaSeconds)
{
    if (IsZeroVector(egg->view.velocity)) {
        SetProximityState(egg, PROXIMITY_OWNER_WAIT);
        return;
    }
    EmitTrail(egg, deltaSeconds);
    TickEgg(egg, deltaSeconds);
    if (egg->proximityState == PROXIMITY_FLYING && egg->view.ageSeconds > PROXIMITY_FALL_AFTER_SECONDS) {
        SetProximityState(egg, PROXIMITY_FALLING);
    } else if (egg->proximityState == PROXIMITY_FALLING && egg->view.ageSeconds > SHOT_LIFETIME_SECONDS) {
        FreeEgg(egg);
    }
}

static void StepLandedProximity(Egg* egg, f32 deltaSeconds, ProximityState next)
{
    if (IsProximityPickedUp(egg)) {
        CollectEgg(egg, ITEM_PROXIMITY_EGGS);
        return;
    }
    egg->proximityTimer -= deltaSeconds;
    if (egg->proximityTimer <= 0.0f) {
        SetProximityState(egg, next);
    }
}

/* func_80800330_cheggproximity. */
static void StepProximityEgg(Egg* egg, f32 deltaSeconds)
{
    switch (egg->proximityState) {
        case PROXIMITY_FLYING:
        case PROXIMITY_FALLING:
            StepFlyingProximity(egg, deltaSeconds);
            return;
        case PROXIMITY_OWNER_WAIT:
            StepLandedProximity(egg, deltaSeconds, PROXIMITY_PICKUP_WAIT);
            return;
        case PROXIMITY_PICKUP_WAIT:
            StepLandedProximity(egg, deltaSeconds, PROXIMITY_FADING);
            return;
        case PROXIMITY_FADING:
            egg->view.alpha -= PROXIMITY_FADE_PER_FRAME * (deltaSeconds / FRAME_SECONDS);
            if (egg->view.alpha < PROXIMITY_ARMED_ALPHA) {
                egg->view.alpha = PROXIMITY_ARMED_ALPHA;
                SetProximityState(egg, PROXIMITY_ARMED);
            }
            return;
        case PROXIMITY_ARMED:
            if (IsTargetNear(egg)) {
                ExplodeEgg(egg, PROXIMITY_BLAST_RADIUS);
            }
            return;
        default:
            LogMessage(BT_LOG_WARNING, "proximity egg in unknown state %d", egg->proximityState);
            FreeEgg(egg);
            return;
    }
}

static void StepEgg(Egg* egg, f32 deltaSeconds)
{
    if (egg->view.type == BT_EGG_PROXIMITY) {
        StepProximityEgg(egg, deltaSeconds);
        return;
    }
    if (egg->view.type == BT_EGG_CLOCKWORK_KAZOOIE) {
        StepClockworkEgg(egg, deltaSeconds);
        return;
    }
    if (egg->motion == EGG_MOTION_LAID) {
        StepLaidEgg(egg, deltaSeconds);
        return;
    }
    StepShotEgg(egg, deltaSeconds);
}

void bt_step_eggs(float deltaSeconds)
{
    for (s32 index = 0; index < EGG_CAPACITY; index++) {
        if (eggs[index].isLive) {
            StepEgg(&eggs[index], deltaSeconds);
        }
    }
    for (s32 index = 0; index < EXPLOSION_CAPACITY; index++) {
        if (explosions[index].isLive) {
            StepExplosion(&explosions[index], deltaSeconds);
        }
    }
    StepShots(deltaSeconds);
}

uint32_t bt_get_eggs(BtEgg* outEggs, uint32_t capacity)
{
    uint32_t count = 0;
    for (s32 index = 0; index < EGG_CAPACITY && count < capacity; index++) {
        if (eggs[index].isLive) {
            outEggs[count++] = eggs[index].view;
        }
    }
    return count + CopyShots(outEggs + count, capacity - count);
}

uint32_t bt_get_explosions(BtExplosion* outExplosions, uint32_t capacity)
{
    uint32_t count = 0;
    for (s32 index = 0; index < EXPLOSION_CAPACITY && count < capacity; index++) {
        if (explosions[index].isLive) {
            outExplosions[count++] = explosions[index].view;
        }
    }
    return count;
}

uint32_t bt_take_egg_events(BtEggEvent* outEvents, uint32_t capacity)
{
    uint32_t count = queuedEventCount < capacity ? queuedEventCount : capacity;
    memcpy(outEvents, eventQueue, count * sizeof(BtEggEvent));
    memmove(eventQueue, eventQueue + count, (queuedEventCount - count) * sizeof(BtEggEvent));
    queuedEventCount -= count;
    return count;
}

/* func_80800124_cheggclockwork: a Breegull Blaster clockwork bursts on what it hits, a laid one hatches. */
static ClockworkLanding PickClockworkHitLanding(const Egg* egg)
{
    if (!CanHatch(egg)) {
        return CLOCKWORK_BREAK;
    }
    return func_800F693C(egg->ownerIndex) ? CLOCKWORK_EXPLODE : CLOCKWORK_HATCH;
}

static Egg* FindEgg(uint32_t eggId)
{
    for (s32 index = 0; index < EGG_CAPACITY; index++) {
        if (eggs[index].isLive && eggs[index].view.id == eggId) {
            return &eggs[index];
        }
    }
    return NULL;
}

/* suegg_entrypoint_9's hit, and a proximity egg struck where it lies (func_808000A8, message 0x40). */
bool bt_egg_hit(uint32_t eggId)
{
    Egg* egg = FindEgg(eggId);
    if (egg == NULL) {
        return HitShot(eggId);
    }
    switch (egg->view.type) {
        case BT_EGG_PROXIMITY:
            ExplodeEgg(egg, PROXIMITY_BLAST_RADIUS);
            return true;
        case BT_EGG_CLOCKWORK_KAZOOIE:
            LandClockwork(egg, PickClockworkHitLanding(egg));
            return true;
        default:
            FinishEgg(egg);
            return true;
    }
}

void bt_set_egg_targets(const float (*positions)[3], uint32_t count)
{
    targetCount = count < EGG_TARGET_CAPACITY ? count : EGG_TARGET_CAPACITY;
    if (targetCount > 0) {
        memcpy(targets, positions, targetCount * sizeof(targets[0]));
    }
}

void bt_clear_eggs(void)
{
    for (s32 index = 0; index < EGG_CAPACITY; index++) {
        if (eggs[index].isLive) {
            FreeEgg(&eggs[index]);
        }
    }
    for (s32 index = 0; index < EXPLOSION_CAPACITY; index++) {
        if (explosions[index].isLive) {
            _chlightfader_entrypoint_1(explosions[index].lightHandle, 1.0f, 2);
            explosions[index].isLive = false;
        }
    }
    ClearShots();
    queuedEventCount = 0;
    targetCount = 0;
}
