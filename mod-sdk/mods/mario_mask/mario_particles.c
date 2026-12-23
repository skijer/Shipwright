#include "mario_particles.h"

#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "mario_rom.h"
#include "mario_surfaces.h"
#include "mario_world.h"

#define PARTICLE_KEY "mario_mask.particles"
#define PARTICLE_MAX 96
#define OWNER_MAX 8

// SM64's PARTICLE_* bits (sm64.h).
#define SM64_PARTICLE_DUST (1u << 0)
#define SM64_PARTICLE_VERTICAL_STAR (1u << 1)
#define SM64_PARTICLE_HORIZONTAL_STAR (1u << 4)
#define SM64_PARTICLE_BUBBLE (1u << 5)
#define SM64_PARTICLE_WATER_SPLASH (1u << 6)
#define SM64_PARTICLE_FIRE (1u << 11)
#define SM64_PARTICLE_SHALLOW_WATER_SPLASH (1u << 12)
#define SM64_PARTICLE_TRIANGLE (1u << 18)

// SM64 (US): group0 (Mario and his particles) is segment 4, common1 is segment 3; offsets are the decomp's.
#define GROUP0_ROM_OFFSET 0x114750
#define SMOKE_TEXTURE 0x1DEA0
#define SMOKE_FRAMES 7
#define BURN_SMOKE_TEXTURE 0x21800
#define SPARKLE_TEXTURE 0x27490
#define SPARKLE_TEXTURES 6
#define TWINKLE_TEXTURE 0x32A88
#define TWINKLE_FRAMES 9
#define SPLASH_TEXTURE 0x2A5C8
#define SPLASH_FRAMES 8
#define BUBBLE_TEXTURE 0x1CD60
#define MIST_TEXTURE 0x00080
#define FLAME_TEXTURE 0x17320
#define FLAME_FRAMES 8
#define STAR_VERTICES 0x2C198
#define STAR_VERTEX_COUNT 10
#define TRIANGLE_VERTICES 0x2C0C8
#define TRIANGLE_VERTEX_COUNT 3
#define TEXTURE_SIZE_32 0x800
#define TEXTURE_SIZE_32X64 0x1000
#define F3D_VERTEX_SIZE 16

#define SM64_FRAMES_PER_SECOND 30.0f
#define GAME_VIS_PER_SECOND 60.0f
#define BINANG_TO_RADIANS (3.14159265f / 32768.0f)
#define MIST_OPACITY 50
#define FLAME_KEEP_TICKS 8
#define BUBBLE_RISE 7.0f
// SM64 sheds them from three points turning around the key, here as close as a cap needs.
#define TWINKLE_POINTS 3
#define TWINKLES_PER_POINT 2
#define TWINKLE_RADIUS 45.0f
#define TWINKLE_STEP_UP 22.0f
#define TWINKLE_SPREAD 45.0f
#define TWINKLE_TURN (-0x3C00)

typedef enum ParticleKind {
    KIND_MIST,
    KIND_SMOKE,
    KIND_POUND_STAR,
    KIND_WALL_STAR,
    KIND_PUNCH_TRIANGLE,
    KIND_SPARKLE,
    KIND_TWINKLE,
    KIND_FLAME,
    KIND_BURN_SMOKE,
    KIND_SPLASH,
    KIND_BUBBLE,
} ParticleKind;

typedef struct Particle {
    bool isActive;
    ParticleKind kind;
    const void* owner;
    float position[3];
    int16_t moveYaw;
    float forwardVelocity;
    float velocityY;
    float scale;
    float scaleStep;
    float graphOffsetY;
    int16_t timer;
    int16_t life;
    int16_t delay;
    int16_t keepAlive;
} Particle;

typedef struct Owner {
    const void* owner;
    float position[3];
    int16_t yaw;
} Owner;

// Angles and pitches of SM64's tiny triangles and wall stars (collide_particles.inc.c).
static const int16_t kTriangleMoves[] = {
    (int16_t)0xD000, 0,      0x3000,         0, (int16_t)0xDE67, 0x2199, 0x2199, 0x2199, (int16_t)0xDE67,
    (int16_t)0xDE67, 0x2199, (int16_t)0xDE67
};
static const int16_t kWallStarMoves[] = { (int16_t)0xE000,
                                          0,
                                          0,
                                          0,
                                          0x2000,
                                          0,
                                          (int16_t)0xE99A,
                                          0x1666,
                                          0x1666,
                                          0x1666,
                                          (int16_t)0xE99A,
                                          (int16_t)0xE99A,
                                          0x1666,
                                          (int16_t)0xE99A };
