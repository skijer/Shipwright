#include "generated/entrypoints.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "fx.h"
#include "assets.h"
#include "../decomp/include/core2/1E93440.h"
#include "../decomp/include/core2/1EB5980.h"

void player_getCoords(PlayerState* self, f32* position);
PlayerState* character_getPlayerState(s32 index);

/*
 * Emitters keep the game's setters and the s16 command lists of func_800BABB8, but spawn straight
 * into the host queue: the host animates particles, so emitters hold no particle storage.
 * Fixed-point fields stay as the game stores them (8.8 seconds and scales).
 */
#define PARTICLE_QUEUE_CAPACITY 1024
#define POOLED_EMITTER_KINDS 0x29
#define LIGHT_CAPACITY 8
#define FIXED_POINT_ONE 256.0f
#define NO_FLOOR (-0x8000)
#define NO_CEILING 0x7FFF
#define FRAME_SECONDS (1.0f / 30.0f)
#define DEGREES_TO_RADIANS (3.14159265f / 180.0f)
#define TIMED_EMITTER_CAPACITY 32
#define MAX_EMITTER_PARTICLES 0xFF
/* func_800B4790 probes for the floor from this far above a moving particle and lifts a bounce this much. */
#define BOUNCE_PROBE_HEIGHT 50.0f
#define BOUNCE_LIFT 2.0f
#define WHACK_BOUNCINESS 0.4f

typedef enum SpawnShape {
    SPAWN_SHAPE_BOX,
    SPAWN_SHAPE_SPHERE,
    SPAWN_SHAPE_CYLINDER
} SpawnShape;

typedef enum VelocityShape {
    VELOCITY_SHAPE_BOX,
    VELOCITY_SHAPE_SPHERICAL,
    VELOCITY_SHAPE_RADIAL
} VelocityShape;

typedef enum EmitterTiming {
    EMITTER_TIMING_CONTINUOUS,
    EMITTER_TIMING_UNTIL_FULL,
    EMITTER_TIMING_ON_REQUEST
} EmitterTiming;

/* The game's emitter flags (unkStruct800BA198.unk0) that change how particles spawn. */
#define EMITTER_FLAG_FLAT 0x1
#define EMITTER_FLAG_BOUNCE_KEEPS_SIZE 0x2
#define EMITTER_FLAG_SPAWN_ALONG_LINE 0x40
#define EMITTER_FLAG_BOUNCE_SLOWS_SIDEWAYS 0x80
#define EMITTER_FLAG_RANDOM_ROTATION 0x400
#define EMITTER_FLAG_MIRRORED 0x800
#define EMITTER_FLAG_VELOCITY_DRAG 0x2000
#define EMITTER_FLAG_ROTATION_DRAG 0x4000
#define EMITTER_FLAG_RADIAL_INWARD 0x8000

typedef struct Emitter {
    s32 spriteId;
    u16 flags;
    s16 position[3];
    u8 color[4];
    f32 fadeInEnd;
    f32 fadeOutStart;
    SpawnShape spawnShape;
    s16 spawnRange[6];
    s16 accelerationRange[6];
    s16 spinRange[6];
    s16 initialRotation[3];
    s16 startFrameRange[2];
    f32 framerateRange[2];
    s16 startScaleRange[2];
    s16 endScaleRange[2];
    s16 lifetimeRange[2];
    u16 bounceCount;
    s16 floorHeight;
    s16 ceilingHeight;
    VelocityShape velocityShape;
    s16 velocityRange[6];
    EmitterTiming timing;
    f32 intervalRange[2];
    f32 activeSeconds;
    s32 capacity;
    s16 drawOffset[3];
    f32 bounciness;
    f32 dragPerFrame;
    f32 pulsePeriodSeconds;
    f32 pulsePhase[3];
    f32 pulseAmplitude[3];
    f32 spawnTimer;
    s32 spawnsLeft;
    u32 liveCount;
    f32 liveLifetimes[MAX_EMITTER_PARTICLES];
    bool isAutoFreed;
} Emitter;

typedef struct PlayerLight {
    bool isActive;
    f32 position[3];
    f32 innerRadius;
    f32 outerRadius;
    f32 color[3];
    f32 fadeSeconds;
    f32 fadeSecondsLeft;
} PlayerLight;

static BtParticle particleQueue[PARTICLE_QUEUE_CAPACITY];
static u32 queuedParticleCount;
static bool hasReportedFullQueue;
static Emitter* pooledEmitters[POOLED_EMITTER_KINDS];
static Emitter* timedEmitters[TIMED_EMITTER_CAPACITY];
/* D_80127F10: the emitters func_800B53A4 hands out, which func_800B50F0 frees once spent unless kept. */
static Emitter** managedEmitters;
static u32 managedCount;
static u32 managedCapacity;
static PlayerLight lights[LIGHT_CAPACITY];

/* D_8011A5C2: the particle capacity of each pooled emitter kind func_800B5BE4 hands out. */
static const u8 pooledEmitterCapacities[POOLED_EMITTER_KINDS] = {
    0, 0x1E, 0x50, 0x19, 0x03, 0x14, 0x32, 0x1E, 0x1E, 0x28, 0x1E, 0x0F, 0x0F, 0x23, 0x32,
    0x1E, 0x0F, 0x28, 0x32, 0x28, 0x1E, 0x1E, 0x1E, 0x1E, 0x50, 0x1E, 0x28, 0x1E, 0x14, 0x14,
    0x14, 0x14, 0x14, 0x1E, 0x28, 0x32, 0x32, 0x14, 0x14, 0x14, 0x14,
};

/* Command lists of the fx overlays the player calls (fxdlsmoke, fxairbub, fxsplash, fxsplash25d, fxripple). */
static const s16 dustCommands[] = {
    0x001D, 0x09DC, 0x002C, -150, 100, -150, 150, 300, 150, 0x001B, -100, -150, 0x0015, 0x0000, 0x0066,
    0x0020, -1, -432, 0x0022, 0x0033, 0x0066, 0x0100, 0x0166, 0x002B, 0x0133, 0x0166, 0x0018, 0x0000,
    0x0013, 0x0CAA, 0x0CAA, 0x0016, 0x1000, 0x0000,
};

static const s16 bubbleCommands[] = {
    0x001D, 0x09D9, 0x0016, 0x1004, 0x001B, 0x0096, 0x0096, 0x0007, 0x0001, 0x0015, 0x0000, 0x00CC, 0x002B,
    0x0300, 0x0300, 0x002C, 0, 0, 0, 0, 0, 0, 0x0020, -1, -257, 0x0022, 0x000C, 0x0017, 0x000C, 0x0017,
    0x002F, 0x0040, 0x0040, 0x0000, 0x0000, 0x0019, 0x0000, 0x0033, 0x0000,
};

static const s16 splashDropCommands[] = {
    0x001D, 0x09DA, 0x0020, -1, -332, 0x001B, -1300, -1300, 0x0007, 0x0001, 0x0015, 0x0000, 0x00CC,
    0x0022, 0x0005, 0x000A, 0x0002, 0x0002, 0x002B, 0x0200, 0x0200, 0x0016, 0x1000, 0x0000,
};

static const s16 splashSheetCommands[] = {
    0x001D, 0x0639, 0x0020, -1, -257, 0x0015, 0x0000, 0x00C7, 0x0018, 0x0000, 0x0000, 0x19B6, 0x19B6,
    0x002B, 0x00B3, 0x00B3, 0x0023, 0x00CC, 0x0000,
};

static const s16 rippleCommands[] = { 0x001D, 0x09DB, 0x0016, 0x1001, 0x0000 };

