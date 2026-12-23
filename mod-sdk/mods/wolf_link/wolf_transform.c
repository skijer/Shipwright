#include "wolf_transform.h"
#include "wolf_body.h"
#ifdef S2H_MOD
#include "overlays/effects/ovl_Effect_Ss_Kirakira/z_eff_ss_kirakira.h"
#else
#include "overlays/effects/ovl_Effect_Ss_KiraKira/z_eff_ss_kirakira.h"
#endif

// OoT's own all-fours clips stand in for TP's changeAtoW and changeWtoA, which drive another skeleton.
static const ALIGN_ASSET(2) char sCrouchAnim[] = "__OTR__objects/gameplay_keep/gPlayerAnim_link_child_tunnel_start";

static const ALIGN_ASSET(2) char sRiseAnim[] = "__OTR__objects/gameplay_keep/gPlayerAnim_link_child_tunnel_end";

#define LINK_CROUCH_END 24.0f

#define LINK_RISE_END 29.0f

#define LINK_CROUCH_MORPH (-3.0f)

#define MODEL_LOAD_FRAMES 3.0f

#define LINK_TO_WOLF_CANCEL_FRAME 23.0f

#define WOLF_CROUCH_MORPH 3.0f

#define FULL_TINT 64.0f

#define TINT_TO_DARKNESS 2.0f

#define SILHOUETTE_DARKNESS 255

#define GLOW_FRAMES 19.0f

#define GLOW_FILTER_WHITE 0x8000

#define GLOW_FILTER_SILENT_WHITE ((s16)0x80F8)

#define PITCH_PROBE_DISTANCE 100.0f

#define PITCH_PROBE_HEIGHT 300.0f

#define PITCH_LIMIT 0x31C7

#define LINK_IDLE_ROOT_X (-57)

#define LINK_IDLE_ROOT_Z 0

#define ANIM_FLAG_KEEP_CHILD_ROOT 4

#define ADULT_ROOT_STRETCH (1.0f / 0.64f - 1.0f)

#define WOLF_CHEST_JOINT 2

#define WOLF_ROOT_JOINT 0

#define ONLOOKER_NEAR 400.0f

#define ONLOOKER_FAR 5000.0f

#define ONLOOKER_FAR_ANGLE 0x4000

#define ONLOOKER_HEIGHT 700.0f

#define LINK_EYE_HEIGHT 100.0f

#define POOL_SHARE 0.2f

#define DUST_SCALE_PER_UNIT 20.0f

#define SPARKLE_SCALE_PER_UNIT (10000.0f / 14.0f)

#define JPA_SIZE_UNIT 25.0f

#define GATHER_RADIUS 400.0f

#define GATHER_SPEED 31.0f

#define GATHER_RATE 10.0f

#define GATHER_EMIT_END 19.0f

#define GATHER_LIFE 13.0f

#define GATHER_HALF_SIZE (1.25f * JPA_SIZE_UNIT)

#define GATHER_LIFESPAN 32.0f

#define STAR_FIRST_FRAME 5.0f

#define STAR_INTERVAL 2.0f

#define STAR_LAST_FRAME 10.0f

#define STAR_LIFE 20.0f

#define STAR_HALF_SIZE (40.0f * JPA_SIZE_UNIT)

#define STAR_ALPHA 90

#define STAR_LIFESPAN 30.0f

#define SHADE_ALPHA_SCALE 0.5f

#define SHADE_LIFESPAN 31.0f

#define SHED_RADIUS 25.0f

#define SHED_STRETCH 1.8f

#define SHED_HALF_SIZE (0.8f * JPA_SIZE_UNIT)

#define BURST_COUNT 100.0f

#define BURST_SPEED 20.0f

#define BURST_DRAG_FIT 0.6f

#define BURST_SPEED_SPREAD 0.75f

#define BURST_LIFE 30.0f

#define BURST_LIFE_SPREAD 0.5f

#define BURST_HALF_SIZE (0.5f * JPA_SIZE_UNIT)

#define BURST_RAISE 5.0f

#define DARK_MOTE_ALPHA 200

typedef enum {
    XFORM_IDLE,
    XFORM_LINK_START,
    XFORM_LINK_CROUCH,
    XFORM_SWAP_TO_WOLF,
    XFORM_WOLF_LOADING,
    XFORM_WOLF_RISE,
    XFORM_WOLF_CROUCH,
    XFORM_LINK_LOADING,
    XFORM_SWAP_TO_LINK,
    XFORM_LINK_RISE,
} XformPhase;

typedef enum {
    FOLEY_TRANSFORM,
    FOLEY_BODY,
    FOLEY_FLOOR,
} LinkFoleyKind;

typedef struct {
    f32 frame;
    f32 value;
} TpKey;

typedef struct {
    f32 frame;
    LinkFoleyKind kind;
} LinkFoley;

