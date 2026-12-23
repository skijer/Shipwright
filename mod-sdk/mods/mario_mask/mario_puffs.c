#include "mario_puffs.h"

#include <math.h>

#include "mario_gear.h"
#include "mario_render.h"
#include "objects/gameplay_keep/gameplay_keep.h"

#define PUFF_MAX 96
#define BURST_COUNT 7
#define BURST_SPEED 4.5f
#define BURST_LIFT 5.0f
#define FULL_TURN 6.28318531f
// The flame's list is this wide at scale 1.
#define FLAME_WIDTH 4200.0f
#define SPIN_PER_FRAME 0x1400

typedef struct PuffKind {
    int16_t life;
    float size;
    float gravity;
    // How much of its size it ends with.
    float endShare;
    Color_RGB8 color;
    Color_RGB8 edge;
} PuffKind;

typedef struct Puff {
    bool isActive;
    MarioPuff kind;
    int16_t age;
    int16_t turn;
    Vec3f position;
    Vec3f velocity;
} Puff;

// Fire and ice take En_Light's yellow and blue torch colours.
static const PuffKind kKinds[MARIO_PUFF_COUNT] = {
    [MARIO_PUFF_FIRE] = { 8, 7.0f, -0.25f, 0.1f, { 255, 200, 0 }, { 255, 0, 0 } },
    [MARIO_PUFF_ICE] = { 8, 4.0f, -0.25f, 0.1f, { 170, 255, 255 }, { 0, 100, 255 } },
    [MARIO_PUFF_GOLD] = { 7, 4.5f, 0.0f, 0.1f, { 255, 255, 255 } },
    [MARIO_PUFF_COIN] = { 22, 5.0f, 1.1f, 0.8f, { 255, 255, 255 } },
};

static Puff sPuffs[PUFF_MAX];
static int32_t sNext;
static uint32_t sFrame;

static void Spawn(MarioPuff kind, Vec3f position, Vec3f velocity) {
    sPuffs[sNext] = (Puff){ true, kind, 0, (int16_t)Rand_S16Offset(-0x7FFF, 0x7FFF), position, velocity };
    sNext = (sNext + 1) % PUFF_MAX;
}

void MarioPuffs_Trail(MarioPuff kind, Vec3f position) {
    Spawn(kind, position, (Vec3f){ 0.0f, 0.0f, 0.0f });
}

void MarioPuffs_Burst(MarioPuff kind, Vec3f position) {
    for (int32_t index = 0; index < BURST_COUNT; index++) {
        const float angle = (index + Rand_ZeroOne() * 0.6f) * FULL_TURN / BURST_COUNT;
        const float speed = BURST_SPEED * (0.7f + Rand_ZeroOne() * 0.6f);

        Spawn(kind, position,
              (Vec3f){ sinf(angle) * speed, BURST_LIFT * (0.5f + Rand_ZeroOne() * 0.7f), cosf(angle) * speed });
    }
}

void MarioPuffs_Update(void) {
    sFrame++;
    for (int32_t index = 0; index < PUFF_MAX; index++) {
        Puff* puff = &sPuffs[index];

        if (!puff->isActive) {
            continue;
        }
        puff->velocity.y -= kKinds[puff->kind].gravity;
        puff->position.x += puff->velocity.x;
        puff->position.y += puff->velocity.y;
        puff->position.z += puff->velocity.z;
        puff->turn += SPIN_PER_FRAME;
        puff->isActive = ++puff->age < kKinds[puff->kind].life;
    }
}

void MarioPuffs_DrawFlame(PlayState* play, MarioPuff kind, Vec3f position, float size, int32_t frame) {
    const Color_RGB8* color = &kKinds[kind].color;
    const Color_RGB8* edge = &kKinds[kind].edge;
    const float scale = size / FLAME_WIDTH;

    OPEN_DISPS(play->state.gfxCtx);
    MARIO_SETUP_XLU(play->state.gfxCtx);
    Matrix_Push();
    Matrix_Translate(position.x, position.y - size * 0.5f, position.z, MTXMODE_NEW);
    MARIO_ROTATE_Y_BINANG((s16)(Camera_GetCamDirYaw(GET_ACTIVE_CAM(play)) + 0x8000));
    Matrix_Scale(scale, scale, scale, MTXMODE_APPLY);
    gSPSegment(POLY_XLU_DISP++, 0x08,
               (uintptr_t)Gfx_TwoTexScroll(play->state.gfxCtx, 0, 0, 0, 32, 64, 1, 0, (frame * -20) & 511, 32, 128));
    gDPSetPrimColor(POLY_XLU_DISP++, 0x80, 0x80, color->r, color->g, color->b, 255);
    gDPSetEnvColor(POLY_XLU_DISP++, edge->r, edge->g, edge->b, 0);
    gSPMatrix(POLY_XLU_DISP++, MARIO_FINALIZE_MATRIX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gSPDisplayList(POLY_XLU_DISP++, (Gfx*)gEffFire1DL);
    Matrix_Pop();
    CLOSE_DISPS(play->state.gfxCtx);
}

static void DrawGold(PlayState* play, const Puff* puff, float size) {
    static const uint8_t kWhite[3] = { 255, 255, 255 };
    MarioMesh* mesh = (puff->kind == MARIO_PUFF_COIN) ? MarioGear_GetCoin() : MarioGear_GetSmoothBall();

    Matrix_Push();
    Matrix_Translate(puff->position.x, puff->position.y, puff->position.z, MTXMODE_NEW);
    MARIO_ROTATE_Y_BINANG(puff->turn);
    Matrix_Scale(size, size, size, MTXMODE_APPLY);
    MarioRender_DrawGoldMesh(play, mesh, kWhite);
    Matrix_Pop();
}

void MarioPuffs_Draw(PlayState* play) {
    for (int32_t index = 0; index < PUFF_MAX; index++) {
        const Puff* puff = &sPuffs[index];
        const PuffKind* kind = &kKinds[puff->kind];
        const float spent = (float)puff->age / kind->life;
        const float size = kind->size * (1.0f + (kind->endShare - 1.0f) * spent);

        if (!puff->isActive) {
            continue;
        }
        if (puff->kind == MARIO_PUFF_FIRE || puff->kind == MARIO_PUFF_ICE) {
            MarioPuffs_DrawFlame(play, puff->kind, puff->position, size, sFrame + index);
        } else {
            DrawGold(play, puff, size);
        }
    }
}

void MarioPuffs_Reset(void) {
    for (int32_t index = 0; index < PUFF_MAX; index++) {
        sPuffs[index].isActive = false;
    }
}
