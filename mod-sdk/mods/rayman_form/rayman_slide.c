// Slide floors are those whose SurfaceType has floor effect 1 (FLOOR_EFFECT_1), where Player_HandleSlopes makes Link
// slip; OoT's ice is a flat slippery walk, with no slope for Rayman 2's gravity slide to run down.
#include "rayman_slide.h"

#include <math.h>

#include "z64items.h"

#include "rayman_audio.h"
#include "rayman_body.h"
#include "rayman_enemy_trace.h"
#include "rayman_model.h"
#include "rayman_shell_icon.h"

// slide.md §2: gravity 20 m/s² times the slope's sine down the fall line, no braking; the top speed seen was 42 m/s.
#define GRAVITY 20.0f
#define MAX_SPEED 42.0f
// §2: the run speed is lost on entry (0.4 m/s on the first tick).
#define ENTRY_SPEED 0.4f
// §3: leaning swings the heading 26° off the fall line in 0.5 s, back in 0.3 s, and slows him to 15-16 m/s.
#define LEAN_DEGREES 26.0f
#define LEAN_SECONDS 0.5f
#define UNLEAN_SECONDS 0.3f
#define LEANING_SPEED 15.5f
#define LEANING_DEGREES 5.0f
// §4: A rises 1.5 m and keeps the take-off speed; Rayman's own jump gravity (rayman_body.c, ray_jh) carries him.
#define JUMP_METRES 1.5f
#define JUMP_RISING_GRAVITY 32.0f
#define JUMP_FALLING_GRAVITY 34.7f
#define MAX_FALL_SPEED 24.0f
// Gentler slide floors than this have no fall line to run down.
#define MIN_SLOPE_DEGREES 5.0f
// Keeps him on the floor as the slope bends away under him: OoT stops calling a steep floor ground a little above it.
#define GLUE_SPEED 1.0f
#define GLUE_UNITS 15.0f

// S95 slide (A37), S171 lean left (A31), S172 lean right (A34), S89 jump (A94) then S90 (A197), all at 30 fps.
#define ANIM_SLIDE 37
#define ANIM_LEAN_LEFT 31
#define ANIM_LEAN_RIGHT 34
#define ANIM_JUMP 94
#define ANIM_JUMP_RISE 197
#define ANIM_FPS 30.0f
#define SOUND_ENTRY 261
#define SOUND_LEAN_RIGHT 18
#define SOUND_JUMP_VOICE 70
#define SOUND_JUMP 140
#define SOUND_JUMP_TURN 79
#define SOUND_LAND 17

#define STICK_FULL 60.0f
#define STICK_DEAD_ZONE 0.12f
#define DEGREES_TO_RADIANS (RAYMAN_PI / 180.0f)
#define DEGREES_TO_BINANG (65536.0f / 360.0f)
#define ITEM_FIGURE_SIZE 0.3f
#define ITEM_SPIN_PER_FRAME 0x300

typedef struct Slide {
    float speed;
    float leanDegrees;
    float verticalVelocity;
    // This frame's mean vertical speed in the air, so the jump's arc tops out at its measured height.
    float stepVelocity;
    int16_t heading;
    bool isAirborne;
    bool hasTurnedInAir;
    int32_t leanSide;
} Slide;

static void UpdateSlide(PlayState* play, Player* player, float stickMagnitude, int16_t stickYaw);

static const RaymanBodyMode kSlideMode = { "slide", UpdateSlide, NULL, false, RAYMAN_ACTION_JUMP };
static Slide sSlide;
static const RaymanFigure* sItemFigure;
static const ALIGN_ASSET(2) char sIconTex[] = "__OTR__" RAYMAN_SLIDE_ICON_RESOURCE;

static bool IsSlidePoly(PlayState* play, CollisionPoly* floor, s32 bgId) {
    return floor != NULL && SurfaceType_GetFloorEffect(&play->colCtx, floor, bgId) == FLOOR_EFFECT_1 &&
           COLPOLY_GET_NORMAL(floor->normal.y) < cosf(MIN_SLOPE_DEGREES * DEGREES_TO_RADIANS);
}