/* D_80800320_fxripple: lifetime and growth of the five ripple sizes. */
static const s16 rippleSizeCommands[5][20] = {
    { 0x002B, 0x00B3, 0x00E6, 0x0015, 0x0000, 0x0080, 0x0022, 0x0019, 0x0019, 0x0066, 0x0099, 0x001F, -1, -512, 0 },
    { 0x002B, 0x00CC, 0x0133, 0x0015, 0x0000, 0x0080, 0x0022, 0x0019, 0x0019, 0x00E6, 0x01CC, 0x001F, -1, -512, 0 },
    { 0x002B, 0x00CC, 0x0100, 0x0015, 0x0000, 0x0080, 0x0022, 0x0019, 0x0019, 0x0099, 0x0100, 0x001F, -1, -512, 0 },
    { 0x002B, 0x00B3, 0x00B3, 0x0015, 0x0000, 0x0080, 0x0022, 0x0066, 0x0066, 0x01CC, 0x01E6, 0x001F, -1, -512, 0 },
    { 0x002B, 0x0180, 0x0180, 0x0015, 0x0000, 0x0080, 0x0022, 0x0019, 0x0019, 0x0C00, 0x0C00, 0x001F, -1, -512, 0 },
};

#define RED_FEATHER_SPRITE 0x9BE
#define GOLD_FEATHER_SPRITE 0x9BF
#define RED_FEATHER_TRAIL_SPRITE 0x9E4
#define GOLD_FEATHER_TRAIL_SPRITE 0x9E2

typedef struct SpriteKind {
    s32 firstSpriteId;
    s32 lastSpriteId;
    BtEffectKind kind;
} SpriteKind;

static const SpriteKind spriteKinds[] = {
    { 0x9DC, 0x9DC, BT_EFFECT_DUST },
    { 0x9D9, 0x9D9, BT_EFFECT_BUBBLE },
    { 0x9DA, 0x9DA, BT_EFFECT_SPLASH },
    { 0x639, 0x639, BT_EFFECT_SPLASH },
    { 0x9DB, 0x9DB, BT_EFFECT_RIPPLE },
    { 0x9DE, 0x9E5, BT_EFFECT_SPARKLE },
    { RED_FEATHER_SPRITE, GOLD_FEATHER_SPRITE, BT_EFFECT_FEATHER },
};

static BtEffectKind ClassifySprite(s32 spriteId)
{
    for (size_t index = 0; index < sizeof(spriteKinds) / sizeof(spriteKinds[0]); index++) {
        if (spriteId >= spriteKinds[index].firstSpriteId && spriteId <= spriteKinds[index].lastSpriteId) {
            return spriteKinds[index].kind;
        }
    }
    return BT_EFFECT_OTHER;
}

static f32 FromFixedPoint(s32 value)
{
    return (f32)value / FIXED_POINT_ONE;
}

static s16 ToFixedPoint(f32 value)
{
    return (s16)(s32)(value * FIXED_POINT_ONE);
}

static s32 PickInteger(s32 low, s32 high)
{
    return low == high ? low : rand_iBounded(low < high ? low : high, low < high ? high : low);
}

static f32 PickFloat(f32 low, f32 high)
{
    return low == high ? low : rand_fBounded(low, high);
}

static void SetVector(s16 out[3], s32 x, s32 y, s32 z)
{
    out[0] = (s16)x;
    out[1] = (s16)y;
    out[2] = (s16)z;
}

static void SetRange(s16 range[6], const s16* values, f32 factor)
{
    for (s32 index = 0; index < 6; index++) {
        range[index] = (s16)(s32)(values[index] * factor);
    }
}

static void ApplyEmitterDefaults(Emitter* emitter, s32 capacity)
{
    memset(emitter, 0, sizeof(*emitter));
    emitter->capacity = capacity;
    emitter->timing = EMITTER_TIMING_ON_REQUEST;
    memset(emitter->color, 0xFF, sizeof(emitter->color));
    emitter->fadeOutStart = 1.0f;
    emitter->floorHeight = NO_FLOOR;
    emitter->ceilingHeight = NO_CEILING;
    emitter->lifetimeRange[1] = ToFixedPoint(5.0f);
    emitter->intervalRange[1] = 5.0f;
    emitter->dragPerFrame = 1.0f;
    emitter->startScaleRange[0] = ToFixedPoint(1.0f);
    emitter->startScaleRange[1] = ToFixedPoint(1.0f);
}

static void QueueParticle(const BtParticle* particle)
{
    if (queuedParticleCount >= PARTICLE_QUEUE_CAPACITY) {
        if (!hasReportedFullQueue) {
            LogMessage(BT_LOG_WARNING, "particle queue full: call bt_take_particles each frame");
            hasReportedFullQueue = true;
        }
        return;
    }
    particleQueue[queuedParticleCount++] = *particle;
}

void EmitParticle(const BtParticle* particle)
{
    QueueParticle(particle);
}

static void PickSpawnPosition(const Emitter* emitter, f32 out[3])
{
    const s16* range = emitter->spawnRange;
    for (s32 axis = 0; axis < 3; axis++) {
        out[axis] = emitter->position[axis];
    }
    switch (emitter->spawnShape) {
        case SPAWN_SHAPE_BOX:
            if (emitter->flags & EMITTER_FLAG_SPAWN_ALONG_LINE) {
                f32 along = rand_f();
                for (s32 axis = 0; axis < 3; axis++) {
                    out[axis] = range[axis] + (range[3 + axis] - range[axis]) * along;
                }
                return;
            }
            for (s32 axis = 0; axis < 3; axis++) {
                out[axis] += (f32)PickInteger(range[axis], range[3 + axis]);
            }
            return;
        case SPAWN_SHAPE_SPHERE: {
            f32 yaw = rand_fBounded(0.0f, 360.0f) * DEGREES_TO_RADIANS;
            f32 pitch = rand_fBounded(-90.0f, 90.0f) * DEGREES_TO_RADIANS;
            f32 distance = (f32)PickInteger(range[0], range[1]);
            out[0] += cosf(pitch) * sinf(yaw) * distance;
            out[1] += sinf(pitch) * distance;
            out[2] += cosf(pitch) * cosf(yaw) * distance;
            return;
        }
        case SPAWN_SHAPE_CYLINDER: {
            f32 yaw = rand_fBounded(0.0f, 360.0f) * DEGREES_TO_RADIANS;
            f32 distance = (f32)PickInteger(range[0], range[1]);
            out[0] += sinf(yaw) * distance;
            out[2] += cosf(yaw) * distance;
            out[1] += (f32)PickInteger(range[3], range[2]);
            return;
        }
        default:
            LogMessage(BT_LOG_WARNING, "fx: unknown spawn shape %d", emitter->spawnShape);
            return;
    }
}

/* func_800EF4E4: (0, 0, speed) turned by pitch (negative is up) and then yaw. */
static void PickSphericalVelocity(const Emitter* emitter, f32 out[3])
{
    const s16* range = emitter->velocityRange;
    f32 pitch = (f32)PickInteger(range[4], range[4] + (s16)((range[3] - range[4] + 360) % 360)) * DEGREES_TO_RADIANS;
    f32 yaw = (f32)PickInteger(range[0], range[0] + (s16)((range[1] - range[0] + 360) % 360)) * DEGREES_TO_RADIANS;
    f32 speed = (f32)PickInteger(range[2], range[5]);
    out[0] = cosf(pitch) * sinf(yaw) * speed;
    out[1] = -sinf(pitch) * speed;
    out[2] = cosf(pitch) * cosf(yaw) * speed;
}

static void PickRadialVelocity(const Emitter* emitter, const f32 position[3], f32 out[3])
{
    const s16* range = emitter->velocityRange;
    f32 length = 0.0f;
    for (s32 axis = 0; axis < 3; axis++) {
        out[axis] = position[axis] - range[2 + axis];
        if (emitter->flags & EMITTER_FLAG_RADIAL_INWARD) {
            out[axis] = -out[axis];
        }
        length += out[axis] * out[axis];
    }
    f32 speed = PickFloat(range[0], range[1]);
    if (length <= 0.0f) {
        out[0] = 0.0f;
        out[1] = speed;
        out[2] = 0.0f;
        return;
    }
    length = sqrtf(length);
    for (s32 axis = 0; axis < 3; axis++) {
        out[axis] *= speed / length;
    }
}

