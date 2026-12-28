#include "tooie_blaster.h"

#include <math.h>

#include "tooie_body.h"
#include "tooie_render.h"

// The hands' depth squeezed in front of the world's: they never sink into a wall the view stands against.
#define HANDS_DEPTH_SCALE 0.01f
#define HANDS_DEPTH_OFFSET (-0.989f)
#define SWAY_PER_DEGREE 0.004f
#define MAX_SWAY 0.06f
#define SWAY_FOLLOW 0.3f
#define MESH_CAPACITY 512

static const SOHModApi* sApi;
static float sLastRotation[2];
static Vec3f sSway;
static BtMeshTriangle sTriangles[MESH_CAPACITY];
static BtMesh sMesh = { .capacity = MESH_CAPACITY, .triangles = sTriangles };

static bool ReadHands(BtBlasterHands* outHands) {
    const BtBanjo* banjo = bt_get_controlled_banjo();

    return sApi->IsFormActive(TOOIE_FORM_KEY) && !sApi->IsFormSuspended() && banjo != NULL &&
           bt_banjo_get_blaster_hands(banjo, outHands);
}

bool TooieBlaster_IsShown(void) {
    BtBlasterHands hands;

    return ReadHands(&hands);
}

int32_t TooieBlaster_GetAnimation(void) {
    BtBlasterHands hands;

    return ReadHands(&hands) ? hands.animationId : 0;
}

static float WrapDegrees(float degrees) {
    return degrees - 360.0f * floorf((degrees + 180.0f) / 360.0f);
}

// The hands lag behind a turn and settle back, a little of the game's look sway (func_80801000).
static void SwayWithTurn(const BtView* view) {
    const float yawTurn = WrapDegrees(view->rotation[1] - sLastRotation[1]);
    const float pitchTurn = WrapDegrees(view->rotation[0] - sLastRotation[0]);
    const float targetX = CLAMP(yawTurn * SWAY_PER_DEGREE, -MAX_SWAY, MAX_SWAY);
    const float targetY = CLAMP(-pitchTurn * SWAY_PER_DEGREE, -MAX_SWAY, MAX_SWAY);

    sSway.x += (targetX - sSway.x) * SWAY_FOLLOW;
    sSway.y += (targetY - sSway.y) * SWAY_FOLLOW;
    sLastRotation[0] = view->rotation[0];
    sLastRotation[1] = view->rotation[1];
}

static void UpdateSway(void) {
    BtBlasterHands hands;
    BtPlayerState state;
    BtView view;

    if (!ReadHands(&hands) || !TooieBody_ReadState(&state, &view)) {
        sSway = (Vec3f){ 0.0f, 0.0f, 0.0f };
        return;
    }
    SwayWithTurn(&view);
}

// Column-major, as MtxF stores it: the view looks down -z with +y up.
static void MakeTurnAboutX(float degrees, MtxF* out) {
    const float angle = degrees * TOOIE_RADIANS_PER_DEGREE;

    SkinMatrix_Clear(out);
    out->mf[1][1] = cosf(angle);
    out->mf[1][2] = sinf(angle);
    out->mf[2][1] = -sinf(angle);
    out->mf[2][2] = cosf(angle);
}

static float GetAspect(PlayState* play) {
    const float width = (float)(play->view.viewport.rightX - play->view.viewport.leftX);
    const float height = (float)(play->view.viewport.bottomY - play->view.viewport.topY);

    return (height > 0.0f) ? width / height : 4.0f / 3.0f;
}

static void PlaceHands(const BtBlasterHands* hands, MtxF* outPlacement) {
    MtxF tilt;

    MakeTurnAboutX(hands->tiltDegrees, &tilt);
    SkinMatrix_SetScale(outPlacement, hands->scale, hands->scale, hands->scale);
    SkinMatrix_MtxFMtxFMult(&tilt, outPlacement, outPlacement);
    outPlacement->mf[3][0] = hands->position[0] + sSway.x;
    outPlacement->mf[3][1] = hands->position[1] + sSway.y;
    outPlacement->mf[3][2] = hands->position[2];
}

// Clip z = scale * z + offset * w keeps the hands' own depth order inside a sliver at the near plane.
static Mtx* MakeHandsProjection(PlayState* play) {
    Mtx* projection = Graph_Alloc(play->state.gfxCtx, sizeof(Mtx));
    u16 perspectiveNormal;
    MtxF perspective;

    guPerspectiveF(perspective.mf, &perspectiveNormal, BT_BLASTER_HANDS_FIELD_OF_VIEW, GetAspect(play),
                   BT_BLASTER_HANDS_NEAR, BT_BLASTER_HANDS_FAR, 1.0f);
    for (int32_t column = 0; column < 4; column++) {
        perspective.mf[column][2] =
            perspective.mf[column][2] * HANDS_DEPTH_SCALE + perspective.mf[column][3] * HANDS_DEPTH_OFFSET;
    }
    Matrix_MtxFToMtx(&perspective, projection);
    return projection;
}

static void ComputeRoomTint(PlayState* play, uint8_t* outTint) {
    BtModelTransform plain;

    TooieRender_MakeFacingTransform(0.0f, &plain);
    TooieRender_ComputeTint(play, GET_PLAYER(play)->actor.world.pos, &plain, outTint);
}

// Drawn last in the overlay list, over everything the world drew, then the world's projection comes back.
static void DrawHands(Actor* actor, PlayState* play) {
    TooieListPlacement placement;
    BtBlasterHands hands;

    if (actor != &GET_PLAYER(play)->actor || !ReadHands(&hands) ||
        !bt_banjo_get_blaster_hands_mesh(bt_get_controlled_banjo(), &sMesh) || sMesh.triangleCount == 0) {
        return;
    }
    PlaceHands(&hands, &placement.model);
    ComputeRoomTint(play, placement.tint);

    OPEN_DISPS(play->state.gfxCtx);

    gSPMatrix(OVERLAY_DISP++, MakeHandsProjection(play), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_PROJECTION);
    TooieRender_DrawMeshInList(play, &OVERLAY_DISP, &sMesh, &placement);
    gSPMatrix(OVERLAY_DISP++, play->view.projectionPtr, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_PROJECTION);
    gSPMatrix(OVERLAY_DISP++, play->view.viewingPtr, G_MTX_NOPUSH | G_MTX_MUL | G_MTX_PROJECTION);

    CLOSE_DISPS(play->state.gfxCtx);
}

void TooieBlaster_Register(const SOHModApi* api) {
    sApi = api;
    SOH_REGISTER_HOOK(api, OnPlayerUpdate, UpdateSway);
    SOH_REGISTER_HOOK_FOR_ID(api, OnActorDrawEnd, ACTOR_PLAYER, DrawHands);
}
