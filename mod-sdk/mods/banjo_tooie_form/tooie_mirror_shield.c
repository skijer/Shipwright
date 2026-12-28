#include "tooie_mirror_shield.h"

#include <math.h>
#include <stdlib.h>

#include "tooie_body.h"
#include "tooie_input.h"

// Banjo-Tooie's BS_STATE_* ids (decomp/include/bs/state.h).
#define BS_CROUCH 0x7
#define BS_KAZOOIE_CROUCH 0xDD
// The hand limb's scale: the game reads the shield's size and its light's reach off the matrix.
#define SHIELD_MATRIX_SCALE 0.01f
#define SHIELD_REACH 14.0f
#define SHIELD_HEIGHT 28.0f
#define SHIELD_HALF_WIDTH 2800.0f
#define SHIELD_BELOW (-2600.0f)
#define SHIELD_ABOVE 2800.0f
#define SHIELD_DRAW_SCALE 0.45f
#define STICK_DEAD_ZONE 8
#define STICK_RANGE 60.0f
#define RAISED_PITCH 0.1f
#define TILT_PITCH 0.85f
#define TILT_YAW 0.8f
#define TILT_STEP 0.12f

static const SOHModApi* sApi;
static bool sIsRaised;
static float sPitch;
static float sYaw;
static u8 sLoweredHandType;

static bool ShouldRaise(PlayState* play) {
    BtPlayerState state;
    BtView view;

    return Player_HasMirrorShieldEquipped(play) && sApi->IsFormActive(TOOIE_FORM_KEY) && !sApi->IsFormSuspended() &&
           TooieBody_ReadState(&state, &view) && (state.stateId == BS_CROUCH || state.stateId == BS_KAZOOIE_CROUCH);
}

static float ReadStick(int8_t value) {
    return (abs(value) < STICK_DEAD_ZONE) ? 0.0f : CLAMP(value / STICK_RANGE, -1.0f, 1.0f);
}

static void Tilt(const Input* input) {
    Math_StepToF(&sPitch, RAISED_PITCH + ReadStick(input->cur.stick_y) * TILT_PITCH, TILT_STEP);
    Math_StepToF(&sYaw, -ReadStick(input->cur.stick_x) * TILT_YAW, TILT_STEP);
}

static void SetAxis(float* x, float* y, float* z, Vec3f axis) {
    *x = axis.x * SHIELD_MATRIX_SCALE;
    *y = axis.y * SHIELD_MATRIX_SCALE;
    *z = axis.z * SHIELD_MATRIX_SCALE;
}

// The game's shield stands along its X axis and faces down its Z axis.
static void PlaceShield(Player* player) {
    const float yaw = player->actor.shape.rot.y * (3.14159265f / 32768.0f) + sYaw;
    const Vec3f facing = { sinf(yaw) * cosf(sPitch), sinf(sPitch), cosf(yaw) * cosf(sPitch) };
    const Vec3f up = { -sinf(yaw) * sinf(sPitch), cosf(sPitch), -cosf(yaw) * sinf(sPitch) };
    const Vec3f side = { cosf(yaw), 0.0f, -sinf(yaw) };
    const Vec3f back = { -facing.x, -facing.y, -facing.z };
    MtxF* shield = &player->shieldMf;

    *shield = (MtxF){ 0 };
    SetAxis(&shield->xx, &shield->yx, &shield->zx, up);
    SetAxis(&shield->xy, &shield->yy, &shield->zy, side);
    SetAxis(&shield->xz, &shield->yz, &shield->zz, back);
    shield->xw = player->actor.world.pos.x + facing.x * SHIELD_REACH;
    shield->yw = player->actor.world.pos.y + SHIELD_HEIGHT;
    shield->zw = player->actor.world.pos.z + facing.z * SHIELD_REACH;
    shield->ww = 1.0f;
}

