#include "tooie_crawl.h"

#include <math.h>

#include "tooie_transform.h"
#include "tooie_walls.h"

// Banjo-Tooie has no crawl: Banjo goes through OoT's crawlspaces himself, hidden in the backpack as the Shack Pack
// (held Z, then C-down while crouched), and the game's own crawl never starts. A crawlspace in front of him centres
// him on its hole, which is barely wider than the pack. A transformation goes through at its own size if it fits the
// hole: the wall OoT closes the hole with (the crawlspace-flagged polys) opens for it.
#define PROBE_HEIGHT 18.0f
#define PROBE_REACH 40.0f
#define CENTRE_REACH 40.0f
#define CENTRED_DISTANCE 1.0f
// A ceiling this close over his feet is the tunnel's: the pack stays on until he is out of it.
#define TUNNEL_HEADROOM 70.0f
#define CLEAR_FRAMES_TO_LEAVE 10
#define STICK_PUSH 0.3f
#define BS_SHACK_PACK_FIRST 0x16A
#define BS_SHACK_PACK_LAST 0x16E

static const SOHModApi* sApi;
static bool sIsSqueezing;
static bool sIsPackingBanjo;
static bool sIsLeaving;
static int32_t sClearFrames;
static bool sIsCDownFrame;

static Vec3f ToGameUnits(const float position[3]) {
    const Vec3f game = { position[0] * TOOIE_GAME_UNITS_PER_BT_UNIT, position[1] * TOOIE_GAME_UNITS_PER_BT_UNIT,
                         position[2] * TOOIE_GAME_UNITS_PER_BT_UNIT };

    return game;
}

static bool FindCrawlspaceAhead(PlayState* play, const BtPlayerState* state, CollisionPoly** outWall, s32* outBgId) {
    const Vec3f feet = ToGameUnits(state->position);
    const float yaw = state->facingYaw * TOOIE_RADIANS_PER_DEGREE;
    Vec3f from = { feet.x, feet.y + PROBE_HEIGHT, feet.z };
    Vec3f to = TooieWalls_Offset(from, (Vec3f){ sinf(yaw), 0.0f, cosf(yaw) }, PROBE_REACH);
    Vec3f hit;

    *outWall = NULL;
    *outBgId = BGCHECK_SCENE;
    return BgCheck_EntityLineTest1(&play->colCtx, &from, &to, &hit, outWall, true, false, false, true, outBgId) &&
           *outWall != NULL && (SurfaceType_GetWallFlags(&play->colCtx, *outWall, *outBgId) & WALL_FLAG_CRAWLSPACE);
}

static bool IsUnderTunnelCeiling(PlayState* play, const BtPlayerState* state) {
    const Vec3f feet = ToGameUnits(state->position);
    Vec3f from = { feet.x, feet.y + 5.0f, feet.z };
    Vec3f to = { feet.x, feet.y + TUNNEL_HEADROOM, feet.z };
    CollisionPoly* poly = NULL;
    s32 bgId = BGCHECK_SCENE;
    Vec3f hit;

    return BgCheck_EntityLineTest1(&play->colCtx, &from, &to, &hit, &poly, false, false, true, true, &bgId);
}

static bool IsShackPacked(int32_t stateId) {
    return stateId >= BS_SHACK_PACK_FIRST && stateId <= BS_SHACK_PACK_LAST;
}

// The hole's wall is one upright quad across the opening: each of its triangles spans the hole's height and width.
static bool DoesFormFitHole(PlayState* play, CollisionPoly* wall, s32 bgId) {
    Vec3f corners[3];

    CollisionPoly_GetVerticesByBgId(wall, bgId, &play->colCtx, corners);

    const float height =
        fmaxf(corners[0].y, fmaxf(corners[1].y, corners[2].y)) - fminf(corners[0].y, fminf(corners[1].y, corners[2].y));
    const float spanX =
        fmaxf(corners[0].x, fmaxf(corners[1].x, corners[2].x)) - fminf(corners[0].x, fminf(corners[1].x, corners[2].x));
    const float spanZ =
        fmaxf(corners[0].z, fmaxf(corners[1].z, corners[2].z)) - fminf(corners[0].z, fminf(corners[1].z, corners[2].z));

    return TooieTransform_GetBodyHeight() < height &&
           TooieTransform_GetBodyRadius() * 2.0f < sqrtf(spanX * spanX + spanZ * spanZ);
}

static bool IsTransformed(void) {
    const BtBanjo* banjo = bt_get_controlled_banjo();

    return banjo != NULL && bt_banjo_get_character(banjo) == BT_CHARACTER_TRANSFORMED;
}

bool TooieCrawl_IsHoleOpen(PlayState* play, CollisionPoly* poly, s32 bgId) {
    return (SurfaceType_GetWallFlags(&play->colCtx, poly, bgId) & WALL_FLAG_CRAWLSPACE) && IsTransformed() &&
           DoesFormFitHole(play, poly, bgId);
}

