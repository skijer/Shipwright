#include "mario_shell.h"

#include "libsm64/libsm64.h"
#include "mario_body.h"
#include "mario_models.h"
#include "mario_world.h"

#define SHELL_SCALE (1.0f / MARIO_WORLD_SCALE)
// Ahead of his hands and under his chin, so they hold its rim and his face shows.
#define SWIM_REACH 11.0f
#define SWIM_DROP 5.0f

static ColliderCylinderInit sColliderInit = MARIO_ATTACK_CYLINDER_INIT(MARIO_DMG_SHELL, 0x02, 34, 24, 0);

static ColliderCylinder sCollider;

static bool IsRiding(void) {
    return (MarioBody_GetAction() & SM64_ACT_FLAG_RIDING_SHELL) != 0;
}

static bool IsSwimming(void) {
    return MarioBody_GetAction() == SM64_ACT_WATER_SHELL_SWIMMING;
}

bool MarioShell_IsOut(void) {
    return MarioBody_IsDriven() && (IsRiding() || IsSwimming());
}

bool MarioShell_Toggle(PlayState* play, Player* player) {
    const bool isInWater = (MarioBody_GetAction() & SM64_ACT_FLAG_SWIMMING) != 0;

    if (!MarioBody_IsDriven()) {
        return false;
    }
    if (IsRiding()) {
        MarioBody_SetAction(SM64_ACT_FREEFALL);
        return true;
    }
    if (IsSwimming()) {
        MarioBody_SetAction(SM64_ACT_WATER_IDLE);
        return true;
    }
    if (isInWater) {
        MarioBody_SetAction(SM64_ACT_WATER_SHELL_SWIMMING);
        return true;
    }
    Collider_InitCylinder(play, &sCollider);
    Collider_SetCylinder(play, &sCollider, &player->actor, &sColliderInit);
    MarioBody_SetAction(MarioBody_IsAirborne() ? SM64_ACT_RIDING_SHELL_FALL : SM64_ACT_RIDING_SHELL_GROUND);
    return true;
}

void MarioShell_Update(PlayState* play, Player* player) {
    if (!IsRiding() || !MarioBody_IsDriven()) {
        return;
    }
    Collider_UpdateCylinder(&player->actor, &sCollider);
    CollisionCheck_SetAT(play, &play->colChkCtx, &sCollider.base);
}

// SM64 draws what he holds in his hands turned as his whole body is, not as the hands are.
static void MoveToHands(void) {
    Vec3f position;
    int16_t pitch;
    int16_t yaw;

    if (!MarioBody_GetHeldBelow(&position, &pitch, &yaw)) {
        return;
    }
    Matrix_Translate(position.x, position.y, position.z, MTXMODE_NEW);
    MARIO_ROTATE_Y_BINANG(yaw);
    MARIO_ROTATE_X_BINANG(pitch);
    Matrix_Translate(0.0f, -SWIM_DROP, SWIM_REACH, MTXMODE_APPLY);
}

void MarioShell_Draw(PlayState* play, Player* player) {
    const bool isSwimming = IsSwimming();

    if (!MarioBody_IsDriven() || (!isSwimming && !IsRiding())) {
        return;
    }
    Matrix_Push();
    if (isSwimming) {
        MoveToHands();
    } else {
        Matrix_Translate(player->actor.world.pos.x, player->actor.world.pos.y, player->actor.world.pos.z, MTXMODE_NEW);
        MARIO_ROTATE_Y_BINANG(player->actor.shape.rot.y);
    }
    Matrix_Scale(SHELL_SCALE, SHELL_SCALE, SHELL_SCALE, MTXMODE_APPLY);
    MarioModels_Draw(play, MARIO_MODEL_SHELL);
    Matrix_Pop();
}
