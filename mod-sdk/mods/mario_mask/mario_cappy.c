#include "mario_cappy.h"

#include <math.h>

#include "libsm64/libsm64.h"
#include "mario_body.h"
#include "mario_gear.h"
#include "mario_models.h"
#include "mario_modes.h"
#include "mario_particles.h"
#include "mario_sounds.h"
#include "mario_world.h"

#define OUT_SPEED 12.0f
#define OUT_FRAMES 12
#define UP_SPEED 11.0f
#define UP_FRAMES 11
#define DOWN_FRAMES 26
#define DOWN_FALL 2.2f
#define DOWN_STEP 26.0f
#define SPIN_FRAMES 30
#define SPIN_TURN 0x0E00
#define SPIN_NEAR 26.0f
#define SPIN_REACH 62.0f
#define COMBO_FRAMES 18
#define COMBO_THROWS 3
#define COMBO_SPEED_SCALE 1.45f
// Odyssey keeps him out two seconds at most.
#define HOVER_FRAMES 40
#define HOVER_MIN_FRAMES 5
#define RETURN_SPEED 30.0f
#define CATCH_DISTANCE 26.0f
#define BOUNCE_RADIUS 46.0f
#define BOUNCE_BELOW (-54.0f)
#define BOUNCE_ABOVE 66.0f
#define BOUNCE_ARM_FRAMES 5
#define HOMING_RANGE 320.0f
#define HOMING_FRAMES 14
#define HOMING_SPEED 24.0f
#define HOMING_ARRIVAL 14.0f
#define THROW_FORWARD 18.0f
#define HAND_HEIGHT 24.0f
#define FLOOR_PROBE 60.0f
#define FLOOR_CLEARANCE 10.0f
#define ROLL_CLEARANCE 16.0f
#define AIR_LIFT 20.0f
#define SPIN_PER_FRAME 0x1800
#define SPIN_SOUND_PERIOD 5

typedef enum CappyPhase { CAPPY_WORN, CAPPY_OUT, CAPPY_HOVER, CAPPY_HOMING, CAPPY_RETURN } CappyPhase;

typedef struct Cappy {
    CappyPhase phase;
    MarioThrow kind;
    bool hasBounced;
    bool hasHomed;
    uint16_t button;
    int16_t yaw;
    int16_t timer;
    int16_t age;
    Vec3f position;
    Vec3f velocity;
    Actor* target;
    ColliderCylinder collider;
} Cappy;

static ColliderCylinderInit sColliderInit = MARIO_ATTACK_CYLINDER_INIT(MARIO_DMG_CAP, 0x02, 18, 28, -12);

static Cappy sCappy;
static bool sHasThrownInAir;
static bool sHasBouncedInAir;
static int16_t sFramesSinceCatch = COMBO_FRAMES;
static int8_t sComboThrows;

static Actor* FindTarget(PlayState* play, const Vec3f* from) {
    Actor* nearest = NULL;
    float nearestDistance = HOMING_RANGE;

    for (Actor* actor = MARIO_FIRST_ACTOR(play, ACTORCAT_ENEMY); actor != NULL; actor = actor->next) {
        const float distance = hypotf(actor->world.pos.x - from->x, actor->world.pos.z - from->z);

        if (actor->update != NULL && distance < nearestDistance) {
            nearestDistance = distance;
            nearest = actor;
        }
    }
    return nearest;
}

static float CountComboThrow(void) {
    sComboThrows = (sFramesSinceCatch < COMBO_FRAMES) ? sComboThrows + 1 : 1;
    if (sComboThrows < COMBO_THROWS) {
        return 1.0f;
    }
    sComboThrows = 0;
    return COMBO_SPEED_SCALE;
}

static void Launch(MarioThrow kind) {
    const float speed = OUT_SPEED * CountComboThrow();
    const Vec3f ahead = { Math_SinS(sCappy.yaw) * speed, 0.0f, Math_CosS(sCappy.yaw) * speed };

    switch (kind) {
        case MARIO_THROW_UP:
            sCappy.velocity = (Vec3f){ 0.0f, UP_SPEED, 0.0f };
            sCappy.timer = UP_FRAMES;
            break;
        case MARIO_THROW_DOWN:
            sCappy.velocity = ahead;
            sCappy.timer = DOWN_FRAMES;
            break;
        case MARIO_THROW_SPIN:
            sCappy.velocity = (Vec3f){ 0.0f, 0.0f, 0.0f };
            sCappy.timer = SPIN_FRAMES;
            break;
        default:
            sCappy.velocity = ahead;
            sCappy.timer = OUT_FRAMES;
            break;
    }
}