typedef struct {
    const char* anim;
    const TpKey* poseFrames;
    s32 poseFrameCount;
    const TpKey* rootZ;
    s32 rootZCount;
    const LinkFoley* foley;
    s32 foleyCount;
    f32 end;
} LinkHalf;

// A JPA level emitter that the proc refreshes every frame is born again once its last particle has died.
typedef struct {
    f32 age;
    f32 prevAge;
    f32 lifespan;
    f32 spawnDebt;
} LevelEmitter;

typedef struct {
    Vec3f pos;
    Vec3f velocity;
    f32 tpHalfSize;
    f32 tpLife;
} ShadowMote;

// TP frame of changeAtoW / changeWtoA -> frame of the OoT clip showing the same pose.
static const TpKey kCrouchPose[] = { { 0, 0 }, { 7, 7 }, { 12, 13 }, { 17, 19 }, { 24, 24 } };

static const TpKey kRisePose[] = { { 0, 40 }, { 8, 48 }, { 16, 52 }, { 22, 62 }, { 29, 70 } };

// The center joint's Z in changeAtoW / changeWtoA: TP moves the actor by it and keeps the body on l_waitBaseAnime.
static const TpKey kCrouchRootZ[] = { { 0, 5.0f },   { 5, 5.7f },   { 6, 6.5f },   { 7, 9.9f },
                                      { 8, 13.9f },  { 9, 14.3f },  { 10, 15.4f }, { 11, 19.1f },
                                      { 13, 26.5f }, { 17, 41.1f }, { 20, 41.5f }, { 24, 40.1f } };

static const TpKey kRiseRootZ[] = { { 0, -45.9f },  { 2, -45.0f },  { 8, -44.0f },  { 9, -46.3f },  { 10, -51.7f },
                                    { 11, -59.6f }, { 12, -66.3f }, { 13, -71.6f }, { 16, -85.0f }, { 17, -86.3f },
                                    { 18, -84.6f }, { 21, -69.7f }, { 22, -66.3f }, { 23, -64.5f }, { 29, -61.3f } };

// The clips' own sound tables: Z2SE_AL_TRANSFORM_A_TO_W, then the FN_*_DUMMY foley the floor replaces.
static const LinkFoley kCrouchFoley[] = { { 1, FOLEY_TRANSFORM }, { 9, FOLEY_BODY }, { 15, FOLEY_FLOOR } };

static const LinkFoley kRiseFoley[] = {
    { 1, FOLEY_BODY }, { 4, FOLEY_FLOOR }, { 8, FOLEY_FLOOR }, { 17, FOLEY_BODY }, { 22, FOLEY_FLOOR },
};

static const LinkHalf kCrouchHalf = {
    sCrouchAnim,
    kCrouchPose,
    ARRAY_COUNT(kCrouchPose),
    kCrouchRootZ,
    ARRAY_COUNT(kCrouchRootZ),
    kCrouchFoley,
    ARRAY_COUNT(kCrouchFoley),
    LINK_CROUCH_END,
};

static const LinkHalf kRiseHalf = {
    sRiseAnim,
    kRisePose,
    ARRAY_COUNT(kRisePose),
    kRiseRootZ,
    ARRAY_COUNT(kRiseRootZ),
    kRiseFoley,
    ARRAY_COUNT(kRiseFoley),
    LINK_RISE_END,
};

// ZI_J_ATOW_A's global prm alpha, ZI_J_ATOW_C's, and ZI_J_WTOA_B's rate, speed, life and size keys.
static const TpKey kGatherAlpha[] = { { 0, 0 }, { 5, 200 }, { 28, 200 }, { 35, 0 } };

static const TpKey kShadeAlpha[] = { { 0, 0 }, { 6, 180 }, { 30, 0 } };

static const TpKey kShedRate[] = { { 0, 6.0f }, { 20, 5.0f }, { 30, 3.0f } };

static const TpKey kShedSpeed[] = { { 0, 3.0f }, { 10, 2.0f } };

static const TpKey kShedLife[] = { { 0, 20.0f }, { 10, 30.0f } };

static const TpKey kShedScale[] = { { 0, 0.25f }, { 10, 0.8f } };

static XformPhase sPhase;
static f32 sFrame;
static f32 sPrevFrame;
static f32 sHoldY;
static s16 sStartPitch;
static Vec3f sLinkChest;
static Vec3f sWolfChest;
static bool sOwnsScreenFill;
static WolfAnim sWolfRiseAnim = WANM_NONE;
static WolfAnim sWolfCrouchAnim = WANM_NONE;
static LevelEmitter sGatherEmitter = { 0.0f, 0.0f, GATHER_LIFESPAN, 0.0f };
static LevelEmitter sStarEmitter = { 0.0f, 0.0f, STAR_LIFESPAN, 0.0f };
static LevelEmitter sShadeEmitter = { 0.0f, 0.0f, SHADE_LIFESPAN, 0.0f };
static LevelEmitter sShedEmitter = { 0.0f, 0.0f, 0.0f, 0.0f };

