// daMidna_c riding the wolf: her animation chain, face, eyes, neck, hands, voices and hiding.
#include "wolf_bind.h"
#include "wolf_body.h"
#include "wolf_damage.h"

#define MIDNA_HEAD_JOINT 4
#define MIDNA_HAIR_5_JOINT 10
#define MIDNA_HAND_R_JOINT 19
#define MIDNA_WAIST_JOINT 20
#define HAIR_HAND_OFFSET 6.5f
#define HAIR_TOP_REACH 100.0f
#define WAITTP_LOOP_FRAME 15.0f
#define WAITTP_RIGHT_GRIP_FRAME 9.0f
#define WAITTP_LEFT_GRIP_FRAME 12.0f
#define HAIR_COLOR_STEP 10.0f
#define MIDNA_BACKBONE1_JOINT 1
#define MIDNA_BACKBONE2_JOINT 2
#define NO_VOICE (-1.0f)
#define IDLE_CHANCE 0.01f
#define IDLE_STILL_SPEED 0.1f
#define SWAITB_CHAIN_FRAME 95.0f
#define SWAITB_CHAIN_CHANCE 0.5f
#define DIE_DETACH_FRAME 72.0f
#define SWIM_DIE_DETACH_FRAME 2.0f
#define NECK_LIMIT_UP (-10000)
#define NECK_LIMIT_DOWN 8000
#define NECK_LIMIT_SIDE 20000
#define EYE_SWING 0.2f
#define EYE_GLANCE_MIN 75.0f
#define EYE_GLANCE_RANGE 30.0f
#define EYE_PER_UNIT (1.0f / 8192.0f)
#define STILL_SPEED 0.01f
// Frames she missed while the wolf was not drawn are not all caught up at once.
#define MAX_STEPS_PER_DRAW 2

// daMidna_c's ANM numbers this port plays; md_waittp, the lead and demo anims need TP's events.
typedef enum {
    MD_WAITA,
    MD_CLING,
    MD_CLINGB,
    MD_WAITB,
    MD_PANIC,
    MD_TALKA,
    MD_LEADTOWAITA,
    MD_CLINGST,
    MD_SWAITB,
    MD_SWAITC,
    MD_WLDIEA,
    MD_WLSWIMDIE,
    MD_ENTRANCE,
    MD_SWAITD,
    MD_HIT,
    MD_LOOKABOUT,
    MD_SWAITA,
    MD_RETURN,
    MD_WAITD,
    MD_CLINGD,
    MD_ROPEWAIT,
    MD_ROPEFALTER,
    MD_DIGIN,
    MD_WAITTP,
    MD_ANIM_COUNT,
} MidnaAnim;

// The wolf clip's m_midnaAnm column: what the wolf's motion asks of Midna.
typedef enum {
    CODE_NONE = 0,
    CODE_CLING = 1,
    CODE_LOW_CLING = 2,
    CODE_LOOK_AROUND = 3,
    CODE_PANIC = 5,
    CODE_WOLF_DEAD = 6,
    CODE_WOLF_SWIM_DEAD = 7,
    CODE_ROPE_WAIT = 8,
    CODE_ROPE_MOVE = 9,
    CODE_DIG_IN = 0xD,
} MidnaCode;

typedef enum {
    HAIR_HAND_SMALL,
    HAIR_HAND_BIG,
    HAIR_HAND_POINTING,
    HAIR_HAND_COUNT,
} HairHandShape;

typedef enum {
    FOLEY_HIP,
    FOLEY_HAND,
    FOLEY_LEG,
    FOLEY_LAND,
    FOLEY_NONE,
} MidnaFoley;

typedef struct {
    const char* clip;
    u8 face;
    bool loops;
    f32 voiceFrame;
    const char* voice;
} MidnaAnimData;

typedef struct {
    const char* btp;
    const char* btk;
} MidnaFace;

typedef struct {
    const char* clip;
    u8 code;
} WolfClipCode;

// m_anmDataTable: clip, m_texDataTable row, voice frame and voice; loop modes are the clips' own.
static const MidnaAnimData kAnims[MD_ANIM_COUNT] = {
    { "md_waita", 0, true, NO_VOICE, NULL },
    { "md_cling", 1, true, NO_VOICE, NULL },
    { "md_clingb", 2, true, NO_VOICE, NULL },
    { "md_waitb", 3, true, NO_VOICE, NULL },
    { "md_panic", 4, true, 1.0f, "MDN_V_LV_PANIC" },
    { "md_talka", 0, true, NO_VOICE, NULL },
    { "md_leadtowaita", 0, false, 2.0f, "MDN_V_HIP" },
    { "md_clingst", 6, false, 3.0f, "MDN_V_CLINGST" },
    { "md_swaitb", 7, false, 3.0f, "MDN_V_SWAITB_1" },
    { "md_swaitc", 8, false, 1.0f, "MDN_V_SWAITC" },
    { "md_wldiea", 9, false, 1.0f, "MDN_V_WLDIEA" },
    { "md_wlswimdie", 10, false, 1.0f, "MDN_V_WLSWIMDIE" },
    { "md_entrance", 12, false, 1.0f, "MDN_V_ENTRANCE" },
    { "md_swaitd", 13, false, 28.0f, "MDN_V_SWAITD" },
    { "md_hit", 14, false, 10.0f, "MDN_V_HIT" },
    { "md_lookabout", 15, false, 11.0f, "MDN_V_LOOKABOUT_1" },
    { "md_swaita", 18, false, 8.0f, "MDN_V_SWAITA" },
    { "md_return", 0, false, NO_VOICE, NULL },
    { "md_waitd", 17, true, NO_VOICE, NULL },
    { "md_clingd", 17, true, NO_VOICE, NULL },
    { "md_ropewait", 0, true, 27.0f, "MDN_V_ROPEWAIT_1" },
    { "md_ropefalter", 0, true, 48.0f, "MDN_V_ROPEFALTER" },
    { "md_digin", 0, false, NO_VOICE, NULL },
    { "md_waittp", 16, true, 7.0f, "MDN_V_WAITTP" },
};