// In the air he hangs a moment, and only gets one throw until he lands or bounces off the cap.
static bool TakeAirThrow(void) {
    const float* velocity = MarioBody_GetState()->velocity;

    if (!MarioBody_IsAirborne()) {
        return true;
    }
    if (sHasThrownInAir) {
        return false;
    }
    sHasThrownInAir = true;
    MarioBody_SetVelocity((Vec3f){ velocity[0], fmaxf(velocity[1], AIR_LIFT), velocity[2] });
    return true;
}

static void Home(PlayState* play, Player* player) {
    if (sCappy.hasHomed || sCappy.kind == MARIO_THROW_SPIN) {
        return;
    }
    sCappy.hasHomed = true;
    sCappy.phase = CAPPY_HOMING;
    sCappy.timer = HOMING_FRAMES;
    sCappy.target = FindTarget(play, &sCappy.position);
    sCappy.velocity = (Vec3f){ Math_SinS(player->actor.shape.rot.y) * OUT_SPEED, 0.0f,
                               Math_CosS(player->actor.shape.rot.y) * OUT_SPEED };
    MARIO_PLAY_SM64(MARIO_SOUND_THROW);
}

bool MarioCappy_ThrowAs(PlayState* play, Player* player, MarioThrow kind) {
    if (!MarioBody_IsDriven()) {
        return false;
    }
    if (sCappy.phase != CAPPY_WORN) {
        Home(play, player);
        return false;
    }
    if (!TakeAirThrow()) {
        return false;
    }
    Collider_InitCylinder(play, &sCappy.collider);
    Collider_SetCylinder(play, &sCappy.collider, &player->actor, &sColliderInit);
    sCappy.phase = CAPPY_OUT;
    sCappy.kind = kind;
    sCappy.hasBounced = false;
    sCappy.hasHomed = false;
    sCappy.button = play->state.input[0].press.button;
    sCappy.yaw = player->actor.shape.rot.y;
    sCappy.age = 0;
    sCappy.position = player->actor.world.pos;
    sCappy.position.x += Math_SinS(sCappy.yaw) * THROW_FORWARD;
    sCappy.position.y += HAND_HEIGHT;
    sCappy.position.z += Math_CosS(sCappy.yaw) * THROW_FORWARD;
    Launch(kind);
    if (MarioBody_IsAirborne()) {
        // On the ground the throwing move makes it.
        MARIO_PLAY_SM64(MARIO_SOUND_THROW);
    }
    return true;
}

bool MarioCappy_Throw(PlayState* play, Player* player) {
    return MarioCappy_ThrowAs(play, player, MARIO_THROW_FORWARD);
}

// The target may have been freed since the throw, so it is only trusted while the enemy list still holds it.
static bool IsTargetAlive(PlayState* play) {
    for (Actor* actor = MARIO_FIRST_ACTOR(play, ACTORCAT_ENEMY); actor != NULL; actor = actor->next) {
        if (actor == sCappy.target) {
            return actor->update != NULL;
        }
    }
    return false;
}

static void SteerToTarget(PlayState* play) {
    if (sCappy.target == NULL || !IsTargetAlive(play)) {
        sCappy.target = NULL;
        return;
    }

    const Vec3f* goal = &sCappy.target->focus.pos;
    const Vec3f to = { goal->x - sCappy.position.x, goal->y - sCappy.position.y, goal->z - sCappy.position.z };
    const float distance = sqrtf(SQ(to.x) + SQ(to.y) + SQ(to.z));

    if (distance < HOMING_ARRIVAL) {
        sCappy.phase = CAPPY_RETURN;
        return;
    }

    const float step = fminf(HOMING_SPEED, distance);

    sCappy.velocity = (Vec3f){ to.x / distance * step, to.y / distance * step, to.z / distance * step };
}

