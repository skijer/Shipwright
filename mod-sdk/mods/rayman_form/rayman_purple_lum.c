#include "rayman_purple_lum.h"

#include <math.h>

#include "rayman_audio.h"
#include "rayman_body.h"
#include "rayman_carry.h"
#include "rayman_enemy_trace.h"
#include "rayman_model.h"
#include "rayman_powerup_item.h"
#include "rayman_shell_icon.h"

#define UNITS(metres) ((metres) * RAYMAN_GAME_UNITS_PER_METRE)
#define HAND_HEIGHT UNITS(1.7f)
#define RAYMAN_STANDING UNITS(2.2f)
// Wirebug-style zip, tuned in game (not Rayman 2): 8 m in 0.4 s, slowing from 30 to 10 m/s, which he keeps after.
#define ZIP_METRES 8.0f
#define ZIP_DISTANCE UNITS(ZIP_METRES)
#define ZIP_SECONDS 0.4f
#define ZIP_EXIT_SPEED 10.0f
#define ZIP_START_SPEED (2.0f * ZIP_METRES / ZIP_SECONDS - ZIP_EXIT_SPEED)
#define ZIP_MIN_DISTANCE UNITS(1.5f)
#define ZIP_GRACE_SECONDS 0.1f
// The lum hangs this far past the zip's end, so holding on swings him on under it.
#define ZIP_ROPE UNITS(3.0f)
#define LUM_CLEARANCE UNITS(0.5f)
// A wall within this of head-on stops the zip; one he only grazes does not.
#define HEAD_ON_WALL 0x3000
// Of the small meter's 48: six zips on a full bar, Din's Fire costs 12.
#define ZIP_MAGIC_COST 8
#define STICK_AIM_MIN 10.0f
// Many interiors have walls but no ceiling collision; where walls ring Rayman, their top stands in for the ceiling.
#define ENCLOSURE_REACH UNITS(15.0f)
#define ENCLOSURE_DIRECTIONS 8
#define ENCLOSURE_MIN_WALLS 6
#define ENCLOSURE_STEP UNITS(0.5f)
#define ENCLOSURE_HEIGHT (ZIP_DISTANCE + ZIP_ROPE + RAYMAN_STANDING)
// Walls that end lower than this are ledges, not a room. Measured in game: the Kokiri shop's walls end 5.2 m up, the
// Twins' house's 9.7 m, well over its ceiling, so a room's top is taken at most 5 m over its floor.
#define ENCLOSURE_MIN_RISE UNITS(3.0f)
#define ROOM_HEIGHT UNITS(5.0f)
#define FLOOR_REACH UNITS(40.0f)
// theta = 120 deg * sin(2 pi t / 2.56 s) fits both the measured period and the peak rate.
#define SWING_AMPLITUDE (120.0f * RAYMAN_PI / 180.0f)
#define SWING_PERIOD 2.56f
// m9_Lr, m9_Lu fitted (pwr4): the plane turns at 1.25/s times its angle to the stick, at most 46 deg/s.
#define PLANE_TURN_MAX (46.0f * RAYMAN_PI / 180.0f)
#define PLANE_TURN_GAIN 1.25f
#define COLLISION_GRACE_SECONDS 0.25f
// m9_Rh: the release rises at 10.5 m/s and peaks 3.1 m up after ~0.55 s, a ballistic arc under 17.8 m/s^2.
#define RELEASE_RISE 10.5f
#define RELEASE_GRAVITY 17.8f
#define RELEASE_FPS 60.0f
#define SWING_ANIM_FPS 30.0f
#define LUM_FAMILY_LEVEL "Rodeo_40"
#define LUM_FAMILY 0x8000
#define LUM_ANIM 1
#define LUM_GLOW_MATERIAL 0x8028
#define LUM_GLOW_METRES 2.0f
#define LUM_FIGURE_SIZE 1.0f
#define ITEM_FIGURE_SIZE 0.35f
#define LUM_SPIN_PER_FRAME 0x200
// The camera-facing pink ring, 0.55 m over the lum's origin in its anim; the glow belongs at its centre.
#define LUM_RING_OBJECT 14
#define ROPE_LOOK 0x8006
#define ROPE_PUFF_SPACING UNITS(0.5f)
#define ROPE_PUFF_METRES 0.7f
#define GLOW_HALF_EXTENT 50.0f
#define SOUND_LATCH 23
#define SOUND_FULL_SWING 145
#define SOUND_RELEASE_BACK 79

