#include "generated/entrypoints.h"
#undef _ncba1p_entrypoint_1
#define ncba1p_entrypoint_1 ncba1p_entrypoint_1_shared
#undef _ncba1p_entrypoint_3
#define ncba1p_entrypoint_3 ncba1p_entrypoint_3_shared
#undef _ncba1p_entrypoint_5
#define ncba1p_entrypoint_5 ncba1p_entrypoint_5_shared
#undef _ncba1p_entrypoint_6
#define ncba1p_entrypoint_6 ncba1p_entrypoint_6_shared
#undef _ncba1p_entrypoint_7
#define ncba1p_entrypoint_7 ncba1p_entrypoint_7_shared
#undef _ncba1p_entrypoint_10
#define ncba1p_entrypoint_10 ncba1p_entrypoint_10_shared
#undef _ncba1p_entrypoint_13
#define ncba1p_entrypoint_13 ncba1p_entrypoint_13_shared

#include <math.h>
#include <string.h>

#include "port.h"
#include "../decomp/include/core2/1E75920.h"
#include "../decomp/include/core2/1E7BFA0.h"
#include "../decomp/include/core2/1EB2840.h"
#include "../decomp/include/core2/1ECE0B0.h"
#include "../decomp/include/core2/1EC8070.h"
#include "../decomp/include/core2/1ECB9F0.h"
#include "../decomp/include/nc/ba/1p.h"

/*
 * The player camera (core2/1EE92B0, 1EE9AB0) reduced to the first-person mode (nc/ba/1p) the moves
 * drive. The host's third-person camera is where first person starts from and returns to.
 */
#define CAMERA_MODE_IDLE 1
#define CAMERA_MODE_FOLLOW_PLAYER 2
#define CAMERA_SLOT_COUNT 8
#define DEFAULT_FIELD_OF_VIEW 40.0f
#define DEFAULT_CAMERA_DISTANCE 500.0f
#define DEFAULT_CAMERA_HEIGHT 150.0f
/* core2/1E9E480 maps the egg cursor's 304x228 screen onto the viewport (func_800C5008). */
#define CURSOR_SCREEN_WIDTH 304.0f
#define CURSOR_SCREEN_HEIGHT 228.0f
#define VIEWPORT_WIDTH 320.0f
#define VIEWPORT_HEIGHT 240.0f
#define PI_F 3.14159265358979323846f

/* The render camera (core2/1EA3AA0) as far as the player reads it. */
typedef struct RenderCamera {
    /* 0x00 */ f32 position[3];
    /* 0x0C */ f32 forward[3];
    /* 0x18 */ f32 rotation[3];
} RenderCamera;

typedef struct PlayerCamera {
    Ba1pCamera modeHost;
    Ba1p firstPerson;
    bool isInUse;
    s32 playerId;
    s16 mode;
    f32 rotationSpeeds[4];
    f32 thirdPersonBlend;
    s16 modeFlags;
    bool isFirstPerson;
    bool shouldResumeFromView;
    bool hasHostPose;
    bool hasBlasterView;
    BtViewMode blasterMode;
    f32 position[3];
    f32 rotation[3];
    RenderCamera render;
    f32 fieldOfView;
} PlayerCamera;

static PlayerCamera cameras[CAMERA_SLOT_COUNT];

s32 _bafpctrl_entrypoint_5(PlayerState* self);
void _baeggcursor_entrypoint_3(PlayerState* self, f32* x, f32* y);
void _baeggfire_entrypoint_3(PlayerState* self, f32 origin[3], f32 direction[3]);
void _bsfirstp_entrypoint_2(PlayerState* self);
s32 func_800EA068(s32 flag);
s32 func_800F693C(s32 playerId);
u8 func_800A3404(PlayerState* self);

static f32 ToRadians(f32 degrees)
{
    return degrees * (PI_F / 180.0f);
}

