#include "tooie_camera.h"

#include <math.h>

#include "tooie_body.h"
#include "tooie_crawl.h"
#include "tooie_transform.h"

// Banjo's middle, where the view keeps him. The game's camera looks well above a standing player, so Banjo may
// drift further below its look target than above before the view follows.
#define BANJO_FOCUS_HEIGHT 25.0f
#define FOLLOW_SLACK_ABOVE 20.0f
#define FOLLOW_SLACK_BELOW 80.0f
#define FOLLOW_RATE 0.5f
// How fast the view slides over to Clockwork Kazooie and back to the pair.
#define PARTNER_FOLLOW_RATE 0.2f
// A tall form pushes the view back by its size over Banjo's, up to this much, and looks at its middle.
#define MAX_VIEW_PUSH 3.0f
// Inside a crawlspace the view trails the Shack Pack down the tunnel, low and far enough back to see the whole pack,
// short of its walls.
#define TUNNEL_VIEW_BACK 80.0f
#define TUNNEL_VIEW_HEIGHT 18.0f
#define TUNNEL_LOOK_AHEAD 40.0f
#define TUNNEL_LOOK_HEIGHT 10.0f
#define TUNNEL_WALL_MARGIN 6.0f
// Under water the view swims behind Banjo and a little above him, as Banjo-Tooie's does, kept under the surface and
// short of walls; it eases in on the dive and back out to the game's view on surfacing.
#define DIVE_VIEW_BACK 150.0f
#define DIVE_VIEW_RISE 45.0f
#define DIVE_EYE_RATE 0.15f
#define DIVE_AT_RATE 0.4f
#define DIVE_BLEND_RATE 0.1f
#define DIVE_SURFACE_MARGIN 12.0f
#define DIVE_WALL_MARGIN 10.0f
#define ITEM_VIEW_PUSH 2.2f
#define ITEM_VIEW_RISE 10.0f
// Paddling Banjo floats with his feet this far under the surface; deeper, his head is under too.
#define SUBMERGED_DEPTH 45.0f

static const SOHModApi* sApi;
static float sLift;
static Vec3f sPartnerShift;
static Vec3f sDiveEye;
static Vec3f sDiveAt;
static float sDiveBlend;

static bool IsFollowingBanjo(const Camera* camera, BtPlayerState* outState) {
    BtView view;

    if (camera->play == NULL || camera != GET_ACTIVE_CAM(camera->play) || !sApi->IsFormActive(TOOIE_FORM_KEY) ||
        sApi->IsFormSuspended()) {
        return false;
    }
    return TooieBody_ReadState(outState, &view) && view.mode == BT_VIEW_THIRD_PERSON;
}

static float MeasureWantedLift(const BtPlayerState* state, const Vec3f* at) {
    const float offset = state->position[1] * TOOIE_GAME_UNITS_PER_BT_UNIT + BANJO_FOCUS_HEIGHT - at->y;

    if (offset > FOLLOW_SLACK_ABOVE) {
        return offset - FOLLOW_SLACK_ABOVE;
    }
    if (offset < -FOLLOW_SLACK_BELOW) {
        return offset + FOLLOW_SLACK_BELOW;
    }
    return 0.0f;
}

// The game's camera keeps to Link, who stays with the waiting pair: the view is shifted onto the partner.
static void ShiftViewToPartner(Vec3f* eye, Vec3f* at) {
    const Vec3f wanted = TooieBody_GetControlledOffset();

    sPartnerShift.x += (wanted.x - sPartnerShift.x) * PARTNER_FOLLOW_RATE;
    sPartnerShift.y += (wanted.y - sPartnerShift.y) * PARTNER_FOLLOW_RATE;
    sPartnerShift.z += (wanted.z - sPartnerShift.z) * PARTNER_FOLLOW_RATE;
    eye->x += sPartnerShift.x;
    eye->y += sPartnerShift.y;
    eye->z += sPartnerShift.z;
    at->x += sPartnerShift.x;
    at->y += sPartnerShift.y;
    at->z += sPartnerShift.z;
}

static void FrameTallForm(Vec3f* eye, Vec3f* at) {
    const float scale = CLAMP(TooieTransform_GetBodyScale(), 1.0f, MAX_VIEW_PUSH);

    if (scale <= 1.0f) {
        return;
    }

    const float middleRise = TooieTransform_GetBodyHeight() * 0.5f - BANJO_FOCUS_HEIGHT;

    at->y += middleRise;
    eye->y += middleRise;
    eye->x = at->x + (eye->x - at->x) * scale;
    eye->y = at->y + (eye->y - at->y) * scale;
    eye->z = at->z + (eye->z - at->z) * scale;
}

static Vec3f Mix(Vec3f from, Vec3f to, float amount) {
    return (Vec3f){ from.x + (to.x - from.x) * amount, from.y + (to.y - from.y) * amount,
                    from.z + (to.z - from.z) * amount };
}

static Vec3f KeepShortOfWalls(PlayState* play, Vec3f from, Vec3f to, float margin) {
    CollisionPoly* poly = NULL;
    s32 bgId = BGCHECK_SCENE;
    Vec3f hit;

    if (!BgCheck_EntityLineTest1(&play->colCtx, &from, &to, &hit, &poly, true, true, true, true, &bgId)) {
        return to;
    }

    const float length = fmaxf(Math_Vec3f_DistXYZ(&from, &to), 0.001f);
    const float reach = fmaxf(Math_Vec3f_DistXYZ(&from, &hit) - margin, 0.0f);

    return Mix(from, to, reach / length);
}