// m_texDataTable: the face's eye and mouth pattern (BTP) and eye movement (BTK).
static const MidnaFace kFaces[] = {
    { "md_maba01.btp", "md_maba01.btk" },
    { "md_cling.btp", "md_fa.btk" },
    { "md_clingb.btp", "md_fa.btk" },
    { "md_waitb.btp", "md_fa.btk" },
    { "md_panic.btp", "md_panic.btk" },
    { "md_maba01.btp", "md_fu.btk" },
    { "md_fclingst.btp", "md_fa.btk" },
    { "md_fswaitb.btp", "md_fswaitb.btk" },
    { "md_fa.btp", "md_fswaitc.btk" },
    { "md_fwldiea.btp", "md_fwldiea.btk" },
    { "md_fwlswimdie.btp", "md_fwlswimdie.btk" },
    { "md_fa.btp", "md_fwarpin.btk" },
    { "md_fentrance.btp", "md_fentrance.btk" },
    { "md_fswaitd.btp", "md_fa.btk" },
    { "md_fhit.btp", "md_fhit.btk" },
    { "md_flookabout.btp", "md_flookabout.btk" },
    { "md_fb.btp", "md_fa.btk" },
    { "md_fc.btp", "md_fa.btk" },
    { "md_fswaita.btp", "md_fswaita.btk" },
    { "md_fd.btp", "md_fa.btk" },
    { "md_fgrabed.btp", "md_fa.btk" },
};

// m_wlAnmDataTable's m_midnaAnm column; every other wolf clip asks for nothing (0).
static const WolfClipCode kWolfClipCodes[] = {
    { "wl_jumpast", 1 },    { "wl_jumpa", 1 },      { "wl_jumpaed", 1 },   { "wl_sit", 1 },
    { "wl_lie", 1 },        { "wl_lief", 2 },       { "wl_waitsit", 1 },   { "wl_boxop", 1 },
    { "wl_vjmpst", 1 },     { "wl_bumpst", 1 },     { "wl_bumped", 1 },    { "wl_vjmpcl", 1 },
    { "wl_vjmpch", 1 },     { "wl_hang", 1 },       { "wl_slip", 1 },      { "wl_turn", 1 },
    { "wl_walkslopew", 1 }, { "wl_slideb", 1 },     { "wl_slidebed", 1 },  { "wl_slidefst", 2 },
    { "wl_ropecll", 1 },    { "wl_ropeclr", 1 },    { "wl_ropewait", 8 },  { "wl_ropefalter", 9 },
    { "wl_dashb", 1 },      { "wl_damff", 2 },      { "wl_damfb", 2 },     { "wl_damfl", 2 },
    { "wl_damfr", 2 },      { "wl_damffup", 2 },    { "wl_damfbup", 2 },   { "wl_damflup", 2 },
    { "wl_damfrup", 2 },    { "wl_swimp", 1 },      { "wl_swaitb", 1 },    { "wl_damf", 1 },
    { "wl_damb", 1 },       { "wl_daml", 1 },       { "wl_damr", 1 },      { "wl_attackbl", 1 },
    { "wl_attackbr", 1 },   { "wl_attackbt", 1 },   { "wl_atsjlst", 1 },   { "wl_atsjled", 1 },
    { "wl_atsjrst", 1 },    { "wl_atsjred", 1 },    { "wl_atsjbst", 1 },   { "wl_atsjbed", 1 },
    { "wl_attackast", 1 },  { "wl_attacka", 1 },    { "wl_attackaed", 1 }, { "wl_attackaedf", 1 },
    { "wl_attackaedb", 1 }, { "wl_attacktst", 2 },  { "wl_attackt", 2 },   { "wl_hdhang", 1 },
    { "wl_hdhangwait", 1 }, { "wl_hdhangsw", 1 },   { "wl_howlb", 1 },     { "wl_howlc", 1 },
    { "wl_landdama", 1 },   { "wl_landdamast", 1 }, { "wl_attacku", 1 },   { "wl_attackued", 1 },
    { "wl_attackung", 1 },  { "wl_rollbst", 1 },    { "wl_rollbed", 1 },   { "wl_digin", 13 },
    { "wl_slidew", 1 },     { "wl_jumpkick", 1 },   { "wl_waitwind", 1 },  { "wl_dashst", 2 },
    { "wl_attackrest", 1 }, { "wl_attackreed", 1 }, { "wl_catchast", 2 },  { "wl_catcha", 2 },
    { "wl_attackregd", 1 }, { "wl_die", 6 },        { "wl_swimdiea", 7 },  { "wl_swimdiep", 7 },
    { "wl_waitf", 2 },      { "wl_entrance", 3 },   { "wl_geta", 1 },      { "wl_get", 1 },
    { "wl_catchyc", 5 },    { "wl_numbb", 2 },      { "wl_listen", 1 },
};

// daMidna_c::setSound's anmSoundLabel, dry and in water.
static const char* const kFoley[FOLEY_NONE][2] = {
    { "MDN_HIP", "MDN_HIP_WTR" },
    { "MDN_HAND", "MDN_HAND_WTR" },
    { "MDN_LEG", "MDN_LEG_WTR" },
    { "MDN_LAND", "MDN_LAND_WTR" },
};

static const Vec3f kMidnaSeatOffset = { -1.6f, -1.56f, -6.6f };
static const Vec3f kMidnaSeat = { 0.0f, -87.0f, 25.0f };
static const Vec3f kHeadCenter = { 0.0f, -10.400001f, 0.0f };
static const Vec3f kEye = { 16.0f, -10.400001f, 0.0f };
static const char* const kHairHandMaterials[HAIR_HAND_COUNT] = { "md_hair_handA_m", "md_hair_handB_m",
                                                                 "md_hair_handC_m" };