static bool IsSlideFloor(PlayState* play, const Player* player) {
    return (player->actor.bgCheckFlags & BGCHECKFLAG_GROUND) &&
           IsSlidePoly(play, player->actor.floorPoly, player->actor.floorBgId);
}

// A slide floor just under his feet that OoT no longer counts as ground: he is put back on it.
static bool GlueToSlide(PlayState* play, Player* player) {
    CollisionPoly* floor;
    s32 bgId;
    Vec3f probe = { player->actor.world.pos.x, player->actor.world.pos.y + GLUE_UNITS, player->actor.world.pos.z };
    const float floorY = BgCheck_EntityRaycastFloor3(&play->colCtx, &floor, &bgId, &probe);

    if (player->actor.world.pos.y - floorY > GLUE_UNITS || !IsSlidePoly(play, floor, bgId)) {
        return false;
    }
    player->actor.world.pos.y = floorY;
    player->actor.floorPoly = floor;
    player->actor.floorBgId = bgId;
    player->actor.bgCheckFlags |= BGCHECKFLAG_GROUND;
    return true;
}

static float ReadStickX(PlayState* play) {
    const float axis = CLAMP(play->state.input[0].rel.stick_x / STICK_FULL, -1.0f, 1.0f);

    if (fabsf(axis) < STICK_DEAD_ZONE) {
        return 0.0f;
    }
    return copysignf((fabsf(axis) - STICK_DEAD_ZONE) / (1.0f - STICK_DEAD_ZONE), axis);
}

bool RaymanSlide_Watch(const RaymanPowerupContext* context) {
    if (!context->isOnGround || !IsSlideFloor(context->play, context->player)) {
        return false;
    }
    sSlide = (Slide){ .speed = ENTRY_SPEED };
    RaymanBody_EnterMode(&kSlideMode);
    RaymanBody_PlayModeAnim(ANIM_SLIDE, true, ANIM_FPS);
    RaymanAudio_PlayBankSound(SOUND_ENTRY, 1.0f);
    RaymanEnemyTrace_Log(context->play, "SLIDE start");
    return true;
}

static void Lean(PlayState* play) {
    const float target = -ReadStickX(play) * LEAN_DEGREES;
    const bool isLeaningOut = fabsf(target) > fabsf(sSlide.leanDegrees);
    const float rate = LEAN_DEGREES / (isLeaningOut ? LEAN_SECONDS : UNLEAN_SECONDS);
    const int32_t side = (sSlide.leanDegrees > LEANING_DEGREES) ? 1 : (sSlide.leanDegrees < -LEANING_DEGREES) ? -1 : 0;

    Math_StepToF(&sSlide.leanDegrees, target, rate * Rayman_GetDeltaSeconds());
    if (side == sSlide.leanSide) {
        return;
    }
    sSlide.leanSide = side;
    if (side < 0) {
        RaymanAudio_PlayBankSound(SOUND_LEAN_RIGHT, 1.0f);
    }
    RaymanBody_PlayModeAnim((side < 0) ? ANIM_LEAN_RIGHT : (side > 0) ? ANIM_LEAN_LEFT : ANIM_SLIDE, true, ANIM_FPS);
}

static void StartJump(PlayState* play) {
    sSlide.isAirborne = true;
    sSlide.hasTurnedInAir = false;
    sSlide.verticalVelocity = sqrtf(2.0f * JUMP_RISING_GRAVITY * JUMP_METRES);
    RaymanAudio_PlayBankSound(SOUND_JUMP_VOICE, 1.0f);
    RaymanAudio_PlayBankSound(SOUND_JUMP, 1.0f);
    RaymanBody_PlayModeAnim(ANIM_JUMP, false, ANIM_FPS);
    RaymanEnemyTrace_Log(play, "SLIDE jump speed %.2f", sSlide.speed);
}

