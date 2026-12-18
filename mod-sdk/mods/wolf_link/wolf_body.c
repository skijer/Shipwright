#include "wolf_body.h"
#include "wolf_carry.h"
#include "wolf_damage.h"

#define BACKBONE2_JOINT 2
#define NECK_JOINT 3
#define HEAD_JOINT 4
#define LEFT_FORELEG_JOINT 17
#define WAIST_JOINT 26
#define FIRST_TAIL_JOINT 37
#define TAIL_JOINTS 3
#define LEG_COUNT 4
#define LEG_CHAIN 4

// daAlinkHIO_wolf_c1: how far the head turns toward what the wolf looks at.
#define MAX_NECK_TURN_H 13000
#define MAX_NECK_TURN_UP (-10000)
#define MAX_NECK_TURN_DOWN 8000
#define HEAD_SHARE 0.9f
#define EYE_AIM_PER_UNIT (1.0f / 8192.0f)
#define EYE_TURN_PER_UNIT (1.0f / 4096.0f)
#define NEAR_TARGET_DISTANCE 30.0f

#define TAIL_LIMIT 0x1000
#define SPINE_TWIST_LIMIT 0x300
#define LEAN_LIMIT 0xC00
#define LEAN_DEAD_ZONE 0x800
#define LEAN_RATE (-3.9f)
#define LEAN_RUN_RATE 0.4f

// wolfFootBgCheck: probe heights, the foot lift cap and the body-pitch probe distance, in TP units.
#define FOOT_PROBE_LIFT 50.0f
#define AUTO_UP_HEIGHT 30.01f
#define FOOT_VALID_RANGE 30.0f
#define MAX_FOOT_LIFT 35.0f
#define PITCH_PROBE_FRONT 50.0f
#define PITCH_PROBE_HEIGHT 165.0f
#define PITCH_VALID_RANGE 55.0f
#define KNEE_LIMIT 0x7000

#define BLINK_CHANCE 0.012f
#define LOW_HEALTH 16
#define EYE_GLANCE_MIN 75.0f
#define EYE_GLANCE_RANGE 30.0f

#define CHAIN_LINKS 4
#define CHAIN_LINK_LENGTH 9.0f
#define CHAIN_GRAVITY (-1.5f)
#define CHAIN_DAMPING 0.8f
#define CHAIN_SWING_LIMIT 0x2000
#define CHAIN_FLOOR_CLEARANCE 3.0f
#define CHAIN_FLOOR_PROBE 10.0f

#define FOOTSTEP_SLOTS 8
#define TP_VOLUME_MAX 127.0f
#define ANGLE_TO_DEGREES (360.0f / 65536.0f)

typedef struct {
    const char* clip;
    const char* voice;
    s8 frames[4];
} AnimVoice;

typedef struct {
    const char* clip;
    const char* btp;
    const char* btk;
} ClipFace;

// One leg: hip, knee and paw joints for the two-bone solve, and the four joints the angles turn.
typedef struct {
    u8 hip;
    u8 knee;
    u8 foot;
    u8 paw;
    u8 chain[LEG_CHAIN];
    u8 angleOfChain[LEG_CHAIN];
} LegJoints;

typedef enum {
    LEG_ANGLE_ANKLE,
    LEG_ANGLE_LOWER,
    LEG_ANGLE_UPPER,
    LEG_ANGLE_COUNT,
} LegAngle;

typedef struct {
    s16 angle[LEG_ANGLE_COUNT];
    MtxF restWorld[LEG_CHAIN];
} Leg;

// m_wlAnmDataTable's voice columns (setWolfAnmVoice); the behaviour modules voice their own clips.
static const AnimVoice kAnimVoices[] = {
    { "wl_waita", "WL_V_BREATH_WAIT", { 10, 40, -1, -1 } },
    { "wl_walka", "WL_V_BREATH_WALK", { 1, 14, -1, -1 } },
    { "wl_walkb", "WL_V_BREATH_WALK", { 1, 14, -1, -1 } },
    { "wl_waitpp", "WL_V_BREATH_WAIT", { 15, -1, -1, -1 } },
    { "wl_pushw", "WL_V_PUSH_ROCK", { 2, -1, -1, -1 } },
    { "wl_pushtswst", "WL_V_PUSH_ROCK", { 6, 32, -1, -1 } },
    { "wl_sit", "WL_V_BREATH_SIT", { 7, -1, -1, -1 } },
    { "wl_waitsit", "WL_V_BREATH_SIT", { 1, -1, -1, -1 } },
    { "wl_boxop", "WL_V_PUSH_ROCK", { 9, -1, -1, -1 } },
    { "wl_vjmpst", "WL_V_BREATH_JUMP", { 9, -1, -1, -1 } },
    { "wl_bumpst", "WL_V_BREATH_JUMP", { 3, -1, -1, -1 } },
    { "wl_vjmpcl", "WL_V_SLIP_CLIMB", { 25, -1, -1, -1 } },
    { "wl_turnback", "WL_V_TURN_BACK", { 3, -1, -1, -1 } },
    { "wl_waitd", "WL_V_BREATH_TIRED", { 10, 30, 50, -1 } },
    { "wl_waitatod", "WL_V_BREATH_TIRED", { 6, -1, -1, -1 } },
    { "wl_hang", "WL_V_BREATH_JUMP", { 6, -1, -1, -1 } },
    { "wl_walkslopew", "WL_V_BREATH_WALK", { 1, 18, -1, -1 } },
    { "wl_ropew", "WL_V_BREATH_WALK", { 1, 14, -1, -1 } },
    { "wl_ropecll", "WL_V_BREATH_JUMP", { 20, -1, -1, -1 } },
    { "wl_ropeclr", "WL_V_BREATH_JUMP", { 26, -1, -1, -1 } },
    { "wl_ropewait", "WL_V_BREATH_WAIT", { 25, 50, -1, -1 } },
    { "wl_ropefalter", "WL_V_BREATH_WALK", { 1, 14, 30, 45 } },
    { "wl_damffup", "WL_V_FAILED", { 32, -1, -1, -1 } },
    { "wl_damfbup", "WL_V_NOSE", { 20, -1, -1, -1 } },
    { "wl_waitb", "WL_V_BREATH_WAIT", { 10, 40, -1, -1 } },
    { "wl_swimwait", "WL_V_BREATH_WAIT", { 13, -1, -1, -1 } },
    { "wl_swiming", "WL_V_BREATH_WALK", { 1, -1, -1, -1 } },
    { "wl_swimdash", "WL_V_DASH", { 3, -1, -1, -1 } },
    { "wl_pickupthrow", "WL_V_HOLD_THROW", { 7, -1, -1, -1 } },
    { "wl_howled", "WL_V_BREATH_WAIT", { 30, -1, -1, -1 } },
    { "wl_landdamast", "WL_V_FAILED", { 4, -1, -1, -1 } },
    { "wl_attackung", "WL_V_NOSE", { 40, -1, -1, -1 } },
    { "wl_dig", "WL_V_NOSE", { 65, -1, -1, -1 } },
    { "wl_through", "WL_V_BREATH_JUMP", { 57, 70, 85, -1 } },
    { "wl_slidew", "WL_V_SLIP_CLIMB", { 1, -1, -1, -1 } },
    { "wl_dashst", "WL_V_DASH", { 1, -1, -1, -1 } },
    { "wl_attackregd", "WL_V_BREATH_JUMP", { 16, -1, -1, -1 } },
    { "wl_waitatosd", "WL_V_BREATH_WAIT", { 15, -1, -1, -1 } },
    { "wl_swaitd", "WL_V_BREATH_WAIT", { 15, 45, -1, -1 } },
    { "wl_get", "WL_V_BREATH_SIT", { 5, -1, -1, -1 } },
    { "wl_waityc", "WL_V_BREATH_WAIT", { 1, -1, -1, -1 } },
    { "wl_listen", "WL_V_BREATH_SIT", { 20, 58, -1, -1 } },
};