static void PickVelocity(const Emitter* emitter, const f32 position[3], f32 out[3])
{
    switch (emitter->velocityShape) {
        case VELOCITY_SHAPE_BOX:
            for (s32 axis = 0; axis < 3; axis++) {
                out[axis] = (f32)PickInteger(emitter->velocityRange[axis], emitter->velocityRange[3 + axis]);
            }
            return;
        case VELOCITY_SHAPE_SPHERICAL:
            PickSphericalVelocity(emitter, out);
            return;
        case VELOCITY_SHAPE_RADIAL:
            PickRadialVelocity(emitter, position, out);
            return;
        default:
            LogMessage(BT_LOG_WARNING, "fx: unknown velocity shape %d", emitter->velocityShape);
            memset(out, 0, sizeof(f32) * 3);
            return;
    }
}

static void SetModelLook(const Emitter* emitter, BtParticle* particle)
{
    bool hasRandomRotation = (emitter->flags & EMITTER_FLAG_RANDOM_ROTATION) != 0;
    particle->modelId = particle->spriteId;
    particle->spriteId = 0;
    for (s32 axis = 0; axis < 3; axis++) {
        particle->modelRotation[axis] = hasRandomRotation ? rand_fBounded(0.0f, 360.0f) : emitter->initialRotation[axis];
        particle->modelSpinPerSecond[axis] = (f32)PickInteger(emitter->spinRange[axis], emitter->spinRange[3 + axis]);
    }
}

static void SetMotionLook(const Emitter* emitter, BtParticle* particle)
{
    for (s32 axis = 0; axis < 3; axis++) {
        particle->drawOffset[axis] = emitter->drawOffset[axis];
        particle->pulsePhase[axis] = emitter->pulsePhase[axis];
        particle->pulseAmplitude[axis] = emitter->pulseAmplitude[axis];
    }
    particle->pulsePeriodSeconds = emitter->pulsePeriodSeconds;
    particle->bounceCount = emitter->bounceCount;
    particle->bounciness = emitter->bounciness;
    particle->dragPerFrame = (emitter->flags & EMITTER_FLAG_VELOCITY_DRAG) ? emitter->dragPerFrame : 1.0f;
    particle->isMirrored = (emitter->flags & EMITTER_FLAG_MIRRORED) != 0;
    particle->ageSeconds = -particle->delaySeconds;
    particle->flags |= (emitter->flags & EMITTER_FLAG_BOUNCE_KEEPS_SIZE) ? BT_PARTICLE_BOUNCE_KEEPS_SIZE : 0;
    particle->flags |= (emitter->flags & EMITTER_FLAG_BOUNCE_SLOWS_SIDEWAYS) ? BT_PARTICLE_BOUNCE_SLOWS_SIDEWAYS : 0;
    particle->flags |= (emitter->flags & EMITTER_FLAG_ROTATION_DRAG) ? BT_PARTICLE_ROTATION_DRAG : 0;
    if (emitter->flags & EMITTER_FLAG_ROTATION_DRAG) {
        particle->dragPerFrame = emitter->dragPerFrame;
    }
}

/* func_800B9B50: one particle drawn from the emitter's ranges; returns its lifetime. */
static f32 SpawnParticle(const Emitter* emitter, f32 delaySeconds)
{
    BtParticle particle;
    memset(&particle, 0, sizeof(particle));
    particle.kind = ClassifySprite(emitter->spriteId);
    particle.spriteId = emitter->spriteId;
    particle.delaySeconds = delaySeconds;
    PickSpawnPosition(emitter, particle.position);
    PickVelocity(emitter, particle.position, particle.velocity);
    for (s32 axis = 0; axis < 3; axis++) {
        particle.acceleration[axis] = (f32)PickInteger(emitter->accelerationRange[axis], emitter->accelerationRange[3 + axis]);
    }
    particle.lifetimeSeconds = FromFixedPoint(PickInteger(emitter->lifetimeRange[0], emitter->lifetimeRange[1]) + 1);
    particle.startScale = FromFixedPoint(PickInteger(emitter->startScaleRange[0], emitter->startScaleRange[1]));
    bool hasEndScale = emitter->endScaleRange[0] != 0 || emitter->endScaleRange[1] != 0;
    particle.endScale = hasEndScale ? FromFixedPoint(PickInteger(emitter->endScaleRange[0], emitter->endScaleRange[1])) : particle.startScale;
    for (s32 channel = 0; channel < 4; channel++) {
        particle.color[channel] = emitter->color[channel] / 255.0f;
    }
    particle.fadeInEnd = emitter->fadeInEnd;
    particle.fadeOutStart = emitter->fadeOutStart;
    particle.startFrame = PickFloat(emitter->startFrameRange[0], emitter->startFrameRange[1]);
    particle.framesPerSecond = PickFloat(emitter->framerateRange[0], emitter->framerateRange[1]);
    bool hasRandomRotation = (emitter->flags & EMITTER_FLAG_RANDOM_ROTATION) != 0;
    particle.rotation = hasRandomRotation ? rand_fBounded(0.0f, 360.0f) : emitter->initialRotation[2];
    particle.spinPerSecond = (f32)PickInteger(emitter->spinRange[2], emitter->spinRange[5]);
    if (particle.spinPerSecond == 0.0f) {
        particle.spinPerSecond = (f32)PickInteger(emitter->spinRange[0], emitter->spinRange[3]);
    }
    particle.floorHeight = emitter->floorHeight;
    particle.ceilingHeight = emitter->ceilingHeight;
    if (emitter->bounceCount > 0 && emitter->floorHeight != NO_FLOOR) {
        particle.flags |= BT_PARTICLE_ENDS_ON_FLOOR;
    }
    if (emitter->bounceCount > 0 && emitter->ceilingHeight != NO_CEILING) {
        particle.flags |= BT_PARTICLE_ENDS_ON_CEILING;
    }
    if (emitter->flags & EMITTER_FLAG_FLAT) {
        particle.flags |= BT_PARTICLE_FLAT;
    }
    SetMotionLook(emitter, &particle);
    if (GetAssetType(emitter->spriteId) == ASSET_TYPE_MODEL) {
        SetModelLook(emitter, &particle);
    }
    QueueParticle(&particle);
    return particle.lifetimeSeconds;
}

static void NotifyHost(const Emitter* emitter)
{
    const BtHostCallbacks* callbacks = GetHostCallbacks();
    if (callbacks->spawnParticles == NULL) {
        return;
    }
    f32 position[3] = { emitter->position[0], emitter->position[1], emitter->position[2] };
    callbacks->spawnParticles(callbacks->userData, ClassifySprite(emitter->spriteId), position);
}

static void RecordLiveParticle(Emitter* emitter, f32 lifetimeSeconds)
{
    if (emitter->liveCount < MAX_EMITTER_PARTICLES) {
        emitter->liveLifetimes[emitter->liveCount++] = lifetimeSeconds;
    }
}

static void SpawnParticles(Emitter* emitter, s32 count)
{
    if (emitter == NULL || count <= 0) {
        return;
    }
    NotifyHost(emitter);
    for (s32 index = 0; index < count; index++) {
        RecordLiveParticle(emitter, SpawnParticle(emitter, 0.0f));
    }
}

/*
 * Timed emitters spawn one particle per interval from UpdateEffects, as func_800B4790 does, while fewer
 * than capacity live. Without an active time the game's would run until freed; here they stop after
 * capacity spawns, since hosts never free the pooled ones.
 */
static void StartTimedSpawning(Emitter* emitter)
{
    emitter->spawnsLeft = emitter->activeSeconds > 0.0f ? -1 : emitter->capacity;
    NotifyHost(emitter);
    for (s32 slot = 0; slot < TIMED_EMITTER_CAPACITY; slot++) {
        if (timedEmitters[slot] == emitter) {
            return;
        }
    }
    for (s32 slot = 0; slot < TIMED_EMITTER_CAPACITY; slot++) {
        if (timedEmitters[slot] == NULL) {
            timedEmitters[slot] = emitter;
            return;
        }
    }
    LogMessage(BT_LOG_WARNING, "fx: %d timed emitters already run", TIMED_EMITTER_CAPACITY);
}

static void StopTimedSpawning(Emitter* emitter)
{
    emitter->timing = EMITTER_TIMING_ON_REQUEST;
    for (s32 slot = 0; slot < TIMED_EMITTER_CAPACITY; slot++) {
        if (timedEmitters[slot] == emitter) {
            timedEmitters[slot] = NULL;
        }
    }
}