static bool IsCameraSlot(s32 playerId)
{
    return playerId >= 0 && playerId < CAMERA_SLOT_COUNT;
}

/* Assumes playerId is a valid camera slot. */
static PlayerCamera* GetPlayerCamera(s32 playerId)
{
    PlayerCamera* camera = &cameras[playerId];
    if (camera->isInUse) {
        return camera;
    }
    memset(camera, 0, sizeof(*camera));
    camera->isInUse = true;
    camera->playerId = playerId;
    camera->mode = CAMERA_MODE_IDLE;
    camera->modeHost.firstPerson = &camera->firstPerson;
    camera->thirdPersonBlend = 1.0f;
    camera->fieldOfView = DEFAULT_FIELD_OF_VIEW;
    ncba1p_entrypoint_1(&camera->modeHost);
    return camera;
}

void ReleasePlayerCamera(s32 playerId)
{
    if (IsCameraSlot(playerId)) {
        cameras[playerId].isInUse = false;
    }
}

/* The decomp passes the camera around typed as a PlayerState*. */
static PlayerCamera* AsPlayerCamera(void* camera)
{
    return (PlayerCamera*)camera;
}

static void CalculateViewForward(const f32 rotation[3], f32 forward[3])
{
    f32 pitch = ToRadians(rotation[0]);
    f32 yaw = ToRadians(rotation[1]);
    forward[0] = -sinf(yaw) * cosf(pitch);
    forward[1] = sinf(pitch);
    forward[2] = -cosf(yaw) * cosf(pitch);
}

/* Camera space looks down -z. Applies roll, then pitch (positive looks up), then yaw. */
static void RotateViewToWorld(const f32 rotation[3], const f32 view[3], f32 world[3])
{
    f32 pitch = ToRadians(rotation[0]);
    f32 yaw = ToRadians(rotation[1]);
    f32 roll = ToRadians(rotation[2]);
    f32 rolled[3] = { view[0] * cosf(roll) - view[1] * sinf(roll), view[0] * sinf(roll) + view[1] * cosf(roll), view[2] };
    f32 pitched[3] = { rolled[0], rolled[1] * cosf(pitch) - rolled[2] * sinf(pitch), rolled[1] * sinf(pitch) + rolled[2] * cosf(pitch) };
    world[0] = pitched[0] * cosf(yaw) + pitched[2] * sinf(yaw);
    world[1] = pitched[1];
    world[2] = -pitched[0] * sinf(yaw) + pitched[2] * cosf(yaw);
}

static void DeriveThirdPersonPose(PlayerCamera* camera, PlayerState* player)
{
    f32 forward[3];
    camera->rotation[0] = 0.0f;
    camera->rotation[1] = ml_normalizeAngle_f(GetCameraYaw());
    camera->rotation[2] = 0.0f;
    CalculateViewForward(camera->rotation, forward);
    player_getCoords(player, camera->position);
    for (int axis = 0; axis < 3; axis++) {
        camera->position[axis] -= forward[axis] * DEFAULT_CAMERA_DISTANCE;
    }
    camera->position[1] += DEFAULT_CAMERA_HEIGHT;
}

void UpdatePlayerCamera(PlayerState* player)
{
    if (!IsCameraSlot(player->unk184)) {
        return;
    }
    PlayerCamera* camera = GetPlayerCamera(player->unk184);
    if (!camera->hasHostPose) {
        DeriveThirdPersonPose(camera, player);
    }
    RenderCamera* render = &camera->render;
    ml_vec3f_copy(render->position, camera->position);
    ml_vec3f_copy(render->rotation, camera->rotation);
    ncba1p_entrypoint_3(&camera->modeHost, render->position, render->rotation);
    UpdateBlasterCamera(player);
    camera->hasBlasterView = GetBlasterView(player, &camera->blasterMode, render->position, render->rotation);
    CalculateViewForward(render->rotation, render->forward);
}