static void UpdateLinkHalf(Player* player, PlayState* play);
static void UpdateWolfHalf(PlayState* play, WolfBody* body, const WolfInput* in);

static const WolfModuleProc kMetamorphose = { "wolf_metamorphose", UpdateWolfHalf, 0 };

static f32 SampleKeys(const TpKey* keys, s32 count, f32 frame) {
    if (frame <= keys[0].frame) {
        return keys[0].value;
    }
    for (s32 i = 1; i < count; i++) {
        if (frame <= keys[i].frame) {
            f32 t = (frame - keys[i - 1].frame) / (keys[i].frame - keys[i - 1].frame);
            return keys[i - 1].value + (keys[i].value - keys[i - 1].value) * t;
        }
    }
    return keys[count - 1].value;
}

static bool DidPass(f32 prev, f32 current, f32 frame) {
    return prev < frame && current >= frame;
}

static bool IsLinkHalf(void) {
    return sPhase == XFORM_LINK_CROUCH || sPhase == XFORM_LINK_RISE;
}

static bool IsWolfHalf(void) {
    return sPhase == XFORM_WOLF_LOADING || sPhase == XFORM_WOLF_RISE || sPhase == XFORM_WOLF_CROUCH ||
           sPhase == XFORM_LINK_LOADING;
}

static bool IsGathering(void) {
    return sPhase >= XFORM_LINK_CROUCH && sPhase <= XFORM_WOLF_RISE;
}

static bool IsShedding(void) {
    return sPhase >= XFORM_WOLF_CROUCH && sPhase <= XFORM_SWAP_TO_LINK;
}

static bool HasWolfSound(const char* name) {
    size_t length = strlen(name);
    for (u32 i = 0; i < gSoundCount; i++) {
        if (strncmp(gSounds[i].name, name, length) == 0 &&
            (gSounds[i].name[length] == '\0' || gSounds[i].name[length] == '_')) {
            return true;
        }
    }
    return false;
}

static void MoveForward(Actor* actor, f32 tpDistance) {
    f32 distance = TpLength(tpDistance);
    actor->world.pos.x += Math_SinS(actor->shape.rot.y) * distance;
    actor->world.pos.z += Math_CosS(actor->shape.rot.y) * distance;
}

// The ground 100 ahead sets the pitch the body leans to; past 70 degrees it is a wall and the body stays level.
static s16 MeasureSlopePitch(PlayState* play, Player* player) {
    CollisionPoly* poly;
    Vec3f probe = player->actor.world.pos;
    probe.x += Math_SinS(player->actor.shape.rot.y) * TpLength(PITCH_PROBE_DISTANCE);
    probe.z += Math_CosS(player->actor.shape.rot.y) * TpLength(PITCH_PROBE_DISTANCE);
    probe.y += TpLength(PITCH_PROBE_HEIGHT);
    f32 groundY = BgCheck_EntityRaycastFloor1(&play->colCtx, &poly, &probe);
    if (groundY <= BGCHECK_Y_MIN) {
        return 0;
    }
    s16 pitch = Math_Atan2S(TpLength(PITCH_PROBE_DISTANCE), player->actor.world.pos.y - groundY);
    return ABS(pitch) > PITCH_LIMIT ? 0 : pitch;
}

static void PlayFloorSfx(PlayState* play, Player* player, u16 baseSfx) {
    if (player->actor.floorPoly == NULL) {
        Player_PlaySfx(&player->actor, baseSfx);
        return;
    }
    u16 surface = SurfaceType_GetSfx(&play->colCtx, player->actor.floorPoly, player->actor.floorBgId);
    Player_PlaySfx(&player->actor, baseSfx + surface);
}

// Z2SE_AL_TRANSFORM_A_TO_W rides on Link's clip, outside the wolf's extracted sounds until the blob carries it.
static void PlayTransformSound(Player* player) {
    if (HasWolfSound("AL_TRANSFORM_A_TO_W")) {
        PlayVoice("AL_TRANSFORM_A_TO_W");
        return;
    }
    Player_PlaySfx(&player->actor, NA_SE_PL_MAGIC_WIND_WARP);
}

static void PlayFoley(PlayState* play, Player* player, LinkFoleyKind kind) {
    switch (kind) {
        case FOLEY_TRANSFORM:
            PlayTransformSound(player);
            break;
        case FOLEY_BODY:
            PlayFloorSfx(play, player, NA_SE_PL_BOUND);
            break;
        case FOLEY_FLOOR:
            PlayFloorSfx(play, player, NA_SE_PL_WALK_GROUND);
            break;
        default:
            break;
    }
}