typedef enum SwingAnim {
    SWING_ANIM_FORWARD = 194,
    SWING_ANIM_BACK = 192,
    RELEASE_ANIM_FORWARD = 209,
    RELEASE_ANIM_BACK = 197,
} SwingAnim;

typedef enum LumStage {
    STAGE_ZIP,
    STAGE_SWING,
    STAGE_RISE,
} LumStage;

typedef struct ZipPath {
    Vec3f direction;
    Vec3f lum;
    float distance;
    bool isShortened;
} ZipPath;

typedef struct Swing {
    LumStage stage;
    ZipPath zip;
    float travelled;
    float rope;
    float planeAngle;
    float seconds;
    float phase;
    float rate;
    int32_t halfSwings;
    float riseVelocity;
    float graceSeconds;
} Swing;

// Steepest first: a low ceiling flattens the zip rather than cutting it short.
static const float kZipPitches[] = { 30.0f, 15.0f, 0.0f };
static const uint16_t kHalfSwingSounds[] = { 131, 132, 133 };
static const ALIGN_ASSET(2) char sIconTex[] = "__OTR__" RAYMAN_PURPLE_LUM_ICON_RESOURCE;

static const SOHModApi* sApi;
static Swing sSwing;
static bool sIsMagicDraining;
static const RaymanFigure* sLumFigure;
static bool sIsLumFigureTried;

static void UpdateSwing(PlayState* play, Player* player, float stickMagnitude, int16_t stickYaw);

static const RaymanBodyMode kSwingMode = { "purple_lum", UpdateSwing, NULL, true, RAYMAN_ACTION_LET_GO };

static Vec3f AddScaled(Vec3f base, Vec3f direction, float scale) {
    return (Vec3f){ base.x + direction.x * scale, base.y + direction.y * scale, base.z + direction.z * scale };
}

static Vec3f Subtract(Vec3f a, Vec3f b) {
    return (Vec3f){ a.x - b.x, a.y - b.y, a.z - b.z };
}

static float GetLength(Vec3f vector) {
    return sqrtf(SQ(vector.x) + SQ(vector.y) + SQ(vector.z));
}

static Vec3f GetHand(const Player* player) {
    return (Vec3f){ player->actor.world.pos.x, player->actor.world.pos.y + HAND_HEIGHT, player->actor.world.pos.z };
}

static bool TestLine(PlayState* play, Vec3f from, Vec3f to, Vec3f* hit) {
    CollisionPoly* poly = NULL;
    int32_t bgId;

    return BgCheck_EntityLineTest1(&play->colCtx, &from, &to, hit, &poly, true, true, true, true, &bgId);
}

static int32_t CountSurroundingWalls(PlayState* play, Vec3f centre) {
    int32_t walls = 0;

    for (int32_t direction = 0; direction < ENCLOSURE_DIRECTIONS; direction++) {
        const int16_t yaw = (int16_t)(direction * (0x10000 / ENCLOSURE_DIRECTIONS));
        const Vec3f reach = { centre.x + Math_SinS(yaw) * ENCLOSURE_REACH, centre.y,
                              centre.z + Math_CosS(yaw) * ENCLOSURE_REACH };
        Vec3f hit;

        if (TestLine(play, centre, reach, &hit)) {
            walls++;
        }
    }
    return walls;
}

static bool IsEnclosedAt(PlayState* play, Vec3f column, float rise) {
    return CountSurroundingWalls(play, (Vec3f){ column.x, column.y + rise, column.z }) >= ENCLOSURE_MIN_WALLS;
}

static float GetFloorBelow(PlayState* play, Vec3f column) {
    Vec3f hit;

    if (!TestLine(play, column, (Vec3f){ column.x, column.y - FLOOR_REACH, column.z }, &hit)) {
        return column.y;
    }
    return hit.y;
}