static Vec3f FindCorner(const MtxF* shield, float up, float side) {
    const Vec3f corner = { shield->xw + shield->xx * up + shield->xy * side,
                           shield->yw + shield->yx * up + shield->yy * side,
                           shield->zw + shield->zx * up + shield->zy * side };

    return corner;
}

static void Guard(PlayState* play, Player* player) {
    const MtxF* shield = &player->shieldMf;
    Vec3f corners[4] = { FindCorner(shield, SHIELD_BELOW, -SHIELD_HALF_WIDTH),
                         FindCorner(shield, SHIELD_ABOVE, -SHIELD_HALF_WIDTH),
                         FindCorner(shield, SHIELD_BELOW, SHIELD_HALF_WIDTH),
                         FindCorner(shield, SHIELD_ABOVE, SHIELD_HALF_WIDTH) };

    player->shieldQuad.base.colType = COLTYPE_METAL;
    Collider_SetQuadVertices(&player->shieldQuad, &corners[0], &corners[1], &corners[2], &corners[3]);
    CollisionCheck_SetAC(play, &play->colChkCtx, &player->shieldQuad.base);
    CollisionCheck_SetAT(play, &play->colChkCtx, &player->shieldQuad.base);
}

static void Lower(Player* player) {
    if (sIsRaised) {
        player->rightHandType = sLoweredHandType;
    }
    sIsRaised = false;
    sPitch = RAISED_PITCH;
    sYaw = 0.0f;
}

// Runs after Link's own update, which clears the shield's flag and colliders, and before every other actor's.
static void FollowCrouch(void) {
    PlayState* play = gPlayState;
    Player* player = GET_PLAYER(play);

    if (!ShouldRaise(play)) {
        Lower(player);
        return;
    }
    if (!sIsRaised) {
        sLoweredHandType = player->rightHandType;
    }
    sIsRaised = true;
    player->rightHandType = PLAYER_MODELTYPE_RH_SHIELD;
    player->stateFlags1 |= PLAYER_STATE1_SHIELDING;
    // Twinrova turns her beam only while the shield's own button is down; Banjo crouches with Z.
    play->state.input[0].cur.button |= BTN_R;
    Tilt(TooieInput_Read());
    PlaceShield(player);
    Guard(play, player);
}

// What the shield stopped must not reach Link's own recoil, which would leave Banjo and slide him back.
static void AbsorbBlock(Player* player, Input* input) {
    if (sIsRaised && (player->shieldQuad.base.acFlags & AC_BOUNCED)) {
        player->shieldQuad.base.acFlags &= ~AC_BOUNCED;
        player->cylinder.base.acFlags &= ~AC_HIT;
        player->actor.colChkInfo.damage = 0;
    }
}

static void ForgetShield(int16_t sceneNum) {
    sIsRaised = false;
}

void TooieMirrorShield_Draw(PlayState* play) {
    if (!sIsRaised) {
        return;
    }

    const Player* player = GET_PLAYER(play);

    Matrix_Push();
    Matrix_Translate(player->shieldMf.xw, player->shieldMf.yw, player->shieldMf.zw, MTXMODE_NEW);
    Matrix_RotateY(player->actor.shape.rot.y * (3.14159265f / 32768.0f) + sYaw, MTXMODE_APPLY);
    Matrix_RotateX(-sPitch, MTXMODE_APPLY);
    Matrix_Scale(SHIELD_DRAW_SCALE, SHIELD_DRAW_SCALE, SHIELD_DRAW_SCALE, MTXMODE_APPLY);
    GetItem_Draw(play, GID_SHIELD_MIRROR);
    Matrix_Pop();
}

void TooieMirrorShield_Register(const SOHModApi* api) {
    sApi = api;
    SOH_REGISTER_HOOK(api, OnPlayerUpdate, FollowCrouch);
    SOH_REGISTER_HOOK(api, OnPlayerFilterInput, AbsorbBlock);
    SOH_REGISTER_HOOK(api, OnSceneInit, ForgetShield);
}
