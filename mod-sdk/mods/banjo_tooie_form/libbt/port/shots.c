#include "generated/entrypoints.h"
#undef _basub_entrypoint_6
#define basub_entrypoint_6 basub_entrypoint_6_shared

#include <math.h>
#include <string.h>

#include "shots.h"
#include "fx.h"
#include "../decomp/include/core2/1E8F430.h"
#include "../decomp/include/core2/1E93440.h"
#include "../decomp/include/core2/1EB5980.h"
#include "../decomp/include/core2/1ECE0B0.h"
#include "../decomp/include/core2/1EE7080.h"
#include "../decomp/include/fx/airbub.h"
#include "../decomp/include/fx/dlsmoke.h"

/*
 * The transformations' shots: the bee's stinger (overlays/ch/stinger), the washing machine's underpants
 * (ch/laundry) and the submarine's torpedo (ch/torpedo). The game steers stingers and torpedoes with its
 * homing-missile helper when a target is locked; libbt flies them straight along the aim.
 */
#define SHOT_CAPACITY 24
#define RADIANS_TO_DEGREES (180.0f / 3.14159265f)
#define WORLD_SWEEP_RADIUS 15.0f

#define STINGER_MODEL 0x837
#define STINGER_SPAWN_LEAD 30.0f
#define STINGER_HIT_RADIUS 80.0f
#define STINGER_RANGE 5000.0f
#define STINGER_ROLL_PER_SECOND 1200.0f
#define STINGER_SPARK_COUNT 3
#define STINGER_DUST_BACK (-25.0f)

#define UNDERPANTS_SPRITE 0x9D1
#define UNDERPANTS_SCALE 0.5f
#define UNDERPANTS_GRAVITY (-800.0f)
#define UNDERPANTS_TERMINAL_SPEED (-22000.0f)
#define UNDERPANTS_HIT_RADIUS 40.0f
#define UNDERPANTS_FRAMES_PER_SECOND 24.0f
#define UNDERPANTS_LIFETIME_SECONDS 4.0f
#define UNDERPANTS_TRAIL_SECONDS 2.5f
#define UNDERPANTS_SPARKLE_KIND 0xD
#define UNDERPANTS_SPARKLE_SPRITE 0x9E5

#define TORPEDO_MODEL 0x627
#define TORPEDO_HIT_RADIUS 40.0f
#define TORPEDO_LIFETIME_SECONDS 3.0f
#define TORPEDO_ROLL_PER_SECOND 1200.0f
#define TORPEDO_BLAST_RADIUS 150.0f
#define TORPEDO_SHAKE 20.0f
#define TORPEDO_BUBBLE_RISE 200.0f
#define TORPEDO_TRAIL_BUBBLE_WIDTH 5.0f
#define TORPEDO_BLAST_BUBBLE_WIDTH 100.0f
#define TORPEDO_BURST_BACK (-70.0f)
#define TORPEDO_BUBBLES_BACK (-50.0f)

typedef struct Shot {
    bool isLive;
    BtEgg view;
    s32 ownerIndex;
    f32 gravity;
    f32 terminalSpeed;
    f32 traveled;
    f32 frame;
    u32 frameCount;
    f32 waterHeight;
} Shot;