static void TrailThroughTunnel(Camera* camera, const BtPlayerState* state, Vec3f* eye, Vec3f* at) {
    const float yaw = state->facingYaw * TOOIE_RADIANS_PER_DEGREE;
    const Vec3f feet = Tooie_ToGameUnits(state->position);
    const Vec3f from = { feet.x, feet.y + TUNNEL_VIEW_HEIGHT, feet.z };
    const Vec3f to = { from.x - sinf(yaw) * TUNNEL_VIEW_BACK, from.y, from.z - cosf(yaw) * TUNNEL_VIEW_BACK };

    *eye = KeepShortOfWalls(camera->play, from, to, TUNNEL_WALL_MARGIN);
    *at = (Vec3f){ feet.x + sinf(yaw) * TUNNEL_LOOK_AHEAD, feet.y + TUNNEL_LOOK_HEIGHT,
                   feet.z + cosf(yaw) * TUNNEL_LOOK_AHEAD };
}

static bool FindSubmergingSurface(PlayState* play, Vec3f feet, float* outSurface) {
    WaterBox* water;

    if (!WaterBox_GetSurfaceImpl(play, &play->colCtx, feet.x, feet.z, outSurface, &water)) {
        return false;
    }
    return feet.y + SUBMERGED_DEPTH * TooieTransform_GetBodyScale() < *outSurface;
}

static void TrailUnderWater(PlayState* play, const BtPlayerState* state, float surface, Vec3f gameEye, Vec3f gameAt) {
    const float yaw = state->facingYaw * TOOIE_RADIANS_PER_DEGREE;
    const float scale = CLAMP(TooieTransform_GetBodyScale(), 1.0f, MAX_VIEW_PUSH);
    const Vec3f feet = Tooie_ToGameUnits(state->position);
    const Vec3f wantedAt = { feet.x, feet.y + BANJO_FOCUS_HEIGHT * scale, feet.z };
    Vec3f wantedEye = { wantedAt.x - sinf(yaw) * DIVE_VIEW_BACK * scale, wantedAt.y + DIVE_VIEW_RISE * scale,
                        wantedAt.z - cosf(yaw) * DIVE_VIEW_BACK * scale };

    if (sDiveBlend <= 0.0f) {
        sDiveEye = gameEye;
        sDiveAt = gameAt;
    }
    wantedEye.y = fminf(wantedEye.y, surface - DIVE_SURFACE_MARGIN);
    sDiveAt = Mix(sDiveAt, wantedAt, DIVE_AT_RATE);
    sDiveEye = KeepShortOfWalls(play, sDiveAt, Mix(sDiveEye, wantedEye, DIVE_EYE_RATE), DIVE_WALL_MARGIN);
}

// Eases between the game's view and the swim view: in while Banjo is under, out once he is back up.
static void FollowUnderWater(Camera* camera, const BtPlayerState* state, Vec3f* eye, Vec3f* at) {
    float surface = 0.0f;
    const bool isSubmerged = !TooieBody_IsPartnerControlled() &&
                             FindSubmergingSurface(camera->play, Tooie_ToGameUnits(state->position), &surface);

    if (!isSubmerged && sDiveBlend <= 0.0f) {
        return;
    }
    if (isSubmerged) {
        TrailUnderWater(camera->play, state, surface, *eye, *at);
    }
    sDiveBlend = CLAMP(sDiveBlend + (isSubmerged ? DIVE_BLEND_RATE : -DIVE_BLEND_RATE), 0.0f, 1.0f);
    *eye = Mix(*eye, sDiveEye, sDiveBlend);
    *at = Mix(*at, sDiveAt, sDiveBlend);
}

// The game frames an item over young Link's head from so near that Banjo's snout fills the view.
static bool IsFramingChildItem(const Camera* camera) {
    return camera->play != NULL && camera == GET_ACTIVE_CAM(camera->play) && sApi->IsFormActive(TOOIE_FORM_KEY) &&
           !LINK_IS_ADULT && (GET_PLAYER(camera->play)->stateFlags1 & PLAYER_STATE1_GETTING_ITEM);
}

static void StepBackFromItem(Camera* camera, Vec3f* eye, Vec3f* at) {
    at->y += ITEM_VIEW_RISE;
    *eye = KeepShortOfWalls(camera->play, *at, Mix(*at, *eye, ITEM_VIEW_PUSH), DIVE_WALL_MARGIN);
}

static void LiftViewWithBanjo(Camera* camera, Vec3f* eye, Vec3f* at, Vec3f* up) {
    BtPlayerState state;

    const bool isFollowing = IsFollowingBanjo(camera, &state);

    if (isFollowing && TooieCrawl_IsSqueezing()) {
        TrailThroughTunnel(camera, &state, eye, at);
        return;
    }
    if (IsFramingChildItem(camera)) {
        StepBackFromItem(camera, eye, at);
    }
    if (!isFollowing) {
        sLift = 0.0f;
        sPartnerShift = (Vec3f){ 0.0f, 0.0f, 0.0f };
        sDiveBlend = 0.0f;
        return;
    }

    sLift += (MeasureWantedLift(&state, at) - sLift) * FOLLOW_RATE;
    eye->y += sLift;
    at->y += sLift;
    FrameTallForm(eye, at);
    ShiftViewToPartner(eye, at);
    FollowUnderWater(camera, &state, eye, at);
}

void TooieCamera_Register(const SOHModApi* api) {
    sApi = api;
    SOH_REGISTER_HOOK(api, OnCameraResolveView, LiftViewWithBanjo);
}

float TooieCamera_GetLift(void) {
    return sLift;
}