// m_faceTexDataTable's wolf rows by the clip whose proc sets them; the rest blink (FTANM_WL_MABA01).
static const ClipFace kClipFaces[] = {
    { "wl_swaita", "wl_fswaita.btp", "wl_fa.btk" },
    { "wl_swimp", "wl_fswimp.btp", "wl_fa.btk" },
    { "wl_swaitb", "wl_fswaitb.btp", "wl_fa.btk" },
    { "wl_dam", "wl_fdam.btp", "wl_fa.btk" },
    { "wl_damf", "wl_fdam.btp", "wl_fa.btk" },
    { "wl_damb", "wl_fdam.btp", "wl_fa.btk" },
    { "wl_daml", "wl_fdam.btp", "wl_fa.btk" },
    { "wl_damr", "wl_fdam.btp", "wl_fa.btk" },
    { "wl_damff", "wl_fb.btp", "wl_fa.btk" },
    { "wl_damfb", "wl_fb.btp", "wl_fa.btk" },
    { "wl_damfl", "wl_fb.btp", "wl_fa.btk" },
    { "wl_damfr", "wl_fb.btp", "wl_fa.btk" },
    { "wl_damffup", "wl_fdamffbup.btp", "wl_fa.btk" },
    { "wl_damfbup", "wl_fdamffbup.btp", "wl_fa.btk" },
    { "wl_damflup", "wl_fdamflrup.btp", "wl_fa.btk" },
    { "wl_damfrup", "wl_fdamflrup.btp", "wl_fa.btk" },
    { "wl_landdamast", "wl_flanddamast.btp", "wl_fa.btk" },
    { "wl_attackung", "wl_fattackung.btp", "wl_fa.btk" },
    { "wl_through", "wl_fthrough.btp", "wl_fa.btk" },
    { "wl_attackrest", "wl_fattackrest.btp", "wl_fa.btk" },
    { "wl_attackreed", "wl_fattackreed.btp", "wl_fa.btk" },
    { "wl_die", "wl_fdie.btp", "wl_fa.btk" },
    { "wl_swimdiea", "wl_fswimdiea.btp", "wl_fa.btk" },
    { "wl_swimdiep", "wl_fswimdiep.btp", "wl_fa.btk" },
    { "wl_mdshock", "wl_fmdshock.btp", "wl_fmdshock.btk" },
    { "wl_entrance", "wl_fentrance.btp", "wl_fentrance.btk" },
    { "wl_howlc", "wl_fhowlc.btp", "wl_fa.btk" },
};

// setWolfFootMatrix: the front chains turn upper, lower, lower, ankle; the back ones upper, upper, lower, ankle.
static const LegJoints kLegs[LEG_COUNT] = {
    { 16, 17, 19, 19, { 16, 17, 18, 19 }, { LEG_ANGLE_UPPER, LEG_ANGLE_LOWER, LEG_ANGLE_LOWER, LEG_ANGLE_ANKLE } },
    { 21, 22, 24, 24, { 21, 22, 23, 24 }, { LEG_ANGLE_UPPER, LEG_ANGLE_LOWER, LEG_ANGLE_LOWER, LEG_ANGLE_ANKLE } },
    { 28, 30, 31, 31, { 28, 29, 30, 31 }, { LEG_ANGLE_UPPER, LEG_ANGLE_UPPER, LEG_ANGLE_LOWER, LEG_ANGLE_ANKLE } },
    { 33, 35, 36, 36, { 33, 34, 35, 36 }, { LEG_ANGLE_UPPER, LEG_ANGLE_UPPER, LEG_ANGLE_LOWER, LEG_ANGLE_ANKLE } },
};

static const Vec3f kHeadCenter = { 0.0f, -5.0f, 0.0f };
static const Vec3f kEye = { 30.0f, -5.0f, 0.0f };
static const Vec3f kPawSole = { 6.0f, -5.0f, 0.0f };
static const Vec3f kChainAnchor = { 22.0f, 0.0f, -12.0f };
static const Vec3f kChainLink = { 0.0f, 0.0f, -CHAIN_LINK_LENGTH };