static const uint8_t kStarTriangles[][3] = { { 0, 1, 2 }, { 3, 4, 1 }, { 0, 5, 3 }, { 6, 7, 0 },
                                             { 2, 8, 6 }, { 1, 9, 2 }, { 0, 3, 1 }, { 2, 6, 0 } };

static const SOHModApi* sApi;
static int16_t sActorId = -1;
static Actor* sActor;
static Particle sParticles[PARTICLE_MAX];
static Owner sOwners[OWNER_MAX];
static uint32_t sNextOwner;
static float sPendingTicks;
static const uint8_t* sGroup0;
static const uint8_t* sCommon1;
static bool sAreAssetsRead;
static Vtx sStarVertices[STAR_VERTEX_COUNT];
static Vtx sTriangleVertices[TRIANGLE_VERTEX_COUNT];
static Vtx sMistQuad[4];
static Vtx sSmokeQuad[4];
static Vtx sSparkleQuad[4];
static Vtx sTwinkleQuad[4];
static Vtx sFlameQuad[4];
static Vtx sBurnSmokeQuad[4];
static Vtx sSplashQuad[4];
static Vtx sBubbleQuad[4];

static float Sins(int16_t angle) {
    return sinf(angle * BINANG_TO_RADIANS);
}

static float Coss(int16_t angle) {
    return cosf(angle * BINANG_TO_RADIANS);
}

static float RandomRange(float low, float range) {
    return low + Rand_ZeroOne() * range;
}

static int16_t ReadHalf(const uint8_t* at) {
    return (int16_t)((at[0] << 8) | at[1]);
}

static void ReadVertices(const uint8_t* bank, uint32_t offset, uint32_t count, Vtx* out) {
    for (uint32_t index = 0; index < count; index++) {
        const uint8_t* source = bank + offset + index * F3D_VERTEX_SIZE;
        Vtx_t* vertex = &out[index].v;

        for (int32_t axis = 0; axis < 3; axis++) {
            vertex->ob[axis] = ReadHalf(source + axis * 2);
        }
        vertex->flag = 0;
        vertex->tc[0] = 0;
        vertex->tc[1] = 0;
        memcpy(vertex->cn, source + 12, 4);
    }
}

// The decomp's billboard quads: centred, `bottom` to `top` tall, the whole texture stretched over them.
static void MakeQuad(Vtx* quad, int16_t halfWidth, int16_t bottom, int16_t top, uint16_t width, uint16_t height,
                     const uint8_t* color) {
    const int16_t corners[4][2] = {
        { -halfWidth, bottom }, { halfWidth, bottom }, { halfWidth, top }, { -halfWidth, top }
    };
    const int16_t texels[4][2] = { { 0, (int16_t)(height << 5) },
                                   { (int16_t)(width << 5), (int16_t)(height << 5) },
                                   { (int16_t)(width << 5), 0 },
                                   { 0, 0 } };

    for (int32_t corner = 0; corner < 4; corner++) {
        Vtx_t* vertex = &quad[corner].v;

        vertex->ob[0] = corners[corner][0];
        vertex->ob[1] = corners[corner][1];
        vertex->ob[2] = 0;
        vertex->flag = 0;
        vertex->tc[0] = texels[corner][0];
        vertex->tc[1] = texels[corner][1];
        memcpy(vertex->cn, color, 4);
    }
}