// Down the fall line the speed grows by g·sin(slope); Rayman follows the floor, his drop matching his speed.
static void SlideDown(PlayState* play, Player* player) {
    const CollisionPoly* floor = player->actor.floorPoly;
    const Vec3f normal = { COLPOLY_GET_NORMAL(floor->normal.x), COLPOLY_GET_NORMAL(floor->normal.y),
                           COLPOLY_GET_NORMAL(floor->normal.z) };
    const float slopeSine = sqrtf(fmaxf(1.0f - normal.y * normal.y, 0.0f));
    const int16_t fallYaw = Math_Atan2S(normal.z, normal.x);
    const float deltaSeconds = Rayman_GetDeltaSeconds();

    Lean(play);
    sSlide.speed = fminf(sSlide.speed + GRAVITY * slopeSine * deltaSeconds, MAX_SPEED);
    if (sSlide.leanSide != 0 && sSlide.speed > LEANING_SPEED) {
        sSlide.speed = fmaxf(sSlide.speed - GRAVITY * deltaSeconds, LEANING_SPEED);
    }
    sSlide.heading = (int16_t)(fallYaw + sSlide.leanDegrees * DEGREES_TO_BINANG);
    sSlide.verticalVelocity =
        -sSlide.speed * slopeSine * cosf(sSlide.leanDegrees * DEGREES_TO_RADIANS) - GLUE_SPEED;
    RaymanEnemyTrace_Log(play, "SLIDE t speed %.2f slope %.1f lean %.1f heading %.1f pos %.1f %.1f %.1f",
                         sSlide.speed, asinf(slopeSine) / DEGREES_TO_RADIANS, sSlide.leanDegrees,
                         sSlide.heading / DEGREES_TO_BINANG, player->actor.world.pos.x, player->actor.world.pos.y,
                         player->actor.world.pos.z);
}

static float GetHorizontalSpeed(void) {
    if (sSlide.isAirborne) {
        return sSlide.speed;
    }
    return sqrtf(fmaxf(sSlide.speed * sSlide.speed - sSlide.verticalVelocity * sSlide.verticalVelocity, 0.0f));
}

static void Fly(PlayState* play, Player* player) {
    const float gravity = (sSlide.verticalVelocity > 0.0f) ? JUMP_RISING_GRAVITY : JUMP_FALLING_GRAVITY;
    const float startVelocity = sSlide.verticalVelocity;

    sSlide.verticalVelocity = fmaxf(sSlide.verticalVelocity - gravity * Rayman_GetDeltaSeconds(), -MAX_FALL_SPEED);
    sSlide.stepVelocity = (startVelocity + sSlide.verticalVelocity) * 0.5f;
    if (!sSlide.hasTurnedInAir && RaymanBody_HasAnimEnded()) {
        sSlide.hasTurnedInAir = true;
        RaymanAudio_PlayBankSound(SOUND_JUMP_TURN, 1.0f);
        RaymanBody_PlayModeAnim(ANIM_JUMP_RISE, false, ANIM_FPS);
    }
    RaymanEnemyTrace_Log(play, "SLIDE air speed %.2f vy %.2f y %.1f", sSlide.speed, sSlide.verticalVelocity,
                         player->actor.world.pos.y);
}

static void Land(PlayState* play) {
    sSlide.isAirborne = false;
    sSlide.leanSide = 0;
    RaymanAudio_PlayBankSound(SOUND_LAND, 1.0f);
    RaymanBody_PlayModeAnim(ANIM_SLIDE, true, ANIM_FPS);
    RaymanEnemyTrace_Log(play, "SLIDE landed");
}

// Off the slide floors Rayman runs on with the slide's speed, and his own moves take it from there.
static void Leave(PlayState* play) {
    RaymanBody_SetModeMotion(METRES_PER_SECOND(GetHorizontalSpeed()), sSlide.heading, sSlide.heading, 0.0f);
    RaymanBody_Stand();
    RaymanEnemyTrace_Log(play, "SLIDE end speed %.2f", sSlide.speed);
}