void bt_banjo_set_camera(BtBanjo* banjo, const float position[3], const float rotation[3])
{
    PlayerState* player = banjo->player;
    if (!IsCameraSlot(player->unk184)) {
        return;
    }
    PlayerCamera* camera = GetPlayerCamera(player->unk184);
    camera->hasHostPose = true;
    for (int axis = 0; axis < 3; axis++) {
        camera->position[axis] = position[axis];
        camera->rotation[axis] = ml_normalizeAngle_f(rotation[axis]);
    }
}

static BtViewMode GetViewMode(const PlayerCamera* camera)
{
    switch (camera->firstPerson.mode) {
        case BA1P_MODE_1_ENTERING:
            return BT_VIEW_ENTERING_FIRST_PERSON;
        case BA1P_MODE_2_ACTIVE:
            return BT_VIEW_FIRST_PERSON;
        case BA1P_MODE_3_LEAVING:
            return BT_VIEW_LEAVING_FIRST_PERSON;
        case BA1P_MODE_0_OFF:
        case BA1P_MODE_4_LEFT:
            return BT_VIEW_THIRD_PERSON;
        default:
            LogMessage(BT_LOG_WARNING, "unknown first-person camera mode %d", camera->firstPerson.mode);
            return BT_VIEW_THIRD_PERSON;
    }
}

/* The egg cursor lives on the game's 304x228 aiming screen, y down. */
static void ReportAim(PlayerState* player, BtView* outView)
{
    outView->isAiming = _bafpctrl_entrypoint_5(player) != 0;
    if (!outView->isAiming) {
        return;
    }
    f32 cursor[2];
    _baeggcursor_entrypoint_3(player, &cursor[0], &cursor[1]);
    outView->aimCursor[0] = (cursor[0] - CURSOR_SCREEN_WIDTH * 0.5f) / (CURSOR_SCREEN_WIDTH * 0.5f);
    outView->aimCursor[1] = (CURSOR_SCREEN_HEIGHT * 0.5f - cursor[1]) / (CURSOR_SCREEN_HEIGHT * 0.5f);
    _baeggfire_entrypoint_3(player, outView->aimOrigin, outView->aimDirection);
}

void bt_banjo_get_view(const BtBanjo* banjo, BtView* outView)
{
    PlayerState* player = banjo->player;
    memset(outView, 0, sizeof(*outView));
    if (!IsCameraSlot(player->unk184)) {
        return;
    }
    PlayerCamera* camera = GetPlayerCamera(player->unk184);
    outView->mode = camera->hasBlasterView ? camera->blasterMode : GetViewMode(camera);
    for (int axis = 0; axis < 3; axis++) {
        outView->position[axis] = camera->render.position[axis];
        outView->rotation[axis] = camera->render.rotation[axis];
        outView->forward[axis] = camera->render.forward[axis];
    }
    outView->fieldOfView = camera->fieldOfView;
    outView->thirdPersonBlend = camera->thirdPersonBlend;
    if (camera->hasBlasterView) {
        outView->thirdPersonBlend = (camera->blasterMode == BT_VIEW_FIRST_PERSON) ? 0.0f : 1.0f;
    }
    ReportAim(player, outView);
}

/* core2/1E82660: the player's camera handle (nonzero when it has one), render camera and viewport. */
s32 func_800A93E4(s32 playerId)
{
    return IsCameraSlot(playerId) ? playerId + 1 : 0;
}

f32* func_800A93F8(s32 playerId)
{
    return IsCameraSlot(playerId) ? GetPlayerCamera(playerId)->render.position : NULL;
}

s32 func_800A940C(s32 playerId)
{
    return playerId;
}

