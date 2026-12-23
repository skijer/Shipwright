#include "mario_fireballs.h"

#include <math.h>

#include "mario_elements.h"
#include "mario_gear.h"
#include "mario_ice.h"
#include "mario_puffs.h"
#include "mario_render.h"
#include "mario_sounds.h"

#define BALL_MAX 12
#define CROSS_BALLS 4
#define TRAIL_PERIOD 2
#define BALL_GRAVITY 1.5f
#define BALL_FORWARD_SPEED 10.0f
#define BALL_UP_SPEED 7.0f
// Every hop is as high as the last, as his fireballs do.
#define BALL_BOUNCE_SPEED 8.5f
// On its own ice it skips low, so the tiles it lays touch.
#define BALL_SKIP_SPEED 4.0f
#define BALL_LIFE 150
#define BALL_BOUNCE_MAX 8
#define BALL_SKIP_MAX 14
#define BALL_RADIUS 3.0f
#define BALL_WALL_RADIUS 8.0f
#define THROW_FORWARD 18.0f
#define THROW_HEIGHT 16.0f
#define FLOOR_PROBE 20.0f
#define COOLDOWN_FRAMES 8
#define DRAWN_RADIUS 7.5f
#define ROLL_PER_FRAME 0x1200

typedef struct FlowerKind {
    uint32_t damageFlags;
    int32_t throwSound;
    int32_t burstSound;
    Color_RGB8 color;
    float flameSize;
    MarioPuff trail;
    MarioPuff burst;
} FlowerKind;

typedef struct Ball {
    bool isActive;
    MarioFlower flower;
    int16_t life;
    int16_t age;
    uint8_t bounces;
    uint8_t skips;
    Vec3f position;
    Vec3f velocity;
    ColliderCylinder collider;
    ColliderCylinder sunRay;
} Ball;

static const FlowerKind kFlowers[MARIO_FLOWER_COUNT] = {
    [MARIO_FLOWER_FIRE] = { MARIO_DMG_FIRE,
                            MARIO_SOUND_SPIT,
                            MARIO_SOUND_FLAME_OUT,
                            { 255, 185, 60 },
                            12.0f,
                            MARIO_PUFF_FIRE,
                            MARIO_PUFF_FIRE },
    [MARIO_FLOWER_ICE] = { MARIO_DMG_ICE,
                           MARIO_SOUND_SPIT,
                           MARIO_SOUND_FLAME_OUT,
                           { 130, 215, 255 },
                           7.5f,
                           MARIO_PUFF_ICE,
                           MARIO_PUFF_ICE },
    [MARIO_FLOWER_GOLD] = { MARIO_DMG_LIGHT,
                            MARIO_SOUND_COIN,
                            MARIO_SOUND_COIN,
                            { 255, 235, 90 },
                            0.0f,
                            MARIO_PUFF_GOLD,
                            MARIO_PUFF_COIN },
};

static ColliderCylinderInit sColliderInit = MARIO_ATTACK_CYLINDER_INIT(MARIO_DMG_FIRE, 0x02, 22, 30, -6);

static Ball sBalls[BALL_MAX];
static int16_t sCooldown;

static Ball* FindFreeBall(void) {
    for (int32_t index = 0; index < BALL_MAX; index++) {
        if (!sBalls[index].isActive) {
            return &sBalls[index];
        }
    }
    return NULL;
}

// Off the last ball the button must rest a moment, and only so many fly at once.
static Ball* ClaimBall(void) {
    return (sCooldown > 0) ? NULL : FindFreeBall();
}

static void PrepareAttack(PlayState* play, Player* player, ColliderCylinder* collider, uint32_t damageFlags) {
    Collider_InitCylinder(play, collider);
    Collider_SetCylinder(play, collider, &player->actor, &sColliderInit);
    MARIO_AT_DAMAGE(collider).dmgFlags = damageFlags;
}