static void AgeLiveParticles(Emitter* emitter, f32 deltaSeconds)
{
    u32 kept = 0;
    for (u32 index = 0; index < emitter->liveCount; index++) {
        emitter->liveLifetimes[index] -= deltaSeconds;
        if (emitter->liveLifetimes[index] > 0.0f) {
            emitter->liveLifetimes[kept++] = emitter->liveLifetimes[index];
        }
    }
    emitter->liveCount = kept;
}

static bool HasSpawnRoom(const Emitter* emitter)
{
    return emitter->liveCount < (u32)emitter->capacity && emitter->liveCount < MAX_EMITTER_PARTICLES && emitter->spawnsLeft != 0;
}

static void UpdateTimedEmitter(Emitter* emitter, f32 deltaSeconds)
{
    if (emitter->activeSeconds > 0.0f) {
        emitter->activeSeconds -= deltaSeconds;
        if (emitter->activeSeconds <= 0.0f) {
            StopTimedSpawning(emitter);
            return;
        }
    }
    emitter->spawnTimer -= deltaSeconds;
    if (emitter->spawnTimer > 0.0f) {
        return;
    }
    emitter->spawnTimer = PickFloat(emitter->intervalRange[0], emitter->intervalRange[1]);
    if (!HasSpawnRoom(emitter)) {
        if (emitter->timing == EMITTER_TIMING_UNTIL_FULL || emitter->spawnsLeft == 0) {
            StopTimedSpawning(emitter);
        }
        return;
    }
    RecordLiveParticle(emitter, SpawnParticle(emitter, 0.0f));
    if (emitter->spawnsLeft > 0) {
        emitter->spawnsLeft--;
    }
}

static Emitter* AllocateEmitter(s32 capacity)
{
    Emitter* emitter = malloc(sizeof(Emitter));
    if (emitter != NULL) {
        ApplyEmitterDefaults(emitter, capacity);
    }
    return emitter;
}

static Emitter* AllocateManagedEmitter(s32 capacity, bool isAutoFreed)
{
    if (managedCount == managedCapacity) {
        u32 grownCapacity = managedCapacity == 0 ? 16 : managedCapacity * 2;
        Emitter** grown = realloc(managedEmitters, sizeof(Emitter*) * grownCapacity);
        if (grown == NULL) {
            return NULL;
        }
        managedEmitters = grown;
        managedCapacity = grownCapacity;
    }
    Emitter* emitter = AllocateEmitter(capacity);
    if (emitter != NULL) {
        emitter->isAutoFreed = isAutoFreed;
        managedEmitters[managedCount++] = emitter;
    }
    return emitter;
}

static s32 FindManagedEmitter(const Emitter* emitter)
{
    for (u32 index = 0; index < managedCount; index++) {
        if (managedEmitters[index] == emitter) {
            return (s32)index;
        }
    }
    return -1;
}

static void FreeManagedEmitter(u32 index)
{
    Emitter* emitter = managedEmitters[index];
    StopTimedSpawning(emitter);
    managedEmitters[index] = managedEmitters[--managedCount];
    free(emitter);
}

static Emitter* AsEmitter(unkStruct800BA198* emitter)
{
    return (Emitter*)emitter;
}

static void SetPosition(Emitter* emitter, const f32* position)
{
    if (position != NULL) {
        for (s32 axis = 0; axis < 3; axis++) {
            emitter->position[axis] = (s16)(s32)position[axis];
        }
    }
}

#define LAST_OPCODE 0x34
#define MAX_OPERANDS 7

/* How many s16 operands follow each func_800BABB8 opcode. */
static const u8 operandCounts[LAST_OPCODE + 1] = {
    0, 6, 0, 2, 1, 1, 1, 1, 2, 1, 6, 4, 1, 1, 2, 0, 0, 0, 3, 0, 0, 2, 1, 1, 4, 2, 0,
    2, 0, 1, 2, 2, 2, 3, 4, 1, 2, 2, 6, 4, 1, 0, 4, 2, 6, 2, 6, 7, 1, 2, 1, 1, 0,
};

static s32 CountOperands(s32 command)
{
    s32 opcode = command & 0xFF;
    return opcode <= LAST_OPCODE ? operandCounts[opcode] : 0;
}

typedef struct CommandContext {
    Emitter* emitter;
    const f32* position;
    const f32* target;
    f32 scale;
    f32 velocityScale;
    s32 countToSpawn;
} CommandContext;

/* Opcodes 0x10, 0x11 and 0x1C start a new emitter; the high byte is its capacity. 0x1C's stays until freed. */
static void StartNewEmitter(CommandContext* context, s32 capacity, bool isAutoFreed)
{
    Emitter* emitter = AllocateManagedEmitter(capacity, isAutoFreed);
    if (emitter == NULL) {
        return;
    }
    context->emitter = emitter;
    SetPosition(emitter, context->position);
}

static void SetSpriteCommand(Emitter* emitter, s16 spriteId)
{
    emitter->spriteId = (u16)spriteId;
}

