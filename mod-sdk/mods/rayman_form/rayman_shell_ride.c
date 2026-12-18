// The rideable shell, measured in Rodeo_40 (rayman2-spike/out/enemies/shell_riding.md, m6): it rests until Rayman
// touches it, says "GO!", then runs on its own at 15.7 m/s while the stick steers and B boosts. Riderless it runs on
// and blows up 2 s later. Its blast is a real OoT bomb explosion, so bombable walls, boulders and flowers react to it.
#include "rayman_shell_ride.h"

#include <math.h>

#include <libultraship/bridge/consolevariablebridge.h>

#include "z64items.h"

#include "rayman_audio.h"
#include "rayman_blast.h"
#include "rayman_enemy_trace.h"
#include "rayman_model.h"
#include "rayman_music.h"
#include "rayman_shell_icon.h"

#define SHELL_ACTOR_KEY "rayman_form.ride_shell"
// The old "Shell Needs Its Item" checkbox; on, it becomes the Shell power-up unchecked.
#define LEGACY_REQUIRES_ITEM_CVAR "gMods.RaymanForm.ShellRequiresItem"
#define SHELL_LEVEL "Rodeo_40"
#define SHELL_FAMILY 0x23
#define STATE_DORMANT 0
#define STATE_RUN_RIDERLESS 1
#define STATE_REST 6
#define STATE_EXPLODED 17
#define STATE_RIDE 16
#define STATE_GO 29

#define CRUISE_SPEED 15.7f
#define TURBO_FACTOR 1.5f
#define TURBO_SECONDS 1.0f
#define FULL_STICK_DEGREES_PER_SECOND 94.0f
#define RIDERLESS_SECONDS 2.0f
#define REMOUNT_SECONDS 0.5f
#define BLOCKED_SECONDS 1.332f
#define MOUNT_METRES 1.0f
#define DIRECT_HIT_METRES 3.0f
#define CRASH_DAMAGE_UNITS 12
#define DIRECT_HIT_DAMAGE_UNITS 20
// Rodeo_40's slope limit (dsgVar_28): walls met more squarely than this stop the shell instead of deflecting it.
#define HEAD_ON_BINANG 0x2000
#define STEP_SECONDS 0.19f
// The shell AI respawns 2.13 s after it blows up; the summoned one frees its slot after the same wait.
#define GONE_SECONDS 2.13f
#define FORGOTTEN_METRES 30.0f
#define SUMMON_METRES 2.0f

#define SOUND_GO_A 216
#define SOUND_GO_VOICE 50
#define SOUND_PANT 265
#define SOUND_STEP 37
#define SOUND_RUN_START 223
#define SOUND_TURBO 226
#define SOUND_SCRAPE 225
#define SOUND_EXPLODE 297
#define FULL_VOLUME_METRES 4.0f
#define SILENT_METRES 40.0f

#define COLLIDER_RADIUS_METRES 0.75f
#define COLLIDER_HEIGHT_METRES 1.62f
#define GRAVITY (-2.0f)
#define MAX_FALL (-20.0f)
#define BGCHECK_WALL_AND_FLOOR ((1 << 0) | (1 << 2))
#define STICK_FULL 60.0f
#define STICK_DEAD_ZONE 0.12f
#define DEGREES_TO_BINANG (65536.0f / 360.0f)
#define ITEM_FIGURE_SIZE 0.35f
#define ITEM_SPIN_PER_FRAME 0x300
#define ANY_DAMAGE 0xFFCFFFFF

typedef enum ShellPhase {
    SHELL_RESTING,
    SHELL_STARTING,
    SHELL_RIDDEN,
    SHELL_RIDERLESS,
    SHELL_EXPLODED,
} ShellPhase;