static float GetEnclosureTop(PlayState* play, Vec3f column) {
    if (!IsEnclosedAt(play, column, 0.0f) || !IsEnclosedAt(play, column, ENCLOSURE_MIN_RISE)) {
        return FLT_MAX;
    }

    const float roomTop = GetFloorBelow(play, column) + ROOM_HEIGHT;

    for (float rise = ENCLOSURE_MIN_RISE + ENCLOSURE_STEP; rise <= ENCLOSURE_HEIGHT; rise += ENCLOSURE_STEP) {
        if (!IsEnclosedAt(play, column, rise)) {
            return MIN(column.y + rise, roomTop);
        }
    }
    return roomTop;
}

// The lum flies from his hand until it meets geometry; the zip ends a rope short of it and below the room's top.
static ZipPath PlanPitch(PlayState* play, const Player* player, int16_t yaw, float pitchDegrees, float roofY) {
    const float pitch = pitchDegrees * (RAYMAN_PI / 180.0f);
    const Vec3f direction = { Math_SinS(yaw) * cosf(pitch), sinf(pitch), Math_CosS(yaw) * cosf(pitch) };
    const Vec3f hand = GetHand(player);
    const float reach = ZIP_DISTANCE + ZIP_ROPE;
    Vec3f hit;
    const float lumReach =
        TestLine(play, hand, AddScaled(hand, direction, reach), &hit) ? GetLength(Subtract(hit, hand)) - LUM_CLEARANCE
                                                                      : reach;
    const float headroom = roofY - LUM_CLEARANCE - RAYMAN_STANDING - player->actor.world.pos.y;
    float distance = lumReach - ZIP_ROPE;

    if (direction.y > 0.0f) {
        distance = MIN(distance, headroom / direction.y);
    }
    return (ZipPath){ direction, AddScaled(hand, direction, distance + ZIP_ROPE), distance, distance < ZIP_DISTANCE };
}

static bool PlanZip(PlayState* play, const Player* player, int16_t yaw, ZipPath* best) {
    const float roofY = GetEnclosureTop(play, GetHand(player));

    best->distance = 0.0f;
    for (int32_t index = 0; index < ARRAY_COUNT(kZipPitches); index++) {
        const ZipPath path = PlanPitch(play, player, yaw, kZipPitches[index], roofY);

        if (path.distance > best->distance + LUM_CLEARANCE) {
            *best = path;
        }
    }
    RaymanEnemyTrace_Log(play, "LUM zip plan distance %.1f roof %.0f", best->distance / RAYMAN_GAME_UNITS_PER_METRE,
                         roofY);
    return best->distance >= ZIP_MIN_DISTANCE;
}

// The stick aims the throw, camera-relative, then the Z target; untouched, Rayman throws the way he faces.
static int16_t GetAimYaw(PlayState* play, const Player* player) {
    float stickMagnitude;
    int16_t stickAngle;

    func_80077D10(&stickMagnitude, &stickAngle, &play->state.input[0]);
    if (stickMagnitude >= STICK_AIM_MIN) {
        return (int16_t)(Camera_GetInputDirYaw(GET_ACTIVE_CAM(play)) + stickAngle);
    }
    if (player->focusActor != NULL) {
        return Math_Vec3f_Yaw((Vec3f*)&player->actor.world.pos, &player->focusActor->focus.pos);
    }
    return RaymanBody_GetFacing();
}

static bool HasMagicForZip(void) {
    const bool isMeterFree =
        gSaveContext.magicState == MAGIC_STATE_IDLE || gSaveContext.magicState == MAGIC_STATE_CONSUME_LENS;

    return gSaveContext.isMagicAcquired && gSaveContext.magic >= ZIP_MAGIC_COST && isMeterFree;
}

static bool CanZipFrom(const RaymanPowerupContext* context) {
    const bool isFree = context->isOnGround || context->isAirborne || RaymanBody_IsInMode(&kSwingMode);

    return isFree && !RaymanCarry_IsBusy() && context->play->msgCtx.msgMode == MSGMODE_NONE &&
           !Player_InCsMode(context->play);
}