static const LinkHalf* GetLinkHalf(void) {
    return sPhase == XFORM_LINK_CROUCH ? &kCrouchHalf : &kRiseHalf;
}

// The crawl clips are child-sized with the child root scaling off; an adult is lifted back to his own hip height.
static void PoseLink(PlayState* play, Player* player, const LinkHalf* half) {
    SkelAnime* skelAnime = &player->skelAnime;
    skelAnime->curFrame = SampleKeys(half->poseFrames, half->poseFrameCount, sFrame);
    LinkAnimation_Update(play, skelAnime);
    skelAnime->jointTable[0].x = LINK_IDLE_ROOT_X;
    skelAnime->jointTable[0].z = LINK_IDLE_ROOT_Z;
    f32 stretch = LINK_IS_ADULT ? ADULT_ROOT_STRETCH : 0.0f;
    player->actor.shape.yOffset = (1.0f - skelAnime->morphWeight) * skelAnime->jointTable[0].y * stretch;
}

static void LeanLink(Player* player) {
    f32 lean;
    if (sPhase == XFORM_LINK_CROUCH) {
        lean = CLAMP((sFrame - 8.0f) / 5.0f, 0.0f, 1.0f);
    } else {
        lean = 1.0f - CLAMP((sFrame - 13.0f) / 4.0f, 0.0f, 1.0f);
    }
    player->actor.shape.rot.x = (s16)(lean * sStartPitch);
}

static void ResetLinkBody(Player* player) {
    player->actor.shape.yOffset = 0.0f;
    player->actor.shape.rot.x = 0;
    player->skelAnime.movementFlags = 0;
    player->stateFlags1 &= ~(PLAYER_STATE1_IN_ITEM_CS | PLAYER_STATE1_IN_CUTSCENE);
}

static void StartLinkHalf(PlayState* play, Player* player, f32 morph) {
    const LinkHalf* half = GetLinkHalf();
    Player_SetupAction(play, player, UpdateLinkHalf, 0);
    LinkAnimation_Change(play, &player->skelAnime, (LinkAnimationHeader*)half->anim, 0.0f,
                         SampleKeys(half->poseFrames, half->poseFrameCount, 0.0f),
                         Animation_GetLastFrame((void*)half->anim), ANIMMODE_ONCE, morph);
    player->skelAnime.movementFlags = ANIM_FLAG_KEEP_CHILD_ROOT;
    player->stateFlags1 |= PLAYER_STATE1_IN_ITEM_CS | PLAYER_STATE1_IN_CUTSCENE;
    WOLF_PLAYER_SPEED(player) = 0.0f;
    sFrame = 0.0f;
    sPrevFrame = 0.0f;
}

// TP swaps the model where the wolf's base pose would put its body: l_wolfBaseAnime.z behind the actor.
static void FinishLinkHalf(PlayState* play, Player* player) {
    ResetLinkBody(player);
    if (sPhase == XFORM_LINK_CROUCH) {
        MoveForward(&player->actor, -BASE_ROOT_Z);
        sPhase = XFORM_SWAP_TO_WOLF;
        return;
    }
    sPhase = XFORM_IDLE;
    func_80839FFC(player, play);
}

static void UpdateLinkHalf(Player* player, PlayState* play) {
    if (!IsLinkHalf()) {
        func_80839FFC(player, play);
        return;
    }
    const LinkHalf* half = GetLinkHalf();
    WOLF_PLAYER_SPEED(player) = 0.0f;
    if (sFrame >= half->end) {
        FinishLinkHalf(play, player);
        return;
    }
    sPrevFrame = sFrame;
    sFrame = MIN(sFrame + TpTicks(), half->end);
    PoseLink(play, player, half);
    LeanLink(player);
    MoveForward(&player->actor, SampleKeys(half->rootZ, half->rootZCount, sFrame) -
                                    SampleKeys(half->rootZ, half->rootZCount, sPrevFrame));
    for (s32 i = 0; i < half->foleyCount; i++) {
        if (DidPass(sPrevFrame, sFrame, half->foley[i].frame)) {
            PlayFoley(play, player, half->foley[i].kind);
        }
    }
    sLinkChest = player->bodyPartsPos[PLAYER_BODYPART_TORSO];
}

// procCoMetamorphose keeps the actor at its height when it stands on nothing.
static void HoldAltitude(WolfBody* body) {
    gWolf.gravity = 0.0f;
    if (IsOnGround(body)) {
        sHoldY = body->actor->world.pos.y;
        return;
    }
    body->actor->world.pos.y = sHoldY;
    body->actor->velocity.y = 0.0f;
}