// The cap jump, once until he lands: whatever Mario is doing, touching the cap launches him.
static bool TryBounce(const Vec3f* mario) {
    const float above = mario->y - sCappy.position.y;

    if (sCappy.kind == MARIO_THROW_SPIN || sCappy.hasBounced || sHasBouncedInAir || sCappy.age < BOUNCE_ARM_FRAMES ||
        !MarioBody_IsDriven() || above < BOUNCE_BELOW || above > BOUNCE_ABOVE ||
        hypotf(mario->x - sCappy.position.x, mario->z - sCappy.position.z) > BOUNCE_RADIUS) {
        return false;
    }
    MarioBody_SetAction(SM64_ACT_CAP_BOUNCE);
    sCappy.hasBounced = true;
    sHasBouncedInAir = true;
    sHasThrownInAir = false;
    sCappy.phase = CAPPY_RETURN;
    return true;
}

static float GetFloorHeight(PlayState* play) {
    CollisionPoly* floor = NULL;
    Vec3f from = sCappy.position;

    from.y += FLOOR_PROBE;

    const float height = BgCheck_EntityRaycastFloor1(&play->colCtx, &floor, &from);

    return (floor != NULL) ? height : BGCHECK_Y_MIN;
}

static void StayAboveFloor(PlayState* play) {
    const float height = GetFloorHeight(play);

    if (height > BGCHECK_Y_MIN && sCappy.position.y < height + FLOOR_CLEARANCE) {
        sCappy.position.y = height + FLOOR_CLEARANCE;
        sCappy.velocity.y = 0.0f;
    }
}

// Falls until it finds the floor, then keeps to it over its rises and dips.
static void RollOnFloor(PlayState* play) {
    const float ground = GetFloorHeight(play) + ROLL_CLEARANCE;
    const bool isNear = sCappy.velocity.y == 0.0f && sCappy.position.y - ground < DOWN_STEP;

    if (ground > BGCHECK_Y_MIN + ROLL_CLEARANCE && (sCappy.position.y <= ground || isNear)) {
        sCappy.position.y = ground;
        sCappy.velocity.y = 0.0f;
        return;
    }
    sCappy.velocity.y -= DOWN_FALL;
}

// False against a wall, where he stays.
static bool Move(PlayState* play) {
    Vec3f previous = sCappy.position;
    Vec3f next = { previous.x + sCappy.velocity.x, previous.y + sCappy.velocity.y, previous.z + sCappy.velocity.z };
    CollisionPoly* wall = NULL;
    Vec3f hit;
    s32 bgId;

    if (BgCheck_EntityLineTest1(&play->colCtx, &previous, &next, &hit, &wall, true, false, true, true, &bgId)) {
        return false;
    }
    sCappy.position = next;
    return true;
}

// Widening circles around Mario wherever he goes.
static void Circle(const Vec3f* mario) {
    const float share = 1.0f - (float)sCappy.timer / SPIN_FRAMES;
    const float radius = SPIN_NEAR + (SPIN_REACH - SPIN_NEAR) * share;
    const int16_t angle = (int16_t)(sCappy.yaw + sCappy.age * SPIN_TURN);

    sCappy.position.x = mario->x + Math_SinS(angle) * radius;
    sCappy.position.y = mario->y + HAND_HEIGHT * 0.75f;
    sCappy.position.z = mario->z + Math_CosS(angle) * radius;
}

static void FlyOut(PlayState* play, const Vec3f* mario) {
    bool isStopped = false;

    if (sCappy.kind == MARIO_THROW_SPIN) {
        Circle(mario);
    } else {
        isStopped = !Move(play);
    }
    if (sCappy.kind == MARIO_THROW_DOWN) {
        RollOnFloor(play);
    } else {
        StayAboveFloor(play);
    }
    if (--sCappy.timer > 0 && !isStopped) {
        return;
    }
    sCappy.phase = (sCappy.kind == MARIO_THROW_SPIN) ? CAPPY_RETURN : CAPPY_HOVER;
    sCappy.timer = 0;
}

// He spins in place for as long as the button that threw him is held.
static void Hover(const Input* input) {
    const bool isHeld = (input->cur.button & sCappy.button) != 0;

    sCappy.timer++;
    if (sCappy.timer >= HOVER_FRAMES || (!isHeld && sCappy.timer >= HOVER_MIN_FRAMES)) {
        sCappy.phase = CAPPY_RETURN;
    }
}