// daMidna_c's light-world hair colours (l_normalColor, l_lNormalKColor[2]) and its grabbing ones (l_lBig*).
static const WolfEnvLerpColors kNormalHairColors = { { 0x50, 0x00, 0x00 }, { 0xFF, 0xDC, 0x00 }, { 0x00, 0xC3, 0xEB } };
static const WolfEnvLerpColors kBigHairColors = { { 0xFF, 0x78, 0x00 }, { 0x1E, 0x00, 0x00 }, { 0xAA, 0xFF, 0xC3 } };

static SkinnedModel sModel;
static bool sIsLoaded;
static bool sHasFailed;
static s32 sClips[MD_ANIM_COUNT];
static s32 sFaceAnims[ARRAY_COUNT(kFaces)][2];

static MidnaAnim sAnim;
static f32 sFrame;
static f32 sPrevFrame;
// TP's mUpperBck: joints from backbone to hand_R, and the hair hand, play it; it follows sAnim but for md_waittp.
static MidnaAnim sUpperAnim;
static f32 sUpperFrame;
static f32 sUpperPrevFrame;
static WolfJointPose sMorphPose[MAX_BONES];
static f32 sMorphWeight;
static f32 sMorphStep;
static bool sIsIdleVariant;
static bool sIsRelanding;
static bool sIsHidden;
static bool sIsDetached;
static MtxF sDetachedSeat;
static u32 sPendingFrames;

static s32 sFace;
static bool sIsBlinkFace;
static f32 sBlinkFrame;
static Vec3s sNeck;
static s16 sBackboneRoll;
static bool sIsEyeMoving;
static f32 sEyeOffset[2][2];
static f32 sGlanceTimer;
static f32 sGlance[2];
static MtxF sSeat;

static s32 sBodyHands[2];
static s32 sGripHands[2];
static s32 sEyeballs[2];
static s32 sHairMaterial;
static s32 sHairHands[HAIR_HAND_COUNT];
static s32 sHairHandJoint;
static f32 sHairColors[3][3];

static s16 Atan2S(f32 y, f32 x) {
    return (s16)(atan2f(y, x) * (32768.0f / M_PI));
}

static s16 GetPitch(const Vec3f* v) {
    return Atan2S(-v->y, sqrtf(v->x * v->x + v->z * v->z));
}

static f32 ToDegrees(s16 angle) {
    return angle * (360.0f / 65536.0f);
}

bool IsMidnaRiding(void) {
    return CVarGetInteger("gMods.WolfLink.Midna", MIDNA_RIDES) == MIDNA_RIDES;
}

static void FindFaceAnims(void) {
    for (s32 i = 0; i < ARRAY_COUNT(kFaces); i++) {
        sFaceAnims[i][0] = SkinnedModel_FindTextureAnimation(&sModel, kFaces[i].btp);
        sFaceAnims[i][1] = SkinnedModel_FindTextureAnimation(&sModel, kFaces[i].btk);
    }
}

static void FindMaterials(void) {
    sBodyHands[0] = SkinnedModel_FindMaterial(&sModel, "md_handLA_m_v");
    sBodyHands[1] = SkinnedModel_FindMaterial(&sModel, "md_handRA_m_v");
    sGripHands[0] = SkinnedModel_FindMaterial(&sModel, "md_handLB_m_v_v");
    sGripHands[1] = SkinnedModel_FindMaterial(&sModel, "md_handRB_m_v_v");
    sEyeballs[0] = SkinnedModel_FindMaterial(&sModel, "md_eyeballL_m_v");
    sEyeballs[1] = SkinnedModel_FindMaterial(&sModel, "md_eyeballR_m_v");
    sHairMaterial = SkinnedModel_FindMaterial(&sModel, "md_hair_m_v");
    for (s32 shape = 0; shape < HAIR_HAND_COUNT; shape++) {
        sHairHands[shape] = SkinnedModel_FindMaterial(&sModel, kHairHandMaterials[shape]);
    }
}

static void ResetHairColors(void) {
    const Color_RGB8* colors = &kNormalHairColors.low;
    for (s32 i = 0; i < 3; i++) {
        sHairColors[i][0] = colors[i].r;
        sHairColors[i][1] = colors[i].g;
        sHairColors[i][2] = colors[i].b;
    }
}

static bool LoadMidna(void) {
    if (sIsLoaded || sHasFailed) {
        return sIsLoaded;
    }
    sHasFailed = true;
    if (!SkinnedModel_Load(&sModel, WOLF_MIDNA_BLOB_PATH, gApi)) {
        gApi->Log("wolf_link: missing or invalid " WOLF_MIDNA_BLOB_PATH);
        return false;
    }
    for (s32 anim = 0; anim < MD_ANIM_COUNT; anim++) {
        sClips[anim] = SkinnedModel_FindClip(&sModel, kAnims[anim].clip);
        if (sClips[anim] < 0) {
            return false;
        }
    }
    FindFaceAnims();
    FindMaterials();
    ResetHairColors();
    // The hair hand is the extractor's last joint, hung off hair_5.
    sHairHandJoint = (s32)sModel.boneCount - 1;
    if (sModel.boneParent[sHairHandJoint] != MIDNA_HAIR_5_JOINT) {
        sHairHandJoint = -1;
    }
    sHasFailed = false;
    sIsLoaded = true;
    return true;
}

static const WolfClip* GetMidnaClip(MidnaAnim anim) {
    return &sModel.clips[sClips[anim]];
}

static f32 GetEndFrame(MidnaAnim anim) {
    return SkinnedModel_LoopLength(GetMidnaClip(anim));
}

static bool IsAnimStopped(void) {
    return !kAnims[sAnim].loops && sFrame >= GetEndFrame(sAnim);
}

static bool DidPass(f32 frame) {
    if (sFrame < sPrevFrame) {
        return sPrevFrame < frame || sFrame >= frame;
    }
    return sPrevFrame < frame && sFrame >= frame;
}