static bool ReadAssetsOnce(void) {
    static const uint8_t kWhite[4] = { 0xFF, 0xFF, 0xFF, 0xFF };
    static const uint8_t kTwinkle[4] = { 0xFF, 0xFF, 0x64, 0xFF };
    static const uint8_t kSmoke[4] = { 0xFF, 0xFF, 0xFF, 0x64 };
    static const uint8_t kBurnSmoke[4] = { 0x14, 0x0A, 0x0A, 0xFF };

    if (sAreAssetsRead) {
        return sGroup0 != NULL && sCommon1 != NULL;
    }
    if (MarioRom_Get() == NULL) {
        return false;
    }
    sAreAssetsRead = true;
    sGroup0 = MarioRom_GetBank(GROUP0_ROM_OFFSET);
    sCommon1 = MarioRom_GetBank(MARIO_ROM_COMMON1);
    if (sGroup0 == NULL || sCommon1 == NULL) {
        return false;
    }
    ReadVertices(sCommon1, STAR_VERTICES, STAR_VERTEX_COUNT, sStarVertices);
    ReadVertices(sCommon1, TRIANGLE_VERTICES, TRIANGLE_VERTEX_COUNT, sTriangleVertices);
    MakeQuad(sMistQuad, 25, -25, 25, 32, 32, kWhite);
    MakeQuad(sSmokeQuad, 32, 0, 64, 32, 32, kSmoke);
    MakeQuad(sSparkleQuad, 32, 0, 64, 32, 32, kWhite);
    MakeQuad(sTwinkleQuad, 32, -32, 32, 32, 32, kTwinkle);
    MakeQuad(sFlameQuad, 25, -25, 25, 32, 32, kWhite);
    MakeQuad(sBurnSmokeQuad, 50, -50, 50, 32, 32, kBurnSmoke);
    MakeQuad(sSplashQuad, 64, 0, 256, 32, 64, kWhite);
    MakeQuad(sBubbleQuad, 16, 0, 32, 32, 32, kWhite);
    return true;
}

static bool HasWork(void) {
    for (int32_t index = 0; index < PARTICLE_MAX; index++) {
        if (sParticles[index].isActive) {
            return true;
        }
    }
    return false;
}

static Particle* Spawn(ParticleKind kind, const void* owner, const float* position, int16_t life) {
    for (int32_t index = 0; index < PARTICLE_MAX; index++) {
        Particle* particle = &sParticles[index];

        if (particle->isActive) {
            continue;
        }
        *particle = (Particle){ 0 };
        particle->isActive = true;
        particle->kind = kind;
        particle->owner = owner;
        particle->life = life;
        particle->scale = 1.0f;
        memcpy(particle->position, position, sizeof(particle->position));
        return particle;
    }
    return NULL;
}

static const Owner* FindOwner(const void* owner) {
    for (int32_t index = 0; index < OWNER_MAX; index++) {
        if (sOwners[index].owner == owner) {
            return &sOwners[index];
        }
    }
    return NULL;
}

void MarioParticles_Follow(const void* owner, Vec3f origin, int16_t yaw) {
    Owner* slot = (Owner*)FindOwner(owner);

    if (slot == NULL) {
        slot = &sOwners[sNextOwner++ % OWNER_MAX];
        slot->owner = owner;
    }
    slot->position[0] = origin.x * MARIO_WORLD_SCALE;
    slot->position[1] = origin.y * MARIO_WORLD_SCALE;
    slot->position[2] = origin.z * MARIO_WORLD_SCALE;
    slot->yaw = yaw;
}

// cur_obj_set_pos_relative: `forward` along Mario's facing, `side` across it.
static void PlaceRelative(float* out, const float* origin, int16_t yaw, float side, float up, float forward) {
    out[0] = origin[0] + forward * Sins(yaw) + side * Coss(yaw);
    out[1] = origin[1] + up;
    out[2] = origin[2] + forward * Coss(yaw) - side * Sins(yaw);
}

static void EmitDust(const void* owner, const float* origin) {
    Particle* mist = Spawn(KIND_MIST, owner, origin, 5);
    Particle* smoke = Spawn(KIND_SMOKE, owner, origin, SMOKE_FRAMES);

    if (mist != NULL) {
        mist->position[0] += RandomRange(-20.0f, 40.0f);
        mist->position[1] += 30.0f;
        mist->position[2] += RandomRange(-20.0f, 40.0f);
    }
    if (smoke != NULL) {
        smoke->position[0] += RandomRange(-20.0f, 40.0f);
        smoke->position[2] += RandomRange(-20.0f, 40.0f);
    }
}

static void EmitPoundStars(const void* owner, const float* origin) {
    for (int32_t index = 0; index < 8; index++) {
        Particle* star = Spawn(KIND_POUND_STAR, owner, origin, 10);

        if (star == NULL) {
            return;
        }
        star->moveYaw = (int16_t)(index * 65536 / 8);
        star->forwardVelocity = 25.0f;
        star->velocityY = 14.0f;
        star->position[1] -= 20.0f;
        star->scale = 0.28f;
        star->scaleStep = -0.015f;
    }
}