/* The emitter lists and sound scripts of each shot actor's data, the words the game stores. */
static const u32 stingerSparkCommands[] = {
    0x001D09E4, 0x0022004C, 0x004C0005, 0x00050027, 0x00000000, 0x03200320, 0x002B004C, 0x004C000E,
    0x000F0028, 0x001BFCE0, 0xFCE00000,
};
static const u32 stingerPuffCommands[] = {
    0x001D09DC, 0x002CFFD8, 0x0032FFD8, 0x00280064, 0x00280015, 0x00140066, 0x0020F0F0, 0xF0500022,
    0x00800099, 0x014C0199, 0x00161000, 0x00180000, 0x00030000, 0x0000002B, 0x00E60100, 0x00210000,
    0x00000000, 0x011A0000,
};
static const u32 stingerFlashCommands[] = {
    0x001D09E4, 0x00150019, 0x004C0016, 0x10000022, 0x00CC00CC, 0x00070007, 0x00270000, 0x03200000,
    0x0320002B, 0x00260026, 0x00000000,
};
static const u32 underpantsTrailSetupCommands[] = {
    0x001D09DC, 0x0020F0C8, 0xC850002C, 0xFFEC001E, 0xFFEC0014, 0x00320014, 0x00220033, 0x0040014C,
    0x01800026, 0x00000000, 0xFFCE0000, 0x00000032, 0x00150019, 0x001E002B, 0x00B300B3, 0x00000000,
    0x011A0000,
};
static const u32 underpantsTrailCommands[] = { 0x011A0000 };
static const u32 underpantsLandSound[] = { 0x0013041F, 0x00163A98, 0x000D00F3, 0x01190001, 0x03E81388, 0x00000000 };
static const u32 torpedoBubbleCommands[] = {
    0x002B0066, 0x008C0022, 0x000C000C, 0x001C001C, 0x002CFFD8, 0xFFD8FFD8, 0x00280028, 0x0028011A, 0x00000000,
};
static const u32 torpedoSmokeCommands[] = {
    0x00220033, 0x00660100, 0x0166002B, 0x00730073, 0x00180000, 0x00132600, 0x26000022, 0x00260033,
    0x009900B3, 0x002CFFD8, 0xFFD8FFD8, 0x00280028, 0x0028011A, 0x00000000,
};
static const u32 torpedoBurstCommands[] = {
    0x0610001D, 0x09D60015, 0x00190099, 0x00320002, 0x00161000, 0x001E001E, 0x001E000E, 0x0032003C,
    0x00190000, 0x00000022, 0x009900CC, 0x01800200, 0x002A0008, 0x000800B3, 0x00B3000F, 0x00000000,
};
static const u32 torpedoBlastBubbleCommands[] = {
    0x000C0023, 0x002B0200, 0x0280002D, 0x00140028, 0x00220014, 0x001E0023, 0x0030041A, 0x000C002D,
    0x002B0180, 0x0200002D, 0x00320046, 0x00220021, 0x0026002E, 0x003A061A, 0x000C0037, 0x002B0100,
    0x0180002D, 0x00460050, 0x00220028, 0x00350040, 0x004C071A, 0x000C003C, 0x002D0050, 0x005A002B,
    0x00800100, 0x0022003D, 0x0040004A, 0x0059081A, 0x00000000,
};

static Shot shots[SHOT_CAPACITY];

extern s32 D_80800C10_basub[];
void func_80800358_basub(PlayerState* self, Unk80132ED0* torpedo);

static f32 MeasureLength(const f32 vector[3])
{
    return sqrtf(vector[0] * vector[0] + vector[1] * vector[1] + vector[2] * vector[2]);
}

/* func_800EFA98: vector scaled to length. */
static void ScaleToLength(f32 out[3], const f32 vector[3], f32 length)
{
    f32 current = MeasureLength(vector);
    for (s32 axis = 0; axis < 3; axis++) {
        out[axis] = current > 0.0f ? vector[axis] * (length / current) : 0.0f;
    }
}

static void OffsetAlong(f32 out[3], const f32 position[3], const f32 direction[3], f32 distance)
{
    f32 offset[3];
    ScaleToLength(offset, direction, distance);
    for (s32 axis = 0; axis < 3; axis++) {
        out[axis] = position[axis] + offset[axis];
    }
}

/* func_80800218_chstinger and func_80800350_chtorpedo: the model points down its flight. */
static void FaceVelocity(Shot* shot)
{
    const f32* velocity = shot->view.velocity;
    f32 horizontal = sqrtf(velocity[0] * velocity[0] + velocity[2] * velocity[2]);
    shot->view.rotation[0] = -atan2f(velocity[1], horizontal) * RADIANS_TO_DEGREES;
    shot->view.rotation[1] = atan2f(velocity[0], velocity[2]) * RADIANS_TO_DEGREES;
}