static void FlyHome(PlayState* play) {
    SteerToTarget(play);
    if (sCappy.phase != CAPPY_HOMING) {
        return;
    }
    if (!Move(play) || --sCappy.timer <= 0) {
        sCappy.phase = CAPPY_RETURN;
    }
    StayAboveFloor(play);
}

static void FlyBack(const Vec3f* mario) {
    const Vec3f to = { mario->x - sCappy.position.x, mario->y + HAND_HEIGHT - sCappy.position.y,
                       mario->z - sCappy.position.z };
    const float distance = sqrtf(SQ(to.x) + SQ(to.y) + SQ(to.z));

    if (distance < fmaxf(CATCH_DISTANCE, RETURN_SPEED)) {
        MarioCappy_Reset();
        sFramesSinceCatch = 0;
        return;
    }
    sCappy.position.x += to.x / distance * RETURN_SPEED;
    sCappy.position.y += to.y / distance * RETURN_SPEED;
    sCappy.position.z += to.z / distance * RETURN_SPEED;
}

// The key's twinkles, and the whirr of every turn.
static void LeaveTrail(void) {
    MarioParticles_ShedTwinkles(&sCappy, sCappy.position);
    if (sCappy.age % SPIN_SOUND_PERIOD == 1) {
        MARIO_PLAY_SM64(MARIO_SOUND_SPIN);
    }
}

void MarioCappy_Update(PlayState* play, Player* player) {
    const Vec3f* mario = &player->actor.world.pos;

    if (!MarioBody_IsAirborne()) {
        sHasThrownInAir = false;
        sHasBouncedInAir = false;
    }
    if (sCappy.phase == CAPPY_WORN) {
        sFramesSinceCatch = MIN(sFramesSinceCatch + 1, COMBO_FRAMES);
        return;
    }
    sCappy.age++;
    LeaveTrail();
    MarioBody_WearCap(false);
    switch (sCappy.phase) {
        case CAPPY_OUT:
            FlyOut(play, mario);
            TryBounce(mario);
            break;
        case CAPPY_HOVER:
            Hover(&play->state.input[0]);
            TryBounce(mario);
            break;
        case CAPPY_HOMING:
            FlyHome(play);
            break;
        case CAPPY_RETURN:
            FlyBack(mario);
            break;
        default:
            MarioCappy_Reset();
            break;
    }
    if (sCappy.phase == CAPPY_WORN) {
        return;
    }
    sCappy.collider.dim.pos.x = (s16)sCappy.position.x;
    sCappy.collider.dim.pos.y = (s16)sCappy.position.y;
    sCappy.collider.dim.pos.z = (s16)sCappy.position.z;
    CollisionCheck_SetAT(play, &play->colChkCtx, &sCappy.collider.base);
}

void MarioCappy_Draw(PlayState* play) {
    static const uint8_t kWhite[3] = { 255, 255, 255 };

    if (sCappy.phase == CAPPY_WORN) {
        return;
    }
    Matrix_Push();
    Matrix_Translate(sCappy.position.x, sCappy.position.y, sCappy.position.z, MTXMODE_NEW);
    if (sCappy.kind == MARIO_THROW_DOWN && sCappy.phase != CAPPY_RETURN) {
        MARIO_ROTATE_Y_BINANG(sCappy.yaw);
        MARIO_ROTATE_Z_BINANG(0x4000);
    }
    MARIO_ROTATE_Y_BINANG((s16)(sCappy.age * SPIN_PER_FRAME));
    Matrix_Scale(MARIO_CAP_SCALE, MARIO_CAP_SCALE, MARIO_CAP_SCALE, MTXMODE_APPLY);
    MarioModels_Draw(play, MARIO_MODEL_CAP);
    if (MarioModes_Get() == MARIO_MODE_ODYSSEY) {
        MarioMesh_Draw(play, MarioGear_GetCapEyes(), kWhite, 255);
    }
    Matrix_Pop();
}

void MarioCappy_Reset(void) {
    if (sCappy.phase != CAPPY_WORN) {
        MarioBody_WearCap(true);
    }
    sCappy.phase = CAPPY_WORN;
    sCappy.target = NULL;
}