static bool DidUpperPass(f32 frame) {
    if (sUpperFrame < sUpperPrevFrame) {
        return sUpperPrevFrame < frame || sUpperFrame >= frame;
    }
    return sUpperPrevFrame < frame && sUpperFrame >= frame;
}

static bool IsWolfClip(const char* name) {
    return gWolf.clip != NULL && strcmp(gWolf.clip->name, name) == 0;
}

// TP's setWolfLockDomeModel sets player status1 0x800000 until the dome closes.
static bool IsDomeUp(void) {
    return gWolf.hasDome;
}

static MidnaCode GetWolfCode(void) {
    if (gWolf.clip == NULL) {
        return CODE_NONE;
    }
    for (s32 i = 0; i < ARRAY_COUNT(kWolfClipCodes); i++) {
        if (strcmp(kWolfClipCodes[i].clip, gWolf.clip->name) == 0) {
            return (MidnaCode)kWolfClipCodes[i].code;
        }
    }
    return CODE_NONE;
}

// checkMidnaDisappearMode: digging under a fence, or the wolf turning back into Link (demo 15), hides her.
static bool IsDisappearing(MidnaCode code) {
    return code == CODE_DIG_IN || IsWolfClip("wl_through") || IsWolfClip("wl_changewtoa");
}

// TP's event check: the game drives the wolf (talks, doors, chests) and her idles pause.
static bool IsEventRunning(void) {
    return gWolf.proc == PROC_WOLF_GAME_DRIVEN;
}

// setLeftHandShape(0) / setRightHandShape(2) grip; 0xFE shows the body's own hand.
static void SetHand(s32 side, bool isGripping) {
    SkinnedModel_ShowMaterial(&sModel, sBodyHands[side], !isGripping);
    SkinnedModel_ShowMaterial(&sModel, sGripHands[side], isGripping);
}

static void SetHands(bool isGripping) {
    for (s32 side = 0; side < 2; side++) {
        SetHand(side, isGripping);
    }
}

static bool IsGrippingAnim(MidnaAnim anim) {
    return anim == MD_CLINGB || anim == MD_CLING || anim == MD_WAITB;
}

static void SetFace(MidnaAnim anim) {
    sFace = kAnims[anim].face;
    sIsBlinkFace = sFace == 0;
    sBlinkFrame = 0.0f;
}

static void SnapshotMorph(f32 morph) {
    if (!sModel.hasPose) {
        return;
    }
    memcpy(sMorphPose, sModel.bonePose, sizeof(sMorphPose));
    sMorphWeight = 1.0f;
    sMorphStep = 1.0f / morph;
}

// setBckAnime + setUpperAnimeAndSe: base and upper layers load the same clip, but for md_waittp.
static void PlayAnim(MidnaAnim anim, f32 morph) {
    sMorphWeight = 0.0f;
    if (morph > 0.0f) {
        SnapshotMorph(morph);
    }
    sAnim = anim;
    sFrame = 0.0f;
    sPrevFrame = 0.0f;
    sUpperAnim = anim;
    sUpperFrame = 0.0f;
    sUpperPrevFrame = 0.0f;
    SetHands(IsGrippingAnim(anim));
    SetFace(anim);
}

// setUpperAnimeAndSe: only the upper layer changes; its new clip shows the body's own hands and its own face.
static void PlayUpperAnim(MidnaAnim anim) {
    SnapshotMorph(MIDNA_MORPH);
    sUpperAnim = anim;
    sUpperFrame = anim == sAnim ? sFrame : 0.0f;
    sUpperPrevFrame = sUpperFrame;
    SetHands(IsGrippingAnim(anim));
    SetFace(anim);
}

// setAnm's switch effects: her disappearing sound, and the wolf's flinch as she lands on its back.
static void StartAnim(MidnaAnim anim, f32 morph) {
    if (anim == MD_RETURN) {
        PlayVoice("MIDNA_DISAPPEAR");
    } else if (anim == MD_LEADTOWAITA) {
        RequestWolfMidnaRideShock();
    }
    PlayAnim(anim, morph);
}

// setAnm's chain for a Midna riding the wolf outside TP's events; she is never tired in OoT.
static MidnaAnim ChooseAnim(MidnaCode code, bool* isInstant) {
    *isInstant = false;
    if (code == CODE_WOLF_DEAD) {
        sIsRelanding = false;
        return MD_WLDIEA;
    }
    if (code == CODE_WOLF_SWIM_DEAD) {
        sIsRelanding = false;
        *isInstant = true;
        return MD_WLSWIMDIE;
    }
    if (sIsRelanding) {
        *isInstant = true;
        if (sAnim == MD_LEADTOWAITA && IsAnimStopped()) {
            sIsRelanding = false;
        }
        return MD_LEADTOWAITA;
    }
    if (IsDashMode()) {
        bool isClinging = (sAnim == MD_CLINGST && IsAnimStopped()) || sAnim == MD_CLING;
        return isClinging ? MD_CLING : MD_CLINGST;
    }
    if (IsDisappearing(code)) {
        *isInstant = true;
        return MD_RETURN;
    }
    if (IsDomeUp()) {
        sIsIdleVariant = false;
        return MD_WAITA;
    }
    switch (code) {
        case CODE_LOOK_AROUND:
            if ((sAnim == MD_ENTRANCE && IsAnimStopped()) || sAnim == MD_SWAITB) {
                *isInstant = true;
                return MD_SWAITB;
            }
            return MD_ENTRANCE;
        case CODE_ROPE_WAIT:
            return MD_ROPEWAIT;
        case CODE_ROPE_MOVE:
            return MD_ROPEFALTER;
        case CODE_CLING:
            return MD_CLING;
        case CODE_LOW_CLING:
            return MD_CLINGB;
        case CODE_PANIC:
            return MD_PANIC;
        default:
            break;
    }
    if (!sIsIdleVariant && sAnim == MD_SWAITB && !IsAnimStopped()) {
        return MD_SWAITB;
    }
    return MD_WAITA;
}