static Vec3s sHeadAngle;
static s16 sNeckPitch;
static s16 sSpineTwist;
static s16 sLean;
static s16 sBodyPitch;
static s16 sTailAngle[TAIL_JOINTS];
static s16 sTailVelocity[TAIL_JOINTS];
static Leg sLegs[LEG_COUNT];
static bool sHasLookTarget;
static Vec3f sLookTarget;
static f32 sEyeMoveRateX;

static s32 sBlinkFace[2];
static s32 sFace[2];
static f32 sBlinkFrame;
static s32 sEyeballMaterial[2];
static f32 sEyeOffset[2][2];
static bool sIsEyeMoving;
static f32 sGlanceTimer;
static f32 sGlance[2];

static SkinnedModel sChainModel;
static bool sIsChainLoaded;
static bool sHasChainFailed;
static bool sIsChainPlaced;
static Vec3f sChainPos[CHAIN_LINKS];
static Vec3f sChainVelocity[CHAIN_LINKS];
static Vec3s sChainRot[CHAIN_LINKS];

static f32 sFootstepFreq[FOOTSTEP_SLOTS];
static f32 sFootstepVolume[FOOTSTEP_SLOTS];
static s8 sFootstepReverb;
static u32 sFootstepSlot;

static f32 ToDegrees(s16 angle) {
    return angle * ANGLE_TO_DEGREES;
}

static s16 Atan2S(f32 y, f32 x) {
    return (s16)(atan2f(y, x) * (32768.0f / M_PI));
}

// cXyz::atan2sY_XZ: positive looks down.
static s16 GetPitch(const Vec3f* v) {
    return Atan2S(-v->y, sqrtf(v->x * v->x + v->z * v->z));
}

static f32 GetModelScale(void) {
    return RenderScale() * (EMERGE_MIN_SCALE + (1.0f - EMERGE_MIN_SCALE) * gEmerge);
}

static void ModelToWorld(Actor* actor, const Vec3f* model, Vec3f* out) {
    f32 scale = GetModelScale();
    f32 sin = Math_SinS(actor->shape.rot.y);
    f32 cos = Math_CosS(actor->shape.rot.y);
    out->x = actor->world.pos.x + (model->x * cos + model->z * sin) * scale;
    out->y = actor->world.pos.y + model->y * scale;
    out->z = actor->world.pos.z + (-model->x * sin + model->z * cos) * scale;
}

static void WorldToModel(Actor* actor, const Vec3f* world, Vec3f* out) {
    f32 scale = GetModelScale();
    f32 sin = Math_SinS(actor->shape.rot.y);
    f32 cos = Math_CosS(actor->shape.rot.y);
    f32 x = world->x - actor->world.pos.x;
    f32 z = world->z - actor->world.pos.z;
    out->x = (x * cos - z * sin) / scale;
    out->y = (world->y - actor->world.pos.y) / scale;
    out->z = (x * sin + z * cos) / scale;
}

static void GetBonePoint(u32 bone, const Vec3f* local, Vec3f* out) {
    SkinMatrix_Vec3fMtxFMultXYZ(&gWolfModel.boneWorld[bone], (Vec3f*)local, out);
}

static bool IsClip(const char* name) {
    return gWolf.clip != NULL && strcmp(gWolf.clip->name, name) == 0;
}

static bool IsDamageClip(void) {
    return gWolf.clip != NULL && strncmp(gWolf.clip->name, "wl_dam", 6) == 0;
}

static bool IsStanding(void) {
    return gWolf.proc == PROC_WOLF_WAIT;
}

// checkModeFlg(0x08000100): the procs in which TP lets the wolf's head follow what it looks at.
static bool CanAimHead(void) {
    bool isAimingProc = gWolf.proc == PROC_WOLF_WAIT || gWolf.proc == PROC_WOLF_MOVE ||
                        gWolf.proc == PROC_WOLF_ATN_MOVE || gWolf.proc == PROC_WOLF_GAME_DRIVEN;
    return isAimingProc && !IsDamageClip() && gWolf.proc != PROC_WOLF_DAMAGE;
}

// getNeckAimPos: the Z-target, else whoever the wolf talks to.
static Actor* GetLookActor(WolfBody* body) {
    if (body->focus != NULL) {
        return body->focus;
    }
    if (body->player != NULL && body->player->talkActor != NULL &&
        (body->player->stateFlags1 & PLAYER_STATE1_TALKING)) {
        return body->player->talkActor;
    }
    return NULL;
}

// setMoveSlantAngle: the spine bends into turns made standing, the body leans into running turns.
static void UpdateSlant(void) {
    s16 turn = (s16)(gWolf.shapeYaw - gWolf.prevShapeYaw);
    f32 speedRate = gWolf.maxSpeed > 0.0f ? fabsf(gWolf.speedF / gWolf.maxSpeed) : 0.0f;
    s16 lean = 0;
    s16 twist = 0;
    if (gWolf.proc == PROC_WOLF_MOVE && speedRate > NOP_IDLE_TO_WALK) {
        s16 targetLean = (s16)CLAMP((s16)(gWolf.prevShapeYaw - gWolf.shapeYaw) * 2, -LEAN_LIMIT, LEAN_LIMIT);
        if (ABS(targetLean) > LEAN_DEAD_ZONE) {
            twist = (s16)(LEAN_RATE * (targetLean > 0 ? targetLean - LEAN_DEAD_ZONE : targetLean + LEAN_DEAD_ZONE));
        }
        lean = speedRate < LEAN_RUN_RATE ? 0 : targetLean;
    } else if (gWolf.proc == PROC_WOLF_WAIT && turn != 0) {
        twist = (s16)(CLAMP(turn, -SPINE_TWIST_LIMIT, SPINE_TWIST_LIMIT) << 3);
    }
    AddCalcAngle(&sLean, lean, 4, 1200, 200);
    if (twist == 0) {
        AddCalcAngle(&sSpineTwist, 0, 2, 4000, 1000);
    } else {
        AddCalcAngle(&sSpineTwist, twist, 4, 1200, 200);
    }
}