static void Launch(PlayState* play, Player* player, Ball* ball, MarioFlower flower, int16_t yaw) {
    const FlowerKind* kind = &kFlowers[flower];

    *ball = (Ball){ .isActive = true, .flower = flower, .life = BALL_LIFE, .position = player->actor.world.pos };
    PrepareAttack(play, player, &ball->collider, kind->damageFlags);
    PrepareAttack(play, player, &ball->sunRay, MARIO_DMG_SUN);
    ball->position.x += Math_SinS(yaw) * THROW_FORWARD;
    ball->position.y += THROW_HEIGHT;
    ball->position.z += Math_CosS(yaw) * THROW_FORWARD;
    ball->velocity = (Vec3f){ Math_SinS(yaw) * BALL_FORWARD_SPEED, BALL_UP_SPEED, Math_CosS(yaw) * BALL_FORWARD_SPEED };
    sCooldown = COOLDOWN_FRAMES;
    MARIO_PLAY_SM64(kind->throwSound);
}

bool MarioFireballs_Throw(PlayState* play, Player* player, MarioFlower flower) {
    Ball* ball = ClaimBall();

    if (ball == NULL) {
        return false;
    }
    Launch(play, player, ball, flower, player->actor.shape.rot.y);
    return true;
}

void MarioFireballs_ThrowCross(PlayState* play, Player* player, MarioFlower flower) {
    for (int32_t index = 0; index < CROSS_BALLS; index++) {
        Ball* ball = FindFreeBall();

        if (ball == NULL) {
            return;
        }
        Launch(play, player, ball, flower, (int16_t)(player->actor.shape.rot.y + index * (0x10000 / CROSS_BALLS)));
    }
}

static bool HitsWall(PlayState* play, Vec3f* previous, Vec3f* current) {
    CollisionPoly* wall = NULL;
    Vec3f hit;
    s32 bgId;

    return BgCheck_EntityLineTest1(&play->colCtx, previous, current, &hit, &wall, true, false, false, true, &bgId);
}

// Probed from above the whole fall, so a fast ball never ends up under the floor.
static void Bounce(PlayState* play, Ball* ball, float previousY) {
    CollisionPoly* floor = NULL;
    Vec3f from = ball->position;

    from.y = fmaxf(previousY, ball->position.y) + FLOOR_PROBE;

    const float height = BgCheck_EntityRaycastFloor1(&play->colCtx, &floor, &from);

    if (floor == NULL || height <= BGCHECK_Y_MIN || ball->position.y > height + BALL_RADIUS) {
        return;
    }
    ball->position.y = height + BALL_RADIUS;
    ball->velocity.y = BALL_BOUNCE_SPEED;
    ball->bounces++;
}

static void Burst(PlayState* play, Ball* ball) {
    const FlowerKind* kind = &kFlowers[ball->flower];

    MarioPuffs_Burst(kind->burst, ball->position);
    if (ball->flower == MARIO_FLOWER_ICE) {
        MarioIce_Scatter(play, ball->position);
    }
    MARIO_PLAY_SM64(kind->burstSound);
    ball->isActive = false;
}

static bool SkipOnIce(PlayState* play, Ball* ball, const Vec3f* previous) {
    float top;

    if (!MarioIce_Lands(previous, &ball->position, &top) &&
        (ball->flower != MARIO_FLOWER_ICE || !MarioIce_LayOnWater(play, previous, &ball->position, &top))) {
        return false;
    }
    ball->position.y = top + BALL_RADIUS;
    ball->velocity.y = BALL_SKIP_SPEED;
    ball->skips++;
    return true;
}

static void Strike(PlayState* play, const Ball* ball, ColliderCylinder* collider) {
    collider->dim.pos.x = (s16)ball->position.x;
    collider->dim.pos.y = (s16)ball->position.y;
    collider->dim.pos.z = (s16)ball->position.z;
    CollisionCheck_SetAT(play, &play->colChkCtx, &collider->base);
}