static void PlayRefusal(PlayState* play, const char* reason) {
    Sfx_PlaySfxCentered(NA_SE_SY_ERROR);
    RaymanEnemyTrace_Log(play, "LUM zip refused: %s magic %d acquired %d state %d", reason, gSaveContext.magic,
                         gSaveContext.isMagicAcquired, gSaveContext.magicState);
}

static int16_t GetZipYaw(void) {
    return Math_Atan2S(sSwing.zip.direction.z, sSwing.zip.direction.x);
}

static void StartZip(PlayState* play, const ZipPath* path) {
    sSwing = (Swing){ .stage = STAGE_ZIP, .zip = *path };
    RaymanBody_EnterMode(&kSwingMode);
    RaymanBody_PlayModeAnim(SWING_ANIM_FORWARD, true, SWING_ANIM_FPS);
    RaymanAudio_PlayBankSound(SOUND_LATCH, 1.0f);
    RaymanEnemyTrace_Log(play, "LUM zip start distance %.1f dir %.2f %.2f %.2f lum %.1f %.1f %.1f",
                         path->distance / RAYMAN_GAME_UNITS_PER_METRE, path->direction.x, path->direction.y,
                         path->direction.z, path->lum.x, path->lum.y, path->lum.z);
}

bool RaymanPurpleLum_CanThrow(const RaymanPowerupContext* context) {
    return CanZipFrom(context) && HasMagicForZip();
}

bool RaymanPurpleLum_Throw(const RaymanPowerupContext* context) {
    ZipPath path;

    if (!CanZipFrom(context)) {
        return false;
    }
    if (!HasMagicForZip()) {
        PlayRefusal(context->play, "magic");
        return false;
    }
    if (!PlanZip(context->play, context->player, GetAimYaw(context->play, context->player), &path)) {
        PlayRefusal(context->play, "room");
        return false;
    }
    sIsMagicDraining = Magic_RequestChange(context->play, ZIP_MAGIC_COST, MAGIC_CONSUME_NOW);
    StartZip(context->play, &path);
    return true;
}

// Like Din's Fire the meter flashes once drained; nothing else ends that, so the lum hands it back at once.
static void ReleaseMagicMeter(PlayState* play) {
    if (!sIsMagicDraining) {
        return;
    }
    if (gSaveContext.magicState == MAGIC_STATE_METER_FLASH_1) {
        Magic_Reset(play);
    }
    sIsMagicDraining =
        gSaveContext.magicState == MAGIC_STATE_CONSUME_SETUP || gSaveContext.magicState == MAGIC_STATE_CONSUME;
}

bool RaymanPurpleLum_Watch(const RaymanPowerupContext* context) {
    ReleaseMagicMeter(context->play);
    return RaymanBody_IsInMode(&kSwingMode);
}

static float GetSwingAngle(void) {
    return SWING_AMPLITUDE * sinf(2.0f * RAYMAN_PI * sSwing.seconds / SWING_PERIOD + sSwing.phase);
}

static float GetSwingRate(void) {
    return cosf(2.0f * RAYMAN_PI * sSwing.seconds / SWING_PERIOD + sSwing.phase);
}

// The swing picks up where the zip left him: his angle under the lum in the plane he faces, moving forward.
static void StartPendulum(PlayState* play, Vec3f position) {
    const Vec3f lum = sSwing.zip.lum;
    const float planeAngle = GetZipYaw() * (RAYMAN_PI / 32768.0f);
    const float ahead = (position.x - lum.x) * sinf(planeAngle) + (position.z - lum.z) * cosf(planeAngle);
    const float angle = CLAMP(atan2f(ahead, lum.y - position.y), -SWING_AMPLITUDE * 0.999f, SWING_AMPLITUDE * 0.999f);

    sSwing.stage = STAGE_SWING;
    sSwing.rope = GetLength(Subtract(position, lum));
    sSwing.planeAngle = planeAngle;
    sSwing.phase = asinf(angle / SWING_AMPLITUDE);
    sSwing.rate = 1.0f;
    sSwing.seconds = 0.0f;
    sSwing.graceSeconds = COLLISION_GRACE_SECONDS;
    RaymanEnemyTrace_Log(play, "LUM swing start rope %.1f angle %.1f", sSwing.rope / RAYMAN_GAME_UNITS_PER_METRE,
                         angle * (180.0f / RAYMAN_PI));
}