// setWolfTailAngle: each tail joint lags behind the body's turn and springs back, passing its swing on.
static void UpdateTail(void) {
    s16 carried = (s16)(gWolf.shapeYaw - gWolf.prevShapeYaw);
    for (s32 i = 0; i < TAIL_JOINTS; i++) {
        sTailAngle[i] -= carried;
        s16 before = sTailAngle[i];
        AddCalcAngle(&sTailAngle[i], 0, 5, 500, 50);
        sTailAngle[i] = (s16)CLAMP(sTailAngle[i] + sTailVelocity[i], -TAIL_LIMIT, TAIL_LIMIT);
        carried = (s16)(sTailAngle[i] - before);
        sTailVelocity[i] = (s16)(carried * 0.5f);
    }
}

// setEyeMove's wolf branch: the iris follows the head's leftover aim, leans into turns, or glances idly.
static bool GetEyeAim(bool hasTarget, s16 aimX, s16 aimY, f32* x, f32* y) {
    if (hasTarget) {
        *y = aimX * EYE_AIM_PER_UNIT;
        *x = aimY * EYE_AIM_PER_UNIT;
        return true;
    }
    if (gWolf.proc == PROC_WOLF_MOVE && sLean != 0) {
        *y = 0.0f;
        *x = -sLean * EYE_TURN_PER_UNIT;
        sEyeMoveRateX = *x;
        return true;
    }
    if (!IsStanding()) {
        return false;
    }
    if (sGlanceTimer > 0.0f) {
        sGlanceTimer -= TpTicks();
    } else {
        sGlanceTimer = EYE_GLANCE_MIN + Rand_ZeroFloat(EYE_GLANCE_RANGE);
        if (sGlance[0] != 0.0f || sGlance[1] != 0.0f) {
            s16 turn = (s16)(((s32)Rand_ZeroFloat(3.0f) << 13) + 0x6000);
            s16 angle = (s16)(Atan2S(sGlance[0], sGlance[1]) + turn);
            bool isRecentring = Rand_ZeroOne() < 0.5f;
            sGlance[0] = isRecentring ? 0.0f : Math_SinS(angle);
            sGlance[1] = isRecentring ? 0.0f : Math_CosS(angle);
        } else {
            s16 angle = (s16)((s32)Rand_ZeroFloat(8.0f) << 13);
            sGlance[0] = Math_SinS(angle);
            sGlance[1] = Math_CosS(angle);
        }
    }
    *x = sGlance[0];
    *y = sGlance[1];
    return true;
}

static void UpdateEyes(bool hasTarget, s16 aimX, s16 aimY) {
    f32 x;
    f32 y;
    sEyeMoveRateX = 0.0f;
    sIsEyeMoving = GetEyeAim(hasTarget, aimX, aimY, &x, &y);
    if (!sIsEyeMoving) {
        sGlance[0] = 0.0f;
        sGlance[1] = 0.0f;
        return;
    }
    x = CLAMP(x, -1.0f, 1.0f);
    y = CLAMP(y, -1.0f, 1.0f);
    f32 left = -(x > 0.0f ? 0.25f * x : 0.15f * x);
    f32 right = -(x > 0.0f ? 0.15f * x : 0.25f * x);
    f32 up = y > 0.0f ? 0.2f * y : 0.1f * y;
    AddCalcF(&sEyeOffset[0][0], left, 0.5f, 0.1f, 0.03f);
    AddCalcF(&sEyeOffset[1][0], right, 0.5f, 0.1f, 0.03f);
    AddCalcF(&sEyeOffset[0][1], up, 0.5f, 0.08f, 0.02f);
    sEyeOffset[1][1] = sEyeOffset[0][1];
}

// setNeckAngle / getNeckAimAngle: the head takes 90% of the turn toward the target, the eyes the rest.
static void UpdateHead(WolfBody* body) {
    Actor* target = CanAimHead() ? GetLookActor(body) : NULL;
    Vec3f center;
    Vec3f eye;
    GetBonePoint(HEAD_JOINT, &kHeadCenter, &center);
    GetBonePoint(HEAD_JOINT, &kEye, &eye);
    Vec3f gaze = { eye.x - center.x, eye.y - center.y, eye.z - center.z };
    s16 basePitch = (s16)(GetPitch(&gaze) - sHeadAngle.x);
    s16 baseYaw = (s16)(Atan2S(gaze.x, gaze.z) - sHeadAngle.y);
    s16 headX = 0;
    s16 headY = sSpineTwist;
    s16 eyeX = 0;
    s16 eyeY = 0;
    sHasLookTarget = target != NULL;
    if (sHasLookTarget) {
        sLookTarget = target->focus.pos;
        Vec3f aim;
        WorldToModel(body->actor, &target->focus.pos, &aim);
        aim.x -= center.x;
        aim.y -= center.y;
        aim.z -= center.z;
        s16 pitch = GetPitch(&aim);
        s16 yaw = Atan2S(aim.x, aim.z);
        if ((yaw > 0x7000 && sHeadAngle.y < 0) || (yaw < -0x7000 && sHeadAngle.y > 0)) {
            yaw = (s16)-yaw;
        }
        s16 wantedYaw = yaw;
        if (sqrtf(aim.x * aim.x + aim.z * aim.z) < NEAR_TARGET_DISTANCE) {
            yaw = sHeadAngle.y;
        }
        s16 clampedPitch = (s16)CLAMP(pitch, MAX_NECK_TURN_UP, MAX_NECK_TURN_DOWN);
        s16 clampedYaw = (s16)CLAMP(yaw, -MAX_NECK_TURN_H, MAX_NECK_TURN_H);
        s16 turnX = (s16)(clampedPitch - basePitch);
        s16 turnY = (s16)(clampedYaw - baseYaw);
        headX = (s16)(HEAD_SHARE * turnX);
        headY = (s16)(HEAD_SHARE * turnY);
        eyeX = (s16)(turnX - headX + (pitch - clampedPitch));
        eyeY = (s16)(turnY - headY + (wantedYaw - clampedYaw));
    }
    AddCalcAngle(&sHeadAngle.x, headX, 3, 0x1000, 0x100);
    AddCalcAngle(&sHeadAngle.y, headY, 3, 0x1000, 0x100);
    UpdateEyes(sHasLookTarget, eyeX, eyeY);
}