typedef struct RideShell {
    Actor actor;
    ColliderCylinder body;
    ColliderCylinder strike;
    const RaymanFigure* figure;
    RaymanPose pose;
    bool hasPose;
    uint32_t state;
    uint16_t anim;
    float frame;
    uint16_t frameCount;
    float framesPerTick;
    ShellPhase phase;
    float phaseSeconds;
    float speed;
    float turboSeconds;
    float blockedSeconds;
    float stepSeconds;
    uint32_t seatFrame;
    Vec3f lastPosition;
} RideShell;

static const SOHModApi* sApi;
static int16_t sShellActorId = -1;
static RideShell* sShell;
static const RaymanFigure* sItemFigure;

static const ALIGN_ASSET(2) char sShellIconTex[] = "__OTR__" RAYMAN_SHELL_ICON_RESOURCE;

static ColliderCylinderInit sBodyInit = {
    { COLTYPE_NONE, AT_NONE, AC_ON | AC_TYPE_PLAYER | AC_TYPE_ENEMY | AC_TYPE_OTHER, OC1_NONE, OC2_NONE,
      COLSHAPE_CYLINDER },
    { ELEMTYPE_UNK0, { 0, 0x00, 0x00 }, { ANY_DAMAGE, 0x00, 0x00 }, TOUCH_NONE, BUMP_ON, OCELEM_NONE },
    { 0, 0, 0, { 0, 0, 0 } },
};

static float ToUnits(float metres) {
    return metres * RAYMAN_GAME_UNITS_PER_METRE;
}

static float GetPlayerMetres(const RideShell* shell, PlayState* play) {
    Vec3f shellPosition = shell->actor.world.pos;
    Vec3f playerPosition = GET_PLAYER(play)->actor.world.pos;

    return Math_Vec3f_DistXYZ(&shellPosition, &playerPosition) / RAYMAN_GAME_UNITS_PER_METRE;
}

static void PlaySound(const RideShell* shell, PlayState* play, uint16_t bankIndex) {
    const float fade = (GetPlayerMetres(shell, play) - FULL_VOLUME_METRES) / (SILENT_METRES - FULL_VOLUME_METRES);

    RaymanAudio_PlayBankSound(bankIndex, 1.0f - CLAMP(fade, 0.0f, 1.0f));
}

static void EnterState(RideShell* shell, uint32_t state) {
    const RaymanFigureState* found = RaymanModel_GetState(shell->figure, state);

    if (found == NULL) {
        return;
    }
    shell->state = state;
    shell->anim = found->anim;
    shell->frame = 0.0f;
    shell->frameCount = (found->anim != RAYMAN_NO_INDEX) ? RaymanAnim_GetFrameCount(found->anim) : 0;
    shell->framesPerTick = found->framesPerSecond / RAYMAN_GAME_FPS;
}

// The ride states loop on their own animation, as the traces show, rather than chaining to their ROM next state.
static bool AdvanceAnim(RideShell* shell) {
    if (shell->frameCount == 0) {
        return true;
    }
    shell->frame += shell->framesPerTick;
    if (shell->frame < shell->frameCount) {
        return false;
    }
    if (shell->state == STATE_GO) {
        shell->frame = shell->frameCount - 0.01f;
        return true;
    }
    shell->frame = fmodf(shell->frame, (float)shell->frameCount);
    return false;
}

// "GO!" starts Rodeo_40's ride theme; a crash, a jump off or a rider lost before the start ends it.
static void FollowRideMusic(ShellPhase phase) {
    if (phase == SHELL_STARTING) {
        RaymanMusic_Play(RAYMAN_THEME_SHELL_RIDE);
    } else if (phase != SHELL_RIDDEN && RaymanMusic_GetTheme() == RAYMAN_THEME_SHELL_RIDE) {
        RaymanMusic_Stop();
    }
}

static void EnterPhase(RideShell* shell, PlayState* play, ShellPhase phase, uint32_t state) {
    FollowRideMusic(phase);
    shell->phase = phase;
    shell->phaseSeconds = 0.0f;
    EnterState(shell, state);
    RaymanEnemyTrace_Log(play, "ride phase %d state S%u", phase, state);
}