static void Fling(PlayState* play, float speed) {
    const int16_t yaw = GetZipYaw();
    const float horizontal = sqrtf(SQ(sSwing.zip.direction.x) + SQ(sSwing.zip.direction.z));

    RaymanBody_SetModeMotion(METRES_PER_SECOND(speed * horizontal), yaw, yaw,
                             METRES_PER_SECOND(speed * sSwing.zip.direction.y));
    RaymanBody_Fall();
    RaymanEnemyTrace_Log(play, "LUM fling speed %.1f", speed);
}

static float GetZipSpeed(void) {
    const float progress = MIN(sSwing.seconds / ZIP_SECONDS, 1.0f);

    return ZIP_START_SPEED + (ZIP_EXIT_SPEED - ZIP_START_SPEED) * progress;
}

static bool IsZipBlocked(const Player* player) {
    const int16_t intoWall = (int16_t)(player->actor.wallYaw + 0x8000 - GetZipYaw());
    const bool isWallHeadOn = (player->actor.bgCheckFlags & BGCHECKFLAG_WALL) && ABS(intoWall) < HEAD_ON_WALL;

    return sSwing.seconds >= ZIP_GRACE_SECONDS &&
           (isWallHeadOn || (player->actor.bgCheckFlags & BGCHECKFLAG_CEILING));
}

// Held, the power-up's button swings him on under the lum; let go, he flies on with the zip's last speed.
static void FinishZip(PlayState* play, Player* player) {
    if (RaymanPowerups_IsButtonHeld(RAYMAN_POWERUP_PURPLE_LUM, &play->state.input[0])) {
        StartPendulum(play, player->actor.world.pos);
        return;
    }
    Fling(play, sSwing.zip.isShortened ? 0.0f : ZIP_EXIT_SPEED);
}

// Moved by velocity, so the game's own collision still stops him at anything the plan missed.
static void UpdateZip(PlayState* play, Player* player) {
    const float deltaSeconds = Rayman_GetDeltaSeconds();
    const float remaining = sSwing.zip.distance - sSwing.travelled;

    if (IsZipBlocked(player)) {
        RaymanEnemyTrace_Log(play, "LUM zip blocked flags %04X", player->actor.bgCheckFlags);
        Fling(play, 0.0f);
        return;
    }
    if (remaining <= 0.0f) {
        FinishZip(play, player);
        return;
    }

    const float speed = MIN(GetZipSpeed(), remaining / RAYMAN_GAME_UNITS_PER_METRE / deltaSeconds);
    const float horizontal = sqrtf(SQ(sSwing.zip.direction.x) + SQ(sSwing.zip.direction.z));
    const int16_t yaw = GetZipYaw();

    sSwing.travelled += UNITS(speed) * deltaSeconds;
    sSwing.seconds += deltaSeconds;
    RaymanBody_SetModeMotion(METRES_PER_SECOND(speed * horizontal), yaw, yaw,
                             METRES_PER_SECOND(speed * sSwing.zip.direction.y));
    RaymanBody_PlayModeAnim(SWING_ANIM_FORWARD, true, SWING_ANIM_FPS);
    RaymanEnemyTrace_Log(play, "LUM zip t %.2f speed %.1f travelled %.1f pos %.1f %.1f %.1f", sSwing.seconds, speed,
                         sSwing.travelled / RAYMAN_GAME_UNITS_PER_METRE, player->actor.world.pos.x,
                         player->actor.world.pos.y, player->actor.world.pos.z);
}