static f32 RaycastFloor(PlayState* play, Vec3f* from, CollisionPoly** poly) {
    s32 bgId;
    return BgCheck_EntityRaycastFloor3(&play->colCtx, poly, &bgId, from);
}

// getGroundAngle: the floor's slope along the wolf's facing, positive nose down like shape_angle.x.
static s16 GetGroundAngle(CollisionPoly* poly, s16 yaw) {
    if (poly == NULL) {
        return 0;
    }
    f32 nx = COLPOLY_GET_NORMAL(poly->normal.x);
    f32 ny = COLPOLY_GET_NORMAL(poly->normal.y);
    f32 nz = COLPOLY_GET_NORMAL(poly->normal.z);
    f32 along = nx * Math_SinS(yaw) + nz * Math_CosS(yaw);
    return Atan2S(along, ny);
}

// setLegAngle's wolf branch: a two-bone solve in the leg's side plane, from the pose before any foot adjustment.
static bool SolveLeg(const Leg* leg, const LegJoints* joints, f32 lift, s16* upper, s16* lower) {
    if (fabsf(lift) < 0.1f) {
        return false;
    }
    Vec3f hip = { 0.0f, leg->restWorld[0].yw, leg->restWorld[0].zw };
    s32 kneeIndex = joints->knee - joints->chain[0];
    Vec3f knee = { 0.0f, leg->restWorld[kneeIndex].yw, leg->restWorld[kneeIndex].zw };
    Vec3f foot = { 0.0f, leg->restWorld[LEG_CHAIN - 1].yw, leg->restWorld[LEG_CHAIN - 1].zw };
    Vec3f thigh = { 0.0f, knee.y - hip.y, knee.z - hip.z };
    Vec3f shin = { 0.0f, foot.y - knee.y, foot.z - knee.z };
    Vec3f goal = foot;
    goal.y += lift;
    if (goal.y >= hip.y) {
        return false;
    }
    Vec3f reach = { 0.0f, goal.y - hip.y, goal.z - hip.z };
    f32 reachSq = reach.y * reach.y + reach.z * reach.z;
    f32 thighSq = thigh.y * thigh.y + thigh.z * thigh.z;
    f32 shinSq = shin.y * shin.y + shin.z * shin.z;
    if (reachSq < 0.0001f || sqrtf(thighSq) + sqrtf(shinSq) <= sqrtf(reachSq)) {
        return false;
    }
    f32 along = (reachSq + thighSq - shinSq) / (2.0f * reachSq);
    f32 height = sqrtf(MAX(0.0f, thighSq - along * reachSq * along));
    Vec3f side = { 0.0f, -reach.z, reach.y };
    f32 sideLength = sqrtf(side.y * side.y + side.z * side.z);
    if (sideLength < 0.0001f) {
        return false;
    }
    Vec3f bend = { 0.0f, hip.y + reach.y * along + side.y * height / sideLength,
                   hip.z + reach.z * along + side.z * height / sideLength };
    s16 upperAngle = Atan2S(bend.y - hip.y, bend.z - hip.z);
    s16 lowerAngle = Atan2S(goal.y - bend.y, goal.z - bend.z);
    s16 bendAngle = (s16)(lowerAngle - upperAngle);
    if (bendAngle < 0) {
        lowerAngle = upperAngle;
    } else if (bendAngle > KNEE_LIMIT) {
        lowerAngle = (s16)(upperAngle + KNEE_LIMIT);
    }
    *upper = (s16)(Atan2S(thigh.y, thigh.z) - upperAngle);
    *lower = (s16)(Atan2S(shin.y, shin.z) - lowerAngle);
    return true;
}

// wolfFootBgCheck: each paw finds its floor, the legs bend to reach it, the body pitches along the slope.
static void UpdateFeet(PlayState* play, WolfBody* body) {
    Actor* actor = body->actor;
    bool isAirborne = !IsOnGround(body) || HasProcFlag(WOLF_PROC_FLAG_IN_WATER) || IsWolfSwimming();
    f32 scale = GetModelScale();
    for (s32 i = 0; i < LEG_COUNT; i++) {
        Leg* leg = &sLegs[i];
        s16 upper = 0;
        s16 lower = 0;
        s16 ankle = (s16)-sBodyPitch;
        if (!isAirborne) {
            Vec3f sole;
            Vec3f world;
            GetBonePoint(kLegs[i].paw, &kPawSole, &sole);
            ModelToWorld(actor, &sole, &world);
            Vec3f probe = { world.x, actor->world.pos.y + (AUTO_UP_HEIGHT + FOOT_PROBE_LIFT) * scale, world.z };
            CollisionPoly* poly = NULL;
            f32 floorY = RaycastFloor(play, &probe, &poly);
            f32 lift = (floorY - actor->world.pos.y) / scale;
            bool isFloorNear = floorY > BGCHECK_Y_MIN && fabsf((world.y - floorY) / scale) < FOOT_VALID_RANGE;
            if (isFloorNear) {
                lift = MIN(lift, MAX_FOOT_LIFT);
                bool canBend = lift > 0.0f || IsStanding();
                if (!canBend || !SolveLeg(leg, &kLegs[i], lift, &upper, &lower)) {
                    upper = 0;
                    lower = 0;
                }
                if (IsStanding()) {
                    ankle = (s16)(ankle + GetGroundAngle(poly, actor->shape.rot.y));
                }
            }
        }
        AddCalcAngle(&leg->angle[LEG_ANGLE_UPPER], upper, 2, 0x1800, 0x10);
        AddCalcAngle(&leg->angle[LEG_ANGLE_LOWER], lower, 2, 0x1800, 0x10);
        AddCalcAngle(&leg->angle[LEG_ANGLE_ANKLE], ankle, 2, 0x1800, 0x10);
    }
    s16 pitch = 0;
    if (!isAirborne) {
        Vec3f front = { actor->world.pos.x + PITCH_PROBE_FRONT * scale * Math_SinS(actor->shape.rot.y),
                        actor->world.pos.y + PITCH_PROBE_HEIGHT * scale,
                        actor->world.pos.z + PITCH_PROBE_FRONT * scale * Math_CosS(actor->shape.rot.y) };
        Vec3f back = { 2.0f * actor->world.pos.x - front.x, front.y, 2.0f * actor->world.pos.z - front.z };
        CollisionPoly* poly = NULL;
        f32 frontY = RaycastFloor(play, &front, &poly);
        f32 backY = RaycastFloor(play, &back, &poly);
        f32 range = PITCH_VALID_RANGE * scale;
        frontY = fabsf(frontY - actor->world.pos.y) < range ? frontY : actor->world.pos.y;
        backY = fabsf(backY - actor->world.pos.y) < range ? backY : actor->world.pos.y;
        Vec3f slope = { front.x - back.x, frontY - backY, front.z - back.z };
        pitch = GetPitch(&slope);
    }
    AddCalcAngle(&sBodyPitch, pitch, 3, 0x1000, 1000);
    AddCalcAngle(&sNeckPitch, IsStanding() ? (s16)-sBodyPitch : 0, 3, 0x1000, 0x100);
}