static bool IsRunning(const RideShell* shell) {
    return shell->phase == SHELL_RIDDEN || shell->phase == SHELL_RIDERLESS;
}

// The ridden crash hits Rayman for 3 HP and a riderless blast within 3 m for 5 HP, the AI's direct hits; the bomb
// itself spares him, as he reads only one of the shell's two messages.
static void Explode(RideShell* shell, PlayState* play, bool canHurtRayman) {
    const bool wasRidden = shell->phase == SHELL_RIDDEN || shell->phase == SHELL_STARTING;
    const float distance = GetPlayerMetres(shell, play);
    const uint8_t damage = wasRidden ? CRASH_DAMAGE_UNITS : DIRECT_HIT_DAMAGE_UNITS;
    const bool isRaymanHit = canHurtRayman && distance < DIRECT_HIT_METRES && sApi->IsFormActive(RAYMAN_FORM_KEY);

    PlaySound(shell, play, SOUND_EXPLODE);
    RaymanBlast_Spawn(play, shell->actor.world.pos);
    if (isRaymanHit) {
        RaymanBlast_Strike(play, &shell->strike, shell->actor.world.pos, DIRECT_HIT_METRES, damage);
    }
    RaymanEnemyTrace_Log(play, "ride explodes ridden %d distance %.2f rayman %d damage %d", wasRidden, distance,
                         isRaymanHit, isRaymanHit ? damage : 0);
    shell->speed = 0.0f;
    shell->actor.speedXZ = 0.0f;
    EnterPhase(shell, play, SHELL_EXPLODED, STATE_EXPLODED);
}

static void Steer(RideShell* shell, PlayState* play, float deltaSeconds) {
    const float raw = play->state.input[0].cur.stick_x / STICK_FULL;
    const float magnitude = fminf(fabsf(raw), 1.0f);

    if (magnitude < STICK_DEAD_ZONE) {
        return;
    }

    const float stick = copysignf((magnitude - STICK_DEAD_ZONE) / (1.0f - STICK_DEAD_ZONE), raw);

    shell->actor.shape.rot.y -= (int16_t)(stick * FULL_STICK_DEGREES_PER_SECOND * deltaSeconds * DEGREES_TO_BINANG);
}

static void UpdateTurbo(RideShell* shell, PlayState* play, float deltaSeconds) {
    shell->turboSeconds -= deltaSeconds;
    if (shell->turboSeconds > 0.0f || !(play->state.input[0].press.button & BTN_B)) {
        return;
    }
    shell->turboSeconds = TURBO_SECONDS;
    PlaySound(shell, play, SOUND_TURBO);
    RaymanEnemyTrace_Log(play, "ride turbo");
}

static float GetTargetSpeed(const RideShell* shell) {
    const bool isBoosted = shell->phase == SHELL_RIDDEN && shell->turboSeconds > 0.0f;

    return isBoosted ? CRUISE_SPEED * TURBO_FACTOR : CRUISE_SPEED;
}

// Glancing walls turn the shell along them with a scrape; true when it met one head-on instead.
static bool MeetWall(RideShell* shell, PlayState* play) {
    Actor* actor = &shell->actor;
    const int16_t intoWall = (int16_t)(actor->wallYaw + 0x8000);
    const int16_t offset = (int16_t)(actor->shape.rot.y - intoWall);

    if (!(actor->bgCheckFlags & BGCHECKFLAG_WALL)) {
        return false;
    }
    if (ABS(offset) < HEAD_ON_BINANG) {
        return true;
    }
    if (ABS(offset) < 0x4000) {
        actor->shape.rot.y = (int16_t)(intoWall + ((offset > 0) ? 0x4000 : -0x4000));
        PlaySound(shell, play, SOUND_SCRAPE);
    }
    return false;
}