static void EmitFlung(ParticleKind kind, const void* owner, const float* origin, int16_t yaw, const int16_t* moves,
                      int32_t count) {
    const bool isTriangle = kind == KIND_PUNCH_TRIANGLE;
    float position[3];

    PlaceRelative(position, origin, yaw, 0.0f, isTriangle ? 60.0f : 30.0f, isTriangle ? 100.0f : 110.0f);
    for (int32_t index = 0; index < count; index++) {
        Particle* particle = Spawn(kind, owner, position, isTriangle ? 7 : 10);

        if (particle == NULL) {
            return;
        }
        particle->moveYaw = (int16_t)(yaw + moves[index * 2] + 0x8000);
        particle->velocityY = Sins(moves[index * 2 + 1]) * 25.0f;
        particle->forwardVelocity = Coss(moves[index * 2 + 1]) * 25.0f;
        particle->scale = isTriangle ? 1.28f : 0.28f;
        particle->scaleStep = isTriangle ? -0.2f : -0.015f;
    }
}

static void EmitSparkle(const void* owner, const float* origin) {
    Particle* sparkle = Spawn(KIND_SPARKLE, owner, origin, 12);

    if (sparkle == NULL) {
        return;
    }
    for (int32_t axis = 0; axis < 3; axis++) {
        sparkle->position[axis] += RandomRange(-50.0f, 100.0f);
    }
    sparkle->graphOffsetY = 25.0f;
}

void MarioParticles_ShedTwinkles(const void* owner, Vec3f origin) {
    static int16_t sPhase;
    const float center[3] = { origin.x * MARIO_WORLD_SCALE, origin.y * MARIO_WORLD_SCALE,
                              origin.z * MARIO_WORLD_SCALE };

    for (int32_t index = 0; index < TWINKLE_POINTS * TWINKLES_PER_POINT; index++) {
        const int32_t point = index % TWINKLE_POINTS;
        const int16_t angle = (int16_t)(sPhase + point * (0x10000 / TWINKLE_POINTS));
        float position[3];
        Particle* twinkle;

        PlaceRelative(position, center, angle, 0.0f, (point - 1) * TWINKLE_STEP_UP, TWINKLE_RADIUS);
        for (int32_t axis = 0; axis < 3; axis++) {
            position[axis] += RandomRange(-TWINKLE_SPREAD * 0.5f, TWINKLE_SPREAD);
        }
        twinkle = Spawn(KIND_TWINKLE, owner, position, TWINKLE_FRAMES);
        if (twinkle != NULL) {
            twinkle->scale = Rand_ZeroOne();
        }
    }
    sPhase += TWINKLE_TURN;
}

static void EmitFlame(const void* owner, const float* origin) {
    for (int32_t index = 0; index < PARTICLE_MAX; index++) {
        Particle* particle = &sParticles[index];

        if (particle->isActive && particle->kind == KIND_FLAME && particle->owner == owner) {
            particle->keepAlive = FLAME_KEEP_TICKS;
            return;
        }
    }

    Particle* flame = Spawn(KIND_FLAME, owner, origin, -1);

    if (flame != NULL) {
        flame->scale = 2.0f;
        flame->graphOffsetY = 70.0f;
        flame->keepAlive = FLAME_KEEP_TICKS;
    }
}

static void EmitSplash(PlayState* play, const void* owner, const float* origin) {
    Particle* splash = Spawn(KIND_SPLASH, owner, origin, 11);

    if (splash == NULL) {
        return;
    }

    const float water = MarioSurfaces_GetWaterLevel(play, origin[0] / MARIO_WORLD_SCALE, origin[2] / MARIO_WORLD_SCALE);

    if (water > MARIO_NO_WATER) {
        splash->position[1] = water * MARIO_WORLD_SCALE;
    }
}

static void EmitBubble(const void* owner, const float* origin) {
    Particle* bubble = Spawn(KIND_BUBBLE, owner, origin, 60);

    if (bubble != NULL) {
        bubble->delay = (int16_t)RandomRange(2.0f, 9.0f);
    }
}