static s32 FindFace(const char* name) {
    return SkinnedModel_FindTextureAnimation(&gWolfModel, name);
}

static void ChooseFace(void) {
    for (s32 i = 0; i < ARRAY_COUNT(kClipFaces); i++) {
        if (IsClip(kClipFaces[i].clip)) {
            sFace[0] = FindFace(kClipFaces[i].btp);
            sFace[1] = FindFace(kClipFaces[i].btk);
            return;
        }
    }
    bool isWeak = gSaveContext.health <= LOW_HEALTH;
    sFace[0] = -1;
    sFace[1] = -1;
    sBlinkFace[0] = FindFace(isWeak ? "wl_fmaba02.btp" : "wl_fmaba01.btp");
    sBlinkFace[1] = FindFace(isWeak ? "wl_fmaba02.btk" : "wl_fmaba01.btk");
}

static f32 GetFaceLength(const s32 faces[2]) {
    f32 length = 0.0f;
    for (s32 i = 0; i < 2; i++) {
        if (faces[i] >= 0) {
            length = MAX(length, gWolfModel.textureAnimations[faces[i]].frameCount - 1.0f);
        }
    }
    return length;
}

// setFaceBasicTexture: the blink is not tied to the body clip; it starts at random and runs once.
static void UpdateFace(void) {
    ChooseFace();
    bool isBlinking = sFace[0] < 0 && sFace[1] < 0;
    const s32* faces = isBlinking ? sBlinkFace : sFace;
    f32 frame = gWolf.frame;
    if (isBlinking) {
        if (sBlinkFrame > 0.0f) {
            sBlinkFrame += TpTicks();
            if (sBlinkFrame > GetFaceLength(sBlinkFace)) {
                sBlinkFrame = 0.0f;
            }
        } else if (Rand_ZeroOne() < BLINK_CHANCE * TpTicks()) {
            sBlinkFrame = TpTicks();
        }
        frame = sBlinkFrame;
    }
    for (s32 i = 0; i < 2; i++) {
        SkinnedModel_ApplyTextureAnimation(&gWolfModel, faces[i], frame);
    }
    if (!sIsEyeMoving) {
        return;
    }
    for (s32 eye = 0; eye < 2; eye++) {
        SkinnedModel_SetUvOffset(&gWolfModel, sEyeballMaterial[eye], sEyeOffset[eye][0], -sEyeOffset[eye][1]);
    }
}

static bool IsCoreProc(void) {
    return gWolf.proc != PROC_WOLF_MODULE;
}

static bool IsBlendDominant(void) {
    return gWolf.blendClip != NULL && gWolf.blendWeight > 0.5f;
}

static bool DidDominantFramePass(f32 frame) {
    return IsBlendDominant() ? DidBlendFramePass(frame) : DidFramePass(frame);
}

static const WolfClip* GetDominantClip(void) {
    return IsBlendDominant() ? gWolf.blendClip : gWolf.clip;
}

static void PlayAnimVoices(void) {
    const WolfClip* clip = GetDominantClip();
    if (!IsCoreProc() || clip == NULL) {
        return;
    }
    for (s32 i = 0; i < ARRAY_COUNT(kAnimVoices); i++) {
        if (strcmp(kAnimVoices[i].clip, clip->name) != 0) {
            continue;
        }
        for (s32 f = 0; f < 4 && kAnimVoices[i].frames[f] >= 0; f++) {
            if (DidDominantFramePass(kAnimVoices[i].frames[f])) {
                PlayVoice(kAnimVoices[i].voice);
            }
        }
    }
}

// TP's _DUMMY steps are swapped for the floor's sound by the audio engine; OoT's floor step plays instead.
static void PlayStep(PlayState* play, Actor* actor, const WolfClipSound* sound) {
    if (actor->floorPoly == NULL) {
        return;
    }
    u16 sfx = NA_SE_PL_WALK_GROUND + SurfaceType_GetSfx(&play->colCtx, actor->floorPoly, actor->floorBgId);
    u32 slot = sFootstepSlot++ % FOOTSTEP_SLOTS;
    sFootstepFreq[slot] = sound->pitch;
    sFootstepVolume[slot] = sound->volume / TP_VOLUME_MAX;
    Audio_PlaySfxGeneral(sfx, &actor->projectedPos, 4, &sFootstepFreq[slot], &sFootstepVolume[slot], &sFootstepReverb);
}

static bool IsStepSound(const char* name) {
    return strncmp(name, "WL_WALK_", 8) == 0 || strncmp(name, "WL_RUN_", 7) == 0;
}

