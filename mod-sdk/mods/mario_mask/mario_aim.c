#include "mario_aim.h"

#include <math.h>

#include "mario_body.h"
#include "mario_form.h"
#include "mario_hud.h"
#include "mario_world.h"

#define PITCH_LIMIT 0x2C00
#define PIVOT_HEIGHT 44.0f
#define SHOULDER_REACH 17.0f
#define CAMERA_BACK 82.0f
#define CAMERA_WALL_GAP 6.0f
#define LOOK_DISTANCE 200.0f
#define TARGET_RANGE 700.0f
#define EASE_IN 0.25f
#define EASE_OUT 0.2f
#define RETICLE_ARM 4
#define RETICLE_GAP 3

static const SOHModApi* sApi;
static bool sIsOn;
static float sEase;
static int16_t sYaw;
static int16_t sPitch;
static Vec3f sPivot;

static Vec3f GetForward(void) {
    const float flat = Math_CosS(sPitch);

    return (Vec3f){ Math_SinS(sYaw) * flat, -Math_SinS(sPitch), Math_CosS(sYaw) * flat };
}

void MarioAim_Start(Player* player) {
    if (sIsOn) {
        return;
    }
    sIsOn = true;
    sYaw = player->actor.shape.rot.y;
    sPitch = 0;
}

void MarioAim_Stop(void) {
    sIsOn = false;
}

bool MarioAim_IsOn(void) {
    return sIsOn;
}

int16_t MarioAim_GetPitch(void) {
    return sIsOn ? sPitch : 0;
}

// The bow's aim turns the focus within a range of the body: the body follows it, so Mario can turn all around.
static void Turn(PlayState* play, Player* player) {
    player->actor.shape.rot.y = sYaw;
    player->actor.focus.rot.y = sYaw;
    player->actor.focus.rot.x = sPitch;
    MARIO_UPDATE_AIM(play, player);
    sYaw = player->actor.focus.rot.y;
    sPitch = CLAMP(player->actor.focus.rot.x, -PITCH_LIMIT, PITCH_LIMIT);
    player->actor.shape.rot.y = sYaw;
    MarioBody_SetFacing(sYaw);
}

void MarioAim_Update(PlayState* play, Player* player) {
    if (sIsOn) {
        Turn(play, player);
    }
    sEase = CLAMP(sEase + (sIsOn ? EASE_IN : -EASE_OUT), 0.0f, 1.0f);
    sPivot = player->actor.world.pos;
    sPivot.y += PIVOT_HEIGHT;
}

static Vec3f AvoidWalls(PlayState* play, Vec3f from, Vec3f to) {
    CollisionPoly* poly = NULL;
    Vec3f hit;
    s32 bgId;

    if (!BgCheck_CameraLineTest1(&play->colCtx, &from, &to, &hit, &poly, true, true, true, -1, &bgId)) {
        return to;
    }

    const float length = fmaxf(sqrtf(SQ(from.x - hit.x) + SQ(from.y - hit.y) + SQ(from.z - hit.z)), 0.001f);
    const float gap = fminf(CAMERA_WALL_GAP / length, 1.0f);

    return (Vec3f){ hit.x + (from.x - hit.x) * gap, hit.y + (from.y - hit.y) * gap, hit.z + (from.z - hit.z) * gap };
}

static Vec3f GetEye(PlayState* play) {
    const Vec3f forward = GetForward();
    const Vec3f shoulder = AvoidWalls(
        play, sPivot,
        (Vec3f){ sPivot.x - Math_CosS(sYaw) * SHOULDER_REACH, sPivot.y, sPivot.z + Math_SinS(sYaw) * SHOULDER_REACH });

    return AvoidWalls(play, shoulder,
                      (Vec3f){ shoulder.x - forward.x * CAMERA_BACK, shoulder.y - forward.y * CAMERA_BACK,
                               shoulder.z - forward.z * CAMERA_BACK });
}

static void Blend(Vec3f* from, Vec3f to, float share) {
    from->x += (to.x - from->x) * share;
    from->y += (to.y - from->y) * share;
    from->z += (to.z - from->z) * share;
}

static void LookOverShoulder(Camera* camera, Vec3f* eye, Vec3f* at, Vec3f* up) {
    if (sEase <= 0.0f || gPlayState == NULL || camera != GET_ACTIVE_CAM(gPlayState) ||
        !sApi->IsFormActive(MARIO_FORM_KEY)) {
        return;
    }

    const float share = sEase * sEase * (3.0f - 2.0f * sEase);
    const Vec3f forward = GetForward();
    const Vec3f aimEye = GetEye(gPlayState);

    Blend(eye, aimEye, share);
    Blend(at,
          (Vec3f){ aimEye.x + forward.x * LOOK_DISTANCE, aimEye.y + forward.y * LOOK_DISTANCE,
                   aimEye.z + forward.z * LOOK_DISTANCE },
          share);
    *up = (Vec3f){ 0.0f, 1.0f, 0.0f };
}

Vec3f MarioAim_GetTarget(PlayState* play) {
    const Vec3f forward = GetForward();
    const Vec3f eye = GetEye(play);
    // From beside Mario on, so nothing between the camera and him is ever the target.
    Vec3f from = { eye.x + forward.x * CAMERA_BACK, eye.y + forward.y * CAMERA_BACK, eye.z + forward.z * CAMERA_BACK };
    Vec3f to = { from.x + forward.x * TARGET_RANGE, from.y + forward.y * TARGET_RANGE,
                 from.z + forward.z * TARGET_RANGE };
    CollisionPoly* poly = NULL;
    Vec3f hit;
    s32 bgId;

    return BgCheck_AnyLineTest3(&play->colCtx, &from, &to, &hit, &poly, true, true, true, true, &bgId) ? hit : to;
}

void MarioAim_DrawReticle(PlayState* play) {
    static const Color_RGBA8 kDot = { 90, 200, 255, 255 };
    static const Color_RGBA8 kArm = { 255, 255, 255, 220 };
    const int32_t x = SCREEN_WIDTH / 2;
    const int32_t y = SCREEN_HEIGHT / 2;

    if (!sIsOn) {
        return;
    }

    Gfx* gfx = MarioHud_Begin(play);

    if (gfx == NULL) {
        return;
    }
    MarioHud_Fill(&gfx, (MarioBox){ x - RETICLE_GAP - RETICLE_ARM, y, RETICLE_ARM, 1 }, kArm);
    MarioHud_Fill(&gfx, (MarioBox){ x + RETICLE_GAP + 1, y, RETICLE_ARM, 1 }, kArm);
    MarioHud_Fill(&gfx, (MarioBox){ x, y - RETICLE_GAP - RETICLE_ARM, 1, RETICLE_ARM }, kArm);
    MarioHud_Fill(&gfx, (MarioBox){ x, y + RETICLE_GAP + 1, 1, RETICLE_ARM }, kArm);
    MarioHud_Fill(&gfx, (MarioBox){ x, y, 1, 1 }, kDot);
    MarioHud_End(play, gfx);
}

void MarioAim_Reset(void) {
    sIsOn = false;
    sEase = 0.0f;
}

void MarioAim_Register(const SOHModApi* api) {
    sApi = api;
    SOH_REGISTER_HOOK(api, OnCameraResolveView, LookOverShoulder);
}
