#include "wolf_carry.h"
#ifdef S2H_MOD
#include "overlays/actors/ovl_En_Bom/z_en_bom.h"
#include "overlays/actors/ovl_En_Ishi/z_en_ishi.h"
#endif

// daAlinkHIO_wlGrab_c0: pot-sized and item-sized mouth grabs, their reversed put-downs, and the head fling.
static const TpAnm kPotGrabAnm = { 20, 1.5f, 0, 3, 15 };

static const TpAnm kPotReleaseAnm = { 20, -1.3f, 0, 3, 5 };

static const TpAnm kBoneGrabAnm = { 14, 1.0f, 0, 3, 15 };

static const TpAnm kBoneReleaseAnm = { 14, -1.0f, 0, 3, -1 };

static const TpAnm kThrowAnm = { 19, 1.3f, 4, 3, 15 };

#define POT_GRAB_DISTANCE 120.0f

#define BONE_GRAB_DISTANCE 80.0f

#define POT_BITE_FRAME 10.0f

#define BONE_BITE_FRAME 7.0f

#define PUT_DISTANCE_BASE 100.0f

#define THROW_RELEASE_FRAME 10.0f

#define THROW_SPEED_H 40.0f

#define THROW_SPEED_V 15.0f

#define GRAB_THROW_STICK_RATE 0.6f

#define PUT_WALL_BACK_OFF 1.5f

#define FREE_WALL_OFFSET 10.0f

#define MOUTH_JOINT 4

#define UPPER_FIRST_JOINT 3

#define UPPER_LAST_JOINT 6

// daAlinkHIO_wlPush_c0 and procCoPushPullWait/procCoPushMove's wolf branches.
#define PUSH_IDLE_ANM_SPEED 1.0f

#define PUSH_IDLE_INTERP 3.0f

#define PUSH_ANM_SPEED 1.0f

#define PUSH_INTERP 3.0f

#define HEAVY_PUSH_ANM_SPEED 0.75f

#define PUSH_LIGHT_END 24.0f

#define PUSH_COMMIT_FRAME 17.0f

#define PUSH_TURN_RESTART_FRAME 12.0f

#define PUSH_WALL_DISTANCE 50.0f

#define PUSH_ALIGN_TURN_RATE 3

#define PUSH_ALIGN_TURN_MAX 0x800

#define PUSH_ALIGN_TURN_MIN 0x100

#define PUSH_ALIGN_RATE 0.5f

#define PUSH_ALIGN_MAX_STEP 10.0f

#define PUSH_ALIGN_MIN_STEP 1.0f

#define PUSH_ALIGNED_DISTANCE 5.0f

#define PUSH_FACING_LIMIT 0x3000

// OoT's own push: Player_Action_8084B898 feeds every block this force a frame.
#define OOT_PUSH_FORCE 2.0f

#define WAIT_PP_VOICE_FRAME 15.0f

#define PUSH_VOICE_FRAME 2.0f

#define PUSH_START_VOICE_FRAME_A 6.0f

#define PUSH_START_VOICE_FRAME_B 32.0f

#define THROW_VOICE_FRAME 7.0f

typedef struct {
    DynaPolyActor* dyna;
    Vec3f cross;
    f32 normalX;
    f32 normalZ;
    s16 facingYaw;
} PushWall;

typedef struct {
    WolfAnim waitPushPull;
    WolfAnim pushLight;
    WolfAnim pushStart;
    WolfAnim push;
    WolfAnim pickupPot;
    WolfAnim pickupBone;
    WolfAnim pickupThrow;
} CarryAnims;

static CarryAnims sAnims;
static bool sAreAnimsFound;
static Actor* sOffer;
static Actor* sHeld;
static bool sIsBoneType;
static bool sIsBitten;
static bool sIsUpperHeld;
static WolfAnim sUpperAnim;
static f32 sUpperFrame;
static Vec3f sGrabOffset;
static s16 sGrabYaw;
static f32 sPutDistance;
static f32 sBiteFrame;
static f32 sCancelFrame;
static PushWall sWall;
static Vec3f sPushTarget;
static bool sIsAligning;
static bool sIsTurnBlock;
static bool sIsTurnStarting;
static bool sIsAutoPush;
static bool sIsFirstPushCycle;