// setBasAnime: the sounds embedded in the playing clip, steps included, start as their frames pass.
static void PlayClipSounds(PlayState* play, Actor* actor) {
    const WolfClip* clip = GetDominantClip();
    if (clip == NULL) {
        return;
    }
    const WolfClipSound* sounds;
    u32 count = SkinnedModel_GetClipSounds(&gWolfModel, clip, &sounds);
    for (u32 i = 0; i < count; i++) {
        if (!DidDominantFramePass(sounds[i].frame)) {
            continue;
        }
        if (IsStepSound(sounds[i].name)) {
            PlayStep(play, actor, &sounds[i]);
        } else {
            PlayVoiceTuned(sounds[i].name, sounds[i].pitch, sounds[i].volume / TP_VOLUME_MAX);
        }
    }
}

static void PlaceLink(const Vec3f* from, const Vec3s* rot, Vec3f* out) {
    Matrix_Push();
    Matrix_SetTranslateRotateYXZ(from->x, from->y, from->z, (Vec3s*)rot);
    Vec3f link = { 0.0f, 0.0f, -CHAIN_LINK_LENGTH * GetModelScale() };
    Matrix_MultVec3f(&link, out);
    Matrix_Pop();
}

static void PlaceChainFirstTime(const Vec3f* anchor, s16 yaw, s16 roll) {
    Vec3s hang = { -0x2000, yaw, 0 };
    PlaceLink(anchor, &hang, &sChainPos[0]);
    sChainRot[0] = (Vec3s){ -0x2000, yaw, roll };
    for (s32 i = 1; i < CHAIN_LINKS; i++) {
        sChainPos[i] = sChainPos[i - 1];
        sChainPos[i].y -= CHAIN_LINK_LENGTH * GetModelScale();
        sChainRot[i] = sChainRot[i - 1];
        sChainRot[i].z += 0x4000;
    }
    for (s32 i = 0; i < CHAIN_LINKS; i++) {
        sChainVelocity[i] = (Vec3f){ 0.0f, 0.0f, 0.0f };
    }
    sIsChainPlaced = true;
}

// setWolfChainPos: four links hang from the left foreleg, swing with damping and rest on the floor.
static void UpdateChain(PlayState* play, Actor* actor) {
    Vec3f anchorModel;
    GetBonePoint(LEFT_FORELEG_JOINT, &kChainAnchor, &anchorModel);
    Vec3f anchor;
    ModelToWorld(actor, &anchorModel, &anchor);
    const MtxF* leg = &gWolfModel.boneWorld[LEFT_FORELEG_JOINT];
    Vec3f forward = { leg->xz, leg->yz, leg->zz };
    s16 baseYaw = (s16)(Atan2S(forward.x, forward.z) + actor->shape.rot.y);
    s16 basePitch = GetPitch(&forward);
    s16 roll = (s16)(Atan2S(leg->yy, sqrtf(leg->xy * leg->xy + leg->zy * leg->zy)) + 0x4000);
    if (!sIsChainPlaced) {
        PlaceChainFirstTime(&anchor, baseYaw, roll);
        return;
    }
    f32 scale = GetModelScale();
    for (s32 i = 0; i < CHAIN_LINKS; i++) {
        Vec3f before = sChainPos[i];
        Vec3f pull = { sChainPos[i].x - anchor.x + sChainVelocity[i].x,
                       sChainPos[i].y - anchor.y + sChainVelocity[i].y + CHAIN_GRAVITY * scale,
                       sChainPos[i].z - anchor.z + sChainVelocity[i].z };
        f32 flat = sqrtf(pull.x * pull.x + pull.z * pull.z);
        s16 pitch = Atan2S(pull.y, flat);
        s16 yaw = flat < scale ? sChainRot[i].y : Atan2S(-pull.x, -pull.z);
        if (i == 0) {
            yaw = (s16)(baseYaw + CLAMP((s16)(yaw - baseYaw), -CHAIN_SWING_LIMIT, CHAIN_SWING_LIMIT));
            pitch = (s16)(basePitch + CLAMP((s16)(pitch - basePitch), -CHAIN_SWING_LIMIT, CHAIN_SWING_LIMIT));
        }
        sChainRot[i] = (Vec3s){ pitch, yaw, roll };
        PlaceLink(&anchor, &sChainRot[i], &sChainPos[i]);
        Vec3f probe = { sChainPos[i].x, sChainPos[i].y + CHAIN_FLOOR_PROBE * scale, sChainPos[i].z };
        CollisionPoly* poly = NULL;
        f32 floorY = RaycastFloor(play, &probe, &poly) + CHAIN_FLOOR_CLEARANCE * scale;
        if (floorY > sChainPos[i].y) {
            f32 rise = floorY - sChainPos[i].y;
            sChainRot[i].x = Atan2S(pull.y + rise, flat + rise);
            PlaceLink(&anchor, &sChainRot[i], &sChainPos[i]);
        }
        sChainVelocity[i].x = (sChainPos[i].x - before.x) * CHAIN_DAMPING;
        sChainVelocity[i].y = (sChainPos[i].y - before.y) * CHAIN_DAMPING;
        sChainVelocity[i].z = (sChainPos[i].z - before.z) * CHAIN_DAMPING;
        anchor = sChainPos[i];
        roll = (s16)(sChainRot[i].z + 0x4000);
    }
}

static bool LoadChain(void) {
    if (sIsChainLoaded || sHasChainFailed) {
        return sIsChainLoaded;
    }
    sHasChainFailed = !SkinnedModel_Load(&sChainModel, WOLF_CHAIN_BLOB_PATH, gApi);
    sIsChainLoaded = !sHasChainFailed;
    return sIsChainLoaded;
}

static void SampleChainRest(void* context, u32 bone, WolfJointPose* out) {
    SkinnedModel_SampleJoint(&sChainModel, &sChainModel.clips[0], 0.0f, bone, out);
}