// With l_wolfBaseAnime as the base pose the clip's root travel moves the actor, not the drawn body.
static void ApplyWolfRootMotion(WolfBody* body) {
    if (!gWolf.rootOverride || gWolf.clip == NULL || gWolf.frame == gWolf.prevFrame) {
        return;
    }
    WolfJointPose from;
    WolfJointPose to;
    SkinnedModel_SampleJoint(&gWolfModel, gWolf.clip, gWolf.prevFrame, WOLF_ROOT_JOINT, &from);
    SkinnedModel_SampleJoint(&gWolfModel, gWolf.clip, gWolf.frame, WOLF_ROOT_JOINT, &to);
    f32 x = TpLength(to.translation[0] - from.translation[0]);
    f32 z = TpLength(to.translation[2] - from.translation[2]);
    f32 sin = Math_SinS(gWolf.shapeYaw);
    f32 cos = Math_CosS(gWolf.shapeYaw);
    body->actor->world.pos.x += x * cos + z * sin;
    body->actor->world.pos.z += -x * sin + z * cos;
}

static void EndTransform(void) {
    sPhase = XFORM_IDLE;
}

static void StepWolfRise(PlayState* play, WolfBody* body, const WolfInput* in) {
    if (IsAnimDone()) {
        EndTransform();
        NextAction(play, body, in, false);
        return;
    }
    bool wantsCancel = IsInputOn(in) || in->aPress;
    if (gWolf.frame > LINK_TO_WOLF_CANCEL_FRAME && wantsCancel && NextAction(play, body, in, true)) {
        EndTransform();
    }
}

static void StepModelLoad(XformPhase next) {
    sFrame += TpTicks();
    if (sFrame < MODEL_LOAD_FRAMES) {
        return;
    }
    sFrame = 0.0f;
    sPhase = next;
    if (next == XFORM_WOLF_RISE) {
        SetAnim(sWolfRiseAnim, 1.0f, 0.0f, -1.0f, 0.0f);
    }
}

static void UpdateWolfHalf(PlayState* play, WolfBody* body, const WolfInput* in) {
    gWolf.speedF = 0.0f;
    HoldAltitude(body);
    ApplyWolfRootMotion(body);
    GetJointWorldPos(body->actor, WOLF_CHEST_JOINT, &sWolfChest);
    switch (sPhase) {
        case XFORM_WOLF_LOADING:
            StepModelLoad(XFORM_WOLF_RISE);
            break;
        case XFORM_WOLF_RISE:
            StepWolfRise(play, body, in);
            break;
        case XFORM_WOLF_CROUCH:
            if (IsAnimDone()) {
                sFrame = 0.0f;
                sPhase = XFORM_LINK_LOADING;
            }
            break;
        case XFORM_LINK_LOADING:
            StepModelLoad(XFORM_SWAP_TO_LINK);
            break;
        case XFORM_SWAP_TO_LINK:
            break;
        default:
            EndTransform();
            NextAction(play, body, in, false);
            break;
    }
}

static f32 GetTint(void) {
    switch (sPhase) {
        case XFORM_LINK_CROUCH:
            if (sFrame < 9.0f) {
                return -15.0f * sFrame / 9.0f;
            }
            return -(15.0f + 49.0f * MIN(1.0f, 0.2f * (sFrame - 9.0f)));
        case XFORM_SWAP_TO_WOLF:
        case XFORM_WOLF_LOADING:
        case XFORM_LINK_LOADING:
        case XFORM_SWAP_TO_LINK:
            return -SILHOUETTE_DARKNESS;
        case XFORM_WOLF_RISE:
            return -FULL_TINT * MAX(0.0f, 1.0f - gWolf.frame / 26.0f);
        case XFORM_WOLF_CROUCH:
            return -FULL_TINT * gWolf.frame / 14.0f;
        default:
            return 0.0f;
    }
}

u8 WolfTransform_GetDarkness(void) {
    f32 tint = GetTint();
    if (tint <= -SILHOUETTE_DARKNESS) {
        return SILHOUETTE_DARKNESS;
    }
    return (u8)CLAMP(-tint * TINT_TO_DARKNESS, 0.0f, 255.0f);
}

static void AgeEmitter(LevelEmitter* emitter) {
    emitter->prevAge = emitter->age;
    emitter->age += TpTicks();
    if (emitter->lifespan > 0.0f && emitter->age >= emitter->lifespan) {
        emitter->age = 0.0f;
        emitter->prevAge = -1.0f;
    }
}

static void ResetEmitter(LevelEmitter* emitter) {
    emitter->age = 0.0f;
    emitter->prevAge = -1.0f;
    emitter->spawnDebt = 0.0f;
}

// OoT has 85 effect slots for the whole scene: TP's particle counts are thinned to a share of it.
static s32 TakeSpawnCount(LevelEmitter* emitter, f32 tpRate) {
    emitter->spawnDebt += tpRate * POOL_SHARE * TpTicks();
    s32 count = (s32)emitter->spawnDebt;
    emitter->spawnDebt -= count;
    return count;
}