static void PlaySteps(RideShell* shell, PlayState* play, float deltaSeconds) {
    shell->stepSeconds += deltaSeconds;
    if (shell->stepSeconds < STEP_SECONDS) {
        return;
    }
    shell->stepSeconds -= STEP_SECONDS;
    PlaySound(shell, play, SOUND_STEP);
}

// Rayman asks for his seat every frame he rides; a frame without it means the game took him off.
static bool HasRiderLeft(const RideShell* shell, PlayState* play) {
    return play->gameplayFrames - shell->seatFrame > 1;
}

static void UpdateRun(RideShell* shell, PlayState* play, float deltaSeconds) {
    const bool isRidden = shell->phase == SHELL_RIDDEN;
    const bool isHeadOn = MeetWall(shell, play);

    shell->blockedSeconds = isHeadOn ? shell->blockedSeconds + deltaSeconds : 0.0f;
    if (isRidden && isHeadOn) {
        Explode(shell, play, true);
        return;
    }
    if ((shell->actor.bgCheckFlags & BGCHECKFLAG_WATER) || shell->blockedSeconds >= BLOCKED_SECONDS) {
        Explode(shell, play, true);
        return;
    }
    if (!isRidden && shell->phaseSeconds >= RIDERLESS_SECONDS) {
        Explode(shell, play, true);
        return;
    }
    if (isRidden) {
        Steer(shell, play, deltaSeconds);
        UpdateTurbo(shell, play, deltaSeconds);
    }
    shell->speed = GetTargetSpeed(shell);
    PlaySteps(shell, play, deltaSeconds);
}

static void StartRunning(RideShell* shell, PlayState* play) {
    shell->speed = CRUISE_SPEED;
    shell->turboSeconds = 0.0f;
    shell->blockedSeconds = 0.0f;
    PlaySound(shell, play, SOUND_RUN_START);
    EnterPhase(shell, play, SHELL_RIDDEN, STATE_RIDE);
}

static bool IsForgotten(const RideShell* shell, PlayState* play) {
    return !sApi->IsFormActive(RAYMAN_FORM_KEY) || GetPlayerMetres(shell, play) > FORGOTTEN_METRES;
}

static void UpdatePhase(RideShell* shell, PlayState* play, float deltaSeconds, bool hasAnimEnded) {
    switch (shell->phase) {
        case SHELL_RESTING:
            if (IsForgotten(shell, play)) {
                Actor_Kill(&shell->actor);
            } else if (shell->frame < shell->framesPerTick) {
                PlaySound(shell, play, SOUND_PANT);
            }
            break;
        case SHELL_STARTING:
            if (HasRiderLeft(shell, play)) {
                EnterPhase(shell, play, SHELL_RESTING, STATE_REST);
            } else if (hasAnimEnded) {
                StartRunning(shell, play);
            }
            break;
        case SHELL_RIDDEN:
            if (HasRiderLeft(shell, play)) {
                EnterPhase(shell, play, SHELL_RIDERLESS, STATE_RUN_RIDERLESS);
            }
            UpdateRun(shell, play, deltaSeconds);
            break;
        case SHELL_RIDERLESS:
            UpdateRun(shell, play, deltaSeconds);
            break;
        case SHELL_EXPLODED:
            if (shell->phaseSeconds >= GONE_SECONDS) {
                Actor_Kill(&shell->actor);
            }
            break;
        default:
            Explode(shell, play, false);
            break;
    }
}

static void TakeHit(RideShell* shell, PlayState* play) {
    if (!(shell->body.base.acFlags & AC_HIT)) {
        return;
    }
    shell->body.base.acFlags &= ~AC_HIT;
    RaymanEnemyTrace_Log(play, "ride hit");
    if (shell->phase != SHELL_EXPLODED) {
        Explode(shell, play, true);
    }
}