static MidnaAnim PickIdleVariant(void) {
    f32 roll = Rand_ZeroFloat(fabsf(gWolf.speedF) < IDLE_STILL_SPEED ? 5.0f : 4.0f);
    if (roll < 1.0f) {
        return MD_WAITB;
    }
    if (roll < 2.0f) {
        return MD_SWAITB;
    }
    if (roll < 3.0f) {
        return MD_SWAITD;
    }
    return roll < 4.0f ? MD_LOOKABOUT : MD_HIT;
}

// The "service wait": standing on a still wolf she now and then stretches, looks about or pats it.
static void UpdateIdleVariant(void) {
    bool isEvent = IsEventRunning();
    if (sIsIdleVariant) {
        bool isOver = IsAnimStopped() || sNeck.x != 0 || sNeck.y != 0 || isEvent ||
                      (sAnim == MD_SWAITC && fabsf(gWolf.speedF) > IDLE_STILL_SPEED);
        if (isOver) {
            sIsIdleVariant = false;
            PlayAnim(MD_WAITA, MIDNA_MORPH);
        } else if (sAnim == MD_SWAITB && DidPass(SWAITB_CHAIN_FRAME) && fabsf(gWolf.speedF) < IDLE_STILL_SPEED &&
                   Rand_ZeroOne() < SWAITB_CHAIN_CHANCE) {
            PlayAnim(MD_SWAITC, 0.0f);
        }
        return;
    }
    bool isLookingAway = sNeck.x != 0 || sNeck.y != 0;
    if (!isEvent && !isLookingAway && Rand_ZeroOne() < IDLE_CHANCE * TpTicks()) {
        sIsIdleVariant = true;
        PlayAnim(PickIdleVariant(), MIDNA_MORPH);
    }
}

// setAnm under the lock dome: the upper body plays md_waittp, gripping the right hand at 9 and the left at 12.
static void UpdateDomeUpperAnim(void) {
    if (sUpperAnim != MD_WAITTP) {
        PlayUpperAnim(MD_WAITTP);
        return;
    }
    if (DidUpperPass(WAITTP_RIGHT_GRIP_FRAME)) {
        SetHand(1, true);
    } else if (DidUpperPass(WAITTP_LEFT_GRIP_FRAME)) {
        SetHand(0, true);
    }
}

static void UpdateAnimChoice(void) {
    MidnaCode code = GetWolfCode();
    bool isInstant;
    MidnaAnim anim = ChooseAnim(code, &isInstant);
    if (anim != MD_WAITA) {
        sIsIdleVariant = false;
    }
    if (anim != sAnim && !(sIsIdleVariant && anim == MD_WAITA)) {
        StartAnim(anim, isInstant ? 0.0f : MIDNA_MORPH);
    } else if (anim == MD_WAITA && IsDomeUp() && !IsEventRunning()) {
        UpdateDomeUpperAnim();
    } else if (sUpperAnim == MD_WAITTP) {
        PlayUpperAnim(sAnim);
    } else if (anim == MD_WAITA) {
        UpdateIdleVariant();
    }
    if (sUpperAnim == MD_SWAITD) {
        if (DidUpperPass(110.0f)) {
            SetHands(false);
        } else if (DidUpperPass(15.0f)) {
            SetHands(true);
        }
    }
}

// setMidnaNoDrawFlg: gone into the shadow she stays hidden until the wolf comes out, then hops back on.
static void UpdateHiding(void) {
    bool isGone = sAnim == MD_RETURN && IsAnimStopped();
    if (isGone) {
        sIsHidden = true;
        return;
    }
    if (!sIsHidden) {
        return;
    }
    sIsHidden = false;
    // Turning into the wolf, TP builds her model anew on its back: she is seated, not hopping on.
    if (IsWolfClip("wl_changeatow")) {
        PlayAnim(MD_WAITA, 0.0f);
        return;
    }
    sIsRelanding = true;
    StartAnim(MD_LEADTOWAITA, 0.0f);
}

static void UpdateDetach(void) {
    bool isDying = (sAnim == MD_WLDIEA && sFrame >= DIE_DETACH_FRAME) ||
                   (sAnim == MD_WLSWIMDIE && sFrame >= SWIM_DIE_DETACH_FRAME);
    if (isDying && !sIsDetached) {
        sDetachedSeat = sSeat;
    }
    sIsDetached = isDying;
}

static bool IsAimDisabled(void) {
    bool isFaceStill = sFace != 0 && strcmp(kFaces[sFace].btk, "md_fa.btk") != 0;
    return sAnim == MD_CLINGB || sAnim == MD_RETURN || isFaceStill || (!sIsIdleVariant && sAnim == MD_SWAITB);
}

static void ToMidnaSpace(const Vec3f* world, Vec3f* out) {
    MtxF inverse;
    SkinMatrix_Invert(&sSeat, &inverse);
    SkinMatrix_Vec3fMtxFMultXYZ(&inverse, (Vec3f*)world, out);
}

static bool GetEyeAim(bool hasTarget, s16 aimX, s16 aimY, f32* x, f32* y) {
    if (hasTarget) {
        *y = aimX * EYE_PER_UNIT;
        *x = aimY * EYE_PER_UNIT;
        return true;
    }
    if (GetWolfEyeMoveRateX() != 0.0f) {
        *y = 0.0f;
        *x = GetWolfEyeMoveRateX();
        return true;
    }
    if (IsEventRunning() || !sIsBlinkFace || fabsf(gWolf.speedF) >= STILL_SPEED) {
        return false;
    }
    if (sGlanceTimer > 0.0f) {
        sGlanceTimer -= TpTicks();
    } else {
        sGlanceTimer = EYE_GLANCE_MIN + Rand_ZeroFloat(EYE_GLANCE_RANGE);
        if (sGlance[0] != 0.0f || sGlance[1] != 0.0f) {
            bool isRecentring = Rand_ZeroOne() < 0.5f;
            s16 angle = (s16)(Atan2S(sGlance[0], sGlance[1]) + ((s32)Rand_ZeroFloat(3.0f) * 0x2000 + 0x6000));
            sGlance[0] = isRecentring ? 0.0f : Math_SinS(angle);
            sGlance[1] = isRecentring ? 0.0f : Math_CosS(angle);
        } else {
            s16 angle = (s16)((s32)Rand_ZeroFloat(8.0f) * 0x2000);
            sGlance[0] = Math_SinS(angle);
            sGlance[1] = Math_CosS(angle);
        }
    }
    *x = sGlance[0];
    *y = sGlance[1];
    return true;
}

