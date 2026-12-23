// TP's wolf interactions: chests, item gets, talk, doors, the hang-bite, the bite-and-fling and the Poe finish.
#include "wolf_internal.h"
#include "wolf_hang_kill.h"
#include "wolf_poe.h"
#include "wolf_skills.h"
#include "overlays/actors/ovl_En_Box/z_en_box.h"

void Player_DrawGetItemImpl(PlayState* play, Player* player, Vec3f* refPos, s32 drawIdPlusOne);

typedef struct {
    WolfAnim boxOpen;
    WolfAnim getStart;
    WolfAnim getHold;
    WolfAnim catchStart;
    WolfAnim catchLoop;
    WolfAnim flingLeft;
    WolfAnim flingRight;
    WolfAnim jumpKick;
    WolfAnim poeStart;
    WolfAnim poe;
    WolfAnim poeEnd;
    WolfAnim poeMiss;
    WolfAnim pullOut;
    WolfAnim backFlipStart;
    WolfAnim backFlipEnd;
} InteractAnims;

typedef enum {
    BITE_NONE,
    BITE_FLING,
    BITE_HANG,
} BiteGrant;

typedef enum {
    FLIP_AFTER_POUNCE,
    FLIP_AFTER_KICK,
} BackFlip;

typedef struct {
    Actor* enemy;
    BiteGrant grant;
} Bite;

typedef struct {
    Actor* enemy;
    s32 attachTimer;
    bool isMashed;
    bool isLooping;
    f32 rate;
    s16 yaw;
    u32 pressHistory;
} HangBite;

typedef struct {
    Actor* enemy;
    Actor* carrier;
    bool isHeld;
    bool isLeft;
    Vec3f velocity;
    s32 flightFrames;
} Fling;

typedef struct {
    Vec3f pinnedPos;
    s16 baseYaw;
    s16 turn;
    bool isFromChest;
} ItemGet;

// d_a_alink.cpp setBodyPartPos: the wolf's head joint and the head top the get-item model floats over.
#define HEAD_JOINT 4

#define HEAD_TOP_LOCAL_Y (-20.0f)

#define BITE_JOINT 13

#define BASE_INTERP 3.0f

#define TRES_OPEN_SHORT_END 21.0f

#define TRES_OPEN_VOICE_FRAME 9.0f

#define GET_TURN_START 10.0f

#define GET_TURN_END 19.0f

#define GET_TURN_SPAN (GET_TURN_END - GET_TURN_START)

#define GET_SIDE_TURN 0x16C1

#define GET_CHEST_SLIDE 3.8888888f

#define GET_VOICE_FRAME 5.0f

#define TALK_TURN_SCALE 4

#define TALK_TURN_MAX 0x1000

#define TALK_TURN_MIN 0x200

// daAlinkHIO_wlAtCjump_c0: the targeted A leap, the only cut an enemy lets the wolf hang from.
#define CJUMP_INIT_SPEED 26.0f

#define CJUMP_MAX_H 45.0f

#define CJUMP_MAX_V 35.0f

#define CJUMP_MIN_V 20.0f

#define CJUMP_FLIP_KICK_POST_START 5.0f

#define CJUMP_FLIP_KICK_POST_ANM_SPEED 0.8f

#define CJUMP_RADIUS_OFFSET 80.0f

#define CJUMP_RADIUS 60.0f

#define CJUMP_HEIGHT 120.0f

#define CJUMP_MIN_H 26.0f

#define CJUMP_HIT_DECEL_RATE 0.5f

#define CJUMP_HIT_MIN_SPEED 10.0f

#define CJUMP_HIT_DECEL 0.1f

// daAlinkHIO_wlAtBite_c0.
#define BITE_ATTACH_TIME 25.0f

#define BITE_THROW_ANM_SPEED 1.2f

#define BITE_THROW_INTERP 3.0f

#define BITE_THROW_CANCEL 20.0f

#define BITE_THROW_RELEASE_FRAME 17.0f

#define BITE_SIDE_THROW_FRAME 14.0f

#define HANG_ANM_SPEED_MIN 1.3f

#define HANG_ANM_SPEED_MAX 2.0f

#define HANG_ANM_SPEED_ACCEL 0.19f

#define HANG_ANM_SPEED_DECEL 0.02f

#define HANG_PAUSE_RATE 0.1f

#define HANG_REST_FRAME_A 0.0f

#define HANG_REST_FRAME_B 17.0f

#define HANG_BACK_OFFSET 60.0f

#define HANG_DROP 135.0f

#define HANG_MIN_FLOOR_CLEARANCE 1.0f

#define HANG_BITE_RADIUS 60.0f

#define HANG_BITE_HEIGHT 120.0f

// The user's rule on top of TP's: A mashed at 5 presses a second or more, over the last second, makes the next bite
// a kill on Poes, Lizalfos and Stalfos.
#define MASH_WINDOW_FRAMES 20
#define MASH_KILL_PRESSES 5

// The TP enemy flies itself once released; OoT enemies don't, so the wolf throws them on this arc.
#define FLING_SPEED_H 20.0f

#define FLING_SPEED_V 25.0f

#define FLING_MAX_FRAMES 60

#define FROZEN_FRAMES 2

// daAlinkHIO_wlAtDown_c0 and daAlinkHIO_wlBackJump_c0.
#define DOWN_LAUNCH_SPEED_V 45.0f

#define DOWN_MAX_DISTANCE 800.0f

#define DOWN_LAND_SHORT 80.0f

#define DOWN_GROUND_PROBE 50.0f

#define DOWN_HIT_RADIUS 100.0f

#define DOWN_HIT_HEIGHT 50.0f

#define DOWN_ROLL_SPEED 13.0f

#define DOWN_ROLL_SPEED_V 13.0f

#define DOWN_MISS_SLIP_START 3.0f

#define DOWN_MISS_SLIP_END 8.0f

#define DOWN_MISS_VOICE_FRAME 40.0f

#define BACK_JUMP_SPEED_H 30.0f

#define BACK_JUMP_SPEED_V 20.0f

#define SHOCK_STRENGTH_STEP 80

#define SHOCK_DECREASE 150

static const TpAnm kHangBitePrepAnm = { 20, 1.6f, 0, 3, 32 };

static const TpAnm kFlipKickAnm = { 7, 1.2f, 2, 1, 8 };

static const TpAnm kLowStanceAnm = { 3, 1.0f, 0, 3, 4 };

static const TpAnm kPushDownAnm = { 16, 1.0f, 0, 3, 17 };