static Shot* SpawnShot(BtEggType type, const f32 position[3], const f32 velocity[3], s32 ownerIndex)
{
    Shot* shot = NULL;
    for (s32 index = 0; index < SHOT_CAPACITY; index++) {
        if (!shots[index].isLive) {
            shot = &shots[index];
            break;
        }
    }
    if (shot == NULL) {
        LogMessage(BT_LOG_WARNING, "shots full; dropping a type %d shot", type);
        return NULL;
    }
    memset(shot, 0, sizeof(*shot));
    shot->isLive = true;
    shot->ownerIndex = ownerIndex;
    shot->view.id = TakeEggId();
    shot->view.type = type;
    shot->view.phase = BT_EGG_PHASE_FLYING;
    shot->view.alpha = 1.0f;
    shot->view.scale = 1.0f;
    memcpy(shot->view.position, position, sizeof(shot->view.position));
    memcpy(shot->view.previousPosition, position, sizeof(shot->view.previousPosition));
    memcpy(shot->view.velocity, velocity, sizeof(shot->view.velocity));
    QueueEggEvent(BT_EGG_EVENT_FIRED, shot->view.id, type, position, 0.0f);
    const BtHostCallbacks* callbacks = GetHostCallbacks();
    if (callbacks->fireEgg != NULL) {
        callbacks->fireEgg(callbacks->userData, type, position, velocity);
    }
    return shot;
}

/* chstinger_entrypoint_0: the stinger leaves a little ahead of where the bee aims from. */
Unk80132ED0* _chstinger_entrypoint_0(f32 position[3], f32 origin[3], f32 velocity[3], s32 isHoming, s32 ownerIndex)
{
    f32 start[3];
    OffsetAlong(start, position, velocity, STINGER_SPAWN_LEAD);
    Shot* shot = SpawnShot(BT_EGG_STINGER, start, velocity, ownerIndex);
    if (shot == NULL) {
        return NULL;
    }
    shot->view.modelId = STINGER_MODEL;
    shot->view.hitRadius = STINGER_HIT_RADIUS;
    FaceVelocity(shot);
    return (Unk80132ED0*)shot;
}

/* chlaundry_entrypoint_1: a pair of underpants lobbed from the drum, flapping as it flies. */
Actor* _chlaundry_entrypoint_1(f32 origin[3], f32 position[3], f32 velocity[3], s32 ownerIndex)
{
    Shot* shot = SpawnShot(BT_EGG_UNDERPANTS, position, velocity, ownerIndex);
    if (shot == NULL) {
        return NULL;
    }
    shot->view.spriteId = UNDERPANTS_SPRITE;
    shot->view.scale = UNDERPANTS_SCALE;
    shot->view.hitRadius = UNDERPANTS_HIT_RADIUS;
    shot->gravity = UNDERPANTS_GRAVITY;
    shot->terminalSpeed = UNDERPANTS_TERMINAL_SPEED;
    shot->frameCount = bt_get_sprite_frame_count(UNDERPANTS_SPRITE);
    func_800BABB8(func_800B5BE4(0x19), shot->view.position, NULL, 1.0f, (void*)underpantsTrailSetupCommands);
    return (Actor*)shot;
}

/* chtorpedo_entrypoint_0: the submarine's torpedo; the sub counts it until it blows up. */
Unk80132ED0* _chtorpedo_entrypoint_0(f32 position[3], f32 origin[3], f32 velocity[3], void* onEvent, s32 ownerIndex, f32 waterHeight)
{
    Shot* shot = SpawnShot(BT_EGG_TORPEDO, position, velocity, ownerIndex);
    if (shot == NULL) {
        return NULL;
    }
    shot->view.modelId = TORPEDO_MODEL;
    shot->view.hitRadius = TORPEDO_HIT_RADIUS;
    shot->waterHeight = waterHeight;
    FaceVelocity(shot);
    return (Unk80132ED0*)shot;
}

static void FreeShot(Shot* shot)
{
    shot->isLive = false;
}

/* func_80800000_chstinger: sparks back along the flight, a puff and a flash where it struck. */
static void BurstStinger(Shot* shot)
{
    f32* position = shot->view.position;
    unkStruct800BA198* sparks = func_800BABB8(func_800B5BE4(0x1B), position, position, 1.0f, (void*)stingerSparkCommands);
    f32 back[3];
    ScaleToLength(back, shot->view.velocity, rand_fBounded(-200.0f, -400.0f));
    s16 x = (s16)back[0];
    s16 y = (s16)back[1];
    s16 z = (s16)back[2];
    func_800BA930(sparks, x, y, z, x, y, z);
    func_800BA22C(sparks, STINGER_SPARK_COUNT);
    f32 puff[3];
    OffsetAlong(puff, position, shot->view.velocity, STINGER_DUST_BACK);
    func_800BBCB8(puff, NULL, 1.0f, 1, (void*)stingerFlashCommands);
    OffsetAlong(puff, puff, shot->view.velocity, STINGER_DUST_BACK);
    func_800BABB8(func_800B5BE4(8), puff, NULL, 1.0f, (void*)stingerPuffCommands);
    QueueEggEvent(BT_EGG_EVENT_SHATTERED, shot->view.id, shot->view.type, position, 0.0f);
    FreeShot(shot);
}