void MarioParticles_Emit(PlayState* play, const void* owner, Vec3f origin, int16_t yaw, uint32_t particleFlags) {
    const float position[3] = { origin.x * MARIO_WORLD_SCALE, origin.y * MARIO_WORLD_SCALE,
                                origin.z * MARIO_WORLD_SCALE };

    if (particleFlags == 0 || play == NULL || !ReadAssetsOnce()) {
        return;
    }
    MarioParticles_Follow(owner, origin, yaw);
    if (particleFlags & SM64_PARTICLE_DUST) {
        EmitDust(owner, position);
    }
    if (particleFlags & SM64_PARTICLE_HORIZONTAL_STAR) {
        EmitPoundStars(owner, position);
    }
    if (particleFlags & SM64_PARTICLE_VERTICAL_STAR) {
        EmitFlung(KIND_WALL_STAR, owner, position, yaw, kWallStarMoves, ARRAY_COUNT(kWallStarMoves) / 2);
    }
    if (particleFlags & SM64_PARTICLE_TRIANGLE) {
        EmitFlung(KIND_PUNCH_TRIANGLE, owner, position, yaw, kTriangleMoves, ARRAY_COUNT(kTriangleMoves) / 2);
    }
    if (particleFlags & SM64_PARTICLE_SPARKLES) {
        EmitSparkle(owner, position);
    }
    if (particleFlags & SM64_PARTICLE_FIRE) {
        EmitFlame(owner, position);
    }
    if (particleFlags & (SM64_PARTICLE_WATER_SPLASH | SM64_PARTICLE_SHALLOW_WATER_SPLASH)) {
        EmitSplash(play, owner, position);
    }
    if (particleFlags & SM64_PARTICLE_BUBBLE) {
        EmitBubble(owner, position);
    }
}

static void MoveForward(Particle* particle) {
    particle->position[0] += Sins(particle->moveYaw) * particle->forwardVelocity;
    particle->position[1] += particle->velocityY;
    particle->position[2] += Coss(particle->moveYaw) * particle->forwardVelocity;
}

static void SpawnBurnSmoke(const Particle* flame, const Owner* owner) {
    float position[3];

    PlaceRelative(position, owner->position, owner->yaw, 0.0f, 0.0f, -30.0f);

    Particle* smoke = Spawn(KIND_BURN_SMOKE, flame->owner, position, 24);

    if (smoke != NULL) {
        smoke->forwardVelocity = RandomRange(0.5f, 2.0f);
        smoke->moveYaw = (int16_t)(owner->yaw + 0x7000 + (int16_t)RandomRange(0.0f, 8192.0f));
        smoke->velocityY = 8.0f;
        smoke->graphOffsetY = 50.0f;
    }
}

static void TickFlame(Particle* flame) {
    const Owner* owner = FindOwner(flame->owner);

    if (owner == NULL || --flame->keepAlive < 0) {
        flame->isActive = false;
        return;
    }
    memcpy(flame->position, owner->position, sizeof(flame->position));
    if (flame->timer & 1) {
        SpawnBurnSmoke(flame, owner);
    }
}

static void TickBubble(PlayState* play, Particle* bubble) {
    if (bubble->delay > 0) {
        const Owner* owner = FindOwner(bubble->owner);

        if (--bubble->delay == 0 && owner != NULL) {
            memcpy(bubble->position, owner->position, sizeof(bubble->position));
            bubble->position[0] += RandomRange(-50.0f, 100.0f);
            bubble->position[1] += RandomRange(0.0f, 50.0f);
            bubble->position[2] += RandomRange(-50.0f, 100.0f);
        }
        return;
    }
    bubble->position[0] += RandomRange(-2.0f, 5.0f);
    bubble->position[1] += BUBBLE_RISE;
    bubble->position[2] += RandomRange(-2.0f, 5.0f);

    const float water = MarioSurfaces_GetWaterLevel(play, bubble->position[0] / MARIO_WORLD_SCALE,
                                                    bubble->position[2] / MARIO_WORLD_SCALE);

    if (water <= MARIO_NO_WATER || bubble->position[1] > water * MARIO_WORLD_SCALE) {
        bubble->isActive = false;
    }
}

static void TickParticle(PlayState* play, Particle* particle) {
    switch (particle->kind) {
        case KIND_MIST:
            particle->scale = particle->timer * 0.5f + 0.1f;
            break;
        case KIND_POUND_STAR:
        case KIND_WALL_STAR:
        case KIND_PUNCH_TRIANGLE:
            MoveForward(particle);
            particle->scale += particle->scaleStep;
            break;
        case KIND_BURN_SMOKE:
            MoveForward(particle);
            break;
        case KIND_FLAME:
            TickFlame(particle);
            break;
        case KIND_BUBBLE:
            TickBubble(play, particle);
            if (particle->delay > 0) {
                return;
            }
            break;
        default:
            break;
    }
    particle->timer++;
    if (particle->life > 0 && particle->timer >= particle->life) {
        particle->isActive = false;
    }
}

