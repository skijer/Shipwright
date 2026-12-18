#include <math.h>
#include <string.h>

#include "wolf_bind.h"
#include "wolf_dome.h"
#include "wolf_internal.h"

#define HIT_SPARKS 40
#define STRAND_POINTS_MAX 38
#define QUADS_PER_LOAD 8
// Vertices are s16: positions relative to the anchor, in eighths of a unit.
#define VERTEX_UNITS 8.0f
// JPA draws its shapes 25 units per unit of particle size.
#define JPA_SIZE_UNIT 25.0f
#define MIN_BIND_SIZE 0.5f
#define MAX_BIND_SIZE 1.3f
#define BIND_SIZE_EYE_HEIGHT 115.0f

#define BEAM_LIFE 6.0f
#define BEAM_WIDTH 0.6f
#define SPARK_LIFE 20.0f
#define SPARK_LIFE_RANDOM 0.4f
#define SPARK_WIDTH 0.26f
#define SPARK_LENGTH 0.9f
#define SPARK_OMNI_SPEED 15.0f
#define SPARK_AXIS_SPEED 30.0f
#define SPARK_UP_SPEED 65.0f
#define SPARK_SPREAD 0.6f
#define SPARK_SPEED_RATIO 0.5f
#define SPARK_AIR_RESIST 0.85f
#define FLASH_END 5.0f
#define FLASH_POINTS 18
#define FLASH_MIN_RADIUS 0.875f
#define STRAND_START 5.0f
#define STRAND_PERIOD 3.0f
#define STRAND_POINTS 38
#define STRAND_RADIUS 100.0f
#define STRAND_MIN_RADIUS 0.5f
#define STRAND_DRIFT 3.0f
#define STRAND_WIDTH 0.7f

typedef struct {
    Vec3f pos;
    Vec3f velocity;
    f32 age;
    f32 life;
} Spark;

typedef struct {
    Actor* actor;
    f32 age;
    f32 size;
    Vec3f origin;
    Vec3f beamEnd;
    bool hasBeam;
    Spark sparks[HIT_SPARKS];
    Vec3f strand[STRAND_POINTS_MAX];
    Vec3f strandDrift[STRAND_POINTS_MAX];
    u32 strandPointCount;
    f32 strandAge;
} BindSlot;

typedef struct {
    Vtx* vertices;
    u32 quadCount;
    u32 quadCapacity;
    const WolfTexture* texture;
    Vec3f anchor;
} QuadBatch;

typedef struct {
    Color_RGBA8 prim;
    Color_RGBA8 env;
    bool isTextureColored;
} BindColors;

// e_prim / e_env, light world: the emitter colours every bind particle multiplies its own by.
static const Color_RGB8 kBindPrim = { 0xFF, 0x78, 0x00 };
static const Color_RGB8 kBindEnv = { 0x5A, 0x2D, 0x2D };
// ZI_J_MIDONA_BIND_B's emitter rotation: 0, 35 and -50 degrees.
static const Vec3s kStrandRotation = { 0, 35 * 0x8000 / 180, -50 * 0x8000 / 180 };

static BindSlot sSlots[LOCK_MAX_TARGETS];

static bool IsLockProc(void) {
    return gWolf.proc == PROC_WOLF_ROLL_CHARGE_MOVE || gWolf.proc == PROC_WOLF_LOCK_ATTACK ||
           gWolf.proc == PROC_WOLF_LOCK_ATTACK_TURN;
}

static bool IsLocked(PlayState* play, Actor* actor) {
    for (s32 i = 0; i < gWolf.lockCount; i++) {
        if (gWolf.locks[i] == actor) {
            return IsLiveActor(play, actor);
        }
    }
    return false;
}

static BindSlot* FindSlot(Actor* actor) {
    for (s32 i = 0; i < LOCK_MAX_TARGETS; i++) {
        if (sSlots[i].actor == actor) {
            return &sSlots[i];
        }
    }
    return NULL;
}

static bool HasActiveSlot(void) {
    for (s32 i = 0; i < LOCK_MAX_TARGETS; i++) {
        if (sSlots[i].actor != NULL) {
            return true;
        }
    }
    return false;
}

static void ScaleVec(Vec3f* v, f32 scale) {
    v->x *= scale;
    v->y *= scale;
    v->z *= scale;
}