static void GetRandomDirection(Vec3f* out) {
    s16 yaw = (s16)(Rand_ZeroOne() * 0x10000);
    f32 y = Rand_CenteredFloat(2.0f);
    f32 ring = sqrtf(MAX(0.0f, 1.0f - y * y));
    out->x = Math_SinS(yaw) * ring;
    out->y = y;
    out->z = Math_CosS(yaw) * ring;
}

static void SpawnShadowMote(PlayState* play, ShadowMote* mote, u8 alpha) {
    Color_RGBA8 black = { 0, 0, 0, alpha };
    Vec3f still = { 0.0f, 0.0f, 0.0f };
    s16 life = MAX(1, TpFrames(mote->tpLife));
    s16 scale = (s16)MIN(TpLength(mote->tpHalfSize) * DUST_SCALE_PER_UNIT, 32767.0f);
    EffectSsDust_Spawn(play, 0, &mote->pos, &mote->velocity, &still, &black, &black, scale, (s16)(-scale / (2 * life)),
                       life, 0);
}

// ZI_J_ATOW_A: black streaks born on a 400 sphere around Link's chest, rushing into it.
static void EmitGatheringStreaks(PlayState* play) {
    if (sGatherEmitter.age >= GATHER_EMIT_END) {
        return;
    }
    u8 alpha = (u8)SampleKeys(kGatherAlpha, ARRAY_COUNT(kGatherAlpha), sGatherEmitter.age);
    s32 count = TakeSpawnCount(&sGatherEmitter, GATHER_RATE);
    for (s32 i = 0; i < count; i++) {
        Vec3f direction;
        GetRandomDirection(&direction);
        ShadowMote mote;
        mote.pos.x = sLinkChest.x + direction.x * TpLength(GATHER_RADIUS);
        mote.pos.y = sLinkChest.y + direction.y * TpLength(GATHER_RADIUS);
        mote.pos.z = sLinkChest.z + direction.z * TpLength(GATHER_RADIUS);
        mote.velocity.x = -direction.x * TpSpeed(GATHER_SPEED);
        mote.velocity.y = -direction.y * TpSpeed(GATHER_SPEED);
        mote.velocity.z = -direction.z * TpSpeed(GATHER_SPEED);
        mote.tpHalfSize = GATHER_HALF_SIZE;
        mote.tpLife = GATHER_LIFE;
        SpawnShadowMote(play, &mote, alpha);
    }
}

// ZI_J_ATOW_B: a black star a few times over the change, translucent and huge around the body.
static void EmitGatheringStars(PlayState* play) {
    bool isStarFrame = false;
    for (f32 frame = STAR_FIRST_FRAME; frame <= STAR_LAST_FRAME; frame += STAR_INTERVAL) {
        isStarFrame |= DidPass(sStarEmitter.prevAge, sStarEmitter.age, frame);
    }
    if (!isStarFrame) {
        return;
    }
    EffectSsKiraKiraInitParams star = { 0 };
    star.pos = sLinkChest;
    star.primColor = (Color_RGBA8){ 0, 0, 0, 255 };
    star.envColor = (Color_RGBA8){ 0, 0, 0, STAR_ALPHA };
    star.scale = (s16)MIN(TpLength(STAR_HALF_SIZE) * SPARKLE_SCALE_PER_UNIT, 32767.0f);
    star.life = MAX(1, TpFrames(STAR_LIFE));
    star.yaw = (s16)(Rand_ZeroOne() * 0x10000);
    EffectSs_Spawn(play, EFFECT_SS_KIRAKIRA, 128, &star);
}

// ZI_J_ATOW_C is a black particle the size of the screen.
static void SetScreenShade(PlayState* play, u8 alpha) {
    if (alpha == 0) {
        if (sOwnsScreenFill) {
            play->envCtx.fillScreen = false;
            sOwnsScreenFill = false;
        }
        return;
    }
    play->envCtx.fillScreen = true;
    play->envCtx.screenFillColor[0] = 0;
    play->envCtx.screenFillColor[1] = 0;
    play->envCtx.screenFillColor[2] = 0;
    play->envCtx.screenFillColor[3] = alpha;
    sOwnsScreenFill = true;
}

static void EmitGathering(PlayState* play) {
    AgeEmitter(&sGatherEmitter);
    AgeEmitter(&sStarEmitter);
    AgeEmitter(&sShadeEmitter);
    EmitGatheringStreaks(play);
    EmitGatheringStars(play);
    f32 shade = SampleKeys(kShadeAlpha, ARRAY_COUNT(kShadeAlpha), sShadeEmitter.age) * SHADE_ALPHA_SCALE;
    SetScreenShade(play, (u8)shade);
}