// daMidna_c::setEyeMove: both irises swing up to a fifth of the texture, the far one less on a diagonal.
static void UpdateEyes(bool hasTarget, s16 aimX, s16 aimY) {
    f32 x;
    f32 y;
    sIsEyeMoving = GetEyeAim(hasTarget, aimX, aimY, &x, &y);
    if (!sIsEyeMoving) {
        return;
    }
    x = CLAMP(x, -1.0f, 1.0f);
    y = CLAMP(y, -1.0f, 1.0f);
    f32 target[2][2] = { { -EYE_SWING * x, EYE_SWING * y }, { EYE_SWING * x, EYE_SWING * y } };
    f32 length = sqrtf(x * x + y * y);
    if (length > 1.0f) {
        s32 far = x * y < 0.0f ? 1 : 0;
        target[far][0] *= fabsf(x) / length;
        target[far][1] *= fabsf(y) / length;
    }
    for (s32 eye = 0; eye < 2; eye++) {
        AddCalcF(&sEyeOffset[eye][0], target[eye][0], 0.5f, 0.1f, 0.03f);
        AddCalcF(&sEyeOffset[eye][1], target[eye][1], 0.5f, 0.1f, 0.03f);
    }
}

// daMidna_c::setNeckAngle: she looks where the wolf looks, half with her head and half with her eyes.
static void UpdateNeck(void) {
    Vec3f target;
    bool hasTarget = !IsAimDisabled() && GetWolfLookTarget(&target);
    s16 neckX = 0;
    s16 neckY = GetWolfProcNeckYaw();
    s16 eyeX = 0;
    s16 eyeY = 0;
    if (hasTarget) {
        Vec3f center;
        Vec3f eye;
        Vec3f aim;
        SkinMatrix_Vec3fMtxFMultXYZ(&sModel.boneWorld[MIDNA_HEAD_JOINT], (Vec3f*)&kHeadCenter, &center);
        SkinMatrix_Vec3fMtxFMultXYZ(&sModel.boneWorld[MIDNA_HEAD_JOINT], (Vec3f*)&kEye, &eye);
        ToMidnaSpace(&target, &aim);
        Vec3f gaze = { eye.x - center.x, eye.y - center.y, eye.z - center.z };
        aim.x -= center.x;
        aim.y -= center.y;
        aim.z -= center.z;
        s16 basePitch = (s16)(GetPitch(&gaze) - sNeck.x);
        s16 baseYaw = (s16)(Atan2S(gaze.x, gaze.z) - sNeck.y);
        s16 pitch = GetPitch(&aim);
        s16 yaw = Atan2S(aim.x, aim.z);
        if ((yaw > 0x7000 && sNeck.y < 0) || (yaw < -0x7000 && sNeck.y > 0)) {
            yaw = (s16)-yaw;
        }
        s16 clampedPitch = (s16)CLAMP(pitch, NECK_LIMIT_UP, NECK_LIMIT_DOWN);
        s16 clampedYaw = (s16)CLAMP(yaw, -NECK_LIMIT_SIDE, NECK_LIMIT_SIDE);
        neckX = (s16)((s16)(clampedPitch - basePitch) >> 1);
        neckY = (s16)((s16)(clampedYaw - baseYaw) >> 1);
        eyeX = (s16)(neckX + pitch - clampedPitch);
        eyeY = (s16)(neckY + yaw - clampedYaw);
    }
    AddCalcAngle(&sNeck.x, neckX, 3, 0x1000, 0x100);
    AddCalcAngle(&sNeck.y, neckY, 3, 0x1000, 0x100);
    UpdateEyes(hasTarget, eyeX, eyeY);
}

// setMatrix: standing up on the wolf's back she leans against half its slope.
static void UpdateBackbone(void) {
    bool isUpright = sAnim == MD_WAITA || sAnim == MD_WAITB || sAnim == MD_TALKA;
    AddCalcAngle(&sBackboneRoll, isUpright ? (s16) - (GetWolfBodyPitch() >> 1) : 0, 3, 0x800, 0x100);
}

static f32 GetFaceLength(s32 face) {
    f32 length = 0.0f;
    for (s32 i = 0; i < 2; i++) {
        s32 index = sFaceAnims[face][i];
        if (index >= 0) {
            length = MAX(length, sModel.textureAnimations[index].frameCount - 1.0f);
        }
    }
    return length;
}

// allAnimePlay: md_maba01 blinks at random; every other face follows her clip's frame.
static void UpdateFace(void) {
    f32 frame = sUpperFrame;
    if (sIsBlinkFace) {
        if (sBlinkFrame > 0.0f) {
            sBlinkFrame += TpTicks();
            if (sBlinkFrame > GetFaceLength(sFace)) {
                sBlinkFrame = 0.0f;
            }
        } else if (Rand_ZeroOne() < 0.012f * TpTicks()) {
            sBlinkFrame = TpTicks();
        }
        frame = sBlinkFrame;
    }
    for (s32 i = 0; i < 2; i++) {
        SkinnedModel_ApplyTextureAnimation(&sModel, sFaceAnims[sFace][i], frame);
    }
    if (!sIsEyeMoving) {
        return;
    }
    for (s32 eye = 0; eye < 2; eye++) {
        SkinnedModel_SetUvOffset(&sModel, sEyeballs[eye], sEyeOffset[eye][0], -sEyeOffset[eye][1]);
    }
}