static void NormalizeVec(Vec3f* v) {
    f32 length = sqrtf(v->x * v->x + v->y * v->y + v->z * v->z);
    if (length > 0.0001f) {
        ScaleVec(v, 1.0f / length);
    }
}

static void CrossVec(const Vec3f* a, const Vec3f* b, Vec3f* out) {
    out->x = a->y * b->z - a->z * b->y;
    out->y = a->z * b->x - a->x * b->z;
    out->z = a->x * b->y - a->y * b->x;
}

static Vec3f GetRandomDirection(void) {
    s16 yaw = (s16)(Rand_ZeroOne() * 0x10000);
    f32 y = Rand_CenteredFloat(2.0f);
    f32 ring = sqrtf(MAX(0.0f, 1.0f - y * y));
    Vec3f out = { ring * Math_SinS(yaw), y, ring * Math_CosS(yaw) };
    return out;
}

// The enemies pass 0.5 (bats) to 1.3 (bulblins); OoT enemies get it from how high their eyes are.
static f32 GetBindSize(Actor* actor) {
    f32 eyeHeight = (actor->focus.pos.y - actor->world.pos.y) / RenderScale();
    return CLAMP(eyeHeight / BIND_SIZE_EYE_HEIGHT, MIN_BIND_SIZE, MAX_BIND_SIZE);
}

// ZI_J_MIDONA_BINDHIT_A: 40 point-emitted streaks, thrown up and out, slowed by air resistance.
static void SpawnSparks(BindSlot* slot) {
    for (s32 i = 0; i < HIT_SPARKS; i++) {
        Spark* spark = &slot->sparks[i];
        Vec3f omni = GetRandomDirection();
        Vec3f axis = { omni.x, 0.0f, omni.z };
        Vec3f up = { Rand_CenteredFloat(2.0f * SPARK_SPREAD), 1.0f, Rand_CenteredFloat(2.0f * SPARK_SPREAD) };
        NormalizeVec(&axis);
        NormalizeVec(&up);
        f32 ratio = 1.0f + Rand_CenteredFloat(2.0f * SPARK_SPEED_RATIO);
        spark->velocity.x = (omni.x * SPARK_OMNI_SPEED + axis.x * SPARK_AXIS_SPEED + up.x * SPARK_UP_SPEED) * ratio;
        spark->velocity.y = (omni.y * SPARK_OMNI_SPEED + up.y * SPARK_UP_SPEED) * ratio;
        spark->velocity.z = (omni.z * SPARK_OMNI_SPEED + axis.z * SPARK_AXIS_SPEED + up.z * SPARK_UP_SPEED) * ratio;
        ScaleVec(&spark->velocity, slot->size);
        spark->pos = (Vec3f){ 0.0f, 0.0f, 0.0f };
        spark->age = 0.0f;
        spark->life = SPARK_LIFE * (1.0f - SPARK_LIFE_RANDOM * Rand_ZeroOne());
    }
}

// The first frame an enemy finds itself locked (bind mode 0 -> 1): beam to Midna's hair, sparks, LOCK_ON.
static void StartBind(BindSlot* slot, Actor* actor) {
    memset(slot, 0, sizeof(*slot));
    slot->actor = actor;
    slot->size = GetBindSize(actor);
    slot->origin = actor->focus.pos;
    slot->hasBeam = GetMidnaHairTop(&slot->beamEnd);
    SpawnSparks(slot);
    PlayVoice("MIDNA_BIND_LOCK_ON");
}

static void SyncSlots(PlayState* play) {
    bool isActive = IsLockProc();
    for (s32 i = 0; i < LOCK_MAX_TARGETS; i++) {
        if (sSlots[i].actor != NULL && (!isActive || !IsLocked(play, sSlots[i].actor))) {
            sSlots[i].actor = NULL;
        }
    }
    if (!isActive) {
        return;
    }
    for (s32 i = 0; i < gWolf.lockCount; i++) {
        Actor* actor = gWolf.locks[i];
        if (FindSlot(actor) != NULL || !IsLiveActor(play, actor)) {
            continue;
        }
        BindSlot* free = FindSlot(NULL);
        if (free != NULL) {
            StartBind(free, actor);
        }
    }
}