// SM64 animates at 30 Hz; the game updates at its own rate.
static void Tick(Actor* actor, PlayState* play) {
    const int32_t updateRate = (R_UPDATE_RATE > 0) ? R_UPDATE_RATE : 3;

    sPendingTicks += SM64_FRAMES_PER_SECOND * updateRate / GAME_VIS_PER_SECOND;
    while (sPendingTicks >= 1.0f) {
        sPendingTicks -= 1.0f;
        for (int32_t index = 0; index < PARTICLE_MAX; index++) {
            if (sParticles[index].isActive) {
                TickParticle(play, &sParticles[index]);
            }
        }
    }
}

typedef enum Blend {
    BLEND_OPAQUE,
    BLEND_CUTOUT,
    BLEND_TRANSLUCENT,
} Blend;

static void SetupBlend(Gfx** displayList, Blend blend) {
    gDPPipeSync((*displayList)++);
    gDPSetCycleType((*displayList)++, G_CYC_1CYCLE);
    gSPClearGeometryMode((*displayList)++, G_LIGHTING | G_FOG | G_CULL_BOTH | G_TEXTURE_GEN | G_TEXTURE_GEN_LINEAR);
    gSPSetGeometryMode((*displayList)++, G_ZBUFFER | G_SHADE | G_SHADING_SMOOTH);
    switch (blend) {
        case BLEND_CUTOUT:
            gDPSetRenderMode((*displayList)++, G_RM_AA_ZB_TEX_EDGE, G_RM_AA_ZB_TEX_EDGE2);
            gDPSetAlphaCompare((*displayList)++, G_AC_THRESHOLD);
            gDPSetBlendColor((*displayList)++, 0, 0, 0, 128);
            break;
        case BLEND_TRANSLUCENT:
            gDPSetRenderMode((*displayList)++, G_RM_AA_ZB_XLU_SURF, G_RM_AA_ZB_XLU_SURF2);
            gDPSetAlphaCompare((*displayList)++, G_AC_NONE);
            break;
        default:
            gDPSetRenderMode((*displayList)++, G_RM_AA_ZB_OPA_SURF, G_RM_AA_ZB_OPA_SURF2);
            gDPSetAlphaCompare((*displayList)++, G_AC_NONE);
            break;
    }
}

static void LoadTexture(Gfx** displayList, const uint8_t* texture, uint32_t format, uint32_t width, uint32_t height) {
    const uint32_t maskT = (height == 64) ? 6 : 5;

    gSPTexture((*displayList)++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON);
    gDPLoadTextureBlock((*displayList)++, texture, format, G_IM_SIZ_16b, width, height, 0, G_TX_NOMIRROR | G_TX_CLAMP,
                        G_TX_NOMIRROR | G_TX_CLAMP, 5, maskT, G_TX_NOLOD, G_TX_NOLOD);
}

static void DrawQuad(Gfx** displayList, const Vtx* quad) {
    gSPVertex((*displayList)++, (uintptr_t)quad, 4, 0);
    gSP2Triangles((*displayList)++, 0, 1, 2, 0, 0, 2, 3, 0);
}

static void DrawShape(Gfx** displayList, const Particle* particle) {
    if (particle->kind == KIND_PUNCH_TRIANGLE) {
        gSPVertex((*displayList)++, (uintptr_t)sTriangleVertices, TRIANGLE_VERTEX_COUNT, 0);
        gSP1Triangle((*displayList)++, 0, 1, 2, 0);
        return;
    }
    gSPVertex((*displayList)++, (uintptr_t)sStarVertices, STAR_VERTEX_COUNT, 0);
    for (size_t index = 0; index < ARRAY_COUNT(kStarTriangles); index++) {
        gSP1Triangle((*displayList)++, kStarTriangles[index][0], kStarTriangles[index][1], kStarTriangles[index][2], 0);
    }
}

static int32_t GetSparkleTexture(const Particle* particle) {
    return SPARKLE_TEXTURES - 1 - MIN(particle->timer / 2, SPARKLE_TEXTURES - 1);
}

// Its five pictures, there and back.
static int32_t GetTwinkleTexture(const Particle* particle) {
    const int32_t middle = TWINKLE_FRAMES / 2;

    return middle - abs(MIN(particle->timer, TWINKLE_FRAMES - 1) - middle);
}