static void UpdateBall(PlayState* play, Ball* ball) {
    Vec3f previous = ball->position;

    ball->age++;
    if ((ball->collider.base.atFlags | ball->sunRay.base.atFlags) & AT_HIT) {
        if (ball->flower == MARIO_FLOWER_ICE) {
            MarioElements_FreezeEnemy(play, ball->collider.base.at);
        }
        Burst(play, ball);
        return;
    }
    ball->velocity.y -= BALL_GRAVITY;
    ball->position.x += ball->velocity.x;
    ball->position.y += ball->velocity.y;
    ball->position.z += ball->velocity.z;
    if (ball->flower == MARIO_FLOWER_FIRE && MarioElements_MeltRedIce(play, &ball->position)) {
        Burst(play, ball);
        return;
    }
    if (HitsWall(play, &previous, &ball->position)) {
        Burst(play, ball);
        return;
    }
    if (!SkipOnIce(play, ball, &previous)) {
        Bounce(play, ball, previous.y);
    }
    if (ball->bounces > BALL_BOUNCE_MAX || ball->skips > BALL_SKIP_MAX || --ball->life <= 0) {
        Burst(play, ball);
        return;
    }
    if (ball->age % TRAIL_PERIOD == 0) {
        MarioPuffs_Trail(kFlowers[ball->flower].trail, ball->position);
    }
    if (ball->flower == MARIO_FLOWER_GOLD && MARIO_DMG_SUN != 0) {
        Strike(play, ball, &ball->sunRay);
    }
    Strike(play, ball, &ball->collider);
}

void MarioFireballs_Update(PlayState* play) {
    if (sCooldown > 0) {
        sCooldown--;
    }
    MarioElements_Update(play);
    for (int32_t index = 0; index < BALL_MAX; index++) {
        if (sBalls[index].isActive) {
            UpdateBall(play, &sBalls[index]);
        }
    }
}

static void MoveToBall(const Ball* ball, float radius) {
    Matrix_Translate(ball->position.x, ball->position.y + BALL_RADIUS, ball->position.z, MTXMODE_NEW);
    MARIO_ROTATE_Y_BINANG(Math_Vec3f_Yaw(&(Vec3f){ 0.0f, 0.0f, 0.0f }, (Vec3f*)&ball->velocity));
    MARIO_ROTATE_X_BINANG((s16)(ball->age * ROLL_PER_FRAME));
    Matrix_Scale(radius, radius, radius, MTXMODE_APPLY);
}

static void DrawBall(PlayState* play, const Ball* ball) {
    const Color_RGB8* color = &kFlowers[ball->flower].color;

    Matrix_Push();
    MoveToBall(ball, DRAWN_RADIUS);
    if (ball->flower == MARIO_FLOWER_GOLD) {
        uint8_t tint[3];

        MarioRender_GetPropTint(play, ball->position, tint);
        MarioRender_DrawGoldMesh(play, MarioGear_GetSmoothBall(), tint);
    } else {
        MarioMesh_Draw(play, MarioGear_GetBall(), (const uint8_t[]){ color->r, color->g, color->b }, 255);
    }
    Matrix_Pop();
    if (ball->flower != MARIO_FLOWER_GOLD) {
        const float size = kFlowers[ball->flower].flameSize;
        const Vec3f flame = { ball->position.x, ball->position.y + size * 0.4f, ball->position.z };

        MarioPuffs_DrawFlame(play, kFlowers[ball->flower].trail, flame, size, ball->age);
    }
}

void MarioFireballs_Draw(PlayState* play) {
    for (int32_t index = 0; index < BALL_MAX; index++) {
        if (sBalls[index].isActive) {
            DrawBall(play, &sBalls[index]);
        }
    }
}

void MarioFireballs_Reset(void) {
    MarioElements_Reset();
    for (int32_t index = 0; index < BALL_MAX; index++) {
        sBalls[index].isActive = false;
    }
}
