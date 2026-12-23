// TP's wolf postures and abilities (d_a_alink_wolf.inc): idle fidgets, tired idle, sit, crawl, howl, dig.
#include "wolf_internal.h"
#include "wolf_skills.h"
#include "overlays/actors/ovl_Door_Ana/z_door_ana.h"
#include "overlays/actors/ovl_En_Tk/z_en_tk.h"
#include "overlays/actors/ovl_Obj_Makekinsuta/z_obj_makekinsuta.h"

#define SERVICE_WAIT_BASE_TIME 300.0f

#define SERVICE_WAIT_RANDOM_TIME 150.0f

#define SERVICE_IDLE_MIN_TIME 150.0f

#define YAWN_FRAME 25.0f

#define BASE_INTERP 3.0f

#define SIT_GET_UP_INTERP 2.0f

#define SITTING_IDLE_ANM_SPEED 0.8f

#define STAND_UP_INTERP 3.0f

#define TIRED_HEALTH 16

#define PRONE_TURN_RATE 5

#define PRONE_TURN_MAX 500

#define PRONE_TURN_MIN 50

#define PRONE_MOVE_INTERP 5.0f

#define HOLE_MIN_ANM_SPEED 0.5f

#define HOLE_MAX_ANM_SPEED 2.0f

#define PRONE_HALF_CYCLE 15.0f

#define LIE_VOICE_INTERVAL 30.0f

#define LIE_SNAP_DISTANCE 90.0f

#define WOLF_ROOF_HEIGHT 115.0f

#define CRAWL_MOUTH_TOLERANCE 8.0f

#define CRAWL_FACING_LIMIT 0x3000

#define CRAWL_WALL_RADIUS 10.0f

#define CRAWL_MOUTH_DEPTH 5.0f

#define HOWL_LOOP_START 38.0f

#define HOWL_LOOP_END 56.0f

#define HOWL_SUCCESS_LOOP_START 27.0f
#define HOWL_CAMERA_PULL_BACK 1.6f
#define HOWL_CAMERA_DROP 14.0f

#define DIG_DISTANCE 50.0f

#define DIG_SNAP_RANGE 80.0f

#define DIG_SOIL_RADIUS 100.0f

#define DIG_GROTTO_RADIUS 120.0f

#define DIG_TREASURE_CHANCE 15.0f

#define DIG_FAIRY_CHANCE 1.0f

#define DIG_TREASURE_HEIGHT 10.0f

#define DIG_RELEASE_FRAME 51.0f

#define DIG_EFFECT_START 11.0f

#define DIG_EFFECT_END 41.0f

#define DIG_FIDGET_START 29.0f

#define DIG_FIDGET_END 59.0f

#define DIG_INTO_GROTTO_FRAME 25.0f

#define GROTTO_HIDDEN_MASK 0x300

#define GROTTO_BOMBABLE 0x200

#define SFX_SAND 1

#define SFX_WATER_SHALLOW 4

#define SFX_WATER_DEEP 5

#define SFX_TALL_GRASS 6

#define SFX_GRASS 8

#define SFX_ICE 12

#ifdef S2H_MOD
#define SFX_SNOW SURFACE_MATERIAL_SNOW
#endif

#define OCARINA_NOTE_BUTTONS (BTN_A | BTN_CUP | BTN_CDOWN | BTN_CLEFT | BTN_CRIGHT)

typedef enum {
    POSE_SIT,
    POSE_WAIT_SIT,
    POSE_LIE,
    POSE_LIE_WALK,
    POSE_WAIT_TIRED,
    POSE_WAIT_TO_TIRED,
    POSE_SERVICE_A,
    POSE_WAIT_A_TO_S,
    POSE_SERVICE_D,
    POSE_HOWL_SIT,
    POSE_HOWL_SUCCESS,
    POSE_HOWL_END,
    POSE_DIG,
    POSE_DIG_IN,
    POSE_COUNT,
} PostureAnim;

typedef enum {
    SERVICE_LIE_DOWN,
    SERVICE_FIDGET,
    SERVICE_AFTER_HOWL,
} ServiceWaitStart;

typedef enum {
    DIG_FIDGET,
    DIG_SOIL,
    DIG_GROTTO,
} DigKind;

typedef enum {
    GROUND_SOIL,
    GROUND_GRASS,
    GROUND_WATER,
    GROUND_SAND,
    GROUND_SNOW,
} GroundKind;

typedef struct {
    PostureAnim anim;
    const char* voice;
    f32 frames[3];
    s32 frameCount;
} AnimVoice;

typedef struct {
    Color_RGBA8 prim;
    Color_RGBA8 env;
} DigDustColor;

// daAlinkHIO_wlLie_c0, wlHowl_c0 and wlChain_c0.
static const TpAnm kSittingAnm = { 14, 1.5f, 0, 3, 10 };

static const TpAnm kProneStartAnm = { 11, 1.5f, 3, 3, 8 };

static const TpAnm kSittingHowlAnm = { 71, 1.0f, 0, 3, 72 };

static const TpAnm kDigFallAnm = { 47, 1.0f, 0, 0, 48 };

static const char* const kPostureClips[POSE_COUNT] = {
    [POSE_SIT] = "wl_sit",          [POSE_WAIT_SIT] = "wl_waitsit",      [POSE_LIE] = "wl_lie",
    [POSE_LIE_WALK] = "wl_lief",    [POSE_WAIT_TIRED] = "wl_waitd",      [POSE_WAIT_TO_TIRED] = "wl_waitatod",
    [POSE_SERVICE_A] = "wl_swaita", [POSE_WAIT_A_TO_S] = "wl_waitatosd", [POSE_SERVICE_D] = "wl_swaitd",
    [POSE_HOWL_SIT] = "wl_howlb",   [POSE_HOWL_SUCCESS] = "wl_howlc",    [POSE_HOWL_END] = "wl_howled",
    [POSE_DIG] = "wl_dig",          [POSE_DIG_IN] = "wl_digin",
};

// m_wlAnmDataTable's voice index and frames for the clips this module plays.
static const AnimVoice kAnimVoices[] = {
    { POSE_SIT, "WL_V_BREATH_SIT", { 7 }, 1 },
    { POSE_WAIT_SIT, "WL_V_BREATH_SIT", { 1 }, 1 },
    { POSE_WAIT_TIRED, "WL_V_BREATH_TIRED", { 10, 30, 50 }, 3 },
    { POSE_WAIT_TO_TIRED, "WL_V_BREATH_TIRED", { 6 }, 1 },
    { POSE_WAIT_A_TO_S, "WL_V_BREATH_WAIT", { 15 }, 1 },
    { POSE_SERVICE_D, "WL_V_BREATH_WAIT", { 15, 45 }, 2 },
    { POSE_HOWL_END, "WL_V_BREATH_WAIT", { 30 }, 1 },
    { POSE_DIG, "WL_V_NOSE", { 65 }, 1 },
};

static const DigDustColor kDigDustColors[] = {
    [GROUND_SOIL] = { { 170, 130, 90, 255 }, { 100, 60, 20, 255 } },
    [GROUND_GRASS] = { { 120, 170, 70, 255 }, { 60, 90, 30, 255 } },
    [GROUND_WATER] = { { 255, 255, 255, 255 }, { 150, 200, 255, 255 } },
    [GROUND_SAND] = { { 200, 180, 130, 255 }, { 130, 110, 70, 255 } },
    [GROUND_SNOW] = { { 255, 255, 255, 255 }, { 200, 210, 230, 255 } },
};

#ifdef S2H_MOD
#define ELEGY_SHELL_FRAME 10
#define ELEGY_END_FRAME 90
#define TIME_RESET_CUTSCENE_INDEX 0xFFF7

void func_80848640(PlayState* play, Player* player);
s32 Player_TryCsAction(PlayState* play, Player* player, PlayerCsAction csAction);
#else
static const s16 kWarpSongEntrances[] = {
    ENTR_SACRED_FOREST_MEADOW_WARP_PAD,
    ENTR_DEATH_MOUNTAIN_CRATER_WARP_PAD,
    ENTR_LAKE_HYLIA_WARP_PAD,
    ENTR_DESERT_COLOSSUS_WARP_PAD,
    ENTR_GRAVEYARD_WARP_PAD,
    ENTR_TEMPLE_OF_TIME_WARP_PAD,
};
#endif