static void UpdateGrabUp(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateGrabPut(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateGrabThrow(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdatePushPullWait(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdatePushMove(PlayState* play, WolfBody* body, const WolfInput* in);

static const WolfModuleProc kGrabUp = { "wolf_grab_up", UpdateGrabUp, WOLF_PROC_FLAG_GROUNDED };

static const WolfModuleProc kGrabPut = { "wolf_grab_put", UpdateGrabPut, WOLF_PROC_FLAG_GROUNDED };

static const WolfModuleProc kGrabThrow = { "wolf_grab_throw", UpdateGrabThrow, WOLF_PROC_FLAG_GROUNDED };

static const WolfModuleProc kPushPullWait = { "wolf_push_pull_wait", UpdatePushPullWait, WOLF_PROC_FLAG_GROUNDED };

static const WolfModuleProc kPushMove = { "wolf_push_move", UpdatePushMove, WOLF_PROC_FLAG_GROUNDED };

static s16 DegreesToAngle(f32 degrees) {
    return (s16)(degrees * 0x8000 / 180.0f);
}

static bool FindCarryAnims(void) {
    if (sAreAnimsFound) {
        return true;
    }
    sAnims.waitPushPull = FindWolfAnim("wl_waitpp");
    sAnims.pushLight = FindWolfAnim("wl_pushw");
    sAnims.pushStart = FindWolfAnim("wl_pushtswst");
    sAnims.push = FindWolfAnim("wl_pushtsw");
    sAnims.pickupPot = FindWolfAnim("wl_pickupa");
    sAnims.pickupBone = FindWolfAnim("wl_pickupb");
    sAnims.pickupThrow = FindWolfAnim("wl_pickupthrow");
    sAreAnimsFound = sAnims.waitPushPull != WANM_NONE && sAnims.pushLight != WANM_NONE &&
                     sAnims.pushStart != WANM_NONE && sAnims.push != WANM_NONE && sAnims.pickupPot != WANM_NONE &&
                     sAnims.pickupBone != WANM_NONE && sAnims.pickupThrow != WANM_NONE;
    return sAreAnimsFound;
}

static bool IsAButtonHeld(PlayState* play, const WolfInput* in) {
    return !in->blocked && CHECK_BTN_ALL(play->state.input[0].cur.button, BTN_A);
}

static void SetLoopingAnim(WolfAnim anim, f32 rate, f32 end, f32 morph) {
    SetAnim(anim, rate, 0.0f, end, morph);
    gWolf.loop = true;
}

// TP's CARRY_ITEM: small things the wolf bites by the middle (PICKUP_B); the rest is held like a pot (PICKUP_A).
static bool IsBoneType(Actor* actor) {
    switch (actor->id) {
        case ACTOR_EN_BOM:
        case ACTOR_EN_BOM_CHU:
        case ACTOR_EN_INSECT:
        case ACTOR_EN_FISH:
            return true;
        default:
            return false;
    }
}

// TP lets the wolf bite only CARRY_LIGHT actors; the heavy lifts and strength gates stay closed to it.
static bool CanMouthGrab(Actor* actor) {
#ifdef S2H_MOD
    switch (actor->id) {
        case ACTOR_EN_BOM:
            return !((EnBom*)actor)->isPowderKeg;
        case ACTOR_EN_ISHI:
            return ENISHI_GET_SIZE_FLAG(actor) == ISHI_SIZE_SMALL_ROCK;
        case ACTOR_EN_MM:
            return false;
        case ACTOR_EN_BOMBF:
        case ACTOR_EN_KUSA:
        case ACTOR_EN_KUSA2:
        case ACTOR_OBJ_GRASS_CARRY:
            return Player_GetStrength() > PLAYER_STRENGTH_DEKU;
        default:
            return true;
    }
#else
    switch (actor->id) {
        case ACTOR_BG_HEAVY_BLOCK:
        case ACTOR_BG_TOKI_SWD:
            return false;
        case ACTOR_EN_ISHI:
            return (actor->params & 0xF) != 1;
        case ACTOR_EN_BOMBF:
        case ACTOR_EN_KUSA:
            return Player_GetStrength() > PLAYER_STR_NONE;
        default:
            return true;
    }
#endif
}

static bool IsVanillaGrabWall(PlayState* play, Player* player) {
    if (!(player->actor.bgCheckFlags & BGCHECKFLAG_PLAYER_WALL_INTERACT) || player->actor.wallPoly == NULL) {
        return false;
    }
    u32 flags = SurfaceType_GetWallFlags(&play->colCtx, player->actor.wallPoly, player->actor.wallBgId);
    u32 otherUses = WALL_FLAG_LADDER | WALL_FLAG_CLIMBABLE | WALL_FLAG_CRAWLSPACE;
    return (flags & WALL_FLAG_GRABBABLE) && !(flags & otherUses);
}

void ClaimWolfCarryTargets(PlayState* play, Player* player) {
    sOffer = NULL;
    Actor* offer = player->interactRangeActor;
    if (offer != NULL && player->getItemId == GI_NONE && offer->id != ACTOR_BG_TOKI_SWD) {
        player->interactRangeActor = NULL;
        if (CanMouthGrab(offer)) {
            sOffer = offer;
        }
    }
    if (IsVanillaGrabWall(play, player)) {
        player->actor.bgCheckFlags &= ~BGCHECKFLAG_PLAYER_WALL_INTERACT;
    }
}

static bool IsCarryProc(void) {
    return IsModuleProc(&kGrabUp) || IsModuleProc(&kGrabPut) || IsModuleProc(&kGrabThrow);
}

void PoseWolfCarryJoint(u32 bone, WolfJointPose* pose) {
    if (!sIsUpperHeld || bone < UPPER_FIRST_JOINT || bone > UPPER_LAST_JOINT || IsCarryProc()) {
        return;
    }
    SkinnedModel_SampleJoint(&gWolfModel, GetClip(sUpperAnim), sUpperFrame, bone, pose);
}

static void HoldUpperGrabPose(void) {
    sIsUpperHeld = true;
    sUpperAnim = gWolf.anim;
    sUpperFrame = gWolf.end - 0.001f;
}

static bool IsHolding(Player* player) {
    return sHeld != NULL && player->heldActor == sHeld && sHeld->parent == &player->actor && sHeld->update != NULL;
}

static void ForgetHeld(void) {
    sHeld = NULL;
    sIsUpperHeld = false;
    sIsBitten = false;
}

static f32 GetMouthHeight(void) {
    return TpLength(HEAD_HEIGHT);
}

// TP's freeGrabItem: a release behind a wall is pulled back to the wolf's side of it.
static void FreeHeld(PlayState* play, Player* player) {
    Actor* item = sHeld;
    ForgetHeld();
    if (item == NULL) {
        return;
    }
    item->shape.rot.x = 0;
    item->shape.rot.z = 0;
    Vec3f from = { player->actor.world.pos.x, player->actor.world.pos.y + GetMouthHeight(), player->actor.world.pos.z };
    Vec3f cross;
    CollisionPoly* poly;
    s32 bgId;
    if (BgCheck_EntityLineTest1(&play->colCtx, &from, &item->world.pos, &cross, &poly, true, false, false, true,
                                &bgId)) {
        item->world.pos.x = cross.x + COLPOLY_GET_NORMAL(poly->normal.x) * TpLength(FREE_WALL_OFFSET);
        item->world.pos.z = cross.z + COLPOLY_GET_NORMAL(poly->normal.z) * TpLength(FREE_WALL_OFFSET);
    }
    if (player->heldActor == item) {
        player->heldActor = NULL;
    }
    if (player->actor.child == item) {
        player->actor.child = NULL;
    }
    item->parent = NULL;
}

// Mirrors Player_Action_80846050's lift: the actor sees a parent and switches to its carried state.
static void AttachHeld(Player* player, Actor* item) {
    sHeld = item;
    player->heldActor = item;
    player->actor.child = item;
    item->parent = &player->actor;
    item->bgCheckFlags &= 0xFF00;
}

// TP's setGrabItemPos wolf branch: the item hangs from the head joint, a pot by its rim, an item across the jaw.
static void PlaceHeldInMouth(Actor* wolf, Actor* item) {
    MtxF model;
    MtxF local;
    MtxF turn;
    MtxF headLocal;
    MtxF world;
    f32 scale = RenderScale();
    SkinMatrix_SetTranslateRotateYXZScale(&model, scale, scale, scale, wolf->shape.rot.x, wolf->shape.rot.y,
                                          wolf->shape.rot.z, wolf->world.pos.x, wolf->world.pos.y, wolf->world.pos.z);
    if (sIsBoneType) {
        SkinMatrix_SetRotateAxis(&turn, DegreesToAngle(-90.0f), 0.0f, 1.0f, 0.0f);
        SkinMatrix_SetRotateAxis(&local, DegreesToAngle(132.0f), 1.0f, 0.0f, 0.0f);
        SkinMatrix_MtxFMtxFMult(&turn, &local, &local);
        local.xw = item->id == ACTOR_EN_FISH ? 32.0f : 30.0f;
        local.yw = item->id == ACTOR_EN_FISH ? 7.0f : 12.0f;
    } else {
        SkinMatrix_SetRotateAxis(&local, DegreesToAngle(138.0f), 0.0f, 0.0f, 1.0f);
        local.xw = 78.0f;
        local.yw = 42.0f;
    }
    local.zw = 0.0f;
    SkinMatrix_MtxFMtxFMult(&gWolfModel.boneWorld[MOUTH_JOINT], &local, &headLocal);
    SkinMatrix_MtxFMtxFMult(&model, &headLocal, &world);
    item->world.pos.x = world.xw;
    item->world.pos.y = world.yw;
    item->world.pos.z = world.zw;
    Matrix_MtxFToYXZRotS(&world, &item->shape.rot, 0);
}

static void PlaceHeldBeforeBite(Actor* wolf, Actor* item) {
    s16 turn = (s16)(wolf->shape.rot.y - sGrabYaw);
    f32 sin = Math_SinS(turn);
    f32 cos = Math_CosS(turn);
    item->world.pos.x = wolf->world.pos.x + sGrabOffset.x * cos + sGrabOffset.z * sin;
    item->world.pos.y = wolf->world.pos.y + sGrabOffset.y;
    item->world.pos.z = wolf->world.pos.z - sGrabOffset.x * sin + sGrabOffset.z * cos;
}

static void UpdateHeld(PlayState* play, WolfBody* body) {
    if (body->player == NULL || sHeld == NULL) {
        return;
    }
    if (!IsHolding(body->player)) {
        ForgetHeld();
        return;
    }
    if (!gWolf.ownsPlayer || gWolf.proc == PROC_WOLF_DAMAGE) {
        FreeHeld(play, body->player);
        return;
    }
    if (IsModuleProc(&kGrabUp) && !sIsBitten) {
        PlaceHeldBeforeBite(body->actor, sHeld);
    } else if (gWolfModel.hasPose) {
        PlaceHeldInMouth(body->actor, sHeld);
    }
}

static bool StartGrabUp(WolfBody* body, Actor* item) {
    if (item->parent != NULL) {
        return false;
    }
    sIsBoneType = IsBoneType(item);
    const TpAnm* anm = sIsBoneType ? &kBoneGrabAnm : &kPotGrabAnm;
    f32 distance = TpLength(sIsBoneType ? BONE_GRAB_DISTANCE : POT_GRAB_DISTANCE);
    SwitchModuleProc(&kGrabUp);
    SetAnimTp(sIsBoneType ? sAnims.pickupBone : sAnims.pickupPot, anm);
    sBiteFrame = sIsBoneType ? BONE_BITE_FRAME : POT_BITE_FRAME;
    sCancelFrame = anm->cancel;
    sIsBitten = false;
    sIsUpperHeld = false;
    AttachHeld(body->player, item);

    Actor* wolf = body->actor;
    FaceYaw(Math_Vec3f_Yaw(&wolf->world.pos, &item->world.pos));
    sGrabYaw = gWolf.shapeYaw;
    wolf->shape.rot.y = gWolf.shapeYaw;
    wolf->world.pos.x = item->world.pos.x - distance * Math_SinS(gWolf.shapeYaw);
    wolf->world.pos.z = item->world.pos.z - distance * Math_CosS(gWolf.shapeYaw);
    Math_Vec3f_Diff(&item->world.pos, &wolf->world.pos, &sGrabOffset);
    sPutDistance = MAX(0.0f, Math_Vec3f_DistXZ(&item->world.pos, &wolf->world.pos) - TpLength(PUT_DISTANCE_BASE));
    gWolf.speedF = 0.0f;
    return true;
}

static void UpdateGrabUp(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (!IsHolding(body->player)) {
        ForgetHeld();
        NextAction(play, body, in, false);
        return;
    }
    if (DidFramePass(sBiteFrame)) {
        PlayVoice("WL_V_HOLD_MOUTH");
    }
    if (gWolf.frame >= sBiteFrame) {
        sIsBitten = true;
    }
    if (IsAnimDone()) {
        HoldUpperGrabPose();
        NextAction(play, body, in, false);
    } else if (gWolf.frame > sCancelFrame) {
        HoldUpperGrabPose();
        if (!NextAction(play, body, in, true)) {
            sIsUpperHeld = false;
        }
    }
}

// TP plays the pickup backwards to set the item down; OoT keeps pots and rocks throw-only, as Link's put does.
static bool ShouldThrow(WolfBody* body, const WolfInput* in) {
    return (sHeld->flags & ACTOR_FLAG_THROW_ONLY) || in->stickValue > GRAB_THROW_STICK_RATE || body->focus != NULL;
}

static void StartGrabPut(void) {
    const TpAnm* anm = sIsBoneType ? &kBoneReleaseAnm : &kPotReleaseAnm;
    SwitchModuleProc(&kGrabPut);
    SetAnim(sIsBoneType ? sAnims.pickupBone : sAnims.pickupPot, anm->speed, anm->end, anm->end, anm->interp);
    sBiteFrame = sIsBoneType ? BONE_BITE_FRAME : POT_BITE_FRAME;
    sCancelFrame = anm->cancel;
    gWolf.speedF = 0.0f;
}

static void PushBackFromPutWall(PlayState* play, Actor* wolf) {
    Vec3f from = { wolf->world.pos.x, wolf->world.pos.y + GetMouthHeight(), wolf->world.pos.z };
    Vec3f cross;
    CollisionPoly* poly;
    s32 bgId;
    if (!BgCheck_EntityLineTest1(&play->colCtx, &from, &sHeld->world.pos, &cross, &poly, true, false, false, true,
                                 &bgId)) {
        return;
    }
    wolf->world.pos.x -= (sHeld->world.pos.x - cross.x) * PUT_WALL_BACK_OFF;
    wolf->world.pos.z -= (sHeld->world.pos.z - cross.z) * PUT_WALL_BACK_OFF;
}

static void UpdateGrabPut(PlayState* play, WolfBody* body, const WolfInput* in) {
    gWolf.frame = MAX(gWolf.frame, 0.0f);
    bool isHolding = IsHolding(body->player);
    if (gWolf.frame >= sBiteFrame) {
        if (!isHolding) {
            ForgetHeld();
            NextAction(play, body, in, false);
            return;
        }
        PushBackFromPutWall(play, body->actor);
        return;
    }
    if (isHolding) {
        WOLF_ACTOR_SPEED(sHeld) = 0.0f;
        sHeld->velocity.y = 0.0f;
        sHeld->world.pos.x += sPutDistance * Math_SinS(gWolf.shapeYaw);
        sHeld->world.pos.z += sPutDistance * Math_CosS(gWolf.shapeYaw);
        FreeHeld(play, body->player);
    }
    if (gWolf.frame <= 0.0f) {
        NextAction(play, body, in, false);
    } else if (gWolf.frame < sCancelFrame) {
        NextAction(play, body, in, true);
    }
}

static void StartGrabThrow(void) {
    SwitchModuleProc(&kGrabThrow);
    SetAnimTp(sAnims.pickupThrow, &kThrowAnm);
    gWolf.moveYaw = gWolf.shapeYaw;
}

// TP's setGrabItemThrow wolf branch: mWolfThrowSpeedH/V from daAlinkHIO_bomb_c0, the item flies on its own physics.
static void ThrowHeld(PlayState* play, Player* player) {
    if (!IsHolding(player)) {
        ForgetHeld();
        return;
    }
    sHeld->world.rot.y = gWolf.shapeYaw;
    WOLF_ACTOR_SPEED(sHeld) = TpSpeed(THROW_SPEED_H);
    sHeld->velocity.y = TpSpeed(THROW_SPEED_V);
    FreeHeld(play, player);
    Player_PlaySfx(&player->actor, NA_SE_PL_THROW);
}

static void UpdateGrabThrow(PlayState* play, WolfBody* body, const WolfInput* in) {
    ChaseF(&gWolf.speedF, 0.0f, NOP_DECELERATION);
    TurnShapeToLockOn(body);
    gWolf.moveYaw = gWolf.shapeYaw;
    if (DidFramePass(THROW_VOICE_FRAME)) {
        PlayVoice("WL_V_HOLD_THROW");
    }
    if (DidFramePass(THROW_RELEASE_FRAME)) {
        ThrowHeld(play, body->player);
    }
    if (IsAnimDone()) {
        NextAction(play, body, in, false);
    } else if (gWolf.frame > kThrowAnm.cancel) {
        NextAction(play, body, in, true);
    }
}

// MM's light blocks are Obj_Oshihiki types 0 and 3 (ObjOshihiki_StrongEnough); OoT's heavy ones are 2, 3, 6, 7.
static bool IsHeavyBlock(Actor* block) {
    s32 type = block->params & 0xF;
#ifdef S2H_MOD
    return block->id == ACTOR_OBJ_OSHIHIKI && type != 0 && type != 3;
#else
    return block->id == ACTOR_OBJ_OSHIHIKI && (type == 2 || type == 3 || type == 6 || type == 7);
#endif
}

// Walls that turn when pushed: Great Bay Temple's valves in MM, the Forest Temple and Shadow Temple walls in OoT.
static bool IsTurnBlock(Actor* block) {
#ifdef S2H_MOD
    return block->id == ACTOR_BG_DBLUE_MOVEBG;
#else
    return block->id == ACTOR_BG_MORI_KAITENKABE || block->id == ACTOR_BG_HAKA_GATE;
#endif
}

// Blocks that slide on their own once shoved: MM's ice-sliding and frozen-enemy blocks, OoT's Ice Cavern block.
static bool IsSlidingBlock(Actor* block) {
#ifdef S2H_MOD
    return block->id == ACTOR_OBJ_SKATEBLOCK || block->id == ACTOR_OBJ_ICEBLOCK;
#else
    return block->id == ACTOR_BG_GND_ICEBLOCK;
#endif
}

// TP's RFLG0_UNK_8 front-wall test: a movable, grabbable dynapoly face straight ahead of the wolf.
static bool FindPushWall(PlayState* play, WolfBody* body, PushWall* out) {
    Actor* wolf = body->actor;
    f32 reach = TpLength(PUSH_WALL_DISTANCE) * 2.0f;
    Vec3f from = { wolf->world.pos.x, wolf->world.pos.y + TpLength(BODY_HEIGHT * BODY_CENTER), wolf->world.pos.z };
    Vec3f to = { from.x + Math_SinS(gWolf.shapeYaw) * reach, from.y, from.z + Math_CosS(gWolf.shapeYaw) * reach };
    CollisionPoly* poly;
    s32 bgId;
    if (!BgCheck_EntityLineTest1(&play->colCtx, &from, &to, &out->cross, &poly, true, false, false, true, &bgId) ||
        bgId == BGCHECK_SCENE) {
        return false;
    }
    out->dyna = DynaPoly_GetActor(&play->colCtx, bgId);
    if (out->dyna == NULL || !(SurfaceType_GetWallFlags(&play->colCtx, poly, bgId) & WALL_FLAG_GRABBABLE)) {
        return false;
    }
    out->normalX = COLPOLY_GET_NORMAL(poly->normal.x);
    out->normalZ = COLPOLY_GET_NORMAL(poly->normal.z);
    out->facingYaw = Math_Atan2S(-out->normalZ, -out->normalX);
    return AngleDistance(gWolf.shapeYaw, out->facingYaw) < PUSH_FACING_LIMIT;
}

static void SetPushTarget(Actor* wolf) {
    f32 distance = TpLength(PUSH_WALL_DISTANCE);
    sPushTarget.x = sWall.cross.x + sWall.normalX * distance;
    sPushTarget.y = wolf->world.pos.y;
    sPushTarget.z = sWall.cross.z + sWall.normalZ * distance;
}

static void EndPushPull(PlayState* play, WolfBody* body, const WolfInput* in) {
    body->player->stateFlags2 &= ~PLAYER_STATE2_MOVING_DYNAPOLY;
    NextAction(play, body, in, false);
}

static void StartPushPullWait(WolfBody* body, bool isAligning) {
    SwitchModuleProc(&kPushPullWait);
    SetLoopingAnim(sAnims.waitPushPull, PUSH_IDLE_ANM_SPEED, -1.0f, PUSH_IDLE_INTERP);
    gWolf.speedF = 0.0f;
    sIsAligning = isAligning;
    if (isAligning) {
        SetPushTarget(body->actor);
    }
}

static void StartPushMove(Actor* block) {
    SwitchModuleProc(&kPushMove);
    sIsTurnBlock = IsTurnBlock(block);
    sIsAutoPush = IsSlidingBlock(block);
    if (sIsTurnBlock) {
        SetAnim(sAnims.pushStart, 1.0f, 0.0f, -1.0f, 3.0f);
    } else {
        f32 rate = IsHeavyBlock(block) ? HEAVY_PUSH_ANM_SPEED : PUSH_ANM_SPEED;
        SetLoopingAnim(sAnims.pushLight, rate, PUSH_LIGHT_END, PUSH_INTERP);
    }
    sIsFirstPushCycle = true;
    sIsTurnStarting = sIsTurnBlock;
    gWolf.speedF = 0.0f;
}

static void ApplyPushForce(WolfBody* body) {
    body->player->stateFlags2 |= PLAYER_STATE2_MOVING_DYNAPOLY;
    func_8002DFA4(sWall.dyna, OOT_PUSH_FORCE, gWolf.shapeYaw);
}

static void FollowPushedWall(Actor* wolf) {
    SetPushTarget(wolf);
    wolf->world.pos.x = sPushTarget.x;
    wolf->world.pos.z = sPushTarget.z;
}

static void AlignToWall(Actor* wolf) {
    AddCalcAngle(&gWolf.shapeYaw, sWall.facingYaw, PUSH_ALIGN_TURN_RATE, PUSH_ALIGN_TURN_MAX, PUSH_ALIGN_TURN_MIN);
    gWolf.moveYaw = gWolf.shapeYaw;
    AddCalcF(&wolf->world.pos.x, sPushTarget.x, PUSH_ALIGN_RATE, TpLength(PUSH_ALIGN_MAX_STEP),
             TpLength(PUSH_ALIGN_MIN_STEP));
    AddCalcF(&wolf->world.pos.z, sPushTarget.z, PUSH_ALIGN_RATE, TpLength(PUSH_ALIGN_MAX_STEP),
             TpLength(PUSH_ALIGN_MIN_STEP));
    f32 remaining = fabsf(wolf->world.pos.x - sPushTarget.x) + fabsf(wolf->world.pos.z - sPushTarget.z);
    if (gWolf.shapeYaw == sWall.facingYaw && remaining < TpLength(PUSH_ALIGNED_DISTANCE)) {
        wolf->world.pos.x = sPushTarget.x;
        wolf->world.pos.z = sPushTarget.z;
        sIsAligning = false;
    }
}

static void UpdatePushPullWait(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (DidFramePass(WAIT_PP_VOICE_FRAME)) {
        PlayVoice("WL_V_BREATH_WAIT");
    }
    if (!IsAButtonHeld(play, in) || !FindPushWall(play, body, &sWall)) {
        EndPushPull(play, body, in);
        return;
    }
    if (sIsAligning) {
        AlignToWall(body->actor);
        return;
    }
    if (IsInputOn(in) && GetCutDirection(in) == DIR_FORWARD) {
        StartPushMove(&sWall.dyna->actor);
    }
}

static void StartTurnPushLoop(void) {
    SetLoopingAnim(sAnims.push, 1.0f, -1.0f, 3.0f);
}

// TP's procCoPushMove loop start: keep shoving while A and the stick hold, or settle back into the ready stance.
static bool ContinuePushCycle(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (!IsAButtonHeld(play, in)) {
        EndPushPull(play, body, in);
        return false;
    }
    if (!IsInputOn(in) || GetCutDirection(in) != DIR_FORWARD) {
        body->player->stateFlags2 &= ~PLAYER_STATE2_MOVING_DYNAPOLY;
        StartPushPullWait(body, false);
        return false;
    }
    ApplyPushForce(body);
    if (!sIsTurnBlock) {
        return true;
    }
    if (!sIsTurnStarting) {
        sIsTurnStarting = true;
        SetAnim(sAnims.pushStart, 1.0f, PUSH_TURN_RESTART_FRAME, -1.0f, 3.0f);
    } else if (IsAnimDone()) {
        StartTurnPushLoop();
    }
    return true;
}

static bool UpdateManualPush(PlayState* play, WolfBody* body, const WolfInput* in) {
    bool isCycleStart = DidFramePass(0.0f) || sIsFirstPushCycle || sIsTurnStarting;
    if (!isCycleStart) {
        ApplyPushForce(body);
        return true;
    }
    if (!(body->player->stateFlags2 & PLAYER_STATE2_MOVING_DYNAPOLY)) {
        return ContinuePushCycle(play, body, in);
    }
    sIsFirstPushCycle = false;
    if (sIsTurnStarting) {
        sIsTurnStarting = false;
        StartTurnPushLoop();
    }
    ApplyPushForce(body);
    return true;
}

static void PlayPushVoice(void) {
    bool isStartAnim = gWolf.anim == sAnims.pushStart;
    bool isVoiceFrame = isStartAnim ? DidFramePass(PUSH_START_VOICE_FRAME_A) || DidFramePass(PUSH_START_VOICE_FRAME_B)
                                    : gWolf.anim == sAnims.pushLight && DidFramePass(PUSH_VOICE_FRAME);
    if (isVoiceFrame) {
        PlayVoice("WL_V_PUSH_ROCK");
    }
}

static void UpdatePushMove(PlayState* play, WolfBody* body, const WolfInput* in) {
    PlayPushVoice();
    if (sIsAutoPush) {
        if (!sIsFirstPushCycle && DidFramePass(0.0f)) {
            EndPushPull(play, body, in);
            return;
        }
        sIsFirstPushCycle = false;
        if (gWolf.frame >= PUSH_COMMIT_FRAME) {
            ApplyPushForce(body);
        }
    } else if (!UpdateManualPush(play, body, in)) {
        return;
    }
    if (!FindPushWall(play, body, &sWall)) {
        EndPushPull(play, body, in);
        return;
    }
    FollowPushedWall(body->actor);
}

static bool TryCarryAction(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (body->player == NULL || !IsOnGround(body) || !FindCarryAnims()) {
        return false;
    }
    if (IsHolding(body->player)) {
        if (!in->aPress && !in->bPress) {
            return false;
        }
        if (ShouldThrow(body, in)) {
            StartGrabThrow();
        } else {
            StartGrabPut();
        }
        return true;
    }
    if (in->aPress && sOffer != NULL && IsLiveActor(play, sOffer) && StartGrabUp(body, sOffer)) {
        sOffer = NULL;
        return true;
    }
    if (IsAButtonHeld(play, in) && FindPushWall(play, body, &sWall)) {
        StartPushPullWait(body, true);
        return true;
    }
    return false;
}

// Outside the wolf no proc runs: an item still in the mouth when the form ends is let go where it hangs.
static void ReleaseAfterForm(WOLF_PLAYER_UPDATE_PARAMS) {
    if (sHeld == NULL || gIsWolf || gPlayState == NULL) {
        return;
    }
    Player* player = GET_PLAYER(gPlayState);
    if (IsHolding(player)) {
        FreeHeld(gPlayState, player);
        return;
    }
    ForgetHeld();
}

static void ForgetCarry(WOLF_SCENE_INIT_PARAMS) {
    ForgetHeld();
    sOffer = NULL;
}

void InitWolfCarry(void) {
    RegisterWolfActionHook(TryCarryAction);
    RegisterWolfFrameHook(UpdateHeld);
    SOH_REGISTER_HOOK(gApi, OnPlayerUpdate, ReleaseAfterForm);
    SOH_REGISTER_HOOK(gApi, OnSceneInit, ForgetCarry);
}