// A releases with no swing momentum: S109 one way, S90 the other, then the release jump, cut short when A lets go.
static void StartRelease(PlayState* play) {
    const bool isSwingingBack = sSwing.stage == STAGE_SWING && sSwing.rate < 0.0f;

    sSwing.stage = STAGE_RISE;
    sSwing.riseVelocity = RELEASE_RISE;
    if (isSwingingBack) {
        RaymanAudio_PlayBankSound(SOUND_RELEASE_BACK, 1.0f);
    }
    RaymanBody_PlayModeAnim(isSwingingBack ? RELEASE_ANIM_BACK : RELEASE_ANIM_FORWARD, false,
                            isSwingingBack ? 0.0f : RELEASE_FPS);
    RaymanEnemyTrace_Log(play, "LUM release %s", isSwingingBack ? "S90" : "S109");
}

static void UpdateRise(PlayState* play) {
    const int16_t facing = RaymanBody_GetFacing();
    const bool isAHeld = (play->state.input[0].cur.button & BTN_A) != 0;

    if (!isAHeld || sSwing.riseVelocity <= 0.0f) {
        RaymanBody_SetModeMotion(0.0f, facing, facing, 0.0f);
        RaymanBody_Fall();
        return;
    }
    RaymanBody_SetModeMotion(0.0f, facing, facing, METRES_PER_SECOND(sSwing.riseVelocity));
    sSwing.riseVelocity -= RELEASE_GRAVITY * Rayman_GetDeltaSeconds();
}

static void TurnPlane(float stickMagnitude, int16_t stickYaw) {
    const float stickAngle = stickYaw * (RAYMAN_PI / 32768.0f);
    const float difference = remainderf(stickAngle - sSwing.planeAngle, 2.0f * RAYMAN_PI);
    const float maxTurn = PLANE_TURN_MAX * Rayman_GetDeltaSeconds();
    const float turn = CLAMP(difference * PLANE_TURN_GAIN * Rayman_GetDeltaSeconds(), -maxTurn, maxTurn);

    if (stickMagnitude > 0.0f) {
        sSwing.planeAngle += turn;
    }
}

static void PlayHalfSwingSounds(float rate) {
    if ((rate < 0.0f) == (sSwing.rate < 0.0f)) {
        return;
    }
    RaymanAudio_PlayBankSound(kHalfSwingSounds[sSwing.halfSwings % ARRAY_COUNT(kHalfSwingSounds)], 1.0f);
    if (sSwing.halfSwings % 2 == 0) {
        RaymanAudio_PlayBankSound(SOUND_FULL_SWING, 1.0f);
    }
    sSwing.halfSwings++;
}

static bool IsTouchingGeometry(const Player* player) {
    return (player->actor.bgCheckFlags & (BGCHECKFLAG_GROUND | BGCHECKFLAG_WALL | BGCHECKFLAG_CEILING)) != 0;
}

// Comport 8042 drives the pendulum itself; the stick only turns its plane, and any touch lets go (not #17).
static void UpdatePendulum(PlayState* play, Player* player, float stickMagnitude, int16_t stickYaw) {
    const float deltaSeconds = Rayman_GetDeltaSeconds();

    if (sSwing.graceSeconds <= 0.0f && IsTouchingGeometry(player)) {
        RaymanBody_Fall();
        RaymanEnemyTrace_Log(play, "LUM touch release flags %04X", player->actor.bgCheckFlags);
        return;
    }
    sSwing.graceSeconds -= deltaSeconds;
    sSwing.seconds += deltaSeconds;
    TurnPlane(stickMagnitude, stickYaw);

    const float angle = GetSwingAngle();
    const float rate = GetSwingRate();
    const Vec3f offset = { sinf(angle) * sinf(sSwing.planeAngle), -cosf(angle), sinf(angle) * cosf(sSwing.planeAngle) };
    const Vec3f position = AddScaled(sSwing.zip.lum, offset, sSwing.rope);

    PlayHalfSwingSounds(rate);
    sSwing.rate = rate;
    RaymanBody_Place(player, position, (int16_t)(sSwing.planeAngle * (32768.0f / RAYMAN_PI)));
    RaymanBody_PlayModeAnim((rate >= 0.0f) ? SWING_ANIM_FORWARD : SWING_ANIM_BACK, true, SWING_ANIM_FPS);
    RaymanEnemyTrace_Log(play, "LUM swing t %.2f angle %.1f rope %.1f plane %.1f pos %.1f %.1f %.1f", sSwing.seconds,
                         angle * (180.0f / RAYMAN_PI), sSwing.rope / RAYMAN_GAME_UNITS_PER_METRE,
                         sSwing.planeAngle * (180.0f / RAYMAN_PI), position.x, position.y, position.z);
}