void Player_StartTalking(PlayState* play, Actor* actor);
void DoorAna_WaitOpen(DoorAna* this, PlayState* play);

static void UpdateServiceWait(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateTiredWait(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateSit(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateLieStart(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateLieMove(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateHowl(PlayState* play, WolfBody* body, const WolfInput* in);
static void UpdateDig(PlayState* play, WolfBody* body, const WolfInput* in);

static const WolfModuleProc kServiceWaitProc = { "service_wait", UpdateServiceWait,
                                                 WOLF_PROC_FLAG_GROUNDED | WOLF_PROC_FLAG_FREE };
static const WolfModuleProc kTiredWaitProc = { "tired_wait", UpdateTiredWait,
                                               WOLF_PROC_FLAG_GROUNDED | WOLF_PROC_FLAG_FREE };
static const WolfModuleProc kSitProc = { "sit", UpdateSit, WOLF_PROC_FLAG_GROUNDED | WOLF_PROC_FLAG_FREE };
static const WolfModuleProc kLieStartProc = { "lie_start", UpdateLieStart, WOLF_PROC_FLAG_GROUNDED };
static const WolfModuleProc kLieMoveProc = { "lie_move", UpdateLieMove, WOLF_PROC_FLAG_GROUNDED };
static const WolfModuleProc kHowlProc = { "howl", UpdateHowl, WOLF_PROC_FLAG_GROUNDED };
static const WolfModuleProc kDigProc = { "dig", UpdateDig, WOLF_PROC_FLAG_GROUNDED };

static WolfAnim sAnims[POSE_COUNT];
static bool sHasAnims;

static f32 sWaitIdleTime;
static bool sIsWaitIdleTimed;
static f32 sServiceTime;
static ServiceWaitStart sServiceStart;
static bool sIsSittingFidget;
static bool sIsGettingUp;
static bool sIsReversing;
static bool sStandsAfterReverse;

static bool sIsInTunnel;
static Vec3f sTunnelMouth;
static s16 sTunnelYaw;
static s32 sForcedCrawlSteps;
static f32 sLieVoiceTime;
static bool sHasCrawlFlag;

static bool sHasOcarinaStarted;
static bool sIsHowlNoteHeld;
static bool sHasSongPlayed;
static bool sHasOcarinaEnded;
static bool sHasOcarinaFlag;
#ifdef S2H_MOD
static s32 sElegyFrames;
#endif

static DigKind sDigKind;
static Actor* sDigActor;
static Vec3f sDigPoint;
static bool sHasUnearthed;
static bool sHasDigSound;
static bool sIsDiggingIn;

static bool HasAnims(void) {
    if (sHasAnims || !gAssetsLoaded) {
        return sHasAnims;
    }
    for (s32 i = 0; i < POSE_COUNT; i++) {
        sAnims[i] = FindWolfAnim(kPostureClips[i]);
        if (sAnims[i] == WANM_NONE) {
            return false;
        }
    }
    sHasAnims = true;
    return true;
}

static bool IsPose(PostureAnim pose) {
    return gWolf.anim == sAnims[pose];
}

static void SetPose(PostureAnim pose, f32 rate, f32 start, f32 end, f32 morph) {
    sIsReversing = false;
    SetAnim(sAnims[pose], rate, start, end, morph);
}

static void SetPoseTp(PostureAnim pose, const TpAnm* params) {
    SetPose(pose, params->speed, params->start, params->end, params->interp);
}

// TP's setSingleAnimeWolfBase: the whole clip at speed 1, morph 3.
static void SetPoseBase(PostureAnim pose) {
    SetPose(pose, 1.0f, 0.0f, -1.0f, BASE_INTERP);
}

// A looping bck plays as a double animation of itself, which is the only looping mode the anim core has.
static void SetLoopPose(PostureAnim pose, f32 rate, f32 morph) {
    sIsReversing = false;
    SetDoubleAnim(0.0f, rate, rate, sAnims[pose], sAnims[pose], morph);
    gWolf.frame = 0.0f;
    gWolf.prevFrame = 0.0f;
}

// TP's speed -1: the anim core only runs clips forward, so a reversed clip is stepped here from its last frame.
static void SetReversedPose(PostureAnim pose, f32 morph) {
    f32 last = GetClip(sAnims[pose])->frameCount - 1.0f;
    SetAnim(sAnims[pose], 0.0f, last, last, morph);
    sIsReversing = true;
}

static bool StepReversedPose(void) {
    gWolf.frame = MAX(0.0f, gWolf.frame - TpTicks());
    gWolf.prevFrame = gWolf.frame;
    return gWolf.frame <= 0.0f;
}

// TP's checkNextActionWolfFromLie: whatever comes next morphs in over daAlinkHIO_wlLie_c0's stand-up time.
static bool NextActionFromLie(PlayState* play, WolfBody* body, const WolfInput* in) {
    const WolfModuleProc* previous = gWolf.moduleProc;
    bool hasNext = NextAction(play, body, in, false);
    bool hasLeft = gWolf.proc != PROC_WOLF_MODULE || gWolf.moduleProc != previous;
    if (hasLeft && gWolf.morphWeight >= 1.0f) {
        gWolf.morphStep = 1.0f / STAND_UP_INTERP;
    }
    return hasNext;
}

static bool IsEventRunning(PlayState* play) {
    return play->csCtx.state != CS_STATE_IDLE || play->msgCtx.msgMode != MSGMODE_NONE;
}

static bool IsFreeToAct(WolfBody* body, const WolfInput* in) {
    return body->player != NULL && !in->blocked && IsOnGround(body) &&
           (IsFreeProc(gWolf.proc) || IsModuleProc(&kServiceWaitProc));
}

static void StartServiceWait(ServiceWaitStart start) {
    SwitchModuleProc(&kServiceWaitProc);
    sServiceStart = start;
    sIsSittingFidget = false;
    sIsGettingUp = false;
    sStandsAfterReverse = false;
    if (start == SERVICE_AFTER_HOWL) {
        SetLoopPose(POSE_SERVICE_D, 1.0f, BASE_INTERP);
    } else if (start == SERVICE_FIDGET && Rand_ZeroOne() < 0.5f) {
        SetPoseBase(POSE_SERVICE_A);
    } else if (start == SERVICE_FIDGET) {
        SetPose(POSE_SIT, 1.0f, kSittingAnm.start, kSittingAnm.end, kSittingAnm.interp);
        sIsSittingFidget = true;
    } else {
        SetPoseBase(POSE_WAIT_A_TO_S);
    }
    sServiceTime = Rand_ZeroFloat(SERVICE_WAIT_RANDOM_TIME) + SERVICE_IDLE_MIN_TIME;
    gWolf.speedF = 0.0f;
    gWolf.moveYaw = gWolf.shapeYaw;
}

// The checkAnmEnd branch of procWolfServiceWait.
static void FinishServicePose(void) {
    if (IsPose(POSE_SERVICE_A)) {
        SetPoseBase(POSE_WAIT_A_TO_S);
        sIsSittingFidget = false;
    } else if (sIsSittingFidget) {
        SetLoopPose(POSE_WAIT_SIT, SITTING_IDLE_ANM_SPEED, BASE_INTERP);
    } else if (!sIsGettingUp) {
        SetLoopPose(POSE_SERVICE_D, 1.0f, BASE_INTERP);
    } else {
        StartServiceWait(SERVICE_FIDGET);
    }
}

static void CountServiceIdle(void) {
    if (IsPose(POSE_WAIT_SIT)) {
        sServiceTime -= TpTicks();
        if (sServiceTime <= 0.0f) {
            SetReversedPose(POSE_SIT, SIT_GET_UP_INTERP);
            sStandsAfterReverse = true;
            sIsSittingFidget = false;
        }
    } else if (IsPose(POSE_SERVICE_A) && DidFramePass(YAWN_FRAME)) {
        PlayVoice("WL_V_YAWN");
    } else if (IsPose(POSE_SERVICE_D) && sServiceStart != SERVICE_AFTER_HOWL) {
        sServiceTime -= TpTicks();
        if (sServiceTime <= 0.0f) {
            SetReversedPose(POSE_WAIT_A_TO_S, BASE_INTERP);
            sIsGettingUp = true;
        }
    }
}

// TP's procWolfServiceWait: lie down, doze, get up, then yawn or sit a while, and lie down again.
static void UpdateServiceWait(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (NextAction(play, body, in, true)) {
        return;
    }
    bool isInterrupted = sServiceStart != SERVICE_AFTER_HOWL && IsEventRunning(play);
    if (isInterrupted || gWolf.shapeYaw != gWolf.prevShapeYaw) {
        NextAction(play, body, in, false);
        return;
    }
    if (sIsReversing) {
        if (!StepReversedPose()) {
            return;
        }
        sIsReversing = false;
        if (sStandsAfterReverse) {
            NextAction(play, body, in, false);
        } else {
            FinishServicePose();
        }
        return;
    }
    if (IsAnimDone()) {
        FinishServicePose();
        return;
    }
    CountServiceIdle();
}

// TP's checkServiceWaitMode, short of what OoT has no counterpart for (wind, boss rooms, sinking).
static bool CanFidget(PlayState* play, WolfBody* body) {
    if (IsEventRunning(play)) {
        return false;
    }
    return body->player == NULL || gWolf.ownsPlayer;
}

// procWolfWait's countdown: initServiceWaitTime's 300-449 frames, quartered for the wolf.
static void CountWaitIdle(PlayState* play, WolfBody* body) {
    if (gWolf.proc != PROC_WOLF_WAIT) {
        sIsWaitIdleTimed = false;
        return;
    }
    if (!sIsWaitIdleTimed || !CanFidget(play, body)) {
        sWaitIdleTime = (f32)((s32)(Rand_ZeroFloat(SERVICE_WAIT_RANDOM_TIME) + SERVICE_WAIT_BASE_TIME) >> 2);
        sIsWaitIdleTimed = true;
        return;
    }
    sWaitIdleTime -= TpTicks();
    if (sWaitIdleTime <= 0.0f) {
        sIsWaitIdleTimed = false;
        StartServiceWait(SERVICE_LIE_DOWN);
    }
}

// TP's checkRestHPAnime: one heart left, nothing targeted, standing still and not turning.
static bool IsTired(WolfBody* body, const WolfInput* in) {
    return body->player != NULL && WOLF_HEALTH <= TIRED_HEALTH && body->focus == NULL && !IsInputOn(in) &&
           IsStopped() && !in->aPress && !in->bPress && !in->bHeld && gWolf.shapeYaw == gWolf.prevShapeYaw;
}

static bool TryTiredWait(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (IsModuleProc(&kTiredWaitProc)) {
        return IsTired(body, in);
    }
    if (!IsFreeToAct(body, in) || !IsTired(body, in)) {
        return false;
    }
    SwitchModuleProc(&kTiredWaitProc);
    gWolf.speedF = 0.0f;
    SetPoseBase(POSE_WAIT_TO_TIRED);
    return true;
}

static void UpdateTiredWait(PlayState* play, WolfBody* body, const WolfInput* in) {
    NextAction(play, body, in, false);
    if (IsModuleProc(&kTiredWaitProc) && IsPose(POSE_WAIT_TO_TIRED) && IsAnimDone()) {
        SetLoopPose(POSE_WAIT_TIRED, 1.0f, BASE_INTERP);
    }
}

// TP's spActionButton: the wolf sits while R is held, the button OoT gives the shield Link cannot carry here.
static bool IsSitHeld(PlayState* play, WolfBody* body) {
    return body->player != NULL && CHECK_BTN_ALL(play->state.input[0].cur.button, BTN_R);
}

static bool TrySit(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (IsModuleProc(&kSitProc)) {
        return IsSitHeld(play, body);
    }
    if (!IsFreeToAct(body, in) || !IsSitHeld(play, body) || !IsStopped() || IsInputOn(in) || body->focus != NULL) {
        return false;
    }
    SwitchModuleProc(&kSitProc);
    if (IsPose(POSE_WAIT_SIT)) {
        return true;
    }
    SetPoseTp(POSE_SIT, &kSittingAnm);
    gWolf.moveYaw = gWolf.shapeYaw;
    return true;
}

static void UpdateSit(PlayState* play, WolfBody* body, const WolfInput* in) {
    ChaseF(&gWolf.speedF, 0.0f, IsDashMode() ? DASH_DECELERATION : NOP_DECELERATION);
    if (!IsSitHeld(play, body) || in->blocked) {
        NextActionFromLie(play, body, in);
        return;
    }
    if (IsPose(POSE_SIT) && IsAnimDone()) {
        SetLoopPose(POSE_WAIT_SIT, SITTING_IDLE_ANM_SPEED, BASE_INTERP);
    }
}

static Vec3f GetWolfOffset(WolfBody* body, f32 x, f32 y, f32 z) {
    f32 scale = RenderScale();
    f32 sin = Math_SinS(gWolf.shapeYaw);
    f32 cos = Math_CosS(gWolf.shapeYaw);
    Vec3f pos = body->actor->world.pos;
    pos.x += (x * cos + z * sin) * scale;
    pos.y += y * scale;
    pos.z += (z * cos - x * sin) * scale;
    return pos;
}

// TP's checkNotCrawlStand: a roof within the wolf's height above the point, or 35 to either side of it.
static bool HasLowRoof(PlayState* play, WolfBody* body, f32 y, f32 z) {
    static const f32 sides[] = { 0.0f, 35.0f, -35.0f };
    for (s32 i = 0; i < ARRAY_COUNT(sides); i++) {
        Vec3f point = GetWolfOffset(body, sides[i], y, z);
        f32 roofY;
        CollisionPoly* poly;
        s32 bgId;
        if (BgCheck_EntityCheckCeiling(&play->colCtx, &roofY, &point, TpLength(WOLF_ROOF_HEIGHT - y), &poly, &bgId,
                                       body->actor)) {
            return true;
        }
    }
    return false;
}

// l_wolfLieStandUpOffset, l_wolfLieFrontUpOffset and l_wolfLieBackUpOffset.
static bool CanStandUp(PlayState* play, WolfBody* body) {
    return !HasLowRoof(play, body, 80.0f, -70.0f) && !HasLowRoof(play, body, 75.0f, 100.0f) &&
           !HasLowRoof(play, body, 75.0f, -70.0f);
}

static bool IsCrawlspaceWall(PlayState* play, Actor* actor) {
    if (!(actor->bgCheckFlags & (BGCHECKFLAG_WALL | BGCHECKFLAG_PLAYER_WALL_INTERACT)) || actor->wallPoly == NULL) {
        return false;
    }
    return (SurfaceType_GetWallFlags(&play->colCtx, actor->wallPoly, actor->wallBgId) & WALL_FLAG_CRAWLSPACE) != 0;
}

static Vec3f GetWallCenter(PlayState* play, Actor* actor) {
    Vec3f vertices[3];
    CollisionPoly_GetVerticesByBgId(actor->wallPoly, actor->wallBgId, &play->colCtx, vertices);
    Vec3f low = vertices[0];
    Vec3f high = vertices[0];
    for (s32 i = 1; i < 3; i++) {
        low.x = MIN(low.x, vertices[i].x);
        low.z = MIN(low.z, vertices[i].z);
        high.x = MAX(high.x, vertices[i].x);
        high.z = MAX(high.z, vertices[i].z);
    }
    Vec3f center = { (low.x + high.x) * 0.5f, actor->world.pos.y, (low.z + high.z) * 0.5f };
    return center;
}

// Player_TryEnteringCrawlspace's test: facing a crawlspace wall and lined up with the middle of its hole.
static bool FindCrawlspaceMouth(PlayState* play, WolfBody* body, Vec3f* mouth) {
    Actor* actor = body->actor;
    if (!IsCrawlspaceWall(play, actor) ||
        AngleDistance(gWolf.shapeYaw, (s16)(actor->wallYaw + 0x8000)) >= CRAWL_FACING_LIMIT) {
        return false;
    }
    *mouth = GetWallCenter(play, actor);
    f32 normalX = COLPOLY_GET_NORMAL(actor->wallPoly->normal.x);
    f32 normalZ = COLPOLY_GET_NORMAL(actor->wallPoly->normal.z);
    f32 side = (actor->world.pos.x - mouth->x) * normalZ - (actor->world.pos.z - mouth->z) * normalX;
    return fabsf(side) < CRAWL_MOUTH_TOLERANCE;
}

// OoT lowers the player's wall and ceiling probes while this is set, which lets the body under a crawlspace's walls.
static void HoldCrawlFlag(WolfBody* body) {
    if (body->player != NULL) {
        body->player->stateFlags2 |= PLAYER_STATE2_CRAWLING;
        sHasCrawlFlag = true;
    }
}

static void DropCrawlFlag(WolfBody* body) {
    if (body->player != NULL && sHasCrawlFlag) {
        body->player->stateFlags2 &= ~PLAYER_STATE2_CRAWLING;
    }
    sHasCrawlFlag = false;
    sIsInTunnel = false;
}

// TP's procWolfLieStartInit(1): the wolf snaps in front of the hole, facing it, and drops to its belly.
static void StartLieStart(WolfBody* body, const Vec3f* mouth) {
    Actor* actor = body->actor;
    SwitchModuleProc(&kLieStartProc);
    SetPoseTp(POSE_LIE, &kProneStartAnm);
    sTunnelMouth = *mouth;
    sTunnelYaw = (s16)(actor->wallYaw + 0x8000);
    sIsInTunnel = true;
    actor->world.pos.x = mouth->x + Math_SinS(actor->wallYaw) * TpLength(LIE_SNAP_DISTANCE);
    actor->world.pos.z = mouth->z + Math_CosS(actor->wallYaw) * TpLength(LIE_SNAP_DISTANCE);
    actor->prevPos = actor->world.pos;
    FaceYaw(sTunnelYaw);
    gWolf.speedF = 0.0f;
    sLieVoiceTime = LIE_VOICE_INTERVAL;
    HoldCrawlFlag(body);
}

static bool TryEnterCrawlspace(PlayState* play, WolfBody* body, const WolfInput* in) {
    Vec3f mouth;
    if (!IsFreeToAct(body, in) || !FindCrawlspaceMouth(play, body, &mouth)) {
        return false;
    }
    body->player->stateFlags2 |= PLAYER_STATE2_DO_ACTION_ENTER;
    if (!in->aPress) {
        return false;
    }
    StartLieStart(body, &mouth);
    return true;
}

// TP's getWolfLieMoveAnmSpeed: a hole's narrow walls allow a wider range than open ground.
static f32 GetLieAnmSpeed(const WolfInput* in) {
    if (sIsInTunnel) {
        return HOLE_MIN_ANM_SPEED + in->stickValue * (HOLE_MAX_ANM_SPEED - HOLE_MIN_ANM_SPEED);
    }
    return PRONE_MIN_ANM_SPEED + in->stickValue * (PRONE_MAX_ANM_SPEED - PRONE_MIN_ANM_SPEED);
}

static void StartLieMove(const WolfInput* in, bool isForced) {
    f32 anmSpeed = GetLieAnmSpeed(in);
    SwitchModuleProc(&kLieMoveProc);
    sForcedCrawlSteps = isForced ? 1 : 0;
    if (!isForced && GetCutDirection(in) == DIR_BACKWARD) {
        anmSpeed = -anmSpeed;
    }
    SetLoopPose(POSE_LIE_WALK, anmSpeed, PRONE_MOVE_INTERP);
    gWolf.moveYaw = gWolf.shapeYaw;
    sLieVoiceTime = LIE_VOICE_INTERVAL;
}

static void UpdateLieStart(PlayState* play, WolfBody* body, const WolfInput* in) {
    HoldCrawlFlag(body);
    if (IsAnimDone()) {
        StartLieMove(in, true);
    }
}

// DidFramePass for a loop that may run backwards.
static bool DidLoopFramePass(f32 frame) {
    if (gWolf.rate >= 0.0f) {
        return DidFramePass(frame);
    }
    if (gWolf.frame > gWolf.prevFrame) {
        return gWolf.prevFrame >= frame || gWolf.frame < frame;
    }
    return gWolf.prevFrame > frame && gWolf.frame <= frame;
}

// TP's stopHalfMoveAnime: the crawl halts on whichever half stride it just finished.
static void StopHalfMove(void) {
    f32 frame = DidLoopFramePass(0.0f) ? 0.0f : PRONE_HALF_CYCLE;
    gWolf.rate = 0.0f;
    gWolf.frame = frame;
    gWolf.prevFrame = frame;
}

// TP's getWolfLieMoveSpeed: the body slides with the stride, two pushes every 30 frames.
static f32 GetLieMoveSpeed(void) {
    f32 phase = gWolf.frame >= PRONE_HALF_CYCLE ? gWolf.frame - PRONE_HALF_CYCLE : gWolf.frame;
    return PRONE_MOVE_RATE * gWolf.rate * sinf(phase * PRONE_STEP_PHASE);
}

static void UpdateLieVoice(void) {
    bool isHalted = gWolf.rate == 0.0f;
    if (isHalted && sLieVoiceTime > 0.0f) {
        sLieVoiceTime -= TpTicks();
    }
    bool isStride = !isHalted && (DidLoopFramePass(11.0f) || DidLoopFramePass(26.0f));
    if (isStride || (isHalted && sLieVoiceTime <= 0.0f)) {
        PlayVoice("WL_V_BREATH_WALK");
        sLieVoiceTime = LIE_VOICE_INTERVAL;
    }
}

// TP's setCrawlMoveHoll: inside a hole the wolf turns to its axis and slides back onto its middle line.
static void KeepOnTunnelAxis(WolfBody* body) {
    if (gWolf.rate != 0.0f) {
        s16 axis = AngleDistance(gWolf.shapeYaw, sTunnelYaw) <= 0x4000 ? sTunnelYaw : (s16)(sTunnelYaw + 0x8000);
        AddCalcAngle(&gWolf.shapeYaw, axis, 5, 0x1000, 0x800);
    }
    Vec3f* pos = &body->actor->world.pos;
    f32 cos = Math_CosS(sTunnelYaw);
    f32 sin = Math_SinS(sTunnelYaw);
    f32 side = (pos->x - sTunnelMouth.x) * cos - (pos->z - sTunnelMouth.z) * sin;
    f32 target = side;
    AddCalcF(&target, 0.0f, 0.5f, TpLength(10.0f), TpLength(1.0f));
    pos->x += (target - side) * cos;
    pos->z -= (target - side) * sin;
}

static void TurnProneToStick(const WolfInput* in) {
    if (sForcedCrawlSteps != 0 || !IsInputOn(in)) {
        return;
    }
    s16 target = GetLieMoveSpeed() >= 0.0f ? in->moveYaw : (s16)(in->moveYaw + 0x8000);
    AddCalcAngle(&gWolf.shapeYaw, target, PRONE_TURN_RATE, PRONE_TURN_MAX, PRONE_TURN_MIN);
}

// Player_TryLeavingCrawlspace's exit walls face back into the tunnel; the wolf crawls on past them.
static void TryLeaveTunnel(PlayState* play, WolfBody* body) {
    Actor* actor = body->actor;
    if (gWolf.speedF == 0.0f || !IsCrawlspaceWall(play, actor) ||
        AngleDistance(gWolf.moveYaw, actor->wallYaw) <= 0x4000) {
        return;
    }
    Vec3f wall = GetWallCenter(play, actor);
    f32 depth = (wall.x - sTunnelMouth.x) * Math_SinS(sTunnelYaw) + (wall.z - sTunnelMouth.z) * Math_CosS(sTunnelYaw);
    actor->world.pos.x += Math_SinS(gWolf.moveYaw) * (CRAWL_WALL_RADIUS + 2.0f);
    actor->world.pos.z += Math_CosS(gWolf.moveYaw) * (CRAWL_WALL_RADIUS + 2.0f);
    actor->prevPos = actor->world.pos;
    if (fabsf(depth) > CRAWL_MOUTH_DEPTH) {
        sIsInTunnel = false;
    }
}

static void UpdateLieStride(const WolfInput* in) {
    f32 anmSpeed = GetLieAnmSpeed(in);
    bool isHalted = gWolf.rate == 0.0f;
    if (!isHalted) {
        gWolf.rate = gWolf.rate > 0.0f ? anmSpeed : -anmSpeed;
    }
    if (!isHalted && !DidLoopFramePass(0.0f) && !DidLoopFramePass(PRONE_HALF_CYCLE)) {
        return;
    }
    if (sForcedCrawlSteps > 0) {
        sForcedCrawlSteps--;
        gWolf.rate = anmSpeed;
    } else if (IsInputOn(in)) {
        gWolf.rate = GetCutDirection(in) == DIR_BACKWARD ? -anmSpeed : anmSpeed;
    } else if (!isHalted) {
        StopHalfMove();
    }
}

// TP's procWolfLieMove: crawl until there is room to stand, held down while inside an OoT crawlspace.
static void UpdateLieMove(PlayState* play, WolfBody* body, const WolfInput* in) {
    HoldCrawlFlag(body);
    bool mustLie = sIsInTunnel || sForcedCrawlSteps > 0 || !CanStandUp(play, body);
    if (!mustLie) {
        DropCrawlFlag(body);
        NextActionFromLie(play, body, in);
        return;
    }
    UpdateLieStride(in);
    UpdateLieVoice();
    if (sIsInTunnel) {
        KeepOnTunnelAxis(body);
    } else {
        TurnProneToStick(in);
    }
    f32 speed = GetLieMoveSpeed();
    gWolf.speedF = fabsf(speed);
    gWolf.moveYaw = speed < 0.0f ? (s16)(gWolf.shapeYaw + 0x8000) : gWolf.shapeYaw;
    if (sIsInTunnel) {
        TryLeaveTunnel(play, body);
    }
}

#ifdef S2H_MOD
// Player_ActionHandler_13: a listener with its own cutscene frames the song; the Zora guitar's listens freely.
static bool HasListenerCutscene(Player* player) {
    Actor* listener = player->ocarinaInteractionActor;
    return listener != NULL && listener->id != ACTOR_EN_ZOT && listener->csId != CS_ID_NONE;
}

static void FrameOcarinaCamera(PlayState* play, Player* player) {
    Actor* listener = player->ocarinaInteractionActor;

    player->stateFlags2 |= PLAYER_STATE2_USING_OCARINA;
    if (listener == NULL || listener->id == ACTOR_EN_ZOT) {
        return;
    }
    player->actor.flags |= ACTOR_FLAG_OCARINA_INTERACTION;
    listener->flags |= ACTOR_FLAG_OCARINA_INTERACTION;
}

// func_808323C0: the item-ocarina cutscene waits its turn in the queue before the staff opens.
static bool IsOcarinaCameraReady(PlayState* play, Player* player) {
    if (HasListenerCutscene(player)) {
        player->csId = CS_ID_NONE;
        return true;
    }
    s16 csId = play->playerCsIds[PLAYER_CS_ID_ITEM_OCARINA];
    if (csId > CS_ID_NONE && CutsceneManager_GetCurrentCsId() != csId) {
        if (!CutsceneManager_IsNext(csId)) {
            CutsceneManager_Queue(csId);
            return false;
        }
        CutsceneManager_Start(csId, &player->actor);
    }
    player->csId = csId;
    return true;
}

static bool IsOcarinaCamera(Camera* camera) {
    return camera->setting == CAM_SET_ITEM1;
}

static void ReleaseOcarina(PlayState* play, Player* player) {
    play->interfaceCtx.bButtonInterfaceDoActionActive = false;
    CutsceneManager_Stop(play->playerCsIds[PLAYER_CS_ID_ITEM_OCARINA]);
    player->actor.flags &= ~ACTOR_FLAG_OCARINA_INTERACTION;
}

// A howl cut short never reaches EndOcarina, so the ocarina cutscene is released here.
static void DropOcarinaFlag(PlayState* play, WolfBody* body) {
    if (body->player != NULL) {
        if (!sHasOcarinaEnded) {
            ReleaseOcarina(play, body->player);
        }
        body->player->stateFlags2 &= ~PLAYER_STATE2_USING_OCARINA;
    }
    sHasOcarinaFlag = false;
}

// Player_Action_63: a listener that accepted the interaction opens its own staff, anywhere else it plays freely.
static void StartOcarina(PlayState* play, Player* player) {
    if (!(player->actor.flags & ACTOR_FLAG_OCARINA_INTERACTION)) {
        Message_DisplayOcarinaStaff(play, OCARINA_ACTION_FREE_PLAY);
    }
}

// Player_Action_63's OCARINA_MODE_END: answer whoever asked for the song, or let Tatl speak her line.
static void EndOcarina(PlayState* play, Player* player) {
    Actor* listener = player->ocarinaInteractionActor;
    ReleaseOcarina(play, player);
    player->stateFlags2 &= ~PLAYER_STATE2_USING_OCARINA;
    sHasOcarinaEnded = true;
    if (player->talkActor != NULL && player->talkActor == listener && player->ocarinaInteractionDistance >= 0.0f) {
        Player_StartTalking(play, player->talkActor);
    } else if (player->tatlTextId < 0 && player->tatlActor != NULL) {
        player->talkActor = player->tatlActor;
        player->tatlActor->textId = -player->tatlTextId;
        Player_StartTalking(play, player->talkActor);
    }
}

static bool IsSoaringSong(u8 mode) {
    return mode >= OCARINA_MODE_WARP_TO_GREAT_BAY_COAST && mode <= OCARINA_MODE_WARP_TO_ENTRANCE;
}

static bool IsTimeSong(u8 mode) {
    return mode == OCARINA_MODE_APPLY_DOUBLE_SOT || mode == OCARINA_MODE_APPLY_INV_SOT_FAST ||
           mode == OCARINA_MODE_APPLY_INV_SOT_SLOW;
}

// Player_Action_63's Song of Time: back to the dawn of the first day once no transition is under way.
static void ReturnToFirstDay(PlayState* play) {
    if (play->transitionTrigger != TRANS_TRIGGER_OFF || play->transitionMode != TRANS_MODE_OFF) {
        return;
    }
    bool isFirstCycle = gSaveContext.save.saveInfo.playerData.threeDayResetCount == 1;
    play->nextEntrance = isFirstCycle ? ENTRANCE(CUTSCENE, 1) : ENTRANCE(CUTSCENE, 0);
    gSaveContext.nextCutsceneIndex = TIME_RESET_CUTSCENE_INDEX;
    play->transitionTrigger = TRANS_TRIGGER_START;
}

// Player_Action_63's soaring and time songs: En_Test7 and En_Test6 play the effect and drive the player.
static void StartSongEffect(PlayState* play, Player* player, u8 mode) {
    s16 effectId = IsSoaringSong(mode) ? ACTOR_EN_TEST7 : ACTOR_EN_TEST6;
    Vec3f* pos = &player->actor.world.pos;
    ReleaseOcarina(play, player);
    sHasOcarinaEnded = true;
    if (Actor_Spawn(&play->actorCtx, play, effectId, pos->x, pos->y, pos->z, 0, 0, 0, mode) == NULL) {
        return;
    }
    player->stateFlags1 &= ~PLAYER_STATE1_20000000;
    player->csAction = PLAYER_CSACTION_NONE;
    Player_TryCsAction(play, NULL, PLAYER_CSACTION_19);
    player->stateFlags1 |= PLAYER_STATE1_10000000 | PLAYER_STATE1_20000000;
}

// Player_Action_88: the Elegy leaves a shell of the player's own form behind, then the song ends.
static void UpdateElegy(PlayState* play, Player* player) {
    sElegyFrames++;
    if (sElegyFrames == ELEGY_SHELL_FRAME) {
        func_80848640(play, player);
    }
    if (sElegyFrames > ELEGY_END_FRAME) {
        play->msgCtx.ocarinaMode = OCARINA_MODE_END;
        player->stateFlags1 &= ~(PLAYER_STATE1_10000000 | PLAYER_STATE1_20000000);
    }
}

static bool HandleOcarinaMode(PlayState* play, Player* player) {
    u8 mode = play->msgCtx.ocarinaMode;
    if (mode == OCARINA_MODE_END) {
        EndOcarina(play, player);
        return true;
    }
    if (mode == OCARINA_MODE_APPLY_SOT) {
        ReturnToFirstDay(play);
        return true;
    }
    if (IsSoaringSong(mode) || IsTimeSong(mode)) {
        StartSongEffect(play, player, mode);
        return true;
    }
    if (mode == OCARINA_MODE_EVENT && play->msgCtx.lastPlayedSong == OCARINA_SONG_ELEGY) {
        if (sElegyFrames == 0) {
            ReleaseOcarina(play, player);
            player->stateFlags1 |= PLAYER_STATE1_10000000 | PLAYER_STATE1_20000000;
        }
        UpdateElegy(play, player);
        return true;
    }
    return false;
}

static bool IsSongPlayed(PlayState* play) {
    u8 mode = play->msgCtx.msgMode;
    return (mode >= MSGMODE_SONG_PLAYED && mode <= MSGMODE_DISPLAY_SONG_PLAYED_TEXT_BEGIN) ||
           mode == MSGMODE_SONG_PROMPT_SUCCESS;
}
#else
// Player_ProcessItemButtons' ocarina start: the turn-around camera frames the player, or the actor asking for a song.
static void FrameOcarinaCamera(PlayState* play, Player* player) {
    Actor* listener = player->unk_6A8;

    player->stateFlags2 |= PLAYER_STATE2_OCARINA_PLAYING;
    Player_SetTurnAroundCamera(play, listener != NULL ? CAM_ITEM_TYPE_91 : CAM_ITEM_TYPE_90);
    if (listener != NULL) {
        player->stateFlags2 |= PLAYER_STATE2_PLAY_FOR_ACTOR;
        Camera_SetParam(Play_GetCamera(play, 0), 8, listener);
    }
}

static bool IsOcarinaCameraReady(PlayState* play, Player* player) {
    return true;
}

static bool IsOcarinaCamera(Camera* camera) {
    return camera->thisIdx == CAM_ID_MAIN && camera->setting == CAM_SET_TURN_AROUND;
}

// A howl cut short never reaches EndOcarina, so the turn-around camera is released here.
static void DropOcarinaFlag(PlayState* play, WolfBody* body) {
    if (body->player != NULL) {
        body->player->stateFlags2 &= ~PLAYER_STATE2_OCARINA_PLAYING;
    }
    if (!sHasOcarinaEnded) {
        func_8005B1A4(Play_GetCamera(play, 0));
    }
    sHasOcarinaFlag = false;
}

// Player_Action_8084E3C4: an ocarina actor nearby listens for its song, anywhere else the ocarina plays freely.
static void StartOcarina(PlayState* play, Player* player) {
    if (player->stateFlags2 & (PLAYER_STATE2_NEAR_OCARINA_ACTOR | PLAYER_STATE2_PLAY_FOR_ACTOR)) {
        player->stateFlags2 |= PLAYER_STATE2_ATTEMPT_PLAY_FOR_ACTOR;
    } else {
        func_8010BD58(play, OCARINA_ACTION_FREE_PLAY);
    }
}

static void StartWarpSong(PlayState* play, Player* player) {
    u8 song = play->msgCtx.lastPlayedSong;
    if (song < ARRAY_COUNT(kWarpSongEntrances)) {
        gSaveContext.respawn[RESPAWN_MODE_RETURN].entranceIndex = kWarpSongEntrances[song];
    }
    gSaveContext.respawn[RESPAWN_MODE_RETURN].playerParams = 0x5FF;
    gSaveContext.respawn[RESPAWN_MODE_RETURN].data = song;
    player->csAction = 0;
    player->stateFlags1 &= ~PLAYER_STATE1_IN_CUTSCENE;
    Player_TryCsAction(play, NULL, 8);
    play->mainCamera.unk_14C &= ~8;
    player->stateFlags1 |= PLAYER_STATE1_IN_ITEM_CS | PLAYER_STATE1_IN_CUTSCENE;
    player->stateFlags2 |= PLAYER_STATE2_OCARINA_PLAYING;
    if (Actor_Spawn(&play->actorCtx, play, ACTOR_DEMO_KANKYO, 0.0f, 0.0f, 0.0f, 0, 0, 0, 0xF) == NULL) {
        Environment_WarpSongLeave(play);
    }
    gSaveContext.seqId = (u8)NA_BGM_DISABLED;
    gSaveContext.natureAmbienceId = NATURE_ID_DISABLED;
}

// Player_Action_8084E3C4's OCARINA_MODE_04: put the ocarina away and answer whoever asked for the song.
static void EndOcarina(PlayState* play, Player* player) {
    bool isForTalkActor = player->talkActor != NULL && player->talkActor == player->unk_6A8;
    func_8005B1A4(Play_GetCamera(play, 0));
    player->stateFlags2 &= ~(PLAYER_STATE2_NEAR_OCARINA_ACTOR | PLAYER_STATE2_ATTEMPT_PLAY_FOR_ACTOR |
                             PLAYER_STATE2_PLAY_FOR_ACTOR | PLAYER_STATE2_OCARINA_PLAYING);
    player->unk_6A8 = NULL;
    sHasOcarinaEnded = true;
    if (isForTalkActor) {
        Player_StartTalking(play, player->talkActor);
    }
}

static bool HandleOcarinaMode(PlayState* play, Player* player) {
    if (play->msgCtx.ocarinaMode == OCARINA_MODE_02) {
        StartWarpSong(play, player);
        return true;
    }
    if (play->msgCtx.ocarinaMode == OCARINA_MODE_04) {
        EndOcarina(play, player);
        return true;
    }
    return false;
}

static bool IsSongPlayed(PlayState* play) {
    u8 mode = play->msgCtx.msgMode;
    return (mode >= MSGMODE_SONG_PLAYED && mode <= MSGMODE_SONG_PLAYED_ACT) ||
           mode == MSGMODE_OCARINA_CORRECT_PLAYBACK || mode == MSGMODE_SONG_PLAYBACK_SUCCESS;
}

#endif

// TP's howl is a free action button; here the Howl skill's button opens the ocarina and the notes become howls.
static bool TryHowl(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (!IsFreeToAct(body, in) || !WasWolfSkillPressed(play, WOLF_SKILL_HOWL)) {
        return false;
    }
    SwitchModuleProc(&kHowlProc);
    SetPoseTp(POSE_SIT, &kSittingAnm);
    FaceYaw(gWolf.shapeYaw);
    gWolf.speedF = 0.0f;
    sHasOcarinaStarted = false;
    sIsHowlNoteHeld = false;
    sHasSongPlayed = false;
    sHasOcarinaEnded = false;
    sHasOcarinaFlag = true;
#ifdef S2H_MOD
    sElegyFrames = 0;
#endif
    FrameOcarinaCamera(play, body->player);
    return true;
}

// KEEP4's turn-around frames a standing Link's chest; the sitting wolf, its head reaching toward the camera and
// Midna on its back, is framed from further back and lower.
static void FrameHowlingWolf(Camera* camera, Vec3f* eye, Vec3f* at, Vec3f* up) {
    if (!sHasOcarinaFlag || camera == NULL || !IsOcarinaCamera(camera)) {
        return;
    }

    Vec3f toEye;

    Math_Vec3f_Diff(eye, at, &toEye);
    Math_Vec3f_Scale(&toEye, HOWL_CAMERA_PULL_BACK);
    Math_Vec3f_Sum(at, &toEye, eye);
    at->y -= HOWL_CAMERA_DROP;
}

// procWolfHowlDemo's note loop: frames 38-56 repeat while a note is held, release skips to 56.
static void UpdateHowlNote(PlayState* play) {
    bool isNoteHeld = (play->state.input[0].cur.button & OCARINA_NOTE_BUTTONS) != 0;
    if (isNoteHeld) {
        if (!sIsHowlNoteHeld || !IsPose(POSE_HOWL_SIT)) {
            SetPoseTp(POSE_HOWL_SIT, &kSittingHowlAnm);
        } else if (gWolf.frame > HOWL_LOOP_END) {
            gWolf.frame = gWolf.frame - HOWL_LOOP_END + HOWL_LOOP_START;
            gWolf.prevFrame = gWolf.frame;
        }
        sIsHowlNoteHeld = true;
        return;
    }
    if (sIsHowlNoteHeld && IsPose(POSE_HOWL_SIT)) {
        SetPose(POSE_HOWL_SIT, kSittingHowlAnm.speed, HOWL_LOOP_END, kSittingHowlAnm.end, BASE_INTERP);
    }
    sIsHowlNoteHeld = false;
    if (IsPose(POSE_HOWL_SIT) && IsAnimDone()) {
        SetLoopPose(POSE_WAIT_SIT, SITTING_IDLE_ANM_SPEED, BASE_INTERP);
    }
}

static void FinishHowl(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (!sHasSongPlayed) {
        NextActionFromLie(play, body, in);
    } else if (!IsPose(POSE_HOWL_END)) {
        SetPoseBase(POSE_HOWL_END);
    } else if (IsAnimDone()) {
        StartServiceWait(SERVICE_AFTER_HOWL);
    }
}

// TP's procWolfHowlDemo, sung through OoT's ocarina: songs, warps and listening actors stay OoT's own.
static void UpdateHowl(PlayState* play, WolfBody* body, const WolfInput* in) {
    Player* player = body->player;
    if (!sHasOcarinaStarted) {
        if (IsAnimDone() && IsOcarinaCameraReady(play, player)) {
            StartOcarina(play, player);
            SetLoopPose(POSE_WAIT_SIT, SITTING_IDLE_ANM_SPEED, BASE_INTERP);
            sHasOcarinaStarted = true;
        }
        return;
    }
    if (sHasOcarinaEnded) {
        FinishHowl(play, body, in);
        return;
    }
    if (HandleOcarinaMode(play, player)) {
        return;
    }
    if (IsPose(POSE_HOWL_SUCCESS)) {
        if (IsAnimDone()) {
            gWolf.frame = HOWL_SUCCESS_LOOP_START;
            gWolf.prevFrame = HOWL_SUCCESS_LOOP_START;
        }
        return;
    }
    if (IsSongPlayed(play)) {
        sHasSongPlayed = true;
        SetPoseBase(POSE_HOWL_SUCCESS);
        return;
    }
    UpdateHowlNote(play);
}

static Vec3f GetDigFront(WolfBody* body) {
    Vec3f front = body->actor->world.pos;
    front.x += TpLength(DIG_DISTANCE) * Math_SinS(gWolf.shapeYaw);
    front.z += TpLength(DIG_DISTANCE) * Math_CosS(gWolf.shapeYaw);
    return front;
}

// MM's 0x300 is a visible scene-exit grotto: only its Song of Storms and bomb types are hidden.
static bool IsHiddenGrotto(Actor* actor) {
#ifdef S2H_MOD
    u32 type = DOORANA_GET_TYPE(actor);
    return actor->id == ACTOR_DOOR_ANA && (type == DOORANA_TYPE_HIDDEN_STORMS || type == DOORANA_TYPE_HIDDEN_BOMB);
#else
    return actor->id == ACTOR_DOOR_ANA && (actor->params & GROTTO_HIDDEN_MASK) != 0;
#endif
}

// The shovel mod's reach (shovel.c UncoverBuriedActors): soft soil within 100 of the dig, a hidden grotto within 120.
static Actor* FindBuriedActor(PlayState* play, Vec3f* front, s16 id, f32 radius) {
    for (Actor* actor = WOLF_FIRST_ACTOR(play, ACTORCAT_ITEMACTION); actor != NULL; actor = actor->next) {
        bool isBuried = actor->update != NULL && actor->id == id && (id != ACTOR_DOOR_ANA || IsHiddenGrotto(actor));
        if (isBuried && Math_Vec3f_DistXYZ(front, &actor->world.pos) < radius) {
            return actor;
        }
    }
    return NULL;
}

// TP's dig spots become OoT's hidden grottos (Obj_Digpl's dig-down) and gold skulltula soft soil (its item spot).
static void FindDigSpot(PlayState* play, Vec3f* front) {
    sDigActor = FindBuriedActor(play, front, ACTOR_DOOR_ANA, DIG_GROTTO_RADIUS);
    sDigKind = DIG_GROTTO;
    if (sDigActor == NULL) {
        sDigActor = FindBuriedActor(play, front, ACTOR_OBJ_MAKEKINSUTA, DIG_SOIL_RADIUS);
        sDigKind = DIG_SOIL;
    }
    if (sDigActor == NULL) {
        sDigKind = DIG_FIDGET;
    }
}

// TP's procWolfDigInit: the wolf faces the spot, standing 50 from it when it is close; elsewhere it digs ahead.
static void FaceDigSpot(WolfBody* body) {
    Actor* actor = body->actor;
    s16 yaw = Math_Vec3f_Yaw(&actor->world.pos, &sDigActor->world.pos);
    FaceYaw(yaw);
    sDigPoint = sDigActor->world.pos;
    if (Actor_WorldDistXZToActor(actor, sDigActor) > DIG_SNAP_RANGE) {
        return;
    }
    actor->world.pos.x = sDigPoint.x - TpLength(DIG_DISTANCE) * Math_SinS(yaw);
    actor->world.pos.z = sDigPoint.z - TpLength(DIG_DISTANCE) * Math_CosS(yaw);
}

static void StartDig(PlayState* play, WolfBody* body) {
    Vec3f front = GetDigFront(body);
    FindDigSpot(play, &front);
    SwitchModuleProc(&kDigProc);
    gWolf.speedF = 0.0f;
    if (sDigActor != NULL) {
        FaceDigSpot(body);
    } else {
        FaceYaw(gWolf.shapeYaw);
        sDigPoint = front;
        sDigPoint.y = body->actor->floorHeight;
    }
    switch (sDigKind) {
        case DIG_GROTTO:
            SetPose(POSE_DIG, 1.0f, 0.0f, 33.0f, BASE_INTERP);
            break;
        case DIG_SOIL:
            SetPose(POSE_DIG, 1.0f, 0.0f, 59.0f, BASE_INTERP);
            break;
        default:
            SetPose(POSE_DIG, 1.0f, DIG_FIDGET_START, DIG_FIDGET_END, BASE_INTERP);
            break;
    }
    sHasUnearthed = false;
    sHasDigSound = false;
    sIsDiggingIn = false;
}

static bool TryDig(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (!IsFreeToAct(body, in) || !WasWolfSkillPressed(play, WOLF_SKILL_DIG)) {
        return false;
    }
    StartDig(play, body);
    return true;
}

static GroundKind GetGroundKind(PlayState* play, Actor* actor) {
    if (actor->yDistToWater > 0.0f) {
        return GROUND_WATER;
    }
    if (actor->floorPoly == NULL) {
        return GROUND_SOIL;
    }
    switch (WOLF_FLOOR_MATERIAL(&play->colCtx, actor->floorPoly, actor->floorBgId)) {
        case SFX_SAND:
            return GROUND_SAND;
        case SFX_GRASS:
        case SFX_TALL_GRASS:
            return GROUND_GRASS;
        case SFX_WATER_SHALLOW:
        case SFX_WATER_DEEP:
            return GROUND_WATER;
        case SFX_ICE:
#ifdef S2H_MOD
        case SFX_SNOW:
#endif
            return GROUND_SNOW;
        default:
            return GROUND_SOIL;
    }
}

// TP's setWolfDigEffect: earth thrown back between the paws, tinted for sand, snow, soil, grass or water.
static void SpawnDigEffect(PlayState* play, WolfBody* body) {
    f32 scale = RenderScale() / DEFAULT_RENDER_SCALE;
    GroundKind ground = GetGroundKind(play, body->actor);
    Vec3f at = sDigPoint;
    if (ground == GROUND_WATER) {
        at.y = body->actor->world.pos.y + body->actor->yDistToWater;
        EffectSsGSplash_Spawn(play, &at, NULL, NULL, 0, (s16)(60 * scale));
        return;
    }
    DigDustColor color = kDigDustColors[ground];
    f32 back = -3.0f * scale;
    Vec3f velocity = { back * Math_SinS(gWolf.shapeYaw) + Rand_CenteredFloat(2.0f) * scale, 3.0f * scale,
                       back * Math_CosS(gWolf.shapeYaw) + Rand_CenteredFloat(2.0f) * scale };
    Vec3f accel = { 0.0f, -0.3f * scale, 0.0f };
    func_8002843C(play, &at, &velocity, &accel, &color.prim, &color.env, (s16)(60 * scale), 15, 12);
}

static void PlaySfxAt(u16 sfxId, Vec3f* pos) {
    Audio_PlaySfxGeneral(sfxId, pos, 4, &gSfxDefaultFreqAndVolScale, &gSfxDefaultFreqAndVolScale, &gSfxDefaultReverb);
}

// shovel.c's RollDrop: a rare fairy, else rupees, recovery, or bombs and nuts.
static s16 RollTreasure(void) {
    f32 roll = Rand_ZeroOne() * 100.0f;
    if (roll < DIG_FAIRY_CHANCE) {
        return ITEM00_FLEXIBLE;
    }
    if (roll < 50.0f) {
        f32 rupeeRoll = Rand_ZeroOne();
        if (rupeeRoll < 0.70f) {
            return ITEM00_RUPEE_GREEN;
        }
        return rupeeRoll < 0.95f ? ITEM00_RUPEE_BLUE : ITEM00_RUPEE_RED;
    }
    if (roll < 75.0f) {
        f32 recoveryRoll = Rand_ZeroOne();
        if (recoveryRoll < 0.50f) {
            return ITEM00_HEART;
        }
        return recoveryRoll < 0.75f ? ITEM00_MAGIC_SMALL : ITEM00_MAGIC_LARGE;
    }
    return Rand_ZeroOne() < 0.6f ? ITEM00_BOMBS_A : ITEM00_NUTS;
}

// shovel.c's DropTreasure: OoT's graveyard gives its heart piece to the first dig (MM has no dug heart piece),
// other ground drops something 15%.
static void DropTreasure(PlayState* play) {
    Vec3f drop = sDigPoint;
    drop.y += DIG_TREASURE_HEIGHT;
#ifndef S2H_MOD
    if (play->sceneNum == SCENE_GRAVEYARD && !Flags_GetItemGetInf(ITEMGETINF_1C)) {
        Item_DropCollectible(play, &drop, ((COLLECTFLAG_GRAVEDIGGING_HEART_PIECE & 0x3F) << 8) | ITEM00_HEART_PIECE);
        Flags_SetItemGetInf(ITEMGETINF_1C);
        PlaySfxAt(NA_SE_SY_CORRECT_CHIME, &drop);
        return;
    }
#endif
    if (Rand_ZeroOne() * 100.0f > DIG_TREASURE_CHANCE) {
        return;
    }
    Item_DropCollectible(play, &drop, RollTreasure());
    PlaySfxAt(NA_SE_SY_GET_ITEM, &drop);
}

// MM's soft soil sends its Skulltula out once its switch is set, as long as the token is still there.
static void WakeSoftSoil(PlayState* play, ObjMakekinsuta* soil) {
#ifdef S2H_MOD
    if (soil->unk144 < 0) {
        return;
    }
    Flags_SetSwitch(play, OBJMAKEKINSUTA_GET_SWITCH_FLAG(&soil->actor));
#else
    soil->unk_152 = 1;
#endif
    PlaySfxAt(NA_SE_SY_PIECE_OF_HEART, &soil->actor.world.pos);
}

// What DoorAna_WaitClosed does when a bomb, hammer or the Song of Storms opens a hidden grotto.
static void RevealGrotto(PlayState* play, DoorAna* grotto) {
#ifdef S2H_MOD
    if (DOORANA_GET_TYPE(&grotto->actor) == DOORANA_TYPE_HIDDEN_BOMB) {
        Collider_DestroyCylinder(play, &grotto->bombCollider);
    }
    DOORANA_SET_TYPE(&grotto->actor, DOORANA_TYPE_VISIBLE);
#else
    if ((grotto->actor.params & GROTTO_BOMBABLE) != 0) {
        Collider_DestroyCylinder(play, &grotto->collider);
    }
    grotto->actor.params &= ~GROTTO_HIDDEN_MASK;
#endif
    grotto->actionFunc = DoorAna_WaitOpen;
    grotto->actor.flags &= ~ACTOR_FLAG_UPDATE_CULLING_DISABLED;
    PlaySfxAt(NA_SE_SY_CORRECT_CHIME, &gSfxDefaultPos);
}

// shovel.c's UncoverBuriedActors: every soft soil and hidden grotto in reach of the dig wakes, not only the one faced.
static void UncoverBuriedActors(PlayState* play) {
    for (Actor* actor = WOLF_FIRST_ACTOR(play, ACTORCAT_ITEMACTION); actor != NULL; actor = actor->next) {
        if (actor->update == NULL) {
            continue;
        }
        f32 distance = Math_Vec3f_DistXYZ(&sDigPoint, &actor->world.pos);
        if (actor->id == ACTOR_OBJ_MAKEKINSUTA && distance < DIG_SOIL_RADIUS) {
            WakeSoftSoil(play, (ObjMakekinsuta*)actor);
        } else if (IsHiddenGrotto(actor) && distance < DIG_GROTTO_RADIUS) {
            RevealGrotto(play, (DoorAna*)actor);
        }
    }
}

static void Unearth(PlayState* play) {
    if (sHasUnearthed) {
        return;
    }
    sHasUnearthed = true;
    UncoverBuriedActors(play);
    DropTreasure(play);
}

static bool IsGrottoOpen(PlayState* play) {
    return sDigKind == DIG_GROTTO && IsLiveActor(play, sDigActor) && !IsHiddenGrotto(sDigActor);
}

// TP changes the scene at frame 25 of the dive; OoT's open grotto drops whoever stands on its middle.
static void DiveIntoGrotto(PlayState* play, WolfBody* body) {
    SpawnDigEffect(play, body);
    if (gWolf.frame < DIG_INTO_GROTTO_FRAME || !IsLiveActor(play, sDigActor)) {
        return;
    }
    body->actor->world.pos.x = sDigActor->world.pos.x;
    body->actor->world.pos.z = sDigActor->world.pos.z;
}

static void UpdateDig(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (sIsDiggingIn && IsAnimDone()) {
        NextAction(play, body, in, false);
        return;
    }
    if (sIsDiggingIn) {
        DiveIntoGrotto(play, body);
        return;
    }
    if (IsAnimDone()) {
        Unearth(play);
        if (IsGrottoOpen(play)) {
            SetPoseTp(POSE_DIG_IN, &kDigFallAnm);
            sIsDiggingIn = true;
            SpawnDigEffect(play, body);
        } else {
            NextAction(play, body, in, false);
        }
        return;
    }
    if (DidFramePass(DIG_RELEASE_FRAME)) {
        Unearth(play);
    }
    if (gWolf.frame >= DIG_EFFECT_START && gWolf.frame <= DIG_EFFECT_END) {
        if (!sHasDigSound) {
            sHasDigSound = true;
            PlayVoice("WL_DIG_GROUND");
        }
        SpawnDigEffect(play, body);
    }
}

static void ForgetSceneState(WOLF_SCENE_INIT_PARAMS) {
    sHasCrawlFlag = false;
    sIsInTunnel = false;
    sDigActor = NULL;
}

static bool IsLieProc(void) {
    return IsModuleProc(&kLieStartProc) || IsModuleProc(&kLieMoveProc);
}

static bool IsPostureProc(void) {
    static const WolfModuleProc* const procs[] = { &kServiceWaitProc, &kTiredWaitProc, &kSitProc, &kLieStartProc,
                                                   &kLieMoveProc,     &kHowlProc,      &kDigProc };
    for (s32 i = 0; i < ARRAY_COUNT(procs); i++) {
        if (IsModuleProc(procs[i])) {
            return true;
        }
    }
    return false;
}

// TP's setWolfAnmVoice for this module's clips.
static void PlayAnimVoices(void) {
    if (!IsPostureProc() || sIsReversing) {
        return;
    }
    for (s32 i = 0; i < ARRAY_COUNT(kAnimVoices); i++) {
        if (!IsPose(kAnimVoices[i].anim)) {
            continue;
        }
        for (s32 frame = 0; frame < kAnimVoices[i].frameCount; frame++) {
            if (DidFramePass(kAnimVoices[i].frames[frame])) {
                PlayVoice(kAnimVoices[i].voice);
            }
        }
    }
}

static void UpdatePostureFrame(PlayState* play, WolfBody* body) {
    if (!HasAnims()) {
        return;
    }
    if (!IsLieProc() && sHasCrawlFlag) {
        DropCrawlFlag(body);
    }
    if (!IsModuleProc(&kHowlProc) && sHasOcarinaFlag) {
        DropOcarinaFlag(play, body);
    }
    CountWaitIdle(play, body);
    PlayAnimVoices();
}

// checkNextActionWolf's order: crawl hole and dig before the posture idles.
static bool TryPostureAction(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (!HasAnims()) {
        return false;
    }
    return TryEnterCrawlspace(play, body, in) || TryDig(play, body, in) || TryHowl(play, body, in) ||
           TrySit(play, body, in) || TryTiredWait(play, body, in);
}

void InitWolfPosture(void) {
    RegisterWolfActionHook(TryPostureAction);
    RegisterWolfFrameHook(UpdatePostureFrame);
    SOH_REGISTER_HOOK(gApi, OnSceneInit, ForgetSceneState);
    SOH_REGISTER_HOOK(gApi, OnCameraResolveView, FrameHowlingWolf);
}