static void StepSparks(BindSlot* slot, f32 ticks) {
    f32 resist = powf(SPARK_AIR_RESIST, ticks);
    for (s32 i = 0; i < HIT_SPARKS; i++) {
        Spark* spark = &slot->sparks[i];
        if (spark->age >= spark->life) {
            continue;
        }
        ScaleVec(&spark->velocity, resist);
        spark->pos.x += TpLength(spark->velocity.x) * ticks;
        spark->pos.y += TpLength(spark->velocity.y) * ticks;
        spark->pos.z += TpLength(spark->velocity.z) * ticks;
        spark->age += ticks;
    }
}

static Vec3f GetSpherePoint(f32 radius, s16 latitude, s16 longitude) {
    Vec3f out = { radius * Math_CosS(latitude) * Math_SinS(longitude), -radius * Math_SinS(latitude),
                  radius * Math_CosS(latitude) * Math_CosS(longitude) };
    return out;
}

// ZI_J_MIDONA_BIND_A: 18 random points on a shell whose radius keys 50 -> 200 -> 100 over its first frames.
static void BuildFlashStrand(BindSlot* slot) {
    f32 volume = slot->age < 2.0f ? 50.0f + 75.0f * slot->age : 200.0f - 50.0f * MIN(slot->age - 2.0f, 2.0f);
    for (s32 i = 0; i < FLASH_POINTS; i++) {
        f32 radius = TpLength(volume * slot->size) * (FLASH_MIN_RADIUS + (1.0f - FLASH_MIN_RADIUS) * Rand_ZeroOne());
        slot->strand[i] = GetSpherePoint(radius, (s16)(Rand_ZeroOne() * 0x10000) >> 1, (s16)(Rand_ZeroOne() * 0x10000));
    }
    slot->strandPointCount = FLASH_POINTS;
    slot->strandAge = 0.0f;
}

static void RotateStrandPoint(Vec3f* point) {
    Vec3f turned;
    Matrix_Push();
    Matrix_RotateZYX(kStrandRotation.x, kStrandRotation.y, kStrandRotation.z, MTXMODE_NEW);
    Matrix_MultVec3f(point, &turned);
    Matrix_Pop();
    *point = turned;
}

// ZI_J_MIDONA_BIND_B: JPAVolumeSphere at fixed interval, 38 points on rings of 1, 4, 8, 12, 8, 4 and 1.
static void BuildYarnStrand(BindSlot* slot) {
    static const u8 kRing[] = { 1, 4, 8, 12, 8, 4, 1 };
    u32 count = 0;
    for (s32 ring = 0; ring < ARRAY_COUNT(kRing); ring++) {
        s16 latitude = (s16)(ring * 0x8000 / (ARRAY_COUNT(kRing) - 1) + 0x4000);
        for (s32 n = 0; n < kRing[ring]; n++) {
            s16 longitude = kRing[ring] > 1 ? (s16)(n * 0x10000 / (kRing[ring] - 1) + 0x8000) : (s16)0x8000;
            f32 radius = TpLength(STRAND_RADIUS * slot->size) *
                         (STRAND_MIN_RADIUS + (1.0f - STRAND_MIN_RADIUS) * Rand_ZeroOne());
            Vec3f point = GetSpherePoint(radius, latitude, longitude);
            RotateStrandPoint(&point);
            slot->strand[count] = point;
            slot->strandDrift[count] = GetRandomDirection();
            ScaleVec(&slot->strandDrift[count], TpLength(STRAND_DRIFT * slot->size) * Rand_ZeroOne());
            count++;
        }
    }
    slot->strandPointCount = count;
    slot->strandAge = 0.0f;
}

// BIND_A flashes on every frame of its first five; BIND_B lays a new strand every third frame, each living three.
static void StepStrands(BindSlot* slot, f32 ticks) {
    f32 previous = slot->age;
    slot->strandAge += ticks;
    for (s32 i = 0; i < (s32)slot->strandPointCount && slot->age >= STRAND_START; i++) {
        slot->strand[i].x += slot->strandDrift[i].x * ticks;
        slot->strand[i].y += slot->strandDrift[i].y * ticks;
        slot->strand[i].z += slot->strandDrift[i].z * ticks;
    }
    slot->age += ticks;
    if (slot->age < FLASH_END) {
        BuildFlashStrand(slot);
        return;
    }
    s32 before = (s32)floorf(MAX(previous - STRAND_START, -1.0f) / STRAND_PERIOD);
    s32 now = (s32)floorf((slot->age - STRAND_START) / STRAND_PERIOD);
    if (previous < STRAND_START || now != before) {
        BuildYarnStrand(slot);
    }
}