static void MoveShell(RideShell* shell, PlayState* play) {
    Actor* actor = &shell->actor;

    actor->world.rot.y = actor->shape.rot.y;
    actor->speedXZ = METRES_PER_SECOND(shell->speed);
    Actor_MoveXZGravity(actor);
    Actor_UpdateBgCheckInfo(play, actor, shell->body.dim.height * 0.5f, shell->body.dim.radius,
                            shell->body.dim.height, BGCHECK_WALL_AND_FLOOR);
}

static void LogMotion(RideShell* shell, PlayState* play, float deltaSeconds) {
    const float metres = Math_Vec3f_DistXZ(&shell->lastPosition, &shell->actor.world.pos) / RAYMAN_GAME_UNITS_PER_METRE;

    shell->lastPosition = shell->actor.world.pos;
    if (!IsRunning(shell)) {
        return;
    }
    RaymanEnemyTrace_Log(play, "ride run phase %d t %.3f pos %.1f %.1f %.1f speed %.2f yaw %.1f turbo %.2f wall %d",
                         shell->phase, shell->phaseSeconds, shell->actor.world.pos.x, shell->actor.world.pos.y,
                         shell->actor.world.pos.z, metres / deltaSeconds, shell->actor.shape.rot.y / DEGREES_TO_BINANG,
                         shell->turboSeconds, (shell->actor.bgCheckFlags & BGCHECKFLAG_WALL) != 0);
}

static void UpdateShell(Actor* actor, PlayState* play) {
    RideShell* shell = (RideShell*)actor;
    const float deltaSeconds = Rayman_GetDeltaSeconds();
    const bool hasAnimEnded = AdvanceAnim(shell);

    shell->phaseSeconds += deltaSeconds;
    TakeHit(shell, play);
    UpdatePhase(shell, play, deltaSeconds, hasAnimEnded);
    if (actor->update == NULL) {
        return;
    }
    MoveShell(shell, play);
    LogMotion(shell, play, deltaSeconds);
    shell->hasPose = shell->anim != RAYMAN_NO_INDEX && RaymanAnim_EvaluatePose(shell->anim, shell->frame, &shell->pose);
    Collider_UpdateCylinder(actor, &shell->body);
    if (shell->phase != SHELL_EXPLODED) {
        CollisionCheck_SetAC(play, &play->colChkCtx, &shell->body.base);
    }
}

static void DrawShell(Actor* actor, PlayState* play) {
    RideShell* shell = (RideShell*)actor;

    if (!shell->hasPose || shell->phase == SHELL_EXPLODED) {
        return;
    }
    RaymanModel_DrawFigure(play, shell->figure, &shell->pose, actor->world.pos, actor->shape.rot.y, 1.0f, 1.0f);
}

static void InitShell(Actor* actor, PlayState* play) {
    RideShell* shell = (RideShell*)actor;

    shell->figure = RaymanModel_LoadFigure(SHELL_LEVEL, SHELL_FAMILY);
    if (shell->figure == NULL || sShell != NULL) {
        shell->figure = NULL;
        Actor_Kill(actor);
        return;
    }
    sShell = shell;
    actor->room = -1;
    actor->flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED;
    actor->gravity = GRAVITY;
    actor->minVelocityY = MAX_FALL;
    actor->colChkInfo.mass = MASS_HEAVY;
    Collider_InitCylinder(play, &shell->body);
    Collider_SetCylinder(play, &shell->body, actor, &sBodyInit);
    shell->body.dim.radius = (int16_t)ToUnits(COLLIDER_RADIUS_METRES);
    shell->body.dim.height = (int16_t)ToUnits(COLLIDER_HEIGHT_METRES);
    Collider_InitCylinder(play, &shell->strike);
    Collider_SetCylinder(play, &shell->strike, actor, RaymanBlast_GetStrikeInit());
    ActorShape_Init(&actor->shape, 0.0f, ActorShadow_DrawCircle, shell->body.dim.radius * 1.6f);
    shell->lastPosition = actor->world.pos;
    EnterPhase(shell, play, SHELL_RESTING, STATE_REST);
}