/* func_800BABB8's command interpreter; operands holds the command's OPERAND_COUNTS[opcode] values. */
static void RunCommand(CommandContext* context, s32 command, const s16* operands)
{
    Emitter* emitter = context->emitter;
    s32 opcode = command & 0xFF;
    s32 highByte = (command >> 8) & 0xFF;
    f32 scale = context->scale;
    if (emitter == NULL && opcode != 0x10 && opcode != 0x11 && opcode != 0x1C) {
        return;
    }
    switch (opcode) {
        case 0x01:
            SetRange(emitter->accelerationRange, operands, context->velocityScale);
            return;
        case 0x02:
            emitter->color[3] = (u8)highByte;
            return;
        case 0x03:
            return;
        case 0x04:
            emitter->bounciness = FromFixedPoint(operands[0]);
            return;
        case 0x05:
            emitter->floorHeight = operands[0];
            return;
        case 0x06:
            emitter->floorHeight = (s16)(s32)((context->position != NULL ? context->position[1] : 0.0f) + operands[0]);
            return;
        case 0x07:
            emitter->bounceCount = (u16)operands[0];
            return;
        case 0x08:
            return;
        case 0x09:
            emitter->ceilingHeight = operands[0];
            return;
        case 0x0A:
            SetRange(emitter->spawnRange, operands, scale);
            emitter->spawnShape = SPAWN_SHAPE_BOX;
            return;
        case 0x0B:
            for (s32 index = 0; index < 4; index++) {
                emitter->spawnRange[index] = (s16)(s32)(operands[index] * scale);
            }
            emitter->spawnShape = SPAWN_SHAPE_CYLINDER;
            return;
        case 0x0C: {
            s32 extent = (s32)(operands[0] * scale);
            SetVector(emitter->spawnRange, -extent, -extent, -extent);
            SetVector(&emitter->spawnRange[3], extent, extent, extent);
            emitter->spawnShape = SPAWN_SHAPE_BOX;
            return;
        }
        case 0x0D: {
            s32 extent = (s32)(operands[0] * scale);
            SetVector(emitter->spawnRange, -extent, 0, -extent);
            SetVector(&emitter->spawnRange[3], extent, extent, extent);
            emitter->spawnShape = SPAWN_SHAPE_BOX;
            return;
        }
        case 0x0E:
            emitter->spawnRange[0] = (s16)(s32)(operands[0] * scale);
            emitter->spawnRange[1] = (s16)(s32)(operands[1] * scale);
            emitter->spawnShape = SPAWN_SHAPE_SPHERE;
            return;
        case 0x0F:
            emitter->timing = EMITTER_TIMING_UNTIL_FULL;
            emitter->spawnTimer = PickFloat(emitter->intervalRange[0], emitter->intervalRange[1]);
            return;
        case 0x10:
            StartNewEmitter(context, highByte, true);
            return;
        case 0x1C:
            StartNewEmitter(context, highByte, false);
            return;
        case 0x11:
            StartNewEmitter(context, highByte, true);
            context->countToSpawn = highByte;
            return;
        case 0x12:
            SetVector(emitter->drawOffset, operands[0], operands[1], operands[2]);
            return;
        case 0x13:
            context->velocityScale = highByte != 0 ? scale : 1.0f;
            return;
        case 0x14:
            emitter->flags = 0x586;
            emitter->bounceCount = 4;
            emitter->bounciness = WHACK_BOUNCINESS;
            emitter->lifetimeRange[0] = 0x300;
            emitter->lifetimeRange[1] = 0x400;
            emitter->fadeInEnd = 0.0f;
            emitter->fadeOutStart = 0.8f;
            SetVector(emitter->spinRange, 200, 0, 200);
            SetVector(&emitter->spinRange[3], 400, 0, 400);
            SetVector(emitter->accelerationRange, 0, -1000, 0);
            SetVector(&emitter->accelerationRange[3], 0, -800, 0);
            return;
        case 0x15:
            emitter->fadeInEnd = FromFixedPoint(operands[0]);
            emitter->fadeOutStart = FromFixedPoint(operands[1]);
            return;
        case 0x16:
            emitter->flags = (u16)operands[0];
            return;
        case 0x17:
            if (rand_percentChance(FromFixedPoint(operands[0]))) {
                emitter->flags |= EMITTER_FLAG_MIRRORED;
            }
            return;
        case 0x18:
            emitter->startFrameRange[0] = operands[0];
            emitter->startFrameRange[1] = operands[1];
            emitter->framerateRange[0] = FromFixedPoint((u16)operands[2]);
            emitter->framerateRange[1] = FromFixedPoint((u16)operands[3]);
            return;
        case 0x19:
            emitter->startFrameRange[0] = operands[0];
            emitter->startFrameRange[1] = operands[1];
            return;
        case 0x1A:
            SpawnParticles(emitter, highByte);
            return;
        case 0x1B:
            SetVector(emitter->accelerationRange, 0, (s32)(operands[0] * context->velocityScale), 0);
            SetVector(&emitter->accelerationRange[3], 0, (s32)(operands[1] * context->velocityScale), 0);
            return;
        case 0x1D:
            SetSpriteCommand(emitter, operands[0]);
            return;
        case 0x1E:
            emitter->position[1] = (s16)(emitter->position[1] + scale * PickFloat(operands[0], operands[1]));
            return;
        case 0x1F:
            emitter->color[0] = (u8)((u16)operands[0] >> 8);
            emitter->color[1] = (u8)operands[0];
            emitter->color[2] = (u8)((u16)operands[1] >> 8);
            return;
        case 0x20:
            emitter->color[0] = (u8)((u16)operands[0] >> 8);
            emitter->color[1] = (u8)operands[0];
            emitter->color[2] = (u8)((u16)operands[1] >> 8);
            emitter->color[3] = (u8)operands[1];
            return;
        case 0x21:
            SetVector(emitter->initialRotation, operands[0], operands[1], operands[2]);
            return;
        case 0x22:
            emitter->startScaleRange[0] = (s16)(s32)(operands[0] * scale);
            emitter->startScaleRange[1] = (s16)(s32)(operands[1] * scale);
            emitter->endScaleRange[0] = (s16)(s32)(operands[2] * scale);
            emitter->endScaleRange[1] = (s16)(s32)(operands[3] * scale);
            return;
        case 0x23: {
            s16 value = (s16)(s32)(operands[0] * scale);
            emitter->startScaleRange[0] = value;
            emitter->startScaleRange[1] = value;
            emitter->endScaleRange[0] = value;
            emitter->endScaleRange[1] = value;
            return;
        }
        case 0x24:
            emitter->startScaleRange[0] = (s16)(s32)(operands[0] * scale);
            emitter->startScaleRange[1] = (s16)(s32)(operands[1] * scale);
            return;
        case 0x25:
            emitter->endScaleRange[0] = (s16)(s32)(operands[0] * scale);
            emitter->endScaleRange[1] = (s16)(s32)(operands[1] * scale);
            return;
        case 0x26:
            SetRange(emitter->spinRange, operands, 1.0f);
            return;
        case 0x27:
            SetVector(emitter->spinRange, operands[0], 0, operands[1]);
            SetVector(&emitter->spinRange[3], operands[2], 0, operands[3]);
            return;
        case 0x28:
            emitter->timing = EMITTER_TIMING_CONTINUOUS;
            emitter->activeSeconds = FromFixedPoint(operands[0]);
            return;
        case 0x29:
            emitter->isAutoFreed = false;
            return;
        case 0x2A:
            emitter->intervalRange[0] = FromFixedPoint(operands[0]);
            emitter->intervalRange[1] = FromFixedPoint(operands[1]);
            if (emitter->spawnTimer == 0.0f || emitter->intervalRange[1] < emitter->spawnTimer) {
                emitter->spawnTimer = PickFloat(emitter->intervalRange[0], emitter->intervalRange[1]);
            }
            emitter->lifetimeRange[0] = operands[2];
            emitter->lifetimeRange[1] = operands[3];
            return;
        case 0x2B:
            emitter->lifetimeRange[0] = operands[0];
            emitter->lifetimeRange[1] = operands[1];
            return;
        case 0x2C:
            SetRange(emitter->velocityRange, operands, context->velocityScale);
            emitter->velocityShape = VELOCITY_SHAPE_BOX;
            return;
        case 0x2D:
            emitter->velocityShape = VELOCITY_SHAPE_RADIAL;
            emitter->velocityRange[0] = (s16)(s32)(operands[0] * context->velocityScale);
            emitter->velocityRange[1] = (s16)(s32)(operands[1] * context->velocityScale);
            for (s32 axis = 0; axis < 3; axis++) {
                emitter->velocityRange[2 + axis] = (s16)(s32)(context->target != NULL ? context->target[axis] : 0.0f);
            }
            return;
        case 0x2E:
            emitter->velocityShape = VELOCITY_SHAPE_SPHERICAL;
            emitter->velocityRange[4] = operands[0];
            emitter->velocityRange[0] = operands[1];
            emitter->velocityRange[2] = (s16)(s32)(operands[2] * context->velocityScale);
            emitter->velocityRange[3] = operands[3];
            emitter->velocityRange[1] = operands[4];
            emitter->velocityRange[5] = (s16)(s32)(operands[5] * context->velocityScale);
            return;
        case 0x2F:
            for (s32 axis = 0; axis < 3; axis++) {
                emitter->pulseAmplitude[axis] = FromFixedPoint(operands[axis]) * scale;
                emitter->pulsePhase[axis] = FromFixedPoint(operands[3 + axis]) * scale;
            }
            emitter->pulsePeriodSeconds = FromFixedPoint(operands[6]);
            return;
        case 0x30:
            emitter->dragPerFrame = FromFixedPoint(operands[0]);
            return;
        case 0x32:
        case 0x33:
            return;
        case 0x31:
            return;
        case 0x34:
            memset(emitter->color, 0xFF, sizeof(emitter->color));
            memset(emitter->velocityRange, 0, sizeof(emitter->velocityRange));
            emitter->velocityShape = VELOCITY_SHAPE_BOX;
            memset(emitter->accelerationRange, 0, sizeof(emitter->accelerationRange));
            memset(emitter->spinRange, 0, sizeof(emitter->spinRange));
            return;
        default:
            LogMessage(BT_LOG_WARNING, "fx: unknown emitter command 0x%X", opcode);
            return;
    }
}

static Emitter* RunCommands(Emitter* emitter, const f32* position, const f32* target, f32 scale, const s16* commands)
{
    CommandContext context = { emitter, position, target, scale, 1.0f, 0 };
    if (emitter != NULL) {
        SetPosition(emitter, position);
    }
    if (commands == NULL) {
        return emitter;
    }
    while (*commands != 0) {
        s32 command = *commands++;
        RunCommand(&context, command, commands);
        commands += CountOperands(command);
    }
    if (context.countToSpawn != 0) {
        SpawnParticles(context.emitter, context.countToSpawn);
    }
    if (context.emitter != NULL && context.emitter->timing != EMITTER_TIMING_ON_REQUEST) {
        StartTimedSpawning(context.emitter);
    }
    return context.emitter;
}

static s16 ReadHalf(const u32* words, s32 index)
{
    u32 word = words[index / 2];
    return (s16)(index % 2 == 0 ? word >> 16 : word & 0xFFFF);
}