static const TpAnm kFrontRollAnm = { 21, 1.0f, 0, 3, 22 };

static const TpAnm kBackRollAnm = { 11, 1.0f, 0, 3, 12 };

static const TpAnm kRollOverAnm = { 84, 0.85f, 0, 3, 60 };

static const TpAnm kProneGetUpAnm = { 6, 1.0f, 0, 3, 9 };

static const TpAnm kBackJumpAnm = { 11, 0.8f, 0, 2, 12 };

static const TpAnm kBackLandAnm = { 28, 1.0f, 0, 3, 1 };

// The enemies that answer TP's onWolfEnemyBiteAll: small ones get flung, large ones let the wolf hang on.
#ifdef S2H_MOD
static const s16 kFlingTargets[] = { ACTOR_EN_FIREFLY,  ACTOR_EN_TITE, ACTOR_EN_CROW, ACTOR_EN_SB,
                                     ACTOR_EN_NEO_REEBA, ACTOR_EN_BAT,  ACTOR_EN_WF,   ACTOR_EN_SKB,
                                     ACTOR_EN_RAIL_SKB,  ACTOR_EN_MKK,  ACTOR_EN_GRASSHOPPER };

static const s16 kHangTargets[] = { ACTOR_EN_DINOFOS, ACTOR_EN_JSO,     ACTOR_EN_JSO2,   ACTOR_EN_IK,
                                    ACTOR_EN_RD,      ACTOR_EN_KAIZOKU, ACTOR_EN_DODONGO };
#else
static const s16 kFlingTargets[] = { ACTOR_EN_FIREFLY, ACTOR_EN_TITE, ACTOR_EN_CROW, ACTOR_EN_DODOJR, ACTOR_EN_SB,
                                     ACTOR_EN_REEBA,   ACTOR_EN_BW,   ACTOR_EN_NY,   ACTOR_EN_WF,     ACTOR_EN_SKB };

static const s16 kHangTargets[] = { ACTOR_EN_ZF, ACTOR_EN_TEST,  ACTOR_EN_IK,     ACTOR_EN_MB,
                                    ACTOR_EN_RD, ACTOR_EN_GELDB, ACTOR_EN_DODONGO };
#endif

static InteractAnims sAnims;
static bool sHasAnims;
static Bite sBite;
static HangBite sHang;
static Fling sFling;
static ItemGet sItemGet;
static Actor* sDownEnemy;