static void UpdateSlide(PlayState* play, Player* player, float stickMagnitude, int16_t stickYaw) {
    const bool isGlued = !sSlide.isAirborne && !(player->actor.bgCheckFlags & BGCHECKFLAG_GROUND) &&
                         GlueToSlide(play, player);
    const bool isGrounded = (player->actor.bgCheckFlags & BGCHECKFLAG_GROUND) != 0;
    const bool isOnSlide = isGlued || IsSlideFloor(play, player);

    if (sSlide.isAirborne && isGrounded && sSlide.verticalVelocity <= 0.0f) {
        if (!isOnSlide) {
            Leave(play);
            return;
        }
        Land(play);
    }
    if (!sSlide.isAirborne && isGrounded && !isOnSlide) {
        Leave(play);
        return;
    }
    if (!sSlide.isAirborne && !isGrounded) {
        sSlide.isAirborne = true;
        sSlide.hasTurnedInAir = true;
        sSlide.verticalVelocity = 0.0f;
    }
    if (!sSlide.isAirborne && (play->state.input[0].press.button & BTN_A)) {
        StartJump(play);
    }
    if (sSlide.isAirborne) {
        Fly(play, player);
    } else {
        SlideDown(play, player);
        sSlide.stepVelocity = sSlide.verticalVelocity;
    }
    RaymanBody_SetModeMotion(METRES_PER_SECOND(GetHorizontalSpeed()), sSlide.heading, sSlide.heading,
                             METRES_PER_SECOND(sSlide.stepVelocity));
}

static const RaymanFigure* GetItemFigure(void) {
    if (sItemFigure == NULL && RaymanRom_LoadOnce()) {
        sItemFigure = RaymanModel_LoadFigure("Learn_10", RAYMAN_FAMILY);
    }
    return sItemFigure;
}

static bool PoseItem(RaymanPose* pose, float frame) {
    return GetItemFigure() != NULL && RaymanAnim_EvaluatePose(ANIM_SLIDE, frame, pose);
}

bool RaymanSlide_PaintIcon(uint8_t* icon) {
    RaymanPose pose;

    return PoseItem(&pose, 0.0f) && RaymanShellIcon_PaintFigure(sItemFigure, &pose, icon);
}

static void DrawItem(PlayState* play, GetItemEntry* getItemEntry) {
    Vec3f origin = { 0.0f, 0.0f, 0.0f };
    Vec3f position;
    RaymanPose pose;

    if (!PoseItem(&pose, play->gameplayFrames * (ANIM_FPS / RAYMAN_GAME_FPS))) {
        return;
    }
    Matrix_MultVec3f(&origin, &position);
    RaymanModel_DrawFigure(play, sItemFigure, &pose, position, (int16_t)(play->gameplayFrames * ITEM_SPIN_PER_FRAME),
                           ITEM_FIGURE_SIZE, 1.0f);
}

void RaymanSlide_Register(const SOHModApi* api) {
    static SOHCustomItemRandomizer sLogic = {
        .structSize = sizeof(SOHCustomItemRandomizer),
        .type = SOH_CUSTOM_ITEM_TYPE_ITEM,
        .logicKey = RAYMAN_SLIDE_ITEM_KEY,
        .hintKey = RAYMAN_SLIDE_ITEM_KEY,
        .progressionGroup = "",
    };

    if (!SOH_MOD_API_HAS(api, SetCustomItemOwned)) {
        return;
    }

    SOHCustomItemDefinition item = Z64Items_Define(RAYMAN_SLIDE_ITEM_KEY, sIconTex, NULL);

    item.displayName = "Slide";
    item.presentationFlags = SOH_ITEM_HIDE_FROM_KALEIDO;
    item.getItemEntry.drawFunc = DrawItem;
    Z64Items_SetTextbox(&item, "You got the %rSlide%w!&As Rayman, slide down steep&slopes fast instead of "
                               "slipping.&\xAA leans, \x9F jumps.");
    RaymanPowerups_SetPoolGate(RAYMAN_POWERUP_SLIDE, &sLogic);
    Z64Items_SetLogic(&item, &sLogic);
    if (!Z64Items_Register(api, &item)) {
        api->Log("Could not register " RAYMAN_SLIDE_ITEM_KEY);
    }
}