static void DestroyShell(Actor* actor, PlayState* play) {
    RideShell* shell = (RideShell*)actor;

    if (shell->figure == NULL) {
        return;
    }
    if (sShell == shell) {
        sShell = NULL;
    }
    Collider_DestroyCylinder(play, &shell->body);
    Collider_DestroyCylinder(play, &shell->strike);
    RaymanModel_ReleaseFigure(shell->figure);
}

bool RaymanShellRide_Summon(const RaymanPowerupContext* context) {
    PlayState* play = context->play;
    const Player* player = context->player;

    if (!context->isOnGround || sShell != NULL || sShellActorId < 0) {
        return false;
    }

    const int16_t yaw = player->actor.shape.rot.y;
    const float angle = yaw * (RAYMAN_PI / 32768.0f);
    const float ahead = ToUnits(SUMMON_METRES);
    const Vec3f at = { player->actor.world.pos.x + sinf(angle) * ahead, player->actor.world.pos.y,
                       player->actor.world.pos.z + cosf(angle) * ahead };

    return Actor_Spawn(&play->actorCtx, play, sShellActorId, at.x, at.y, at.z, 0, yaw, 0, 0) != NULL;
}

bool RaymanShellRide_TryMount(PlayState* play, Player* player) {
    RideShell* shell = sShell;
    const bool isResting = shell != NULL && shell->phase == SHELL_RESTING;
    const bool isRemountable =
        shell != NULL && shell->phase == SHELL_RIDERLESS && shell->phaseSeconds >= REMOUNT_SECONDS;

    if ((!isResting && !isRemountable) || GetPlayerMetres(shell, play) >= MOUNT_METRES) {
        return false;
    }
    shell->seatFrame = play->gameplayFrames;
    if (isRemountable) {
        shell->phase = SHELL_RIDDEN;
        EnterState(shell, STATE_RIDE);
        RaymanEnemyTrace_Log(play, "ride remount");
        return true;
    }
    PlaySound(shell, play, SOUND_GO_A);
    PlaySound(shell, play, SOUND_GO_VOICE);
    PlaySound(shell, play, SOUND_PANT);
    PlaySound(shell, play, SOUND_STEP);
    EnterPhase(shell, play, SHELL_STARTING, STATE_GO);
    return true;
}

// Rayman sits at the shell's own origin, as in the Rodeo_40 traces; his riding pose lifts him onto it.
bool RaymanShellRide_GetSeat(PlayState* play, Vec3f* position, int16_t* yaw) {
    RideShell* shell = sShell;

    if (shell == NULL || (shell->phase != SHELL_STARTING && shell->phase != SHELL_RIDDEN)) {
        return false;
    }
    shell->seatFrame = play->gameplayFrames;
    *position = shell->actor.world.pos;
    *yaw = shell->actor.shape.rot.y;
    return true;
}

bool RaymanShellRide_JumpOff(PlayState* play) {
    RideShell* shell = sShell;

    if (shell == NULL || shell->phase != SHELL_RIDDEN) {
        return false;
    }
    shell->speed = CRUISE_SPEED;
    shell->turboSeconds = 0.0f;
    EnterPhase(shell, play, SHELL_RIDERLESS, STATE_RUN_RIDERLESS);
    return true;
}

void RaymanShellRide_ExplodeUnderRider(PlayState* play) {
    RideShell* shell = sShell;

    if (shell == NULL || (shell->phase != SHELL_STARTING && shell->phase != SHELL_RIDDEN)) {
        return;
    }
    Explode(shell, play, false);
}

// Loaded once for the item's model and icon and kept for good.
static const RaymanFigure* GetItemFigure(void) {
    if (sItemFigure == NULL && RaymanRom_LoadOnce()) {
        sItemFigure = RaymanModel_LoadFigure(SHELL_LEVEL, SHELL_FAMILY);
    }
    return sItemFigure;
}