static f32 GetFadeInOut(f32 age, f32 life) {
    f32 t = age / life;
    if (t < 0.25f) {
        return t / 0.25f;
    }
    return t > 0.75f ? MAX(0.0f, (1.0f - t) / 0.25f) : 1.0f;
}

static u32 Log2(u32 value) {
    u32 bits = 0;
    while ((1u << bits) < value) {
        bits++;
    }
    return bits;
}

static Vtx MakeVertex(const QuadBatch* batch, const Vec3f* world, f32 s, f32 t) {
    Vtx vertex;
    memset(&vertex, 0, sizeof(vertex));
    vertex.v.ob[0] = (s16)CLAMP((world->x - batch->anchor.x) * VERTEX_UNITS, -32768.0f, 32767.0f);
    vertex.v.ob[1] = (s16)CLAMP((world->y - batch->anchor.y) * VERTEX_UNITS, -32768.0f, 32767.0f);
    vertex.v.ob[2] = (s16)CLAMP((world->z - batch->anchor.z) * VERTEX_UNITS, -32768.0f, 32767.0f);
    vertex.v.tc[0] = (s16)(s * batch->texture->drawWidth * 32.0f);
    vertex.v.tc[1] = (s16)(t * batch->texture->drawHeight * 32.0f);
    memset(vertex.v.cn, 0xFF, sizeof(vertex.v.cn));
    return vertex;
}

// A ribbon from a to b turned to face the camera: JPA's Direction and Stripe shapes.
static void AddRibbon(QuadBatch* batch, PlayState* play, const Vec3f* a, const Vec3f* b, f32 halfWidth, f32 t0,
                      f32 t1) {
    if (batch->quadCount >= batch->quadCapacity) {
        return;
    }
    Vec3f along = { b->x - a->x, b->y - a->y, b->z - a->z };
    Vec3f toCamera = { play->view.eye.x - a->x, play->view.eye.y - a->y, play->view.eye.z - a->z };
    Vec3f side;
    CrossVec(&along, &toCamera, &side);
    NormalizeVec(&side);
    ScaleVec(&side, halfWidth);
    Vec3f corners[4] = { { a->x - side.x, a->y - side.y, a->z - side.z },
                         { a->x + side.x, a->y + side.y, a->z + side.z },
                         { b->x + side.x, b->y + side.y, b->z + side.z },
                         { b->x - side.x, b->y - side.y, b->z - side.z } };
    Vtx* out = &batch->vertices[batch->quadCount * 4];
    out[0] = MakeVertex(batch, &corners[0], 0.0f, t0);
    out[1] = MakeVertex(batch, &corners[1], 1.0f, t0);
    out[2] = MakeVertex(batch, &corners[2], 1.0f, t1);
    out[3] = MakeVertex(batch, &corners[3], 0.0f, t1);
    batch->quadCount++;
}

static bool BeginBatch(PlayState* play, QuadBatch* batch, u32 bindTexture, const Vec3f* anchor, u32 quads) {
    batch->texture = WolfDome_GetBindTexture(bindTexture);
    batch->vertices = Graph_Alloc(play->state.gfxCtx, quads * 4 * sizeof(Vtx));
    batch->quadCount = 0;
    batch->quadCapacity = quads;
    batch->anchor = *anchor;
    return batch->texture != NULL && batch->vertices != NULL;
}