/* The decomp's lists are u32 words of two s16 each; reading stops at the end command, past which a word may not exist. */
static const s16* ReadCommandWords(const void* words, s16* buffer, s32 capacity)
{
    s32 count = 0;
    s32 index = 0;
    while (count + 1 + MAX_OPERANDS < capacity) {
        s16 command = ReadHalf(words, index++);
        buffer[count++] = command;
        if (command == 0) {
            break;
        }
        for (s32 operand = 0; operand < CountOperands(command); operand++) {
            buffer[count++] = ReadHalf(words, index++);
        }
    }
    buffer[count] = 0;
    return buffer;
}

#define COMMAND_BUFFER_LENGTH 256

unkStruct800BA198* func_800BABB8(unkStruct800BA198* emitter, f32 position[3], f32 target[3], f32 scale, void* commandWords)
{
    s16 commands[COMMAND_BUFFER_LENGTH];
    const s16* list = commandWords != NULL ? ReadCommandWords(commandWords, commands, COMMAND_BUFFER_LENGTH) : NULL;
    return (unkStruct800BA198*)RunCommands(AsEmitter(emitter), position, target, scale, list);
}

void* func_800B53A4(s32 capacity)
{
    return AllocateManagedEmitter(capacity, true);
}

/* An emitter the manager already freed (or a pooled one) is not in the list, so a late free is harmless. */
void func_800B5450(unkStruct800BA198* emitter)
{
    s32 index = FindManagedEmitter(AsEmitter(emitter));
    if (index >= 0) {
        FreeManagedEmitter((u32)index);
    }
}

void func_800B5534(unkStruct800BA198* emitter)
{
    if (emitter != NULL) {
        AsEmitter(emitter)->isAutoFreed = false;
    }
}

/* func_800B5BE4: kinds share one emitter, so settings a command list leaves alone carry over. */
void* func_800B5BE4(s32 kind)
{
    if (kind <= 0 || kind >= POOLED_EMITTER_KINDS) {
        LogMessage(BT_LOG_WARNING, "fx: pooled emitter kind %d out of range", kind);
        kind = 1;
    }
    if (pooledEmitters[kind] == NULL) {
        pooledEmitters[kind] = AllocateEmitter(pooledEmitterCapacities[kind]);
    }
    return pooledEmitters[kind];
}

unkStruct800BA198* func_800BBCB8(f32 position[3], f32 target[3], f32 scale, s32 count, void* commandWords)
{
    unkStruct800BA198* emitter = func_800B53A4(count);
    func_800BABB8(emitter, position, target, scale, commandWords);
    func_800BA22C(emitter, count);
    return emitter;
}

void func_800BA22C(unkStruct800BA198* emitter, s32 count)
{
    SpawnParticles(AsEmitter(emitter), count);
}

void func_800BA3FC(unkStruct800BA198* emitter, AssetId spriteId)
{
    Emitter* target = AsEmitter(emitter);
    if (target == NULL) {
        return;
    }
    target->spriteId = spriteId;
}

void func_800BA450(unkStruct800BA198* emitter, s32 minX, s32 minY, s32 minZ, s32 maxX, s32 maxY, s32 maxZ)
{
    Emitter* target = AsEmitter(emitter);
    if (target == NULL) {
        return;
    }
    SetVector(target->accelerationRange, minX, minY, minZ);
    SetVector(&target->accelerationRange[3], maxX, maxY, maxZ);
}

void func_800BA5BC(unkStruct800BA198* emitter, f32 lowest, f32 highest)
{
    Emitter* target = AsEmitter(emitter);
    if (target == NULL) {
        return;
    }
    target->framerateRange[0] = lowest;
    target->framerateRange[1] = highest;
}

void func_800BA670(unkStruct800BA198* emitter, s32 spriteId)
{
    Emitter* target = AsEmitter(emitter);
    if (target == NULL) {
        return;
    }
    target->spriteId = spriteId & 0xFFFF;
}

void func_800BA730(unkStruct800BA198* emitter, s16 innerRadius, s16 outerRadius, s16 highest, s16 lowest)
{
    Emitter* target = AsEmitter(emitter);
    if (target == NULL) {
        return;
    }
    target->spawnShape = SPAWN_SHAPE_CYLINDER;
    target->spawnRange[0] = innerRadius;
    target->spawnRange[1] = outerRadius;
    target->spawnRange[2] = highest;
    target->spawnRange[3] = lowest;
}

void func_800BA75C(unkStruct800BA198* emitter, f32 position[3])
{
    Emitter* target = AsEmitter(emitter);
    if (target == NULL) {
        return;
    }
    SetPosition(target, position);
}

void func_800BA77C(unkStruct800BA198* emitter, s16 pitch, s16 yaw, s16 roll)
{
    Emitter* target = AsEmitter(emitter);
    if (target == NULL) {
        return;
    }
    SetVector(target->initialRotation, pitch, yaw, roll);
}

void func_800BA7C4(unkStruct800BA198* emitter, f32 lowest, f32 highest)
{
    Emitter* target = AsEmitter(emitter);
    if (target == NULL) {
        return;
    }
    target->startScaleRange[0] = ToFixedPoint(lowest);
    target->startScaleRange[1] = ToFixedPoint(highest);
}

void func_800BA7FC(unkStruct800BA198* emitter, f32 lowest, f32 highest)
{
    Emitter* target = AsEmitter(emitter);
    if (target == NULL) {
        return;
    }
    target->endScaleRange[0] = ToFixedPoint(lowest);
    target->endScaleRange[1] = ToFixedPoint(highest);
}

void func_800BA8F8(unkStruct800BA198* emitter, f32 shortest, f32 longest)
{
    Emitter* target = AsEmitter(emitter);
    if (target == NULL) {
        return;
    }
    target->lifetimeRange[0] = ToFixedPoint(shortest);
    target->lifetimeRange[1] = ToFixedPoint(longest);
}

void func_800BA930(unkStruct800BA198* emitter, s16 minX, s16 minY, s16 minZ, s16 maxX, s16 maxY, s16 maxZ)
{
    Emitter* target = AsEmitter(emitter);
    if (target == NULL) {
        return;
    }
    target->velocityShape = VELOCITY_SHAPE_BOX;
    SetVector(target->velocityRange, minX, minY, minZ);
    SetVector(&target->velocityRange[3], maxX, maxY, maxZ);
}

void func_800BA994(unkStruct800BA198* emitter, s16 minPitch, s16 minYaw, s16 minSpeed, s16 maxPitch, s16 maxYaw, s16 maxSpeed)
{
    Emitter* target = AsEmitter(emitter);
    if (target == NULL) {
        return;
    }
    target->velocityShape = VELOCITY_SHAPE_SPHERICAL;
    target->velocityRange[4] = minPitch;
    target->velocityRange[3] = maxPitch;
    target->velocityRange[0] = minYaw;
    target->velocityRange[1] = maxYaw;
    target->velocityRange[2] = minSpeed;
    target->velocityRange[5] = maxSpeed;
}

/* Lights need the map's dynamic lighting; libbt hosts always get the light. */
s32 func_800BF8E4(void)
{
    return 1;
}

static void SetSpawnBox(Emitter* emitter, f32 halfWidth)
{
    emitter->spawnShape = SPAWN_SHAPE_BOX;
    SetVector(emitter->spawnRange, (s32)-halfWidth, 0, (s32)-halfWidth);
    SetVector(&emitter->spawnRange[3], (s32)halfWidth, 0, (s32)halfWidth);
}

unkStruct800BA198* _fxdlsmoke_entrypoint_0(f32 position[3])
{
    return (unkStruct800BA198*)RunCommands(func_800B5BE4(8), position, NULL, 1.0f, dustCommands);
}

/* fxairbub: bubbles rise from a box until they reach the water surface. */
unkStruct800BA198* _fxairbub_entrypoint_1(f32 position[3], f32 halfWidth, f32 surfaceHeight, f32 scale)
{
    Emitter* emitter = func_800B5BE4(2);
    emitter->ceilingHeight = (s16)(s32)surfaceHeight;
    SetSpawnBox(emitter, halfWidth);
    return (unkStruct800BA198*)RunCommands(emitter, position, NULL, scale, bubbleCommands);
}