/* pl/camera: whether the player keeps the camera from setting up its first-person mode. */
s32 _plcamera_entrypoint_1(s32 playerId)
{
    PlayerState* player = character_getPlayerStateBounded(playerId);
    if (player == NULL) {
        return 0;
    }
    bool isInBreegullBlaster = func_800A3404(player) != 0;
    if (isInBreegullBlaster && func_800F693C(playerId) != 0 && func_800EA068(8) != 0) {
        _bsfirstp_entrypoint_2(player);
        return 1;
    }
    return isInBreegullBlaster;
}

/* core2/1EE92B0 */
PlayerState* func_80110014(s32 handle)
{
    return (PlayerState*)GetPlayerCamera(handle - 1);
}

void func_8010F9C0(s32 handle, s32 mode)
{
    GetPlayerCamera(handle - 1)->mode = (s16)mode;
}

s32 func_8010FAE4(s32 handle)
{
    return GetPlayerCamera(handle - 1)->mode;
}

/* core2/1ECD170: puts the player in play (or out of it) and points its camera at it. */
void func_800F44DC(PlayerState* self, s32 isInPlay)
{
    self->unk17C = isInPlay;
    func_8010F9C0(func_800A93E4(self->unk184), isInPlay ? CAMERA_MODE_FOLLOW_PLAYER : CAMERA_MODE_IDLE);
}

/* core2/1EE9AB0 */
s32 func_80110840(void* camera)
{
    return AsPlayerCamera(camera)->playerId;
}

void func_80110728(void* camera, s32 isFirstPerson)
{
    AsPlayerCamera(camera)->isFirstPerson = isFirstPerson != 0;
}

void func_801107F0(PlayerState* camera, f32 position[3])
{
    ml_vec3f_copy(position, AsPlayerCamera(camera)->position);
}

void func_80110818(PlayerState* camera, f32 rotation[3])
{
    ml_vec3f_copy(rotation, AsPlayerCamera(camera)->rotation);
}

void func_80110BF0(PlayerState* camera)
{
    PlayerCamera* playerCamera = AsPlayerCamera(camera);
    ncba1p_entrypoint_5(&playerCamera->modeHost, BA1P_MODE_1_ENTERING);
    ncba1p_entrypoint_6(&playerCamera->modeHost, playerCamera->position);
    ncba1p_entrypoint_7(&playerCamera->modeHost, playerCamera->rotation);
}

void func_80110C2C(PlayerState* camera)
{
    PlayerCamera* playerCamera = AsPlayerCamera(camera);
    Ba1pMode mode = ncba1p_entrypoint_10(&playerCamera->modeHost);
    if (mode == BA1P_MODE_0_OFF || mode == BA1P_MODE_3_LEAVING) {
        return;
    }
    if (playerCamera->shouldResumeFromView) {
        ncba1p_entrypoint_13(&playerCamera->modeHost, playerCamera->position, playerCamera->rotation);
    }
    ncba1p_entrypoint_5(&playerCamera->modeHost, BA1P_MODE_3_LEAVING);
}

void func_8011607C(void* camera, s16 flags)
{
    AsPlayerCamera(camera)->modeFlags = flags;
}

void func_801163A0(void* camera, f32 blend)
{
    AsPlayerCamera(camera)->thirdPersonBlend = blend;
}

void func_80111590(void* camera, f32 arg1, f32 arg2, f32 pitchSpeed, f32 yawSpeed)
{
    f32* speeds = AsPlayerCamera(camera)->rotationSpeeds;
    speeds[0] = arg1;
    speeds[1] = arg2;
    speeds[2] = pitchSpeed;
    speeds[3] = yawSpeed;
}