// ZI_J_WTOA_B: black flakes peel off the wolf's chest, slowly, as long as the wolf is there.
static void EmitShedding(PlayState* play) {
    AgeEmitter(&sShedEmitter);
    f32 age = sShedEmitter.age;
    s32 count = TakeSpawnCount(&sShedEmitter, SampleKeys(kShedRate, ARRAY_COUNT(kShedRate), age));
    s16 yaw = gWolf.shapeYaw;
    for (s32 i = 0; i < count; i++) {
        Vec3f direction;
        GetRandomDirection(&direction);
        f32 forward = direction.z * SHED_STRETCH;
        ShadowMote mote;
        mote.pos.x = sWolfChest.x + TpLength(SHED_RADIUS) * (direction.x * Math_CosS(yaw) + forward * Math_SinS(yaw));
        mote.pos.y = sWolfChest.y + TpLength(SHED_RADIUS) * direction.y;
        mote.pos.z = sWolfChest.z + TpLength(SHED_RADIUS) * (forward * Math_CosS(yaw) - direction.x * Math_SinS(yaw));
        f32 speed = TpSpeed(SampleKeys(kShedSpeed, ARRAY_COUNT(kShedSpeed), age));
        mote.velocity = (Vec3f){ direction.x * speed, direction.y * speed, direction.z * speed };
        mote.tpHalfSize = SHED_HALF_SIZE * SampleKeys(kShedScale, ARRAY_COUNT(kShedScale), age);
        mote.tpLife = SampleKeys(kShedLife, ARRAY_COUNT(kShedLife), age);
        SpawnShadowMote(play, &mote, DARK_MOTE_ALPHA);
    }
}

// ZI_J_WTOA_A: Link bursts out of the wolf's shadow; OoT's dust knows no drag, so the speed is cut to TP's reach.
static void EmitBurst(PlayState* play) {
    s32 count = (s32)(BURST_COUNT * POOL_SHARE);
    for (s32 i = 0; i < count; i++) {
        Vec3f direction;
        GetRandomDirection(&direction);
        f32 speed = TpSpeed(BURST_SPEED * BURST_DRAG_FIT) * (1.0f + BURST_SPEED_SPREAD * Rand_CenteredFloat(2.0f));
        ShadowMote mote;
        mote.pos = sWolfChest;
        mote.pos.y += TpLength(BURST_RAISE);
        mote.velocity = (Vec3f){ direction.x * speed, direction.y * speed, direction.z * speed };
        mote.tpHalfSize = BURST_HALF_SIZE;
        mote.tpLife = BURST_LIFE * (1.0f - BURST_LIFE_SPREAD * Rand_ZeroOne());
        SpawnShadowMote(play, &mote, DARK_MOTE_ALPHA);
    }
}

static void StepEffects(PlayState* play) {
    if (IsGathering()) {
        EmitGathering(play);
    } else {
        SetScreenShade(play, 0);
    }
    if (IsShedding()) {
        EmitShedding(play);
    }
}

static void ResetEffects(void) {
    ResetEmitter(&sGatherEmitter);
    ResetEmitter(&sStarEmitter);
    ResetEmitter(&sShadeEmitter);
    ResetEmitter(&sShedEmitter);
}

static bool IsOnlooker(PlayState* play, Actor* npc, Player* player) {
    Vec3f eye = player->actor.world.pos;
    eye.y += TpLength(LINK_EYE_HEIGHT);
    bool isPartner = gPartner != NULL && npc == &gPartner->actor;
    if (isPartner || npc->update == NULL || fabsf(eye.y - npc->focus.pos.y) > TpLength(ONLOOKER_HEIGHT)) {
        return false;
    }
    f32 distance = Math_Vec3f_DistXZ(&npc->focus.pos, &eye);
    s16 facing = (s16)(Actor_WorldYawTowardActor(npc, &player->actor) - npc->shape.rot.y);
    bool isNear = distance <= TpLength(ONLOOKER_NEAR);
    bool isFacingFar = distance <= TpLength(ONLOOKER_FAR) && ABS(facing) <= ONLOOKER_FAR_ANGLE;
    if (!isNear && !isFacingFar) {
        return false;
    }
    Vec3f hit;
    CollisionPoly* poly;
    s32 bgId;
    return !BgCheck_EntityLineTest1(&play->colCtx, &npc->focus.pos, &eye, &hit, &poly, true, true, true, true, &bgId);
}

bool WolfTransform_IsWatched(PlayState* play, Player* player) {
    for (Actor* npc = WOLF_FIRST_ACTOR(play, ACTORCAT_NPC); npc != NULL; npc = npc->next) {
        if (IsOnlooker(play, npc, player)) {
            return true;
        }
    }
    return false;
}

bool WolfTransform_IsActive(void) {
    return sPhase != XFORM_IDLE;
}

bool WolfTransform_IsArriving(void) {
    return sPhase == XFORM_SWAP_TO_WOLF;
}