void DrawWolfChain(PlayState* play, Actor* wolf) {
    if (!sIsChainPlaced || !LoadChain()) {
        return;
    }
    SkinnedModel_Pose(&sChainModel, SampleChainRest, NULL);
    f32 scale = GetModelScale();
    for (s32 i = 0; i < CHAIN_LINKS; i++) {
        Matrix_SetTranslateRotateYXZ(sChainPos[i].x, sChainPos[i].y, sChainPos[i].z, &sChainRot[i]);
        Matrix_Scale(scale, scale, scale, MTXMODE_APPLY);
        SkinnedModel_Draw(&sChainModel, play, MATRIX_NEWMTX(play->state.gfxCtx));
    }
}

static void UpdateBody(PlayState* play, WolfBody* body) {
    if (!gAssetsLoaded || !gWolfModel.hasPose) {
        return;
    }
    sEyeballMaterial[0] = SkinnedModel_FindMaterial(&gWolfModel, "wl_eyeballL_m");
    sEyeballMaterial[1] = SkinnedModel_FindMaterial(&gWolfModel, "wl_eyeballR_m");
    UpdateSlant();
    UpdateTail();
    UpdateHead(body);
    UpdateFeet(play, body);
    UpdateFace();
    PlayAnimVoices();
    PlayClipSounds(play, body->actor);
    UpdateChain(play, body->actor);
}

bool GetWolfLookTarget(Vec3f* out) {
    if (sHasLookTarget) {
        *out = sLookTarget;
    }
    return sHasLookTarget;
}

s16 GetWolfProcNeckYaw(void) {
    return sSpineTwist;
}

s16 GetWolfBodyPitch(void) {
    return sBodyPitch;
}

f32 GetWolfEyeMoveRateX(void) {
    return sEyeMoveRateX;
}

void InitWolfBody(void) {
    RegisterWolfFrameHook(UpdateBody);
}

static void TurnLocal(WolfJointPose* pose, s16 x, s16 y, s16 z) {
    WolfBoneFrame turn = { 0.0f, 0.0f, 0.0f, ToDegrees(x), ToDegrees(y), ToDegrees(z), 1.0f, 1.0f, 1.0f };
    SkinnedModel_RotatePoseLocal(pose, &turn);
}

// The root carries shape_angle's pitch and lean: the whole body turns about the model's origin.
static void TurnRoot(WolfJointPose* pose) {
    if (sBodyPitch == 0 && sLean == 0) {
        return;
    }
    WolfBoneFrame turn = { 0.0f, 0.0f, 0.0f, ToDegrees(sBodyPitch), 0.0f, ToDegrees(sLean), 1.0f, 1.0f, 1.0f };
    MtxF rotation;
    SkinnedModel_BuildFrameMatrix(&turn, &rotation);
    SkinnedModel_RotatePoseInModel(&gWolfModel, 0, pose, &rotation);
    Vec3f position = { pose->translation[0], pose->translation[1], pose->translation[2] };
    Vec3f turned;
    SkinMatrix_Vec3fMtxFMultXYZ(&rotation, &position, &turned);
    pose->translation[0] = turned.x;
    pose->translation[1] = turned.y;
    pose->translation[2] = turned.z;
}

static bool FindLegJoint(u32 bone, s32* leg, s32* link) {
    for (s32 i = 0; i < LEG_COUNT; i++) {
        for (s32 j = 0; j < LEG_CHAIN; j++) {
            if (kLegs[i].chain[j] == bone) {
                *leg = i;
                *link = j;
                return true;
            }
        }
    }
    return false;
}

// setWolfFootMatrix turns each leg joint by its own angle about the body's side axis, not by its parent's.
static void TurnLeg(u32 bone, WolfJointPose* pose) {
    s32 leg;
    s32 link;
    if (!FindLegJoint(bone, &leg, &link)) {
        return;
    }
    MtxF local;
    SkinnedModel_GetPoseMatrix(pose, &local);
    const MtxF* parentRest =
        link == 0 ? &gWolfModel.boneWorld[gWolfModel.boneParent[bone]] : &sLegs[leg].restWorld[link - 1];
    SkinMatrix_MtxFMtxFMult((MtxF*)parentRest, &local, &sLegs[leg].restWorld[link]);
    s16 angle = sLegs[leg].angle[kLegs[leg].angleOfChain[link]];
    s16 parentAngle = link == 0 ? 0 : sLegs[leg].angle[kLegs[leg].angleOfChain[link - 1]];
    s16 turn = (s16)(angle - parentAngle);
    if (turn == 0) {
        return;
    }
    WolfBoneFrame frame = { 0.0f, 0.0f, 0.0f, ToDegrees(turn), 0.0f, 0.0f, 1.0f, 1.0f, 1.0f };
    MtxF rotation;
    SkinnedModel_BuildFrameMatrix(&frame, &rotation);
    SkinnedModel_RotatePoseInModel(&gWolfModel, bone, pose, &rotation);
}

// daAlink_c::jointControll's wolf branch, after the carry hold and the damage tumble have had their say.
void AdjustWolfJoint(u32 bone, WolfJointPose* pose) {
    WolfJointPose sampled = *pose;
    PoseWolfCarryJoint(bone, pose);
    bool isHeldByCarry = memcmp(&sampled, pose, sizeof(sampled)) != 0;
    ApplyWolfDamageTumble(bone, pose);
    switch (bone) {
        case 0:
            TurnRoot(pose);
            break;
        case BACKBONE2_JOINT:
        case WAIST_JOINT:
            TurnLocal(pose, 0, (s16)-sSpineTwist, 0);
            break;
        case NECK_JOINT:
            TurnLocal(pose, 0, 0, isHeldByCarry ? 0 : sNeckPitch);
            break;
        case HEAD_JOINT:
            if (!isHeldByCarry) {
                TurnLocal(pose, 0, (s16)-sHeadAngle.y, 0);
                TurnLocal(pose, 0, 0, sHeadAngle.x);
            }
            break;
        case FIRST_TAIL_JOINT:
        case FIRST_TAIL_JOINT + 1:
        case FIRST_TAIL_JOINT + 2:
            TurnLocal(pose, 0, sTailAngle[bone - FIRST_TAIL_JOINT], 0);
            break;
        default:
            TurnLeg(bone, pose);
            break;
    }
}