/* Turns rotation toward target along the shortest arc, each axis at its own degrees per second. */
void func_80111410(void* camera, f32 target[3], f32 rotation[3], f32 rollSpeed)
{
    const f32* speeds = AsPlayerCamera(camera)->rotationSpeeds;
    f32 difference[3];
    for (int axis = 0; axis < 3; axis++) {
        difference[axis] = ml_absNormalizeAngle_f(target[axis] - rotation[axis]);
    }
    f32 distance = sqrtf(difference[2] * difference[2] + (difference[0] * difference[0] + difference[1] * difference[1]));
    if (distance == 0.0f) {
        return;
    }
    f32 delta = time_getDelta();
    f32 inverseDistance = 1.0f / distance;
    f32 steps[3] = {
        difference[0] * inverseDistance * (speeds[2] * delta),
        difference[1] * inverseDistance * (speeds[3] * delta),
        difference[2] * inverseDistance * (rollSpeed * delta),
    };
    for (int axis = 0; axis < 3; axis++) {
        rotation[axis] += func_800F212C(steps[axis], difference[axis]);
    }
}

/* core2/1E9E480: the viewport's field of view, narrowed by the Amaze-O-Gaze zoom scale. */
void func_800C51A4(s32 viewport, f32 scale)
{
    if (!IsCameraSlot(viewport)) {
        return;
    }
    PlayerCamera* camera = GetPlayerCamera(viewport);
    if (scale == 1.0f) {
        camera->fieldOfView = DEFAULT_FIELD_OF_VIEW;
        return;
    }
    f32 halfTangent = tanf(ToRadians(DEFAULT_FIELD_OF_VIEW * 0.5f));
    camera->fieldOfView = 2.0f * atan2f(halfTangent, scale) * (180.0f / PI_F);
}

void func_800C5008(s32 viewport, f32 cursor[2], f32 viewportPoint[2])
{
    viewportPoint[0] = cursor[0] * (VIEWPORT_WIDTH / CURSOR_SCREEN_WIDTH);
    viewportPoint[1] = cursor[1] * (VIEWPORT_HEIGHT / CURSOR_SCREEN_HEIGHT);
}

/* Unprojects a viewport point (z: distance in front of the camera) through the view the camera shows. */
void func_800C4E58(s32 viewport, f32 viewportPoint[3], f32 world[3])
{
    if (!IsCameraSlot(viewport)) {
        ml_vec3f_clear(world);
        return;
    }
    PlayerCamera* camera = GetPlayerCamera(viewport);
    f32 focalLength = VIEWPORT_HEIGHT * 0.5f / tanf(ToRadians(camera->fieldOfView * 0.5f));
    f32 depth = -viewportPoint[2];
    f32 view[3] = {
        depth * -(viewportPoint[0] - VIEWPORT_WIDTH * 0.5f) / focalLength,
        depth * (viewportPoint[1] - VIEWPORT_HEIGHT * 0.5f) / focalLength,
        depth,
    };
    RotateViewToWorld(camera->render.rotation, view, world);
    ml_vec3f_add(world, camera->render.position);
}

/* core2/1EA3AA0 */
static RenderCamera* AsRenderCamera(f32* camera)
{
    return (RenderCamera*)camera;
}

void func_800CA7E4(f32* camera, f32 position[3])
{
    ml_vec3f_copy(position, AsRenderCamera(camera)->position);
}

void func_800CA740(f32* camera, f32 forward[3])
{
    ml_vec3f_copy(forward, AsRenderCamera(camera)->forward);
}

void func_800CA9D8(f32* camera, f32 rotation[3])
{
    ml_vec3f_copy(rotation, AsRenderCamera(camera)->rotation);
}

void func_800CA628(f32* camera, f32 position[3], f32 rotation[3])
{
    ml_vec3f_copy(AsRenderCamera(camera)->position, position);
    ml_vec3f_copy(AsRenderCamera(camera)->rotation, rotation);
}

/* Moves point distance units toward the camera. */
void func_800CA3F4(f32* camera, f32 point[3], f32 distance)
{
    f32 towardCamera[3];
    ml_getdiff_vec3f(towardCamera, AsRenderCamera(camera)->position, point);
    ml_vec3f_set_length(towardCamera, distance);
    ml_vec3f_add(point, towardCamera);
}