static int32_t GetSplashFrame(const Particle* particle) {
    const int32_t frame = (particle->timer < 6) ? particle->timer / 2 : particle->timer - 3;

    return MIN(frame, SPLASH_FRAMES - 1);
}

// Each look is the decomp's display list of that particle, rebuilt with the textures of the decoded banks.
static void DrawLook(Gfx** displayList, const Particle* particle) {
    switch (particle->kind) {
        case KIND_MIST:
            gDPSetCombineLERP((*displayList)++, TEXEL0, 0, SHADE, 0, TEXEL0, 0, ENVIRONMENT, 0, TEXEL0, 0, SHADE, 0,
                              TEXEL0, 0, ENVIRONMENT, 0);
            gDPSetEnvColor((*displayList)++, 255, 255, 255, MIST_OPACITY);
            LoadTexture(displayList, sCommon1 + MIST_TEXTURE, G_IM_FMT_IA, 32, 32);
            DrawQuad(displayList, sMistQuad);
            break;
        case KIND_SMOKE:
            gDPSetCombineLERP((*displayList)++, TEXEL0, 0, SHADE, 0, TEXEL0, 0, SHADE, 0, TEXEL0, 0, SHADE, 0, TEXEL0,
                              0, SHADE, 0);
            LoadTexture(displayList, sGroup0 + SMOKE_TEXTURE + MIN(particle->timer, SMOKE_FRAMES - 1) * TEXTURE_SIZE_32,
                        G_IM_FMT_IA, 32, 32);
            DrawQuad(displayList, sSmokeQuad);
            break;
        case KIND_SPARKLE:
            gDPSetCombineLERP((*displayList)++, 0, 0, 0, TEXEL0, 0, 0, 0, TEXEL0, 0, 0, 0, TEXEL0, 0, 0, 0, TEXEL0);
            LoadTexture(displayList, sGroup0 + SPARKLE_TEXTURE + GetSparkleTexture(particle) * TEXTURE_SIZE_32,
                        G_IM_FMT_RGBA, 32, 32);
            DrawQuad(displayList, sSparkleQuad);
            break;
        case KIND_TWINKLE:
            gDPSetCombineLERP((*displayList)++, TEXEL0, 0, SHADE, 0, TEXEL0, 0, SHADE, 0, TEXEL0, 0, SHADE, 0, TEXEL0,
                              0, SHADE, 0);
            LoadTexture(displayList, sGroup0 + TWINKLE_TEXTURE + GetTwinkleTexture(particle) * TEXTURE_SIZE_32,
                        G_IM_FMT_IA, 32, 32);
            DrawQuad(displayList, sTwinkleQuad);
            break;
        case KIND_FLAME:
            gDPSetCombineLERP((*displayList)++, TEXEL0, 0, ENVIRONMENT, 0, TEXEL0, 0, ENVIRONMENT, 0, TEXEL0, 0,
                              ENVIRONMENT, 0, TEXEL0, 0, ENVIRONMENT, 0);
            gDPSetEnvColor((*displayList)++, 255, 50, 0, 200);
            LoadTexture(displayList, sCommon1 + FLAME_TEXTURE + (particle->timer % FLAME_FRAMES) * TEXTURE_SIZE_32,
                        G_IM_FMT_IA, 32, 32);
            DrawQuad(displayList, sFlameQuad);
            break;
        case KIND_BURN_SMOKE:
            gDPSetCombineLERP((*displayList)++, TEXEL0, 0, SHADE, 0, TEXEL0, 0, SHADE, 0, TEXEL0, 0, SHADE, 0, TEXEL0,
                              0, SHADE, 0);
            LoadTexture(displayList, sGroup0 + BURN_SMOKE_TEXTURE, G_IM_FMT_RGBA, 32, 32);
            DrawQuad(displayList, sBurnSmokeQuad);
            break;
        case KIND_SPLASH:
            gDPSetCombineLERP((*displayList)++, 0, 0, 0, TEXEL0, 0, 0, 0, TEXEL0, 0, 0, 0, TEXEL0, 0, 0, 0, TEXEL0);
            LoadTexture(displayList, sGroup0 + SPLASH_TEXTURE + GetSplashFrame(particle) * TEXTURE_SIZE_32X64,
                        G_IM_FMT_RGBA, 32, 64);
            DrawQuad(displayList, sSplashQuad);
            break;
        case KIND_BUBBLE:
            gDPSetCombineLERP((*displayList)++, 0, 0, 0, TEXEL0, 0, 0, 0, TEXEL0, 0, 0, 0, TEXEL0, 0, 0, 0, TEXEL0);
            LoadTexture(displayList, sGroup0 + BUBBLE_TEXTURE, G_IM_FMT_RGBA, 32, 32);
            DrawQuad(displayList, sBubbleQuad);
            break;
        default:
            gSPTexture((*displayList)++, 0, 0, 0, G_TX_RENDERTILE, G_OFF);
            gDPSetCombineLERP((*displayList)++, 0, 0, 0, SHADE, 0, 0, 0, SHADE, 0, 0, 0, SHADE, 0, 0, 0, SHADE);
            DrawShape(displayList, particle);
            break;
    }
}