static void UpdateSwing(PlayState* play, Player* player, float stickMagnitude, int16_t stickYaw) {
    if (sSwing.stage == STAGE_RISE) {
        UpdateRise(play);
        return;
    }
    if (play->state.input[0].press.button & BTN_A) {
        if (sSwing.stage == STAGE_ZIP) {
            Fling(play, GetZipSpeed());
            return;
        }
        StartRelease(play);
        UpdateRise(play);
        return;
    }
    if (sSwing.stage == STAGE_ZIP) {
        UpdateZip(play, player);
        return;
    }
    UpdatePendulum(play, player, stickMagnitude, stickYaw);
}

typedef struct Billboard {
    const RaymanGlow* glow;
    Vec3f position;
    float metres;
    uint8_t alpha;
} Billboard;

static void DrawBillboard(PlayState* play, const Billboard* billboard) {
    const float scale = billboard->metres * RAYMAN_GAME_UNITS_PER_METRE * 0.5f / GLOW_HALF_EXTENT;

    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL_25Xlu(play->state.gfxCtx);
    Matrix_Push();
    Matrix_Translate(billboard->position.x, billboard->position.y, billboard->position.z, MTXMODE_NEW);
    Matrix_ReplaceRotation(&play->billboardMtxF);
    Matrix_Scale(scale, scale, scale, MTXMODE_APPLY);
    gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gDPSetPrimColor(POLY_XLU_DISP++, 0, 0, 255, 255, 255, billboard->alpha);
    gSPDisplayList(POLY_XLU_DISP++, billboard->glow->displayList);
    Matrix_Pop();
    CLOSE_DISPS(play->state.gfxCtx);
}

static const RaymanFigure* GetLumFigure(void) {
    if (!sIsLumFigureTried && RaymanRom_IsLoaded()) {
        sIsLumFigureTried = true;
        sLumFigure = RaymanModel_LoadFigure(LUM_FAMILY_LEVEL, LUM_FAMILY);
    }
    return sLumFigure;
}

static Vec3f GetRingCentre(const RaymanPose* pose, Vec3f position, float size) {
    for (uint32_t channel = 0; channel < pose->channelCount; channel++) {
        if (pose->objectIndex[channel] == LUM_RING_OBJECT) {
            const Vec3f centre = RaymanModel_GetChannelPosition(pose, channel, position, 0);

            return AddScaled(position, Subtract(centre, position), size);
        }
    }
    return position;
}

static void DrawLum(PlayState* play, Vec3f position, float size) {
    const RaymanFigure* figure = GetLumFigure();
    const RaymanGlow* glow = RaymanModel_GetMaterialGlow(LUM_GLOW_MATERIAL);
    Vec3f glowCentre = position;
    RaymanPose pose;

    if (figure != NULL && RaymanAnim_EvaluatePose(LUM_ANIM, 0.0f, &pose)) {
        RaymanModel_DrawFigure(play, figure, &pose, position, (int16_t)(play->gameplayFrames * LUM_SPIN_PER_FRAME),
                               size, 1.0f);
        glowCentre = GetRingCentre(&pose, position, size);
    }
    if (glow != NULL) {
        const Billboard billboard = { glow, glowCentre, LUM_GLOW_METRES * size, 255 };

        DrawBillboard(play, &billboard);
    }
}