// JPA's TEV: colour = lerp(env, prim, texel) or the prim alone, alpha = texel alpha * prim alpha; z test, no write.
static void DrawBatch(PlayState* play, const QuadBatch* batch, const BindColors* colors) {
    if (batch->quadCount == 0) {
        return;
    }
    const WolfTexture* texture = batch->texture;
    OPEN_DISPS(play->state.gfxCtx);
    Matrix_Translate(batch->anchor.x, batch->anchor.y, batch->anchor.z, MTXMODE_NEW);
    Matrix_Scale(1.0f / VERTEX_UNITS, 1.0f / VERTEX_UNITS, 1.0f / VERTEX_UNITS, MTXMODE_APPLY);
    gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gDPPipeSync(POLY_XLU_DISP++);
    gSPLoadGeometryMode(POLY_XLU_DISP++, G_SHADE | G_SHADING_SMOOTH | G_ZBUFFER);
    gDPSetCycleType(POLY_XLU_DISP++, G_CYC_2CYCLE);
    gDPSetRenderMode(POLY_XLU_DISP++, G_RM_PASS, G_RM_ZB_XLU_SURF2);
    gDPSetTextureFilter(POLY_XLU_DISP++, G_TF_BILERP);
    if (colors->isTextureColored) {
        gDPSetCombineLERP(POLY_XLU_DISP++, PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT, TEXEL0, 0, PRIMITIVE, 0, 0, 0,
                          0, COMBINED, 0, 0, 0, COMBINED);
    } else {
        gDPSetCombineLERP(POLY_XLU_DISP++, 0, 0, 0, PRIMITIVE, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, COMBINED, 0, 0, 0,
                          COMBINED);
    }
    gDPSetPrimColor(POLY_XLU_DISP++, 0, 0, colors->prim.r, colors->prim.g, colors->prim.b, colors->prim.a);
    gDPSetEnvColor(POLY_XLU_DISP++, colors->env.r, colors->env.g, colors->env.b, 255);
    gSPTexture(POLY_XLU_DISP++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON);
    gDPLoadTextureTile(POLY_XLU_DISP++, texture->pixels, G_IM_FMT_RGBA, G_IM_SIZ_32b, texture->drawWidth,
                       texture->drawHeight, 0, 0, texture->drawWidth - 1, texture->drawHeight - 1, 0,
                       texture->wrapS == WOLF_WRAP_CLAMP ? G_TX_CLAMP : G_TX_WRAP,
                       texture->wrapT == WOLF_WRAP_CLAMP ? G_TX_CLAMP : G_TX_WRAP, Log2(texture->drawWidth),
                       Log2(texture->drawHeight), G_TX_NOLOD, G_TX_NOLOD);
    for (u32 first = 0; first < batch->quadCount; first += QUADS_PER_LOAD) {
        u32 quads = MIN(QUADS_PER_LOAD, batch->quadCount - first);
        gSPVertex(POLY_XLU_DISP++, (uintptr_t)&batch->vertices[first * 4], quads * 4, 0);
        for (u32 q = 0; q < quads; q++) {
            gSP2Triangles(POLY_XLU_DISP++, q * 4, q * 4 + 1, q * 4 + 2, 0, q * 4, q * 4 + 2, q * 4 + 3, 0);
        }
    }
    CLOSE_DISPS(play->state.gfxCtx);
}

static Color_RGBA8 TintPrim(u8 level, u8 alpha) {
    Color_RGBA8 out = { (u8)(kBindPrim.r * level / 255), (u8)(kBindPrim.g * level / 255),
                        (u8)(kBindPrim.b * level / 255), alpha };
    return out;
}

static Color_RGBA8 GetBindEnv(void) {
    Color_RGBA8 out = { kBindEnv.r, kBindEnv.g, kBindEnv.b, 255 };
    return out;
}

// ZI_J_MIDONA_BINDBEAM_A: a crossed quad from the enemy to the hair, 6 frames; its prim alpha keys 255 -> 100 -> 0.
static void DrawBeam(PlayState* play, const BindSlot* slot) {
    if (!slot->hasBeam || slot->age >= BEAM_LIFE) {
        return;
    }
    QuadBatch batch;
    if (!BeginBatch(play, &batch, WOLF_DOME_BIND_BEAM, &slot->origin, 1)) {
        return;
    }
    f32 keyed = slot->age < 7.0f ? 255.0f - 155.0f * slot->age / 7.0f : 100.0f * (8.0f - slot->age);
    f32 fade = slot->age < BEAM_LIFE * 0.5f ? 1.0f : 1.0f - (slot->age / BEAM_LIFE - 0.5f) / 0.5f;
    AddRibbon(&batch, play, &slot->origin, &slot->beamEnd, TpLength(JPA_SIZE_UNIT * BEAM_WIDTH * slot->size), 0.0f,
              1.0f);
    BindColors colors = { TintPrim(255, (u8)CLAMP(keyed * fade, 0.0f, 255.0f)), GetBindEnv(), true };
    DrawBatch(play, &batch, &colors);
}