f32 player_getWaterHeight(PlayerState* self);

/* func_8009FBB0: bubbles from the player that pop at the water surface. */
unkStruct800BA198* func_8009FBB0(PlayerState* self, f32 position[3], f32 halfWidth)
{
    return _fxairbub_entrypoint_1(position, halfWidth, player_getWaterHeight(self), 1.0f);
}

unkStruct800BA198* _fxsplash_entrypoint_2(f32 position[3], f32 halfWidth)
{
    Emitter* emitter = func_800B5BE4(1);
    SetSpawnBox(emitter, halfWidth);
    emitter->floorHeight = (s16)(s32)position[1];
    return (unkStruct800BA198*)RunCommands(emitter, position, NULL, 1.0f, splashDropCommands);
}

/* fxsplash25d: one animated splash sheet just above the water. */
void _fxsplash25d_entrypoint_0(f32 position[3])
{
    f32 above[3] = { position[0], position[1] + 14.0f, position[2] };
    func_800BA22C((unkStruct800BA198*)RunCommands(func_800B5BE4(4), above, NULL, 1.0f, splashSheetCommands), 1);
}

#define RIPPLE_SIZE_COUNT 5

void _fxripple_entrypoint_0(s32 size, f32 position[3])
{
    if (size < 0 || size >= RIPPLE_SIZE_COUNT) {
        LogMessage(BT_LOG_WARNING, "fx: ripple size %d out of range", size);
        return;
    }
    f32 onSurface[3] = { position[0], position[1] + 3.0f, position[2] };
    Emitter* emitter = RunCommands(func_800B5BE4(3), onSurface, NULL, 1.0f, rippleCommands);
    func_800BA22C((unkStruct800BA198*)RunCommands(emitter, NULL, NULL, 1.0f, rippleSizeCommands[size]), 1);
}

#define FEATHER_HEIGHT 48.0f
#define FEATHER_SIDE_YAW 30.0f
#define FEATHER_SPEED (22.0f * 30.0f)
#define FEATHER_RISE (48.0f * 30.0f)
#define FEATHER_GRAVITY (-3.5f * 30.0f * 30.0f)
#define FEATHER_LIFETIME 1.2f
#define FEATHER_FADE_SECONDS 0.3f
#define FEATHER_SCALE 0.45f
#define FEATHER_TRAIL_SECONDS 0.7f
#define FEATHER_TRAIL_SPREAD 25.0f

/* The trail chusefeather emits each frame along the feather's flight (D_80800340_chusefeather). */
static void SpawnFeatherTrail(const BtParticle* feather, s32 trailSprite)
{
    for (f32 time = 0.0f; time < FEATHER_TRAIL_SECONDS; time += FRAME_SECONDS) {
        BtParticle sparkle;
        memset(&sparkle, 0, sizeof(sparkle));
        sparkle.kind = BT_EFFECT_SPARKLE;
        sparkle.spriteId = trailSprite;
        sparkle.delaySeconds = time;
        for (s32 axis = 0; axis < 3; axis++) {
            sparkle.position[axis] = feather->position[axis] + feather->velocity[axis] * time
                + 0.5f * feather->acceleration[axis] * time * time + rand_fBounded(-1.0f, 1.0f) * FEATHER_TRAIL_SPREAD;
        }
        sparkle.lifetimeSeconds = 0.25f;
        sparkle.startScale = FromFixedPoint(0x3D);
        sparkle.endScale = FromFixedPoint(0x02);
        sparkle.color[0] = 1.0f;
        sparkle.color[1] = 1.0f;
        sparkle.color[2] = 1.0f;
        sparkle.color[3] = 1.0f;
        sparkle.fadeOutStart = FromFixedPoint(0x4C);
        QueueParticle(&sparkle);
    }
}

/* chusefeather: a spent feather flies up and off to one side of the camera's view, trailing sparkles. */
void _chusefeather_entrypoint_1(s32 characterIndex, s32 isGold)
{
    PlayerState* player = character_getPlayerState(characterIndex);
    if (player == NULL) {
        return;
    }
    BtParticle feather;
    memset(&feather, 0, sizeof(feather));
    feather.kind = BT_EFFECT_FEATHER;
    feather.spriteId = isGold ? GOLD_FEATHER_SPRITE : RED_FEATHER_SPRITE;
    player_getCoords(player, feather.position);
    feather.position[1] += FEATHER_HEIGHT;
    f32 yaw = (GetCameraYaw() + (rand_f() > 0.5f ? FEATHER_SIDE_YAW : -FEATHER_SIDE_YAW)) * DEGREES_TO_RADIANS;
    feather.velocity[0] = sinf(yaw) * FEATHER_SPEED;
    feather.velocity[1] = FEATHER_RISE;
    feather.velocity[2] = cosf(yaw) * FEATHER_SPEED;
    feather.acceleration[1] = FEATHER_GRAVITY;
    feather.lifetimeSeconds = FEATHER_LIFETIME;
    feather.startScale = FEATHER_SCALE;
    feather.endScale = FEATHER_SCALE;
    for (s32 channel = 0; channel < 4; channel++) {
        feather.color[channel] = 1.0f;
    }
    feather.fadeOutStart = 1.0f - FEATHER_FADE_SECONDS / FEATHER_LIFETIME;
    QueueParticle(&feather);
    SpawnFeatherTrail(&feather, isGold ? GOLD_FEATHER_TRAIL_SPRITE : RED_FEATHER_TRAIL_SPRITE);
}

uint32_t bt_take_particles(BtParticle* outParticles, uint32_t capacity)
{
    uint32_t count = queuedParticleCount < capacity ? queuedParticleCount : capacity;
    memcpy(outParticles, particleQueue, sizeof(BtParticle) * count);
    memmove(particleQueue, particleQueue + count, sizeof(BtParticle) * (queuedParticleCount - count));
    queuedParticleCount -= count;
    hasReportedFullQueue = false;
    return count;
}

static bool HasFloorHeight(const BtParticle* particle)
{
    return particle->floorHeight > (f32)NO_FLOOR;
}

static bool HasCeilingHeight(const BtParticle* particle)
{
    return particle->ceilingHeight < (f32)NO_CEILING;
}

/* func_800B46B0: the emitter's floor and ceiling heights when it has them, else the world below. */
static bool FindBounceContact(BtParticle* particle)
{
    if (!HasFloorHeight(particle) && !HasCeilingHeight(particle)) {
        const f32 above[3] = { particle->position[0], particle->position[1] + BOUNCE_PROBE_HEIGHT, particle->position[2] };
        CollisionHit hit;
        if (!CastCollisionRay(above, particle->position, &hit)) {
            return false;
        }
        memcpy(particle->position, hit.position, sizeof(particle->position));
        return true;
    }
    if (HasCeilingHeight(particle) && particle->ceilingHeight < particle->position[1]) {
        particle->position[1] = particle->ceilingHeight;
        return true;
    }
    if (HasFloorHeight(particle) && particle->position[1] < particle->floorHeight) {
        particle->position[1] = particle->floorHeight;
        return true;
    }
    return false;
}

/* func_800B4790's bounce; returns false on the last one. */
static bool BounceParticle(BtParticle* particle)
{
    f32 bounciness = particle->bounciness;
    particle->position[1] += BOUNCE_LIFT;
    particle->velocity[1] = fabsf(particle->velocity[1]) * bounciness;
    if (particle->flags & BT_PARTICLE_BOUNCE_SLOWS_SIDEWAYS) {
        particle->velocity[0] *= bounciness;
        particle->velocity[2] *= bounciness;
    }
    if (!(particle->flags & BT_PARTICLE_BOUNCE_KEEPS_SIZE)) {
        particle->startScale *= bounciness;
        particle->endScale *= bounciness;
    }
    particle->spinPerSecond *= bounciness;
    for (s32 axis = 0; axis < 3; axis++) {
        particle->modelSpinPerSecond[axis] *= bounciness;
    }
    particle->bounceCount--;
    return particle->bounceCount > 0;
}

