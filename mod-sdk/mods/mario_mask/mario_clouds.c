#include "mario_clouds.h"

#include <math.h>

#include "libsm64/libsm64.h"
#include "mario_body.h"
#include "mario_gear.h"
#include "mario_render.h"
#include "mario_sounds.h"
#include "mario_surfaces.h"
#include "mario_timed.h"
#include "mario_world.h"

#define CLOUD_RADIUS 27.0f
#define CLOUD_LIFE 160
#define CLOUD_FADE 20
#define CLOUD_POP 3
#define REFILL_FRAMES 8
#define ON_CLOUD_HEIGHT 6.0f
#define ORBIT_RADIUS 26.0f
#define ORBIT_HEIGHT 24.0f
#define ORBIT_BOB 4.0f
#define ORBIT_SPEED 0x500
#define ORBIT_BALL_SIZE 4.5f

typedef struct Cloud {
    bool isActive;
    int16_t age;
    uint32_t surfaceId;
    Vec3f position;
} Cloud;

static Cloud sClouds[MARIO_CLOUD_MAX];
static int32_t sLeft = MARIO_CLOUD_MAX;
static int16_t sGroundedFrames;
static uint16_t sOrbit;

static void Remove(Cloud* cloud) {
    if (cloud->isActive) {
        sm64_surface_object_delete(cloud->surfaceId);
    }
    cloud->isActive = false;
}

bool MarioClouds_Place(PlayState* play, Player* player) {
    // Where he is by now: he is shown a tick late.
    const float* mario = MarioBody_GetState()->position;

    if (sLeft <= 0) {
        return false;
    }
    for (int32_t index = 0; index < MARIO_CLOUD_MAX; index++) {
        Cloud* cloud = &sClouds[index];

        if (cloud->isActive) {
            continue;
        }
        cloud->isActive = true;
        cloud->age = 0;
        cloud->position =
            (Vec3f){ mario[0] / MARIO_WORLD_SCALE, mario[1] / MARIO_WORLD_SCALE, mario[2] / MARIO_WORLD_SCALE };
        cloud->surfaceId = MarioSurfaces_CreateDisc(cloud->position, CLOUD_RADIUS, MARIO_FLOOR_PLAIN);
        sLeft--;
        sGroundedFrames = 0;
        MARIO_PLAY_SM64(MARIO_SOUND_CLOUD);
        return true;
    }
    return false;
}

static bool IsOnCloud(const Vec3f* mario) {
    for (int32_t index = 0; index < MARIO_CLOUD_MAX; index++) {
        const Cloud* cloud = &sClouds[index];

        if (cloud->isActive && fabsf(mario->y - cloud->position.y) < ON_CLOUD_HEIGHT &&
            hypotf(mario->x - cloud->position.x, mario->z - cloud->position.z) < CLOUD_RADIUS + ON_CLOUD_HEIGHT) {
            return true;
        }
    }
    return false;
}

static void Refill(Player* player) {
    if (MarioBody_IsAirborne() || IsOnCloud(&player->actor.world.pos)) {
        sGroundedFrames = 0;
        return;
    }
    if (++sGroundedFrames >= REFILL_FRAMES) {
        sLeft = MARIO_CLOUD_MAX;
    }
}

void MarioClouds_Update(PlayState* play, Player* player) {
    sOrbit += ORBIT_SPEED;
    for (int32_t index = 0; index < MARIO_CLOUD_MAX; index++) {
        if (sClouds[index].isActive && ++sClouds[index].age >= CLOUD_LIFE) {
            Remove(&sClouds[index]);
        }
    }
    Refill(player);
}

static float GetSize(const Cloud* cloud) {
    const float grown = fminf((cloud->age + 1.0f) / CLOUD_POP, 1.0f);
    const float left = fminf((float)(CLOUD_LIFE - cloud->age) / CLOUD_FADE, 1.0f);

    return grown * left;
}

static void DrawCloud(PlayState* play, const Cloud* cloud) {
    const float size = GetSize(cloud);
    uint8_t tint[3];

    MarioRender_GetPropTint(play, cloud->position, tint);
    for (int32_t channel = 0; channel < 3; channel++) {
        tint[channel] = (uint8_t)((tint[channel] + 255) / 2);
    }
    Matrix_Push();
    Matrix_Translate(cloud->position.x, cloud->position.y, cloud->position.z, MTXMODE_NEW);
    Matrix_Scale(size, size, size, MTXMODE_APPLY);
    MarioMesh_Draw(play, MarioGear_GetCloud(), tint, 190);
    Matrix_Pop();
}

// One white ball follows Mario for each cloud he can still make.
static void DrawOrbit(PlayState* play, Player* player) {
    static const uint8_t kWhite[3] = { 255, 255, 255 };
    const Vec3f* mario = &player->actor.world.pos;

    for (int32_t ball = 0; ball < sLeft; ball++) {
        const int16_t angle = (int16_t)(sOrbit + ball * (0x10000 / MARIO_CLOUD_MAX));

        Matrix_Push();
        Matrix_Translate(mario->x + Math_SinS(angle) * ORBIT_RADIUS,
                         mario->y + ORBIT_HEIGHT + Math_SinS((s16)(angle * 2)) * ORBIT_BOB,
                         mario->z + Math_CosS(angle) * ORBIT_RADIUS, MTXMODE_NEW);
        Matrix_Scale(ORBIT_BALL_SIZE, ORBIT_BALL_SIZE, ORBIT_BALL_SIZE, MTXMODE_APPLY);
        MarioMesh_Draw(play, MarioGear_GetBall(), kWhite, 255);
        Matrix_Pop();
    }
}

void MarioClouds_Draw(PlayState* play, Player* player) {
    for (int32_t index = 0; index < MARIO_CLOUD_MAX; index++) {
        if (sClouds[index].isActive) {
            DrawCloud(play, &sClouds[index]);
        }
    }
    if (MarioTimed_GetActive() == MARIO_TIMED_CLOUD) {
        DrawOrbit(play, player);
    }
}

void MarioClouds_Reset(void) {
    for (int32_t index = 0; index < MARIO_CLOUD_MAX; index++) {
        Remove(&sClouds[index]);
    }
    sLeft = MARIO_CLOUD_MAX;
}