/* func_808003A0_chlaundry: a sparkle and a soft thump where the underpants land. */
static void LandUnderpants(Shot* shot)
{
    f32* position = shot->view.position;
    func_8010D930(0, -1, position, (s32*)underpantsLandSound);
    EmitSparkle(position, UNDERPANTS_SPARKLE_KIND, UNDERPANTS_SPARKLE_SPRITE, UNDERPANTS_SCALE);
    QueueEggEvent(BT_EGG_EVENT_SHATTERED, shot->view.id, shot->view.type, position, 0.0f);
    FreeShot(shot);
}

static bool IsUnderwater(const Shot* shot)
{
    return shot->view.position[1] < shot->waterHeight;
}

/* func_808001E0_chtorpedo, state 3, and basub_entrypoint_6: the blast, its light and bubbles, the sub's tally. */
static void ExplodeTorpedo(Shot* shot)
{
    f32* position = shot->view.position;
    ShakeCamera(TORPEDO_SHAKE);
    AddExplosion(BT_EGG_TORPEDO, position, TORPEDO_BLAST_RADIUS);
    f32 behind[3];
    OffsetAlong(behind, position, shot->view.velocity, TORPEDO_BURST_BACK);
    func_800BABB8(NULL, behind, NULL, 1.0f, (void*)torpedoBurstCommands);
    OffsetAlong(behind, position, shot->view.velocity, TORPEDO_BUBBLES_BACK);
    if (IsUnderwater(shot)) {
        unkStruct800BA198* bubbles = _fxairbub_entrypoint_1(behind, TORPEDO_BLAST_BUBBLE_WIDTH, behind[1] + TORPEDO_BUBBLE_RISE, 1.0f);
        func_800BABB8(bubbles, behind, position, 1.0f, (void*)torpedoBlastBubbleCommands);
    }
    func_8010D930(6, -1, position, D_80800C10_basub);
    PlayerState* owner = character_getPlayerStateBounded(shot->ownerIndex);
    if (owner != NULL && owner->sub != NULL) {
        func_80800358_basub(owner, (Unk80132ED0*)shot);
    }
    FreeShot(shot);
}

static void FinishShot(Shot* shot)
{
    switch (shot->view.type) {
        case BT_EGG_STINGER:
            BurstStinger(shot);
            return;
        case BT_EGG_UNDERPANTS:
            LandUnderpants(shot);
            return;
        case BT_EGG_TORPEDO:
            ExplodeTorpedo(shot);
            return;
        default:
            LogMessage(BT_LOG_WARNING, "shot of unknown type %d", shot->view.type);
            FreeShot(shot);
            return;
    }
}

/* func_8010B990's flight: gravity with a floor on the fall, then the sweep; true when it struck the world. */
static bool MoveShot(Shot* shot, f32 deltaSeconds)
{
    f32* velocity = shot->view.velocity;
    f32* position = shot->view.position;
    memcpy(shot->view.previousPosition, position, sizeof(shot->view.previousPosition));
    velocity[1] += shot->gravity * deltaSeconds;
    if (shot->terminalSpeed < 0.0f) {
        velocity[1] = fmaxf(velocity[1], shot->terminalSpeed * deltaSeconds);
    }
    f32 next[3];
    for (s32 axis = 0; axis < 3; axis++) {
        next[axis] = position[axis] + velocity[axis] * deltaSeconds;
    }
    f32 normal[3];
    bool isStruck = SweepSphere(position, next, WORLD_SWEEP_RADIUS, normal);
    shot->traveled += sqrtf((next[0] - position[0]) * (next[0] - position[0]) + (next[1] - position[1]) * (next[1] - position[1])
        + (next[2] - position[2]) * (next[2] - position[2]));
    memcpy(position, next, sizeof(next));
    shot->view.ageSeconds += deltaSeconds;
    return isStruck;
}

