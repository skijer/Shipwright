#include "tooie_termite_climb.h"

#include <math.h>

#include "tooie_floe.h"
#include "tooie_walls.h"

#define PROBE_HEIGHT 10.0f
#define PROBE_REACH 30.0f
#define CLIMB_STEP 15.0f
#define MAX_CLIMB_HEIGHT 600.0f
#define TOP_EDGE_RISE 4.0f
// Lower walls are a jump's, which A still does.
#define MIN_CLIMB_HEIGHT 30.0f
#define SAME_FACE_MIN_DOT 0.7f
#define SAME_FACE_MAX_STEP 20.0f
#define WALL_STANDOFF 12.0f
#define CLIMB_SPEED 90.0f
// Fell off the foothold (a hit, a push): the climb lets go.
#define LOST_FOOTING_DROP 20.0f

typedef struct TermiteClimb {
    Actor* foothold;
    Vec3f wallNormal;
    Vec3f feet;
    Vec3f over;
    Vec3f ledge;
    float yaw;
} TermiteClimb;

static TermiteClimb sClimb;
static bool sIsClimbing;
static bool sWasAHeld;
static uint32_t sClimbCount;

static bool IsSameFace(Vec3f previous, Vec3f hit, Vec3f normal, Vec3f hitNormal) {
    const float dx = hit.x - previous.x;
    const float dz = hit.z - previous.z;

    return normal.x * hitNormal.x + normal.z * hitNormal.z >= SAME_FACE_MIN_DOT &&
           sqrtf(dx * dx + dz * dz) <= SAME_FACE_MAX_STEP;
}

// Up the wall a step at a time while it keeps facing the same way, as the Claw Clamber Boots' trails go.
static Vec3f FindTopEdge(PlayState* play, Vec3f feet, Vec3f wallHit, Vec3f normal) {
    Vec3f lastOnWall = wallHit;

    for (float height = PROBE_HEIGHT + CLIMB_STEP; height <= MAX_CLIMB_HEIGHT; height += CLIMB_STEP) {
        const Vec3f level = { wallHit.x, feet.y + height, wallHit.z };
        Vec3f hit;
        Vec3f hitNormal;

        if (!TooieWalls_FindClamberable(play, TooieWalls_Offset(level, normal, PROBE_REACH),
                                        TooieWalls_Offset(level, normal, -PROBE_REACH), &hit, &hitNormal) ||
            !IsSameFace(lastOnWall, hit, normal, hitNormal)) {
            break;
        }
        lastOnWall = hit;
    }
    lastOnWall.y += TOP_EDGE_RISE;
    return lastOnWall;
}

static bool FindClimb(PlayState* play, const BtPlayerState* state, TermiteClimb* outClimb) {
    const Vec3f feet = Tooie_ToGameUnits(state->position);
    const float yaw = state->facingYaw * TOOIE_RADIANS_PER_DEGREE;
    const Vec3f from = { feet.x, feet.y + PROBE_HEIGHT, feet.z };
    const Vec3f to = TooieWalls_Offset(from, (Vec3f){ sinf(yaw), 0.0f, cosf(yaw) }, PROBE_REACH);
    Vec3f hit;
    Vec3f normal;

    if (!TooieWalls_FindClamberable(play, from, to, &hit, &normal)) {
        return false;
    }

    const Vec3f topEdge = FindTopEdge(play, feet, hit, normal);

    if (topEdge.y - feet.y < MIN_CLIMB_HEIGHT ||
        !TooieWalls_FindSafeLedgeTop(play, topEdge, normal, &outClimb->over, &outClimb->ledge)) {
        return false;
    }
    outClimb->wallNormal = normal;
    outClimb->feet = TooieWalls_Offset((Vec3f){ hit.x, feet.y, hit.z }, normal, WALL_STANDOFF);
    outClimb->yaw = atan2f(-normal.x, -normal.z) / TOOIE_RADIANS_PER_DEGREE;
    return true;
}

static void PlaceTermite(BtBanjo* banjo, Vec3f feet) {
    float position[3];

    Tooie_ToTooieUnits(feet, position);
    bt_banjo_set_position(banjo, position);
}

static void StopClimb(void) {
    if (sClimb.foothold != NULL) {
        Actor_Kill(sClimb.foothold);
    }
    sClimb.foothold = NULL;
    sIsClimbing = false;
}

static void StartClimb(PlayState* play, BtBanjo* banjo) {
    sClimb.foothold = TooieFloe_Spawn(play, sClimb.feet, TOOIE_FLOE_FOOTHOLD);
    if (sClimb.foothold == NULL) {
        return;
    }
    sIsClimbing = true;
    PlaceTermite(banjo, sClimb.feet);
    bt_banjo_set_facing(banjo, sClimb.yaw);
}

// The foothold rises under the termite; over the top edge it steps onto the floor behind it.
static void Climb(BtBanjo* banjo, const BtPlayerState* state) {
    const Vec3f feet = Tooie_ToGameUnits(state->position);

    if (feet.y < sClimb.feet.y - LOST_FOOTING_DROP || sClimb.foothold->update == NULL) {
        StopClimb();
        return;
    }
    sClimb.feet.y += CLIMB_SPEED * Tooie_GetDeltaSeconds();
    if (sClimb.feet.y >= sClimb.over.y) {
        PlaceTermite(banjo, sClimb.ledge);
        StopClimb();
        sClimbCount++;
        return;
    }
    sClimb.foothold->world.pos = sClimb.feet;
    PlaceTermite(banjo, sClimb.feet);
}

void TooieTermiteClimb_ShapeInput(PlayState* play, BtBanjo* banjo, BtInput* input) {
    BtPlayerState state;
    const bool isAHeld = (input->buttonsHeld & BT_BUTTON_A) != 0;
    const bool isAPressed = isAHeld && !sWasAHeld;

    sWasAHeld = isAHeld;
    bt_banjo_get_state(banjo, &state);
    if (state.transformation != BT_TRANSFORM_BK_TERMITE) {
        StopClimb();
        return;
    }
    if (!sIsClimbing && (!isAPressed || !state.isGrounded || !FindClimb(play, &state, &sClimb))) {
        return;
    }
    if (!sIsClimbing) {
        StartClimb(play, banjo);
    } else {
        Climb(banjo, &state);
    }
    input->stickX = 0.0f;
    input->stickY = 0.0f;
    input->buttonsHeld = 0;
}

// Turns the model about its feet so it faces up the wall with its belly on it: forward becomes up, up points out.
void TooieTermiteClimb_ShapeMesh(BtMesh* mesh) {
    if (!sIsClimbing) {
        return;
    }

    const float yaw = sClimb.yaw * TOOIE_RADIANS_PER_DEGREE;
    const float forward[3] = { sinf(yaw), 0.0f, cosf(yaw) };
    const float right[3] = { cosf(yaw), 0.0f, -sinf(yaw) };
    float* matrix = mesh->transform.matrix;

    for (int32_t column = 0; column < 4; column++) {
        float* axis = &matrix[column * 4];
        const float along = axis[0] * forward[0] + axis[2] * forward[2];
        const float across = axis[0] * right[0] + axis[2] * right[2];
        const float up = axis[1];

        axis[0] = right[0] * across - forward[0] * up;
        axis[1] = along;
        axis[2] = right[2] * across - forward[2] * up;
    }
}

void TooieTermiteClimb_ForgetScene(void) {
    sClimb.foothold = NULL;
    sIsClimbing = false;
}

bool TooieTermiteClimb_IsClimbing(void) {
    return sIsClimbing;
}

uint32_t TooieTermiteClimb_CountClimbs(void) {
    return sClimbCount;
}