static void ApplyDrag(BtParticle* particle, f32 deltaSeconds)
{
    if (particle->dragPerFrame == 1.0f || particle->dragPerFrame <= 0.0f) {
        return;
    }
    f32 kept = powf(particle->dragPerFrame, deltaSeconds / FRAME_SECONDS);
    for (s32 axis = 0; axis < 3; axis++) {
        if (particle->flags & BT_PARTICLE_ROTATION_DRAG) {
            particle->modelRotation[axis] *= kept;
        } else {
            particle->velocity[axis] *= kept;
        }
    }
}

static bool HasCrossedEndHeight(const BtParticle* particle)
{
    if ((particle->flags & BT_PARTICLE_ENDS_ON_FLOOR) && particle->position[1] < particle->floorHeight) {
        return true;
    }
    return (particle->flags & BT_PARTICLE_ENDS_ON_CEILING) && particle->position[1] > particle->ceilingHeight;
}

bool bt_advance_particle(BtParticle* particle, float deltaSeconds)
{
    particle->ageSeconds += deltaSeconds;
    if (particle->ageSeconds <= 0.0f) {
        return true;
    }
    f32 movingSeconds = fminf(deltaSeconds, particle->ageSeconds);
    if (particle->ageSeconds >= particle->lifetimeSeconds) {
        return false;
    }
    for (s32 axis = 0; axis < 3; axis++) {
        particle->position[axis] += particle->velocity[axis] * movingSeconds;
        particle->modelRotation[axis] += particle->modelSpinPerSecond[axis] * movingSeconds;
        particle->velocity[axis] += particle->acceleration[axis] * movingSeconds;
    }
    particle->rotation += particle->spinPerSecond * movingSeconds;
    ApplyDrag(particle, movingSeconds);
    if (particle->bounceCount > 0 && FindBounceContact(particle)) {
        return BounceParticle(particle);
    }
    return !HasCrossedEndHeight(particle);
}

/* func_800BBED8's pulse on top of the start-to-end scale. */
void bt_get_particle_scale(const BtParticle* particle, float outScale[3])
{
    f32 progress = particle->lifetimeSeconds > 0.0f ? fminf(fmaxf(particle->ageSeconds / particle->lifetimeSeconds, 0.0f), 1.0f) : 0.0f;
    f32 scale = particle->startScale + (particle->endScale - particle->startScale) * progress;
    f32 halfPeriod = particle->pulsePeriodSeconds * 0.5f;
    for (s32 axis = 0; axis < 3; axis++) {
        outScale[axis] = scale;
        if (particle->pulsePeriodSeconds <= 0.0f || particle->pulseAmplitude[axis] == 0.0f) {
            continue;
        }
        f32 amplitude = particle->pulseAmplitude[axis];
        f32 swing = fabsf(fmodf(particle->pulsePhase[axis] + fmaxf(particle->ageSeconds, 0.0f), particle->pulsePeriodSeconds) - halfPeriod);
        outScale[axis] *= (1.0f - amplitude) + (swing / halfPeriod) * 2.0f * amplitude;
    }
}

/* Player lights (func_800C8A98 and friends) are 1-based handles; 0 means none. */
static PlayerLight* FindLight(s32 handle)
{
    if (handle <= 0 || handle > LIGHT_CAPACITY || !lights[handle - 1].isActive) {
        return NULL;
    }
    return &lights[handle - 1];
}

s32 func_800C8A98(void)
{
    for (s32 index = 0; index < LIGHT_CAPACITY; index++) {
        if (!lights[index].isActive) {
            memset(&lights[index], 0, sizeof(lights[index]));
            lights[index].isActive = true;
            return index + 1;
        }
    }
    LogMessage(BT_LOG_WARNING, "fx: no free player light");
    return 0;
}

void func_800C8E54(s32 handle, f32 innerRadius, f32 outerRadius)
{
    PlayerLight* light = FindLight(handle);
    if (light != NULL) {
        light->innerRadius = innerRadius;
        light->outerRadius = outerRadius;
    }
}

void func_800C8F64(s32 handle, s32 flags)
{
}

void func_800C8E84(s32 handle, const u32 color[3])
{
    PlayerLight* light = FindLight(handle);
    if (light != NULL) {
        for (s32 channel = 0; channel < 3; channel++) {
            light->color[channel] = (f32)color[channel] / 255.0f;
        }
    }
}

void func_800C8CB8(s32 handle, const f32 position[3])
{
    PlayerLight* light = FindLight(handle);
    if (light != NULL) {
        memcpy(light->position, position, sizeof(light->position));
    }
}

/* chlightfader takes the light over and fades it out over `seconds`; the caller's handle clears. */
s32 _chlightfader_entrypoint_1(s32 handle, f32 seconds, s32 mode)
{
    PlayerLight* light = FindLight(handle);
    if (light == NULL) {
        return 0;
    }
    if (seconds <= 0.0f) {
        light->isActive = false;
        return 0;
    }
    light->fadeSeconds = seconds;
    light->fadeSecondsLeft = seconds;
    return 0;
}

static void FadeLights(f32 deltaSeconds)
{
    for (s32 index = 0; index < LIGHT_CAPACITY; index++) {
        PlayerLight* light = &lights[index];
        if (!light->isActive || light->fadeSeconds <= 0.0f) {
            continue;
        }
        light->fadeSecondsLeft -= deltaSeconds;
        light->isActive = light->fadeSecondsLeft > 0.0f;
    }
}

static bool IsTimed(const Emitter* emitter)
{
    for (s32 slot = 0; slot < TIMED_EMITTER_CAPACITY; slot++) {
        if (timedEmitters[slot] == emitter) {
            return true;
        }
    }
    return false;
}

/* func_800B50F0: spent auto-freed emitters (no spawning left, no particle alive) go. */
static void FreeSpentEmitters(void)
{
    for (u32 index = managedCount; index > 0; index--) {
        Emitter* emitter = managedEmitters[index - 1];
        if (emitter->isAutoFreed && emitter->liveCount == 0 && !IsTimed(emitter)) {
            FreeManagedEmitter(index - 1);
        }
    }
}

void UpdateEffects(f32 deltaSeconds)
{
    for (s32 kind = 0; kind < POOLED_EMITTER_KINDS; kind++) {
        if (pooledEmitters[kind] != NULL) {
            AgeLiveParticles(pooledEmitters[kind], deltaSeconds);
        }
    }
    for (u32 index = 0; index < managedCount; index++) {
        AgeLiveParticles(managedEmitters[index], deltaSeconds);
    }
    for (s32 slot = 0; slot < TIMED_EMITTER_CAPACITY; slot++) {
        if (timedEmitters[slot] != NULL) {
            UpdateTimedEmitter(timedEmitters[slot], deltaSeconds);
        }
    }
    FadeLights(deltaSeconds);
    FreeSpentEmitters();
}

static f32 MeasureDistance(const f32 a[3], const f32 b[3])
{
    f32 x = a[0] - b[0];
    f32 y = a[1] - b[1];
    f32 z = a[2] - b[2];
    return sqrtf(x * x + y * y + z * z);
}

void GetPlayerLightColor(const f32 position[3], f32 outColor[4])
{
    memset(outColor, 0, sizeof(f32) * 4);
    for (s32 index = 0; index < LIGHT_CAPACITY; index++) {
        const PlayerLight* light = &lights[index];
        if (!light->isActive || light->outerRadius <= 0.0f) {
            continue;
        }
        f32 distance = MeasureDistance(position, light->position);
        f32 span = light->outerRadius - light->innerRadius;
        f32 intensity = distance <= light->innerRadius ? 1.0f : 1.0f - (distance - light->innerRadius) / (span > 0.0f ? span : 1.0f);
        if (light->fadeSeconds > 0.0f) {
            intensity *= light->fadeSecondsLeft / light->fadeSeconds;
        }
        if (intensity <= 0.0f) {
            continue;
        }
        for (s32 channel = 0; channel < 3; channel++) {
            outColor[channel] = fminf(outColor[channel] + light->color[channel] * intensity, 1.0f);
        }
        outColor[3] = fmaxf(outColor[3], intensity);
    }
}