static Blend GetBlend(ParticleKind kind) {
    switch (kind) {
        case KIND_MIST:
        case KIND_SMOKE:
        case KIND_FLAME:
        case KIND_TWINKLE:
        case KIND_BURN_SMOKE:
            return BLEND_TRANSLUCENT;
        case KIND_SPARKLE:
        case KIND_SPLASH:
        case KIND_BUBBLE:
            return BLEND_CUTOUT;
        default:
            return BLEND_OPAQUE;
    }
}

static void DrawParticle(PlayState* play, const Particle* particle) {
    const Blend blend = GetBlend(particle->kind);
    const float scale = particle->scale / MARIO_WORLD_SCALE;

    if (particle->delay > 0 || scale <= 0.0f) {
        return;
    }

    OPEN_DISPS(play->state.gfxCtx);

    Gfx** displayList = (blend == BLEND_TRANSLUCENT) ? &POLY_XLU_DISP : &POLY_OPA_DISP;

    SetupBlend(displayList, blend);
    Matrix_Translate(particle->position[0] / MARIO_WORLD_SCALE,
                     (particle->position[1] + particle->graphOffsetY) / MARIO_WORLD_SCALE,
                     particle->position[2] / MARIO_WORLD_SCALE, MTXMODE_NEW);
    Matrix_ReplaceRotation(&play->billboardMtxF);
    Matrix_Scale(scale, scale, scale, MTXMODE_APPLY);
    gSPMatrix((*displayList)++, MARIO_FINALIZE_MATRIX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    DrawLook(displayList, particle);
    gDPPipeSync((*displayList)++);
    gSPTexture((*displayList)++, 0, 0, 0, G_TX_RENDERTILE, G_OFF);

    CLOSE_DISPS(play->state.gfxCtx);
}

static void Draw(Actor* actor, PlayState* play) {
    if (!ReadAssetsOnce()) {
        return;
    }
    for (int32_t index = 0; index < PARTICLE_MAX; index++) {
        if (sParticles[index].isActive) {
            DrawParticle(play, &sParticles[index]);
        }
    }
}

static void Init(Actor* actor, PlayState* play) {
    sActor = actor;
    actor->flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED;
}

// The scene is gone: its particles stood in it.
static void Destroy(Actor* actor, PlayState* play) {
    if (sActor == actor) {
        sActor = NULL;
    }
    memset(sParticles, 0, sizeof(sParticles));
    memset(sOwners, 0, sizeof(sOwners));
}

void MarioParticles_EnsureActor(PlayState* play) {
    if (sActor != NULL || sActorId < 0 || play == NULL || !HasWork()) {
        return;
    }
    Actor_Spawn(&play->actorCtx, play, sActorId, 0.0f, 0.0f, 0.0f, 0, 0, 0, 0);
}

void MarioParticles_Register(const SOHModApi* api) {
    SOHActorDefinition definition = { 0 };

    sApi = api;
    if (!SOH_MOD_API_HAS(api, RegisterActor)) {
        return;
    }
    definition.structSize = sizeof(definition);
    definition.key = PARTICLE_KEY;
    definition.description = "Mario's SM64 particles";
    definition.category = ACTORCAT_MISC;
    definition.objectId = MARIO_GAMEPLAY_KEEP;
    definition.instanceSize = sizeof(Actor);
    definition.init = Init;
    definition.destroy = Destroy;
    definition.update = Tick;
    definition.draw = Draw;
    sActorId = api->RegisterActor(&definition);
}