// The blue energy rope from Rayman's hand to the lum, in the purple-power fist's look.
static void DrawRope(PlayState* play, const Player* player, Vec3f lum) {
    const RaymanGlow* look = RaymanModel_GetSpriteLook(ROPE_LOOK);
    const Vec3f toLum = Subtract(lum, player->actor.world.pos);
    const float length = GetLength(toLum);
    const Vec3f hand = AddScaled(player->actor.world.pos, toLum, (length > 0.0f) ? HAND_HEIGHT / length : 0.0f);
    const Vec3f span = Subtract(lum, hand);
    const int32_t puffs = (int32_t)(GetLength(span) / ROPE_PUFF_SPACING);

    if (look == NULL) {
        return;
    }
    for (int32_t puff = 0; puff <= puffs; puff++) {
        const Billboard billboard = { look, AddScaled(hand, span, (puffs > 0) ? (float)puff / puffs : 0.0f),
                                      ROPE_PUFF_METRES, 200 };

        DrawBillboard(play, &billboard);
    }
}

static void DrawLumAndRope(Actor* actor, PlayState* play) {
    const Player* player = (const Player*)actor;

    if (!sApi->IsFormActive(RAYMAN_FORM_KEY) || !RaymanRom_IsLoaded() || actor != &GET_PLAYER(play)->actor ||
        !RaymanBody_IsInMode(&kSwingMode) || sSwing.stage == STAGE_RISE) {
        return;
    }
    DrawLum(play, sSwing.zip.lum, LUM_FIGURE_SIZE);
    DrawRope(play, player, sSwing.zip.lum);
}

// The lum figure over its own glow, as it floats in Rayman 2.
bool RaymanPurpleLum_PaintIcon(uint8_t* icon) {
    static uint8_t sGlow[RAYMAN_ICON_SIZE * RAYMAN_ICON_SIZE * 4];
    const RaymanFigure* figure = GetLumFigure();
    RaymanPose pose;

    if (figure == NULL || !RaymanAnim_EvaluatePose(LUM_ANIM, 0.0f, &pose)) {
        return false;
    }
    for (uint32_t channel = 0; channel < pose.channelCount; channel++) {
        if (pose.objectIndex[channel] == LUM_RING_OBJECT) {
            RaymanShellIcon_FaceViewer(&pose.world[channel]);
        }
    }
    if (!RaymanShellIcon_PaintFigure(figure, &pose, icon)) {
        return false;
    }
    if (!RaymanModel_PaintMaterialIcon(LUM_GLOW_MATERIAL, 0, true, sGlow)) {
        return true;
    }
    for (int32_t index = 0; index < RAYMAN_ICON_SIZE * RAYMAN_ICON_SIZE; index++) {
        uint8_t* front = &icon[index * 4];
        const uint8_t* back = &sGlow[index * 4];
        const uint32_t backWeight = back[3] * (255 - front[3]) / 255;
        const uint32_t alpha = front[3] + backWeight;

        for (int32_t channel = 0; channel < 3 && alpha > 0; channel++) {
            front[channel] = (uint8_t)((front[channel] * front[3] + back[channel] * backWeight) / alpha);
        }
        front[3] = (uint8_t)alpha;
    }
    return true;
}

static void DrawItem(PlayState* play, GetItemEntry* entry) {
    Vec3f origin = { 0.0f, 0.0f, 0.0f };
    Vec3f position;

    Matrix_MultVec3f(&origin, &position);
    DrawLum(play, position, ITEM_FIGURE_SIZE);
}

static void ForgetScene(int16_t sceneNum) {
    sSwing = (Swing){ 0 };
}

void RaymanPurpleLum_Register(const SOHModApi* api) {
    const RaymanPowerupItem item = {
        RAYMAN_POWERUP_PURPLE_LUM,
        sIconTex,
        RaymanPowerups_SetItemText(RAYMAN_POWERUP_PURPLE_LUM,
                                   "You got the %rPurple Lum Power%w!&As Rayman, {button} throws a&purple lum where "
                                   "\xAA points and&zips you up toward it.^Hold {button} to swing&from the lum; \x9F "
                                   "lets go.&Throw again in the air to&zip on. Each lum costs magic."),
        DrawItem,
    };

    sApi = api;
    RaymanPowerupItem_Register(api, &item);
    SOH_REGISTER_HOOK(api, OnSceneInit, ForgetScene);
    SOH_REGISTER_HOOK_FOR_ID(api, OnActorDrawEnd, ACTOR_PLAYER, DrawLumAndRope);
}