static void UpdateChargeJump(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateHangBite(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateJumpKick(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateBackFlip(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateBackFlipLand(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateEnemyThrow(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateDownAttack(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateDownAtLand(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateDownAtMissLand(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateOpenChest(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateGetItem(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateTalk(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateDoor(PlayState* play, WolfBody* body, const WolfInput* in);

static const WolfModuleProc kChargeJumpProc = { "WolfJumpAttackCharge", UpdateChargeJump, 0 };
static const WolfModuleProc kHangBiteProc = { "WolfEnemyHangBite", UpdateHangBite, 0 };
static const WolfModuleProc kJumpKickProc = { "WolfJumpAttackKick", UpdateJumpKick, 0 };
static const WolfModuleProc kBackFlipProc = { "WolfBackJump", UpdateBackFlip, 0 };
static const WolfModuleProc kBackFlipLandProc = { "WolfBackJumpLand", UpdateBackFlipLand, WOLF_PROC_FLAG_GROUNDED };
static const WolfModuleProc kEnemyThrowProc = { "WolfEnemyThrow", UpdateEnemyThrow, WOLF_PROC_FLAG_GROUNDED };
static const WolfModuleProc kDownAttackProc = { "WolfDownAttack", UpdateDownAttack, 0 };
static const WolfModuleProc kDownAtLandProc = { "WolfDownAtLand", UpdateDownAtLand, WOLF_PROC_FLAG_GROUNDED };
static const WolfModuleProc kDownAtMissLandProc = { "WolfDownAtMissLand", UpdateDownAtMissLand,
                                                    WOLF_PROC_FLAG_GROUNDED };
static const WolfModuleProc kOpenChestProc = { "CoOpenTreasure", UpdateOpenChest, 0 };
static const WolfModuleProc kGetItemProc = { "CoGetItem", UpdateGetItem, 0 };
static const WolfModuleProc kTalkProc = { "CoTalk", UpdateTalk, 0 };
static const WolfModuleProc kDoorProc = { "CoDoorOpen", UpdateDoor, 0 };

static bool LoadInteractAnims(void) {
    if (sHasAnims) {
        return true;
    }
    if (!gAssetsLoaded) {
        return false;
    }
    sAnims.boxOpen = FindWolfAnim("wl_boxop");
    sAnims.getStart = FindWolfAnim("wl_geta");
    sAnims.getHold = FindWolfAnim("wl_get");
    sAnims.catchStart = FindWolfAnim("wl_catchast");
    sAnims.catchLoop = FindWolfAnim("wl_catcha");
    sAnims.flingLeft = FindWolfAnim("wl_flingl");
    sAnims.flingRight = FindWolfAnim("wl_flingr");
    sAnims.jumpKick = FindWolfAnim("wl_jumpkick");
    sAnims.poeStart = FindWolfAnim("wl_attackust");
    sAnims.poe = FindWolfAnim("wl_attacku");
    sAnims.poeEnd = FindWolfAnim("wl_attackued");
    sAnims.poeMiss = FindWolfAnim("wl_attackung");
    sAnims.pullOut = FindWolfAnim("wl_pullout");
    sAnims.backFlipStart = FindWolfAnim("wl_rollbst");
    sAnims.backFlipEnd = FindWolfAnim("wl_rollbed");
    sHasAnims = true;
    return true;
}

static bool HasAnim(WolfAnim anim) {
    return anim != WANM_NONE;
}

static void SetLoopAnim(WolfAnim anim, f32 rate, f32 morph) {
    SetAnim(anim, rate, 0.0f, -1.0f, morph);
    gWolf.loop = true;
    gWolf.end = SkinnedModel_LoopLength(gWolf.clip);
}

static bool IsActorIn(const Actor* actor, const s16* ids, s32 count) {
    for (s32 i = 0; i < count; i++) {
        if (actor->id == ids[i]) {
            return true;
        }
    }
    return false;
}

static bool IsAlive(PlayState* play, Actor* enemy) {
    return enemy != NULL && IsLiveActor(play, enemy) && enemy->colChkInfo.health > 0;
}

// TP's dComIfGp_getVibration().StartShock: only the player's own pad shakes.
static void StartShock(WolfBody* body, s32 strength, f32 tpFrames) {
    if (body->player == NULL) {
        return;
    }
    Rumble_Request(0.0f, (u8)(strength * SHOCK_STRENGTH_STEP), (u8)TpFrames(tpFrames), SHOCK_DECREASE);
}

static void LeaveGroundWithSpeed(WolfBody* body, f32 tpSpeedH, f32 tpSpeedV) {
    gWolf.speedF = tpSpeedH;
    body->actor->velocity.y = TpSpeed(tpSpeedV);
    body->actor->bgCheckFlags &= ~BG_ON_GROUND;
}

static void HoldStill(WolfBody* body) {
    gWolf.speedF = 0.0f;
    gWolf.gravity = 0.0f;
    body->actor->velocity.y = 0.0f;
}

static void ClearBite(void) {
    sBite.enemy = NULL;
    sBite.grant = BITE_NONE;
}

static void StartBackFlipLand(WolfBody* body) {
    SwitchModuleProc(&kBackFlipLandProc);
    SetAnimTp(sAnims.backFlipEnd, &kBackLandAnm);
    gWolf.speedF = 0.0f;
    gWolf.pendingEffects |= PENDING_SMALL_LAND_CENTER;
    Player_PlaySfx(body->actor, WOLF_SFX_LAND);
}

// TP's procWolfBackJumpInit(1) after a Poe pounce and (2) after the kick off an enemy.
static void StartBackFlip(WolfBody* body, BackFlip flip) {
    SwitchModuleProc(&kBackFlipProc);
    if (flip == FLIP_AFTER_POUNCE) {
        SetAnimTp(sAnims.backFlipStart, &kBackRollAnm);
        LeaveGroundWithSpeed(body, DOWN_ROLL_SPEED, DOWN_ROLL_SPEED_V);
        PlayVoice("WL_V_BREATH_JUMP");
    } else {
        SetAnim(sAnims.backFlipStart, CJUMP_FLIP_KICK_POST_ANM_SPEED, CJUMP_FLIP_KICK_POST_START, kBackJumpAnm.end,
                kBackJumpAnm.interp);
        LeaveGroundWithSpeed(body, BACK_JUMP_SPEED_H, BACK_JUMP_SPEED_V);
    }
    gWolf.moveYaw = (s16)(gWolf.shapeYaw + 0x8000);
}

static void UpdateBackFlip(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (IsAnimDone() && IsOnGround(body)) {
        StartBackFlipLand(body);
    }
}

static void UpdateBackFlipLand(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (IsAnimDone()) {
        NextAction(play, body, in, false);
    } else if (gWolf.frame > kBackLandAnm.cancel) {
        NextAction(play, body, in, true);
    }
}

static void StartJumpKick(WolfBody* body) {
    if (!HasAnim(sAnims.jumpKick)) {
        StartBackFlip(body, FLIP_AFTER_KICK);
        return;
    }
    SwitchModuleProc(&kJumpKickProc);
    SetAnimTp(sAnims.jumpKick, &kFlipKickAnm);
    HoldStill(body);
    PlayVoice("WL_V_ATTACK_S");
    PlayVoice("WOLFATTACK_WIND_S");
}

static void UpdateJumpKick(PlayState* play, WolfBody* body, const WolfInput* in) {
    body->actor->velocity.y = 0.0f;
    if (IsAnimDone()) {
        StartBackFlip(body, FLIP_AFTER_KICK);
    }
}

// TP's setWolfEnemyHangBitePos: the enemy's down pos is its OoT focus, the wolf hangs below and behind it.
static bool PlaceOnEnemy(PlayState* play, WolfBody* body, Actor* enemy) {
    if (!IsAlive(play, enemy)) {
        return false;
    }
    Vec3f from = body->actor->world.pos;
    Vec3f to = enemy->focus.pos;
    to.x -= TpLength(HANG_BACK_OFFSET) * Math_SinS(gWolf.shapeYaw);
    // A Poe floats at the wolf's height, so TP's drop under its eyes would sink the wolf through the floor.
    to.y = MAX(to.y - TpLength(HANG_DROP), body->actor->floorHeight + HANG_MIN_FLOOR_CLEARANCE);
    to.z -= TpLength(HANG_BACK_OFFSET) * Math_CosS(gWolf.shapeYaw);
    Vec3f hit;
    CollisionPoly* poly;
    s32 bgId;
    if (BgCheck_EntityLineTest1(&play->colCtx, &from, &to, &hit, &poly, true, true, true, true, &bgId)) {
        return false;
    }
    body->actor->world.pos = to;
    body->actor->velocity.y = 0.0f;
    return true;
}

static void StartHangBite(PlayState* play, WolfBody* body) {
    Actor* enemy = sBite.enemy;
    ClearBite();
    SwitchModuleProc(&kHangBiteProc);
    SetAnimTp(sAnims.catchStart, &kHangBitePrepAnm);
    HoldStill(body);
    sHang.enemy = enemy;
    sHang.attachTimer = TpFrames(BITE_ATTACH_TIME);
    sHang.isMashed = false;
    sHang.isLooping = false;
    sHang.rate = HANG_ANM_SPEED_MIN;
    sHang.yaw = gWolf.shapeYaw;
    sHang.pressHistory = 0;
    if (IsWolfPoe(enemy)) {
        HoldWolfPoe(enemy);
    }
    if (!PlaceOnEnemy(play, body, enemy)) {
        StartJumpKick(body);
        return;
    }
    gWolf.moveYaw = gWolf.shapeYaw;
    PlayVoice("WL_V_BITE_ATTACK");
}

static s32 CountRecentPresses(void) {
    s32 presses = 0;
    for (u32 history = sHang.pressHistory; history != 0; history >>= 1) {
        presses += history & 1;
    }
    return presses;
}

static bool IsMashingHard(void) {
    return CountRecentPresses() >= MASH_KILL_PRESSES;
}

// TP's setWolfBiteDamage: the bite lands through the wolf's own attack cylinder, so the enemy takes it as OoT damage.
// A held Poe is frozen out of collision, so it takes TP's direct bite instead. False once the enemy lets go.
static bool BiteHungEnemy(PlayState* play, WolfBody* body) {
    StartShock(body, 3, 31.0f);
    bool isKillingBite = IsMashingHard();
    if (IsWolfPoe(sHang.enemy)) {
        return !BiteWolfPoe(play, sHang.enemy, isKillingBite);
    }
    if (isKillingBite && IsHangKillTarget(sHang.enemy)) {
        KillHungEnemy(play, sHang.enemy);
        return false;
    }
    SetAttackCollider(play, body, HANG_BITE_RADIUS, HANG_BITE_HEIGHT, HANG_BACK_OFFSET, WOLF_ATTACK_WEAK);
    return true;
}

static void PauseHangAt(f32 frame) {
    gWolf.frame = frame;
    gWolf.prevFrame = frame;
    gWolf.rate = 0.0f;
}

static void UpdateHangLoop(PlayState* play, WolfBody* body, const WolfInput* in) {
    ChaseF(&sHang.rate, in->aPress ? HANG_ANM_SPEED_MAX : HANG_ANM_SPEED_MIN,
           in->aPress ? HANG_ANM_SPEED_ACCEL : HANG_ANM_SPEED_DECEL);
    if (gWolf.rate < HANG_PAUSE_RATE) {
        if (sHang.isMashed) {
            sHang.isMashed = false;
            gWolf.rate = sHang.rate;
        }
        return;
    }
    gWolf.rate = sHang.rate;
    bool isAtRestA = DidFramePass(HANG_REST_FRAME_A);
    if (isAtRestA || DidFramePass(HANG_REST_FRAME_B)) {
        if (sHang.isMashed) {
            sHang.isMashed = false;
        } else {
            PauseHangAt(isAtRestA ? HANG_REST_FRAME_A : HANG_REST_FRAME_B);
        }
    } else if ((DidFramePass(14.0f) || DidFramePass(36.0f)) && !BiteHungEnemy(play, body)) {
        StartJumpKick(body);
    } else if (DidFramePass(7.5f) || DidFramePass(30.0f)) {
        PlayVoice("WL_V_BITE_ATTACK");
    } else if (DidFramePass(20.0f)) {
        PlayVoice("WL_V_BITE_THROAT");
    }
}

// TP's procWolfEnemyHangBite: mashing A keeps the wolf latched and speeds the gnawing.
static void UpdateHangBite(PlayState* play, WolfBody* body, const WolfInput* in) {
    gWolf.attackActive = false;
    if (!PlaceOnEnemy(play, body, sHang.enemy)) {
        StartJumpKick(body);
        return;
    }
    if (IsWolfPoe(sHang.enemy)) {
        HoldWolfPoe(sHang.enemy);
    }
    sHang.pressHistory = ((sHang.pressHistory << 1) | (in->aPress ? 1 : 0)) & ((1u << MASH_WINDOW_FRAMES) - 1);
    AddCalcAngle(&gWolf.shapeYaw, sHang.yaw, 2, 0x2000, 0x800);
    gWolf.moveYaw = gWolf.shapeYaw;
    if (in->aPress) {
        sHang.isMashed = true;
        sHang.attachTimer = TpFrames(BITE_ATTACH_TIME);
    } else if (sHang.attachTimer > 0) {
        sHang.attachTimer--;
    }
    if (sHang.isLooping) {
        if (sHang.attachTimer == 0) {
            StartJumpKick(body);
            return;
        }
        UpdateHangLoop(play, body, in);
        return;
    }
    if (!IsAnimDone()) {
        return;
    }
    if (sHang.isMashed) {
        SetLoopAnim(sAnims.catchLoop, sHang.rate, BASE_INTERP);
        sHang.isMashed = false;
        sHang.isLooping = true;
    } else if (sHang.attachTimer == 0) {
        StartJumpKick(body);
    }
}

// TP's procWolfEnemyThrowInit: 2 and 3 fling to the side the bite came from, 4 (a lunge landing) to either.
static bool StartEnemyThrow(PlayState* play, WolfBody* body, bool isLeft, f32 startFrame) {
    Actor* enemy = sBite.enemy;
    ClearBite();
    WolfAnim anim = isLeft ? sAnims.flingLeft : sAnims.flingRight;
    if (!HasAnim(anim) || !IsAlive(play, enemy)) {
        return false;
    }
    SwitchModuleProc(&kEnemyThrowProc);
    SetAnim(anim, BITE_THROW_ANM_SPEED, startFrame, -1.0f, BITE_THROW_INTERP);
    SetRootOverride(1.0f);
    gWolf.speedF = 0.0f;
    body->actor->velocity.y = 0.0f;
    gWolf.moveYaw = gWolf.shapeYaw;
    sFling.enemy = enemy;
    sFling.carrier = body->actor;
    sFling.isHeld = true;
    sFling.isLeft = isLeft;
    sFling.flightFrames = 0;
    return true;
}

static void UpdateEnemyThrow(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (IsAnimDone()) {
        NextAction(play, body, in, false);
    } else if (gWolf.frame > BITE_THROW_CANCEL) {
        NextAction(play, body, in, true);
    }
}

static void ReleaseFlungEnemy(void) {
    sFling.enemy->freezeTimer = 0;
    sFling.enemy = NULL;
}

static void LaunchFlungEnemy(void) {
    s16 side = (s16)(gWolf.shapeYaw + (sFling.isLeft ? 0x4000 : -0x4000));
    sFling.isHeld = false;
    sFling.velocity.x = TpSpeed(FLING_SPEED_H) * Math_SinS(side);
    sFling.velocity.y = TpSpeed(FLING_SPEED_V);
    sFling.velocity.z = TpSpeed(FLING_SPEED_H) * Math_CosS(side);
}

// A frozen actor skips its own update, so it neither escapes the jaws nor fights the arc it is thrown on.
static void CarryFlungEnemy(PlayState* play, WolfBody* body) {
    if (sFling.enemy == NULL || sFling.carrier != body->actor) {
        return;
    }
    Actor* enemy = sFling.enemy;
    if (!IsLiveActor(play, enemy)) {
        sFling.enemy = NULL;
        return;
    }
    enemy->freezeTimer = FROZEN_FRAMES;
    if (sFling.isHeld) {
        bool isStillInJaws = IsModuleProc(&kEnemyThrowProc) && !DidFramePass(BITE_THROW_RELEASE_FRAME);
        Vec3f mouth;
        if (isStillInJaws && GetJointWorldPos(body->actor, BITE_JOINT, &mouth)) {
            enemy->world.pos = mouth;
            return;
        }
        LaunchFlungEnemy();
    }
    Math_Vec3f_Sum(&enemy->world.pos, &sFling.velocity, &enemy->world.pos);
    sFling.velocity.y += TpAccel(TP_WOLF_GRAVITY);
    sFling.flightFrames++;
    Vec3f probe = enemy->world.pos;
    probe.y += TpLength(DOWN_GROUND_PROBE);
    CollisionPoly* poly;
    f32 floorY = BgCheck_EntityRaycastFloor1(&play->colCtx, &poly, &probe);
    bool hasLanded = sFling.velocity.y < 0.0f && floorY > BGCHECK_Y_MIN && enemy->world.pos.y <= floorY;
    if (hasLanded) {
        enemy->world.pos.y = floorY;
    }
    if (hasLanded || sFling.flightFrames >= FLING_MAX_FRAMES) {
        ReleaseFlungEnemy();
    }
}

static bool IsBiteCut(void) {
    bool isSideBite = gWolf.proc == PROC_WOLF_WAIT_ATTACK &&
                      (gWolf.waitAttack == ATTACK_BITE_LEFT || gWolf.waitAttack == ATTACK_BITE_RIGHT);
    return isSideBite || gWolf.proc == PROC_WOLF_JUMP_ATTACK || IsModuleProc(&kChargeJumpProc);
}

// TP's e_po takes the hang-bite as the large enemies do.
static bool IsHangTarget(Actor* enemy) {
    return IsActorIn(enemy, kHangTargets, ARRAY_COUNT(kHangTargets)) || IsWolfPoe(enemy);
}

Actor* GetWolfHungEnemy(void) {
    return IsModuleProc(&kHangBiteProc) ? sHang.enemy : NULL;
}

// TP's onWolfEnemyBiteAll: the bitten enemy grants a hang only to the targeted A leap, a fling to the bites.
static void UpdateBiteGrant(WolfBody* body) {
    if (!IsBiteCut()) {
        ClearBite();
        return;
    }
    if (sBite.enemy != NULL || !DidAttackHit() || gAttackCylinder.base.actor != body->actor) {
        return;
    }
    Actor* enemy = gAttackCylinder.base.at;
    if (enemy == NULL) {
        return;
    }
    if (IsModuleProc(&kChargeJumpProc) && HasAnim(sAnims.catchStart) && IsHangTarget(enemy) &&
        IsWolfSkillOwned(WOLF_SKILL_HANG_BITE)) {
        sBite.enemy = enemy;
        sBite.grant = BITE_HANG;
    } else if (IsActorIn(enemy, kFlingTargets, ARRAY_COUNT(kFlingTargets))) {
        sBite.enemy = enemy;
        sBite.grant = BITE_FLING;
    }
}

static bool IsLungeLanding(WolfBody* body) {
    return gWolf.proc == PROC_WOLF_JUMP_ATTACK && gWolf.airborne && IsOnGround(body);
}

static bool TryThrowFromLanding(PlayState* play, WolfBody* body) {
    if (sBite.grant != BITE_FLING || !StartEnemyThrow(play, body, Rand_ZeroOne() < 0.5f, 0.0f)) {
        return false;
    }
    StartShock(body, 1, 15.0f);
    return true;
}

// TP's procWolfWaitAttack and procWolfJumpAttack branches into procWolfEnemyThrowInit, run ahead of those procs.
static bool TryBittenAction(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (!LoadInteractAnims()) {
        return false;
    }
    UpdateBiteGrant(body);
    if (sBite.grant != BITE_FLING) {
        return false;
    }
    if (gWolf.proc == PROC_WOLF_WAIT_ATTACK && gWolf.frame >= BITE_SIDE_THROW_FRAME) {
        return StartEnemyThrow(play, body, gWolf.waitAttack == ATTACK_BITE_LEFT, 3.0f);
    }
    return IsLungeLanding(body) && TryThrowFromLanding(play, body);
}

// TP's procWolfJumpAttackInit(1) aim: the leap peaks at the target's eye under TP gravity.
static void AimChargeJump(WolfBody* body, f32* h, f32* v) {
    Actor* target = body->focus;
    f32 scale = RenderScale();
    f32 rise = (target->world.pos.y - body->actor->world.pos.y) / scale - LUNGE_TARGET_EYE;
    f32 time = rise > 0.0f ? sqrtf((2.0f * rise) / -TP_WOLF_GRAVITY) : 0.0f;
    if (time < 1.0f) {
        *h = CJUMP_INIT_SPEED;
        *v = CJUMP_MIN_V;
        return;
    }
    *h = Math_Vec3f_DistXZ(&body->actor->world.pos, &target->world.pos) / scale / time;
    *v = CLAMP(rise / time - 0.5f * TP_WOLF_GRAVITY * time, CJUMP_MIN_V, CJUMP_MAX_V);
}

static void StartChargeJump(PlayState* play, WolfBody* body) {
    f32 h;
    f32 v;
    SwitchModuleProc(&kChargeJumpProc);
    ClearBite();
    FaceLockOn(body);
    SetAttackCollider(play, body, CJUMP_RADIUS, CJUMP_HEIGHT, CJUMP_RADIUS_OFFSET, WOLF_ATTACK_STRONG);
    SetAnimTp(WANM_ATTACK_A_START, &kNjumpAerialAnm);
    AimChargeJump(body, &h, &v);
    LeaveGroundWithSpeed(body, CLAMP(h, CJUMP_MIN_H, CJUMP_MAX_H), v);
    gWolf.airborne = false;
    gWolf.aerialLoop = false;
    PlayVoice("WL_V_ATTACK_L");
    PlayVoice("WOLFATTACK_WIND_SCREW");
}

// TP's procWolfJumpAttack for the targeted leap: a hit brakes it, a large enemy lets the wolf hang on.
static void UpdateChargeJump(PlayState* play, WolfBody* body, const WolfInput* in) {
    bool hasBraked = gWolf.procValue != 0.0f;
    if (hasBraked && gWolf.speedF > CJUMP_HIT_MIN_SPEED) {
        ChaseF(&gWolf.speedF, CJUMP_HIT_MIN_SPEED, CJUMP_HIT_DECEL);
    }
    if (DidAttackHit() && !hasBraked) {
        gWolf.speedF *= CJUMP_HIT_DECEL_RATE;
        gWolf.procValue = 1.0f;
    }
    if (DidAttackBounce() && gWolf.airborne) {
        StartAttackReverse(body);
        return;
    }
    if (IsOnGround(body) && gWolf.airborne) {
        if (!TryThrowFromLanding(play, body)) {
            StartLungeLand(play, body, true, false);
        }
        return;
    }
    if (sBite.grant == BITE_HANG) {
        StartHangBite(play, body);
        return;
    }
    gWolf.airborne = true;
    if (IsAnimDone() && !gWolf.aerialLoop) {
        gWolf.aerialLoop = true;
        SetAnim(WANM_ATTACK_A, NJUMP_AERIAL_ANM_SPEED, 0.0f, -1.0f, kNjumpAerialAnm.interp);
    }
    gWolf.attackActive = true;
}

// TP's FINISH do-status: a downed Poe leaves the lock-on, so it is found by reach, not by target.
static Actor* FindFinishablePoe(WolfBody* body) {
    Actor* poe = GetWolfFinishablePoe();
    bool isInReach = poe != NULL &&
                     Math_Vec3f_DistXZ(&body->actor->world.pos, &poe->world.pos) < TpLength(DOWN_MAX_DISTANCE);
    return isInReach && HasAnim(sAnims.poeStart) ? poe : NULL;
}

// TP's procWolfDownAttackInit: a ballistic pounce solved to land 80 short of the downed Poe.
static void StartDownAttack(PlayState* play, WolfBody* body, Actor* target) {
    f32 scale = RenderScale();
    Vec3f landing = target->world.pos;
    Vec3f probe = landing;
    probe.y += TpLength(DOWN_GROUND_PROBE);
    CollisionPoly* poly;
    f32 floorY = BgCheck_EntityRaycastFloor1(&play->colCtx, &poly, &probe);
    if (floorY > BGCHECK_Y_MIN) {
        landing.y = floorY;
    }
    SwitchModuleProc(&kDownAttackProc);
    SetAnimTp(sAnims.poeStart, &kLowStanceAnm);
    sDownEnemy = target;
    gWolf.moveYaw = Math_Vec3f_Yaw(&body->actor->world.pos, &landing);
    landing.x -= TpLength(DOWN_LAND_SHORT) * Math_SinS(gWolf.moveYaw);
    landing.z -= TpLength(DOWN_LAND_SHORT) * Math_CosS(gWolf.moveYaw);
    f32 distance = MIN(Math_Vec3f_DistXZ(&body->actor->world.pos, &landing) / scale, DOWN_MAX_DISTANCE);
    f32 drop = (landing.y - body->actor->world.pos.y) / scale;
    f32 firstTick = DOWN_LAUNCH_SPEED_V + TP_WOLF_GRAVITY;
    f32 discriminant = SQ(firstTick) + 2.0f * TP_WOLF_GRAVITY * drop;
    f32 speed = discriminant < 0.0f ? distance * TP_WOLF_GRAVITY / -firstTick
                                    : distance * TP_WOLF_GRAVITY / (-sqrtf(discriminant) - firstTick);
    LeaveGroundWithSpeed(body, MAX(0.0f, speed), DOWN_LAUNCH_SPEED_V);
    PlayVoice("WL_V_ATTACK_POU_ST");
    PlayVoice("WOLFATTACK_WIND_S");
}

static bool IsPoeUnderJaws(PlayState* play, WolfBody* body) {
    Actor* enemy = sDownEnemy;
    Vec3f head;
    if (enemy == NULL || !IsLiveActor(play, enemy) || !IsWolfPoeDown(enemy) ||
        !GetJointWorldPos(body->actor, HEAD_JOINT, &head)) {
        return false;
    }
    return Math_Vec3f_DistXZ(&head, &enemy->world.pos) < TpLength(DOWN_HIT_RADIUS) &&
           fabsf(enemy->world.pos.y - body->actor->world.pos.y) < TpLength(DOWN_HIT_HEIGHT);
}

static void StartDownAtLand(WolfBody* body) {
    PullWolfPoe();
    SwitchModuleProc(&kDownAtLandProc);
    SetAnimTp(sAnims.poeEnd, &kFrontRollAnm);
    gWolf.speedF = 0.0f;
    gWolf.pendingEffects |= PENDING_SMALL_LAND_FRONT_PAWS;
    PlayVoice("WL_V_ATTACK_POU_BITE");
    StartShock(body, 2, 15.0f);
}

static void StartDownAtMissLand(WolfBody* body) {
    SwitchModuleProc(&kDownAtMissLandProc);
    SetAnimTp(sAnims.poeMiss, &kRollOverAnm);
    SetRootOverride(1.0f);
    gWolf.speedF = 0.0f;
    sDownEnemy = NULL;
    StartShock(body, 1, 15.0f);
}

static void UpdateDownAttack(PlayState* play, WolfBody* body, const WolfInput* in) {
    bool hasLeftGround = gWolf.procValue != 0.0f;
    gWolf.procValue = 1.0f;
    if (hasLeftGround && IsOnGround(body) && body->actor->velocity.y <= 0.0f) {
        if (IsPoeUnderJaws(play, body)) {
            StartDownAtLand(body);
        } else {
            StartDownAtMissLand(body);
        }
        return;
    }
    if (gWolf.anim != sAnims.poeStart) {
        return;
    }
    if (IsAnimDone()) {
        SetAnimTp(sAnims.poe, &kPushDownAnm);
        gWolf.shapeYaw = gWolf.moveYaw;
    } else {
        AddCalcAngle(&gWolf.shapeYaw, gWolf.moveYaw, 2, 0x2000, 0x800);
    }
}

// TP's onWolfDownPullEndFlg: the soul comes out.
static void FinishPoe(PlayState* play, WolfBody* body) {
    sDownEnemy = NULL;
    FinishWolfPoe(play, body->actor);
    StartBackFlip(body, FLIP_AFTER_POUNCE);
}

static void UpdateDownAtLand(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (IsAnimDone()) {
        if (gWolf.anim == sAnims.pullOut || !HasAnim(sAnims.pullOut)) {
            FinishPoe(play, body);
            return;
        }
        SetAnimTp(sAnims.pullOut, &kProneGetUpAnm);
        StartShock(body, 2, 15.0f);
    } else if (gWolf.anim == sAnims.poeEnd && (DidFramePass(9.0f) || DidFramePass(16.0f))) {
        StartShock(body, 2, 15.0f);
    }
}

static void SpawnMissSlip(PlayState* play, Actor* actor) {
    Vec3f paw;
    for (s32 i = PAW_FRONT_LEFT; i <= PAW_FRONT_RIGHT; i++) {
        if (GetPawWorldPos(actor, i, &paw)) {
            WolfEffects_SpawnFoot(play, actor, &paw, WOLF_FOOT_SLIP, RenderScale() / DEFAULT_RENDER_SCALE);
        }
    }
}

static void UpdateDownAtMissLand(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (IsAnimDone()) {
        NextAction(play, body, in, false);
        return;
    }
    if (gWolf.frame > kRollOverAnm.cancel) {
        NextAction(play, body, in, true);
        return;
    }
    if (gWolf.frame >= DOWN_MISS_SLIP_START && gWolf.frame < DOWN_MISS_SLIP_END) {
        Player_PlaySfx(body->actor, NA_SE_PL_SLIP_LEVEL);
        SpawnMissSlip(play, body->actor);
    }
    if (DidFramePass(DOWN_MISS_VOICE_FRAME)) {
        PlayVoice("WL_V_NOSE");
    }
}

// TP's decideDoStatus for the wolf: FINISH on a downed Poe, else A at a target is the leap (UNK_139).
static bool TryInteractAction(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (!in->aPress || !IsOnGround(body) || !LoadInteractAnims()) {
        return false;
    }
    Actor* downPoe = FindFinishablePoe(body);
    if (downPoe != NULL) {
        StartDownAttack(play, body, downPoe);
        return true;
    }
    if (body->focus == NULL) {
        return false;
    }
    WolfDir dir = GetCutDirection(in);
    if (dir != DIR_NONE && dir != DIR_FORWARD) {
        return false;
    }
    StartChargeJump(play, body);
    return true;
}

static bool IsHoldingUpItem(Player* player) {
    return player->actionFunc == WOLF_ACTION_GET_ITEM && player->av2.actionVar2 != 0;
}

static Actor* GetOpeningChest(Player* player) {
    Actor* chest = player->interactRangeActor;
    if (chest == NULL || chest->id != ACTOR_EN_BOX || WOLF_CHEST_OPEN_STATE((EnBox*)chest) == 0 ||
        IsHoldingUpItem(player)) {
        return NULL;
    }
    return chest;
}

// The game drives Link through these demos; the wolf keeps the spot and facing its TP proc gives it.
static void PinWolf(WolfBody* body) {
    body->actor->world.pos.x = sItemGet.pinnedPos.x;
    body->actor->world.pos.z = sItemGet.pinnedPos.z;
    body->actor->shape.rot.y = gWolf.shapeYaw;
    gWolf.moveYaw = gWolf.shapeYaw;
    gWolf.speedF = 0.0f;
}

static void EndInteraction(WolfBody* body, bool keepsFacing) {
    if (keepsFacing) {
        body->actor->shape.rot.y = gWolf.shapeYaw;
        body->player->yaw = gWolf.shapeYaw;
    }
    SwitchProc(PROC_WOLF_GAME_DRIVEN);
}

// TP's procCoOpenTreasureInit: OoT's kick (an item already owned) is TP's full-length open, the slow open stops at 21.
static void StartOpenChest(WolfBody* body, Actor* chest) {
    bool isKick = WOLF_CHEST_OPEN_STATE((EnBox*)chest) < 0;
    SwitchModuleProc(&kOpenChestProc);
    SetAnim(sAnims.boxOpen, 1.0f, 0.0f, isKick ? -1.0f : TRES_OPEN_SHORT_END, BASE_INTERP);
    SetRootOverride(1.0f);
    gWolf.shapeYaw = chest->shape.rot.y;
    sItemGet.pinnedPos.x = chest->world.pos.x - TpLength(130.0f) * Math_SinS(gWolf.shapeYaw);
    sItemGet.pinnedPos.z = chest->world.pos.z - TpLength(130.0f) * Math_CosS(gWolf.shapeYaw);
    PinWolf(body);
}

// TP's procCoGetItemInit: from a chest the wolf turns about, otherwise it turns to just off the camera's line.
static void StartGetItem(PlayState* play, WolfBody* body, bool isFromChest) {
    SwitchModuleProc(&kGetItemProc);
    if (isFromChest) {
        SetAnim(sAnims.getStart, 1.0f, 0.0f, -1.0f, BASE_INTERP);
        sItemGet.turn = (s16)-0x8000;
    } else {
        SetAnim(sAnims.getStart, 1.0f, GET_TURN_START, -1.0f, BASE_INTERP);
        s16 toCamera = (s16)(body->actor->shape.rot.y - (Camera_GetCamDirYaw(GET_ACTIVE_CAM(play)) + 0x8000));
        s16 turnLeft = (s16)(toCamera + GET_SIDE_TURN);
        s16 turnRight = (s16)(toCamera - GET_SIDE_TURN);
        sItemGet.turn = ABS(turnLeft) > ABS(turnRight) ? turnRight : turnLeft;
        sItemGet.pinnedPos = body->actor->world.pos;
    }
    SetRootOverride(1.0f);
    gWolf.shapeYaw = body->actor->shape.rot.y;
    sItemGet.baseYaw = gWolf.shapeYaw;
    sItemGet.isFromChest = isFromChest;
    PinWolf(body);
}

static void UpdateOpenChest(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (!(body->player->stateFlags1 & PLAYER_STATE1_GETTING_ITEM)) {
        EndInteraction(body, true);
        return;
    }
    if (IsHoldingUpItem(body->player)) {
        StartGetItem(play, body, true);
        return;
    }
    if (DidFramePass(TRES_OPEN_VOICE_FRAME)) {
        PlayVoice("WL_V_PUSH_ROCK");
    }
    PinWolf(body);
}

static void TurnToItemGet(void) {
    if (gWolf.frame < GET_TURN_START) {
        return;
    }
    if (gWolf.frame >= GET_TURN_END) {
        gWolf.shapeYaw = (s16)(sItemGet.baseYaw - sItemGet.turn);
        return;
    }
    gWolf.shapeYaw = (s16)(sItemGet.baseYaw - sItemGet.turn * (gWolf.frame - GET_TURN_START) / GET_TURN_SPAN);
    if (sItemGet.isFromChest) {
        f32 slide = TpSpeed(GET_CHEST_SLIDE);
        sItemGet.pinnedPos.x -= slide * Math_SinS(sItemGet.baseYaw);
        sItemGet.pinnedPos.z -= slide * Math_CosS(sItemGet.baseYaw);
    }
}

// TP's procCoGetItem: GET_A turns the wolf, GET holds the pose while OoT runs the fanfare and the text.
static void UpdateGetItem(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (!(body->player->stateFlags1 & PLAYER_STATE1_GETTING_ITEM)) {
        EndInteraction(body, true);
        return;
    }
    if (gWolf.anim == sAnims.getStart) {
        TurnToItemGet();
        if (IsAnimDone()) {
            SetLoopAnim(sAnims.getHold, 1.0f, BASE_INTERP);
        }
    } else if (DidFramePass(GET_VOICE_FRAME)) {
        PlayVoice("WL_V_BREATH_SIT");
    }
    PinWolf(body);
}

// TP's procCoTalk: no talk animation, the blended wait turned toward the speaker; the fairy stands in for Midna.
static void StartTalk(WolfBody* body) {
    SwitchModuleProc(&kTalkProc);
    gWolf.speedF = 0.0f;
    gWolf.shapeYaw = body->actor->shape.rot.y;
    SetBlendMoveAnim(body, IDLE_INTERP);
}

static void UpdateTalk(PlayState* play, WolfBody* body, const WolfInput* in) {
    Player* player = body->player;
    if (player->stateFlags1 & PLAYER_STATE1_GETTING_ITEM) {
        StartGetItem(play, body, false);
        return;
    }
    if (!(player->stateFlags1 & PLAYER_STATE1_TALKING)) {
        EndInteraction(body, true);
        return;
    }
    Actor* speaker = player->talkActor;
    if (speaker != NULL && speaker != WOLF_FAIRY_ACTOR(player)) {
        s16 toSpeaker = Math_Vec3f_Yaw(&body->actor->world.pos, &speaker->world.pos);
        AddCalcAngle(&gWolf.shapeYaw, toSpeaker, TALK_TURN_SCALE, TALK_TURN_MAX, TALK_TURN_MIN);
    }
    gWolf.speedF = 0.0f;
    gWolf.moveYaw = gWolf.shapeYaw;
    body->actor->shape.rot.y = gWolf.shapeYaw;
    SetBlendMoveAnim(body, -1.0f);
}

// TP has no wolf door animation: the door swings on Link's timing while the wolf walks through at his pace.
static void UpdateDoor(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (body->player->actionFunc != WOLF_ACTION_KNOB_DOOR) {
        EndInteraction(body, false);
        return;
    }
    gWolf.speedF = ToTpSpeed(Math_Vec3f_DistXZ(&body->actor->prevPos, &body->actor->world.pos));
    gWolf.maxSpeed = NOP_MAX_SPEED;
    gWolf.shapeYaw = body->actor->shape.rot.y;
    gWolf.moveYaw = gWolf.shapeYaw;
    SetBlendMoveAnim(body, -1.0f);
}

static bool CanStartGameDrivenProc(WolfBody* body) {
    return body->player != NULL && !gWolf.ownsPlayer && gWolf.proc == PROC_WOLF_GAME_DRIVEN &&
           !(body->player->stateFlags1 & PLAYER_STATE1_IN_WATER) && LoadInteractAnims();
}

static void StartGameDrivenProc(PlayState* play, WolfBody* body) {
    if (!CanStartGameDrivenProc(body)) {
        return;
    }
    Player* player = body->player;
    if ((player->stateFlags1 & PLAYER_STATE1_GETTING_ITEM) && HasAnim(sAnims.getStart)) {
        Actor* chest = GetOpeningChest(player);
        if (chest == NULL) {
            StartGetItem(play, body, false);
        } else if (HasAnim(sAnims.boxOpen)) {
            StartOpenChest(body, chest);
        }
        return;
    }
    if (player->stateFlags1 & PLAYER_STATE1_TALKING) {
        StartTalk(body);
        return;
    }
    if (player->actionFunc == WOLF_ACTION_KNOB_DOOR) {
        SwitchModuleProc(&kDoorProc);
    }
}

static void UpdateInteractFrame(PlayState* play, WolfBody* body) {
    CarryFlungEnemy(play, body);
    StartGameDrivenProc(play, body);
}

// Assumes the model was posed by a previous draw; maps a point in a joint's space to the world.
static bool GetJointPointWorldPos(Actor* actor, s32 joint, Vec3f* local, Vec3f* out) {
    if (!gWolfModel.hasPose) {
        return false;
    }
    Vec3f model;
    SkinMatrix_Vec3fMtxFMultXYZ(&gWolfModel.boneWorld[joint], local, &model);
    f32 scale = RenderScale() * (EMERGE_MIN_SCALE + (1.0f - EMERGE_MIN_SCALE) * gEmerge);
    f32 sin = Math_SinS(actor->shape.rot.y);
    f32 cos = Math_CosS(actor->shape.rot.y);
    out->x = actor->world.pos.x + (model.x * cos + model.z * sin) * scale;
    out->y = actor->world.pos.y + model.y * scale;
    out->z = actor->world.pos.z + (model.z * cos - model.x * sin) * scale;
    return true;
}

#ifdef S2H_MOD
// Vanilla's held-item draw, skipped with Link's body, is what takes the get-item object's load message in MM.
static bool IsGetItemObjectReady(Player* player) {
    if (player->giObjectLoading && osRecvMesg(&player->giObjectLoadQueue, NULL, OS_MESG_NOBLOCK) != 0) {
        return false;
    }
    player->giObjectLoading = false;
    return true;
}
#else
static bool IsGetItemObjectReady(Player* player) {
    return true;
}
#endif

// TP's mItemPos is the wolf's head top; vanilla's held-item draw is skipped with Link's body.
static void DrawHeldGetItem(WOLF_ACTOR_DRAW_PARAMS) {
    Player* player = (Player*)actor;
    s32 drawIdPlusOne = ABS(WOLF_GET_ITEM_DRAW_ID(player));
    if (!gIsWolf || !gAssetsLoaded || drawIdPlusOne == 0 || !IsGetItemObjectReady(player)) {
        return;
    }
    Vec3f headTopLocal = { 0.0f, HEAD_TOP_LOCAL_Y, 0.0f };
    Vec3f headTop;
    if (GetJointPointWorldPos(actor, HEAD_JOINT, &headTopLocal, &headTop)) {
        Player_DrawGetItemImpl(gPlayState, player, &headTop, drawIdPlusOne);
    }
}

void InitWolfInteract(void) {
    RegisterWolfActionHook(TryInteractAction);
    RegisterWolfPreStepHook(TryBittenAction);
    RegisterWolfFrameHook(UpdateInteractFrame);
    WOLF_REGISTER_ACTOR_DRAW(gApi, ACTOR_PLAYER, DrawHeldGetItem);
}