bool WolfTransform_IsLeaving(void) {
    return sPhase == XFORM_SWAP_TO_LINK;
}

static bool HasWolfClips(void) {
    if (!LoadAssets()) {
        return false;
    }
    sWolfRiseAnim = FindWolfAnim("wl_changeatow");
    sWolfCrouchAnim = FindWolfAnim("wl_changewtoa");
    return sWolfRiseAnim != WANM_NONE && sWolfCrouchAnim != WANM_NONE;
}

bool WolfTransform_StartToWolf(PlayState* play, Player* player) {
    if (!HasWolfClips()) {
        return false;
    }
    ResetEffects();
    sLinkChest = player->bodyPartsPos[PLAYER_BODYPART_TORSO];
    sStartPitch = MeasureSlopePitch(play, player);
    sPhase = XFORM_LINK_START;
    return true;
}

bool WolfTransform_StartToLink(PlayState* play, Player* player) {
    if (!HasWolfClips() || !gWolf.ownsPlayer) {
        return false;
    }
    ResetEffects();
    sStartPitch = GetWolfBodyPitch();
    sHoldY = player->actor.world.pos.y;
    SwitchModuleProc(&kMetamorphose);
    SetAnim(sWolfCrouchAnim, 1.0f, 0.0f, -1.0f, WOLF_CROUCH_MORPH);
    SetRootOverride(1.0f);
    gWolf.gravity = 0.0f;
    gWolf.speedF = 0.0f;
    sFrame = 0.0f;
    sPhase = XFORM_WOLF_CROUCH;
    return true;
}

void WolfTransform_BeginWolfHalf(PlayState* play, Player* player) {
    gWolf.moveYaw = player->actor.shape.rot.y;
    gWolf.shapeYaw = player->actor.shape.rot.y;
    gWolf.speedF = 0.0f;
    sHoldY = player->actor.world.pos.y;
    SwitchModuleProc(&kMetamorphose);
    SetAnim(sWolfRiseAnim, 0.0f, 0.0f, -1.0f, 0.0f);
    SetRootOverride(1.0f);
    gWolf.gravity = 0.0f;
    sFrame = 0.0f;
    sPhase = XFORM_WOLF_LOADING;
}

// TP lights Link up as he comes out (mProcVar3 +64 fading to 0); OoT's white colour filter fades out the same way.
void WolfTransform_BeginLinkHalf(PlayState* play, Player* player) {
    sPhase = XFORM_LINK_RISE;
    StartLinkHalf(play, player, 0.0f);
    Actor_SetColorFilter(&player->actor, GLOW_FILTER_WHITE, GLOW_FILTER_SILENT_WHITE, 0, TpFrames(GLOW_FRAMES));
    EmitBurst(play);
}

bool WolfTransform_ToggleFormInstantly(void) {
    s32 previous = CVarGetInteger(WOLF_INSTANT_TRANSFORM_CVAR, 0);
    CVarSetInteger(WOLF_INSTANT_TRANSFORM_CVAR, 1);
    bool isToggled = gApi->ToggleForm(WOLF_FORM_KEY);
    if (previous != 0) {
        CVarSetInteger(WOLF_INSTANT_TRANSFORM_CVAR, previous);
    } else {
        CVarClear(WOLF_INSTANT_TRANSFORM_CVAR);
    }
    return isToggled;
}

static void SwapForm(Player* player) {
    if (sPhase == XFORM_SWAP_TO_LINK) {
        MoveForward(&player->actor, BASE_ROOT_Z);
    }
    if (!WolfTransform_ToggleFormInstantly()) {
        EndTransform();
    }
}

// A hit, a void-out or a cutscene can take Link or the wolf out of the change halfway.
static bool IsInterrupted(Player* player) {
    if (IsLinkHalf()) {
        return player->actionFunc != UpdateLinkHalf;
    }
    if (IsWolfHalf()) {
        return !gIsWolf || !IsModuleProc(&kMetamorphose);
    }
    return false;
}

void WolfTransform_Update(void) {
    PlayState* play = gPlayState;
    if (play == NULL) {
        return;
    }
    Player* player = GET_PLAYER(play);
    if (player == NULL) {
        return;
    }
    if (IsInterrupted(player)) {
        if (IsLinkHalf()) {
            ResetLinkBody(player);
        }
        EndTransform();
    }
    switch (sPhase) {
        case XFORM_LINK_START:
            sPhase = XFORM_LINK_CROUCH;
            StartLinkHalf(play, player, LINK_CROUCH_MORPH);
            break;
        case XFORM_SWAP_TO_WOLF:
        case XFORM_SWAP_TO_LINK:
            SwapForm(player);
            break;
        default:
            break;
    }
    StepEffects(play);
}

void WolfTransform_Forget(void) {
    sPhase = XFORM_IDLE;
    sOwnsScreenFill = false;
    ResetEffects();
}