/* func_80800420_chstinger: it spins down its flight until it strikes or has flown its range. */
static void StepStinger(Shot* shot, f32 deltaSeconds)
{
    bool isStruck = MoveShot(shot, deltaSeconds);
    FaceVelocity(shot);
    shot->view.rotation[2] = fmodf(shot->view.rotation[2] + deltaSeconds * STINGER_ROLL_PER_SECOND, 360.0f);
    if (isStruck || shot->traveled > STINGER_RANGE) {
        BurstStinger(shot);
    }
}

/* func_80800218_chlaundry: the underpants flap (24 frames a second) and trail dust in their first moments. */
static void StepUnderpants(Shot* shot, f32 deltaSeconds)
{
    if (shot->view.ageSeconds < UNDERPANTS_TRAIL_SECONDS) {
        func_800BABB8(func_800B5BE4(0x19), shot->view.position, NULL, 1.0f, (void*)underpantsTrailCommands);
    }
    if (shot->frameCount > 0) {
        shot->frame = fmodf(shot->frame + deltaSeconds * UNDERPANTS_FRAMES_PER_SECOND, (f32)shot->frameCount);
        shot->view.frame = (uint32_t)shot->frame;
    }
    bool isStruck = MoveShot(shot, deltaSeconds);
    if (isStruck || shot->view.ageSeconds > UNDERPANTS_LIFETIME_SECONDS) {
        LandUnderpants(shot);
    }
}

/* func_80800000_chtorpedo: bubbles under water, smoke above it. */
static void TrailTorpedo(Shot* shot)
{
    f32* position = shot->view.position;
    if (IsUnderwater(shot)) {
        unkStruct800BA198* bubbles = _fxairbub_entrypoint_1(position, TORPEDO_TRAIL_BUBBLE_WIDTH, position[1] + TORPEDO_BUBBLE_RISE, 1.0f);
        func_800BABB8(bubbles, position, NULL, 1.0f, (void*)torpedoBubbleCommands);
        return;
    }
    func_800BABB8(_fxdlsmoke_entrypoint_0(position), position, NULL, 1.0f, (void*)torpedoSmokeCommands);
}

/* func_808003DC_chtorpedo: it runs three seconds unless it strikes something first. */
static void StepTorpedo(Shot* shot, f32 deltaSeconds)
{
    bool isStruck = MoveShot(shot, deltaSeconds);
    FaceVelocity(shot);
    shot->view.rotation[2] = fmodf(shot->view.rotation[2] + deltaSeconds * TORPEDO_ROLL_PER_SECOND, 360.0f);
    TrailTorpedo(shot);
    if (isStruck || shot->view.ageSeconds > TORPEDO_LIFETIME_SECONDS) {
        ExplodeTorpedo(shot);
    }
}

void StepShots(f32 deltaSeconds)
{
    for (s32 index = 0; index < SHOT_CAPACITY; index++) {
        Shot* shot = &shots[index];
        if (!shot->isLive) {
            continue;
        }
        switch (shot->view.type) {
            case BT_EGG_STINGER:
                StepStinger(shot, deltaSeconds);
                break;
            case BT_EGG_UNDERPANTS:
                StepUnderpants(shot, deltaSeconds);
                break;
            case BT_EGG_TORPEDO:
                StepTorpedo(shot, deltaSeconds);
                break;
            default:
                FinishShot(shot);
                break;
        }
    }
}

u32 CopyShots(BtEgg* outShots, u32 capacity)
{
    u32 count = 0;
    for (s32 index = 0; index < SHOT_CAPACITY && count < capacity; index++) {
        if (shots[index].isLive) {
            outShots[count++] = shots[index].view;
        }
    }
    return count;
}

bool HitShot(u32 shotId)
{
    for (s32 index = 0; index < SHOT_CAPACITY; index++) {
        if (shots[index].isLive && shots[index].view.id == shotId) {
            FinishShot(&shots[index]);
            return true;
        }
    }
    return false;
}

void ClearShots(void)
{
    memset(shots, 0, sizeof(shots));
}