static MidnaFoley GetFoley(void) {
    switch (sUpperAnim) {
        case MD_SWAITB:
            return DidUpperPass(24.0f) || DidUpperPass(99.0f) ? FOLEY_HIP : FOLEY_NONE;
        case MD_CLINGST:
            return DidUpperPass(11.0f) ? FOLEY_HIP : FOLEY_NONE;
        case MD_LEADTOWAITA:
            return DidUpperPass(2.0f) ? FOLEY_HIP : FOLEY_NONE;
        case MD_HIT:
            if (DidUpperPass(10.0f) || DidUpperPass(11.0f)) {
                return FOLEY_HAND;
            }
            return DidUpperPass(28.0f) || DidUpperPass(35.0f) ? FOLEY_LEG : FOLEY_NONE;
        case MD_SWAITC:
            if (DidUpperPass(2.0f)) {
                return FOLEY_LAND;
            }
            return DidUpperPass(67.0f) ? FOLEY_HIP : FOLEY_NONE;
        case MD_WAITTP:
            return DidUpperPass(WAITTP_RIGHT_GRIP_FRAME) || DidUpperPass(WAITTP_LEFT_GRIP_FRAME) ? FOLEY_HAND
                                                                                                 : FOLEY_NONE;
        case MD_DIGIN:
            return DidUpperPass(19.0f) || DidUpperPass(24.0f) || DidUpperPass(34.0f) ? FOLEY_HAND : FOLEY_NONE;
        default:
            return FOLEY_NONE;
    }
}

// daMidna_c::setSound: the clip's voice at its frame, a few second lines, and her body's foley.
static void PlaySounds(void) {
    const MidnaAnimData* data = &kAnims[sUpperAnim];
    if (data->voice != NULL && DidUpperPass(data->voiceFrame)) {
        PlayVoice(data->voice);
    }
    if (sUpperAnim == MD_SWAITB && DidUpperPass(83.0f)) {
        PlayVoice("MDN_V_SWAITB_3");
    } else if (sUpperAnim == MD_ROPEWAIT && DidUpperPass(66.0f)) {
        PlayVoice("MDN_V_ROPEWAIT_2");
    }
    MidnaFoley foley = GetFoley();
    if (foley != FOLEY_NONE) {
        PlayVoice(kFoley[foley][IsWolfSwimming() ? 1 : 0]);
    }
}

// md_waittp's mUpperBck loops back to frame 15, not 0; any other upper clip is the base one.
static void AdvanceUpperAnim(f32 ticks) {
    sUpperPrevFrame = sUpperFrame;
    if (sUpperAnim != MD_WAITTP) {
        sUpperFrame = sFrame;
        return;
    }
    f32 end = GetEndFrame(MD_WAITTP);
    sUpperFrame += ticks;
    if (sUpperFrame >= end) {
        sUpperFrame = WAITTP_LOOP_FRAME + fmodf(sUpperFrame - end, end - WAITTP_LOOP_FRAME);
    }
}

static void AdvanceMidnaAnim(void) {
    f32 ticks = TpTicks();
    f32 end = GetEndFrame(sAnim);
    sPrevFrame = sFrame;
    sFrame += ticks;
    if (kAnims[sAnim].loops) {
        sFrame = fmodf(sFrame, end);
    } else {
        sFrame = MIN(sFrame, end);
    }
    sMorphWeight = MAX(0.0f, sMorphWeight - sMorphStep * ticks);
    AdvanceUpperAnim(ticks);
}

static bool HasLockTarget(void) {
    return gWolf.lockCount > 0 && gWolf.locks[0] != NULL;
}

// setBodyPartMatrix: the big hands while the dome is up, the pointing one once md_waittp aims at a lock.
static HairHandShape GetHairHandShape(void) {
    if (!IsDomeUp()) {
        return HAIR_HAND_SMALL;
    }
    return sUpperAnim == MD_WAITTP && HasLockTarget() ? HAIR_HAND_POINTING : HAIR_HAND_BIG;
}

static void ChaseColor(f32* value, u8 target) {
    Math_StepToF(value, target, HAIR_COLOR_STEP * TpTicks());
}

// The draw sets C1 and K1 on md_hair and C1, K1, K2 on every hair hand; they chase their target 10 a frame.
static void UpdateHairHand(void) {
    HairHandShape shown = GetHairHandShape();
    const WolfEnvLerpColors* target = shown == HAIR_HAND_SMALL ? &kNormalHairColors : &kBigHairColors;
    const Color_RGB8* targets = &target->low;
    for (s32 shape = 0; shape < HAIR_HAND_COUNT; shape++) {
        SkinnedModel_ShowMaterial(&sModel, sHairHands[shape], shape == (s32)shown);
    }
    for (s32 i = 0; i < 3; i++) {
        ChaseColor(&sHairColors[i][0], targets[i].r);
        ChaseColor(&sHairColors[i][1], targets[i].g);
        ChaseColor(&sHairColors[i][2], targets[i].b);
    }
    WolfEnvLerpColors colors;
    Color_RGB8* out = &colors.low;
    for (s32 i = 0; i < 3; i++) {
        out[i].r = (u8)sHairColors[i][0];
        out[i].g = (u8)sHairColors[i][1];
        out[i].b = (u8)sHairColors[i][2];
    }
    SkinnedModel_SetEnvLerpColors(&sModel, sHairMaterial, &colors);
    for (s32 shape = 0; shape < HAIR_HAND_COUNT; shape++) {
        SkinnedModel_SetEnvLerpColors(&sModel, sHairHands[shape], &colors);
    }
}

// daMidna_c::execute, one game frame: play, choose the next clip, aim, then sound.
static void StepMidna(void) {
    AdvanceMidnaAnim();
    UpdateAnimChoice();
    UpdateHiding();
    UpdateDetach();
    UpdateBackbone();
    UpdateNeck();
    UpdateFace();
    UpdateHairHand();
    PlaySounds();
}

void UpdateMidna(void) {
    sPendingFrames++;
}