// The same middle Player_TryEnteringCrawlspace measures from: the centre of the hole poly's bounding box.
static float MeasureSidewaysFromHole(PlayState* play, CollisionPoly* wall, s32 bgId, Vec3f position) {
    Vec3f corners[3];

    CollisionPoly_GetVerticesByBgId(wall, bgId, &play->colCtx, corners);

    const float centreX = (fminf(corners[0].x, fminf(corners[1].x, corners[2].x)) +
                           fmaxf(corners[0].x, fmaxf(corners[1].x, corners[2].x))) *
                          0.5f;
    const float centreZ = (fminf(corners[0].z, fminf(corners[1].z, corners[2].z)) +
                           fmaxf(corners[0].z, fmaxf(corners[1].z, corners[2].z))) *
                          0.5f;

    return (position.x - centreX) * COLPOLY_GET_NORMAL(wall->normal.z) -
           (position.z - centreZ) * COLPOLY_GET_NORMAL(wall->normal.x);
}

// Runs after the player update, so Banjo's next step starts from the middle of the hole.
static void CentreAtCrawlspace(void* actor) {
    PlayState* play = gPlayState;
    BtBanjo* banjo = bt_get_controlled_banjo();
    BtPlayerState state;
    CollisionPoly* wall;
    s32 bgId;

    if (play == NULL || banjo == NULL || !sApi->IsFormActive(TOOIE_FORM_KEY) || sApi->IsFormSuspended()) {
        return;
    }
    bt_banjo_get_state(banjo, &state);
    if (!state.isGrounded || !FindCrawlspaceAhead(play, &state, &wall, &bgId)) {
        return;
    }

    const Vec3f feet = ToGameUnits(state.position);
    const float sideways = MeasureSidewaysFromHole(play, wall, bgId, feet);

    if (fabsf(sideways) < CENTRED_DISTANCE || fabsf(sideways) > CENTRE_REACH) {
        return;
    }

    const float centred[3] = {
        (feet.x - sideways * COLPOLY_GET_NORMAL(wall->normal.z)) * TOOIE_BT_UNITS_PER_GAME_UNIT,
        state.position[1],
        (feet.z + sideways * COLPOLY_GET_NORMAL(wall->normal.x)) * TOOIE_BT_UNITS_PER_GAME_UNIT,
    };

    bt_banjo_set_position(banjo, centred);
}

// Pushing into a crawlspace starts the squeeze, for a transformation only if it fits the hole; it ends once he has been
// clear of the tunnel for a moment.
static void FollowTunnel(PlayState* play, const BtPlayerState* state, const BtInput* input, bool isTransformed) {
    CollisionPoly* wall;
    s32 bgId;
    const bool isPushing = sqrtf(input->stickX * input->stickX + input->stickY * input->stickY) > STICK_PUSH;
    const bool isAtHole = state->isGrounded && isPushing && FindCrawlspaceAhead(play, state, &wall, &bgId);
    const bool isInTunnel = IsUnderTunnelCeiling(play, state);

    if (!sIsSqueezing) {
        sIsSqueezing = isAtHole && (!isTransformed || DoesFormFitHole(play, wall, bgId));
        sClearFrames = 0;
        return;
    }
    sClearFrames = (isAtHole || isInTunnel) ? 0 : sClearFrames + 1;
    if (sClearFrames > CLEAR_FRAMES_TO_LEAVE) {
        sIsSqueezing = false;
        sIsLeaving = true;
    }
}

// Transformations go through at their own size, or the hole's wall holds them out: only Banjo packs up.
void TooieCrawl_ShapeInput(PlayState* play, BtBanjo* banjo, BtInput* input) {
    BtPlayerState state;
    const BtCharacter character = bt_banjo_get_character(banjo);
    const bool isTransformed = character == BT_CHARACTER_TRANSFORMED;

    bt_banjo_get_state(banjo, &state);
    sIsLeaving = sIsLeaving && IsShackPacked(state.stateId);
    if (bt_banjo_get_partner(banjo) != NULL) {
        sIsSqueezing = false;
        sIsPackingBanjo = false;
        return;
    }
    FollowTunnel(play, &state, input, isTransformed);
    sIsPackingBanjo = sIsSqueezing && !isTransformed;
    if (!sIsPackingBanjo || character != BT_CHARACTER_BANJO) {
        return;
    }
    input->buttonsHeld |= BT_BUTTON_Z;
    sIsCDownFrame = !sIsCDownFrame && !IsShackPacked(state.stateId);
    if (sIsCDownFrame) {
        input->buttonsHeld |= BT_BUTTON_C_DOWN;
    }
}

bool TooieCrawl_IsSqueezing(void) {
    return sIsSqueezing || sIsLeaving;
}

bool TooieCrawl_IsPackingBanjo(void) {
    return sIsPackingBanjo || sIsLeaving;
}

void TooieCrawl_Register(const SOHModApi* api) {
    sApi = api;
    SOH_REGISTER_HOOK_FOR_ID(api, OnActorUpdate, ACTOR_PLAYER, CentreAtCrawlspace);
}