// Each spark's prim keys white at 3 to black at 15, through the emitter's orange.
static void DrawSparks(PlayState* play, const BindSlot* slot) {
    QuadBatch batch;
    if (!BeginBatch(play, &batch, WOLF_DOME_BIND_SPARK, &slot->origin, HIT_SPARKS)) {
        return;
    }
    f32 width = TpLength(JPA_SIZE_UNIT * SPARK_WIDTH * slot->size);
    f32 sumLevel = 0.0f;
    f32 sumAlpha = 0.0f;
    s32 shown = 0;
    for (s32 i = 0; i < HIT_SPARKS; i++) {
        const Spark* spark = &slot->sparks[i];
        if (spark->age >= spark->life) {
            continue;
        }
        Vec3f head = { slot->origin.x + spark->pos.x, slot->origin.y + spark->pos.y, slot->origin.z + spark->pos.z };
        Vec3f along = spark->velocity;
        NormalizeVec(&along);
        f32 length = TpLength(JPA_SIZE_UNIT * SPARK_LENGTH * 2.0f * slot->size) * (1.0f - spark->age / spark->life);
        Vec3f tail = { head.x - along.x * length, head.y - along.y * length, head.z - along.z * length };
        AddRibbon(&batch, play, &tail, &head, width, 0.0f, 1.0f);
        sumLevel += spark->age < 3.0f ? 255.0f : MAX(0.0f, 255.0f * (1.0f - (spark->age - 3.0f) / 12.0f));
        sumAlpha += 255.0f * GetFadeInOut(spark->age, spark->life);
        shown++;
    }
    if (shown == 0) {
        return;
    }
    BindColors colors = { TintPrim((u8)(sumLevel / shown), (u8)(sumAlpha / shown)), GetBindEnv(), false };
    DrawBatch(play, &batch, &colors);
}

static void DrawStrand(PlayState* play, const BindSlot* slot) {
    if (slot->strandPointCount < 2) {
        return;
    }
    QuadBatch batch;
    const Vec3f* anchor = &slot->actor->focus.pos;
    if (!BeginBatch(play, &batch, WOLF_DOME_BIND_HAIR, anchor, slot->strandPointCount - 1)) {
        return;
    }
    f32 halfWidth = TpLength(JPA_SIZE_UNIT * STRAND_WIDTH * slot->size);
    for (u32 i = 0; i + 1 < slot->strandPointCount; i++) {
        Vec3f a = { anchor->x + slot->strand[i].x, anchor->y + slot->strand[i].y, anchor->z + slot->strand[i].z };
        Vec3f b = { anchor->x + slot->strand[i + 1].x, anchor->y + slot->strand[i + 1].y,
                    anchor->z + slot->strand[i + 1].z };
        f32 t0 = (f32)i / (slot->strandPointCount - 1);
        f32 t1 = (f32)(i + 1) / (slot->strandPointCount - 1);
        AddRibbon(&batch, play, &a, &b, halfWidth, t0, t1);
    }
    f32 life = slot->age < FLASH_END ? 1.0f : STRAND_PERIOD;
    f32 alpha = slot->age < FLASH_END ? 255.0f : 255.0f * GetFadeInOut(MIN(slot->strandAge, life), life);
    BindColors colors = { TintPrim(255, (u8)alpha), GetBindEnv(), true };
    DrawBatch(play, &batch, &colors);
}

void WolfBind_Draw(PlayState* play) {
    if (gWolf.lockCount == 0 && !HasActiveSlot()) {
        return;
    }
    if (!WolfDome_Load(gApi)) {
        return;
    }
    SyncSlots(play);
    f32 ticks = TpTicks();
    for (s32 i = 0; i < LOCK_MAX_TARGETS; i++) {
        BindSlot* slot = &sSlots[i];
        if (slot->actor == NULL) {
            continue;
        }
        StepSparks(slot, ticks);
        StepStrands(slot, ticks);
        DrawBeam(play, slot);
        DrawSparks(play, slot);
        DrawStrand(play, slot);
    }
}