static void TurnLocal(WolfJointPose* pose, s16 x, s16 y, s16 z) {
    WolfBoneFrame turn = { 0.0f, 0.0f, 0.0f, ToDegrees(x), ToDegrees(y), ToDegrees(z), 1.0f, 1.0f, 1.0f };
    SkinnedModel_RotatePoseLocal(pose, &turn);
}

// baseModelCallBack swaps mUpperBck in after the root and back out after hand_R.
static bool IsUpperJoint(u32 bone) {
    return (bone > 0 && bone <= MIDNA_HAND_R_JOINT) || (s32)bone == sHairHandJoint;
}

// setBodyPartMatrix with FLG0_UNK_200000: hair_5 moved 6.5 along it, turned about its X axis toward the lock.
static void AimHairHand(WolfJointPose* out) {
    WolfJointPose aimed = { { HAIR_HAND_OFFSET, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 1.0f }, { 1.0f, 1.0f, 1.0f } };
    if (HasLockTarget()) {
        MtxF hand;
        SkinMatrix_MtxFMtxFMult(&sSeat, &sModel.boneWorld[MIDNA_HAIR_5_JOINT], &hand);
        Vec3f offset = { HAIR_HAND_OFFSET, 0.0f, 0.0f };
        Vec3f at;
        SkinMatrix_Vec3fMtxFMultXYZ(&hand, &offset, &at);
        const Vec3f* eye = &gWolf.locks[0]->focus.pos;
        s16 yaw = Atan2S(eye->x - at.x, eye->z - at.z);
        TurnLocal(&aimed, (s16)(yaw - gWolf.shapeYaw), 0, 0);
    }
    *out = aimed;
}

// daMidna_c::modelCallBack: the head turns toward her target, the back leans with the wolf.
static void SampleMidnaJoint(void* context, u32 bone, WolfJointPose* out) {
    if (IsUpperJoint(bone)) {
        SkinnedModel_SampleJoint(&sModel, GetMidnaClip(sUpperAnim), sUpperFrame, bone, out);
    } else {
        SkinnedModel_SampleJoint(&sModel, GetMidnaClip(sAnim), sFrame, bone, out);
    }
    if ((s32)bone == sHairHandJoint && sUpperAnim == MD_WAITTP) {
        AimHairHand(out);
    }
    if (sMorphWeight > 0.0f) {
        SkinnedModel_BlendJointPose(out, &sMorphPose[bone], sMorphWeight, out);
    }
    switch (bone) {
        case MIDNA_HEAD_JOINT:
            TurnLocal(out, 0, (s16)-sNeck.y, 0);
            TurnLocal(out, 0, 0, sNeck.x);
            break;
        case MIDNA_BACKBONE1_JOINT:
        case MIDNA_BACKBONE2_JOINT:
            TurnLocal(out, 0, 0, sBackboneRoll);
            break;
        default:
            break;
    }
}

// daMidna_c::setMatrix's wolf branch: the wolf's md joint turned onto her axes, her origin moved to the seat.
static void GetSeatMatrix(Actor* wolf, MtxF* out) {
    WolfBoneFrame turnFrame = { 0.0f, 0.0f, 0.0f, -90.0f, -90.0f, 0.0f, 1.0f, 1.0f, 1.0f };
    MtxF turn;
    SkinnedModel_BuildFrameMatrix(&turnFrame, &turn);
    MtxF turned;
    SkinMatrix_MtxFMtxFMult(&gWolfModel.boneWorld[MIDNA_JOINT], &turn, &turned);
    MtxF offset;
    SkinMatrix_SetTranslate(&offset, kMidnaSeatOffset.x, kMidnaSeatOffset.y, kMidnaSeatOffset.z);
    MtxF seat;
    SkinMatrix_MtxFMtxFMult(&turned, &offset, &seat);
    Vec3f origin = { 0.0f, 0.0f, 0.0f };
    const Vec3f* place = sAnim == MD_WLSWIMDIE ? &origin : &kMidnaSeat;
    Vec3f position;
    SkinMatrix_Vec3fMtxFMultXYZ(&seat, (Vec3f*)place, &position);
    seat.xw = position.x;
    seat.yw = position.y;
    seat.zw = position.z;
    SetActorModelMatrix(wolf);
    MtxF model;
    Matrix_Get(&model);
    SkinMatrix_MtxFMtxFMult(&model, &seat, out);
}

// getMtxHairTop: hair_5's matrix; setMidnaBindEffect aims the beam 100 along it.
bool GetMidnaHairTop(Vec3f* out) {
    if (!IsMidnaRiding() || !sIsLoaded || !sModel.hasPose || sIsHidden) {
        return false;
    }
    MtxF hairTop;
    SkinMatrix_MtxFMtxFMult(&sSeat, &sModel.boneWorld[MIDNA_HAIR_5_JOINT], &hairTop);
    Vec3f reach = { HAIR_TOP_REACH, 0.0f, 0.0f };
    SkinMatrix_Vec3fMtxFMultXYZ(&hairTop, &reach, out);
    return true;
}

// Midna reads the wolf's md joint of this frame, so she steps here, after the wolf is posed.
void DrawMidna(PlayState* play, Actor* wolf) {
    DrawWolfChain(play, wolf);
    if (!IsMidnaRiding() || !LoadMidna() || !gWolfModel.hasPose) {
        return;
    }
    if (!sIsDetached) {
        GetSeatMatrix(wolf, &sSeat);
    } else {
        sSeat = sDetachedSeat;
    }
    for (u32 step = MIN(sPendingFrames, MAX_STEPS_PER_DRAW); step > 0; step--) {
        StepMidna();
    }
    sPendingFrames = 0;
    if (sIsHidden) {
        return;
    }
    SkinnedModel_Pose(&sModel, SampleMidnaJoint, NULL);
    Matrix_Put(&sSeat);
    SkinnedModel_Draw(&sModel, play, MATRIX_NEWMTX(play->state.gfxCtx));
    WolfBind_Draw(play);
}