// The shell standing at its spawn point (S0).
bool RaymanShellRide_PaintIcon(uint8_t* icon) {
    const RaymanFigure* figure = GetItemFigure();
    const uint16_t anim = (figure != NULL) ? RaymanModel_GetStateAnim(figure, STATE_DORMANT) : RAYMAN_NO_INDEX;
    RaymanPose pose;

    if (anim == RAYMAN_NO_INDEX || !RaymanAnim_EvaluatePose(anim, 0.0f, &pose)) {
        return false;
    }
    return RaymanShellIcon_PaintFigure(figure, &pose, icon);
}

static void DrawShellItem(PlayState* play, GetItemEntry* getItemEntry) {
    Vec3f origin = { 0.0f, 0.0f, 0.0f };
    Vec3f position;
    RaymanPose pose;

    if (GetItemFigure() == NULL) {
        return;
    }

    const uint16_t anim = RaymanModel_GetStateAnim(sItemFigure, STATE_REST);

    if (anim == RAYMAN_NO_INDEX ||
        !RaymanAnim_EvaluatePose(anim, (float)play->gameplayFrames, &pose)) {
        return;
    }
    Matrix_MultVec3f(&origin, &position);
    RaymanModel_DrawFigure(play, sItemFigure, &pose, position, (int16_t)(play->gameplayFrames * ITEM_SPIN_PER_FRAME),
                           ITEM_FIGURE_SIZE, 1.0f);
}

static void RegisterItem(const SOHModApi* api) {
    static SOHCustomItemRandomizer sLogic = {
        .structSize = sizeof(SOHCustomItemRandomizer),
        .type = SOH_CUSTOM_ITEM_TYPE_ITEM,
    };
    SOHCustomItemDefinition item = Z64Items_Define(RAYMAN_SHELL_ITEM_KEY, sShellIconTex, NULL);

    item.displayName = "Rayman's Shell";
    item.presentationFlags = SOH_ITEM_HIDE_FROM_KALEIDO;
    Z64Items_SetTextbox(&item, RaymanPowerups_SetItemText(RAYMAN_POWERUP_SHELL,
                                                          "You got %rRayman's Shell%w!&On the ground, {button} "
                                                          "calls&up a shell. Touch it to ride.^It runs by itself: "
                                                          "\xAA steers,&\xA0 speeds up, \x9F jumps off.&Ram a wall "
                                                          "and it blows up&like a bomb!"));
    item.getItemEntry.drawFunc = DrawShellItem;
    RaymanPowerups_SetPoolGate(RAYMAN_POWERUP_SHELL, &sLogic);
    Z64Items_SetLogic(&item, &sLogic);
    if (!Z64Items_Register(api, &item)) {
        api->Log("Could not register " RAYMAN_SHELL_ITEM_KEY);
    }
}

static void MigrateRequiresItemOption(void) {
    if (CVarGetInteger(LEGACY_REQUIRES_ITEM_CVAR, 0) != 0) {
        CVarSetInteger(RAYMAN_SHELL_OWNED_CVAR, 0);
    }
    CVarClear(LEGACY_REQUIRES_ITEM_CVAR);
}

void RaymanShellRide_Register(const SOHModApi* api) {
    SOHActorDefinition definition = { 0 };

    sApi = api;
    MigrateRequiresItemOption();
    RegisterItem(api);
    if (!SOH_MOD_API_HAS(api, RegisterActor)) {
        return;
    }
    definition.structSize = sizeof(definition);
    definition.key = SHELL_ACTOR_KEY;
    definition.description = "Rayman's rideable shell";
    // It updates before the player, so Rayman sits where the shell is this very frame.
    definition.category = ACTORCAT_BG;
    definition.objectId = OBJECT_GAMEPLAY_KEEP;
    definition.instanceSize = sizeof(RideShell);
    definition.init = InitShell;
    definition.destroy = DestroyShell;
    definition.update = UpdateShell;
    definition.draw = DrawShell;
    sShellActorId = api->RegisterActor(&definition);
}
