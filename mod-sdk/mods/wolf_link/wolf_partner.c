#include "wolf_internal.h"

// The old call played the howl's wave once: 1.7 s of it.
#define CALL_HOWL_FRAMES 34

static s16 sPartnerActorId = -1;
static bool sIsPartnerServiceJoined;
static s16 sCallHowlFrames;

static WolfInput AimStick(s16 yaw, f32 value);
static WolfInput ReadCommandInput(WolfPartner* partner);
static bool IsHuntable(Actor* enemy, Player* player);
static Actor* FindPrey(PlayState* play, WolfPartner* partner, Player* player);
static WolfInput ThinkHunt(WolfPartner* partner, Actor* prey);
static bool IsInPlayerPath(WolfPartner* partner, Player* player);
static WolfInput ThinkFollow(WolfPartner* partner, Player* player);
static bool ShouldRecallPartner(WolfPartner* partner, Player* player);
static void PlaceBehindPlayer(Actor* actor, Player* player);
static void HoldCallHowl(void);
static void InitPartner(Actor* actor, PlayState* play);
static void DestroyPartner(Actor* actor, PlayState* play);
static void UpdatePartner(Actor* actor, PlayState* play);
static void DrawPartner(Actor* actor, PlayState* play);
static Actor* GetCommandablePartner(PlayState* play);
static bool BeginPartnerCommand(PlayState* play);
static void EndPartnerCommand(PlayState* play);
static void PassPartnerCommand(PlayState* play, const Input* input, s16 cameraYaw);
static void JoinPartnerService(void);
static bool IsPartnerWanted(void);

CrystalMode GetCrystalMode(void) {
    return CVarGetInteger("gMods.WolfLink.CrystalMode", CRYSTAL_TRANSFORMS);
}

static WolfInput AimStick(s16 yaw, f32 value) {
    WolfInput in = { 0 };
    in.stickValue = value;
    in.stickYaw = yaw;
    in.moveYaw = yaw;
    return in;
}

static WolfInput ReadCommandInput(WolfPartner* partner) {
    WolfInput in = { 0 };
    f32 stickMagnitude;
    func_80077D10(&stickMagnitude, &in.stickYaw, &partner->command);
    in.stickValue = MIN(stickMagnitude / STICK_RANGE, 1.0f);
    in.moveYaw = (s16)(partner->commandCameraYaw + in.stickYaw);
    in.aPress = CHECK_BTN_ALL(partner->command.press.button, BTN_A);
    in.bPress = CHECK_BTN_ALL(partner->command.press.button, BTN_B);
    in.bHeld = CHECK_BTN_ALL(partner->command.cur.button, BTN_B);
    return in;
}

static bool IsHuntable(Actor* enemy, Player* player) {
    bool isTargetable = (enemy->flags & ACTOR_FLAG_ATTENTION_ENABLED) && enemy->update != NULL;
    return isTargetable && Actor_WorldDistXZToActor(&player->actor, enemy) < PARTNER_HUNT_RANGE &&
           fabsf(enemy->world.pos.y - player->actor.world.pos.y) < PARTNER_HUNT_HEIGHT;
}

// Link's own target comes first, then the enemy nearest the wolf that threatens Link.
static Actor* FindPrey(PlayState* play, WolfPartner* partner, Player* player) {
    Actor* focus = player->focusActor;
    if (focus != NULL && focus->category == ACTORCAT_ENEMY && IsHuntable(focus, player)) {
        return focus;
    }
    Actor* prey = NULL;
    f32 nearest = FLT_MAX;
    for (Actor* enemy = WOLF_FIRST_ACTOR(play, ACTORCAT_ENEMY); enemy != NULL; enemy = enemy->next) {
        f32 distance = Actor_WorldDistXZToActor(&partner->actor, enemy);
        if (IsHuntable(enemy, player) && distance < nearest) {
            nearest = distance;
            prey = enemy;
        }
    }
    return prey;
}

static WolfInput ThinkHunt(WolfPartner* partner, Actor* prey) {
    f32 distance = Actor_WorldDistXZToActor(&partner->actor, prey);
    f32 reach = TpLength(PARTNER_ATTACK_RANGE);
    WolfInput in = AimStick(Actor_WorldYawTowardActor(&partner->actor, prey), distance > reach ? 1.0f : 0.0f);
    if (distance <= reach && partner->biteCooldown <= 0 && IsFreeProc(gWolf.proc)) {
        in.bPress = true;
        partner->biteCooldown = PARTNER_BITE_INTERVAL;
    }
    return in;
}

static bool IsInPlayerPath(WolfPartner* partner, Player* player) {
    s16 towardWolf = Actor_WorldYawTowardActor(&player->actor, &partner->actor);
    return WOLF_PLAYER_SPEED(player) >= PLAYER_WALKING_SPEED &&
           AngleDistance(towardWolf, player->yaw) < PARTNER_YIELD_ANGLE &&
           Actor_WorldDistXZToActor(&player->actor, &partner->actor) < PARTNER_YIELD_LOOKAHEAD;
}

// Same courtesy as Malon and Cojiro: trail Link at a short gap, step out of his way, never crowd him.
static WolfInput ThinkFollow(WolfPartner* partner, Player* player) {
    Actor* actor = &partner->actor;
    f32 clearance = Actor_WorldDistXZToActor(actor, &player->actor) - PARTNER_RADIUS - PLAYER_RADIUS;
    s16 towardLink = Actor_WorldYawTowardActor(actor, &player->actor);

    if (IsInPlayerPath(partner, player)) {
        s16 side = (s16)(Actor_WorldYawTowardActor(&player->actor, actor) - player->yaw) >= 0 ? 0x4000 : -0x4000;
        partner->isCatchingUp = false;
        return AimStick((s16)(player->yaw + side), FULL_STICK_VALUE);
    }
    if (clearance < PARTNER_BACK_OFF_GAP) {
        partner->isCatchingUp = false;
        return AimStick((s16)(towardLink + 0x8000), PARTNER_MIN_STICK);
    }
    if (partner->isCatchingUp ? clearance <= PARTNER_FOLLOW_GAP : clearance < PARTNER_RESUME_GAP) {
        partner->isCatchingUp = false;
        return AimStick(towardLink, 0.0f);
    }
    partner->isCatchingUp = true;
    f32 share = (clearance - PARTNER_FOLLOW_GAP) / (PARTNER_RUN_GAP - PARTNER_FOLLOW_GAP);
    WolfInput in = AimStick(towardLink, CLAMP(share, PARTNER_MIN_STICK, 1.0f));
    in.aPress = clearance > PARTNER_DASH_GAP && IsFreeProc(gWolf.proc);
    return in;
}

static bool ShouldRecallPartner(WolfPartner* partner, Player* player) {
    bool isLinkGrounded = player->actor.bgCheckFlags & BG_ON_GROUND;
    bool isFar = Actor_WorldDistXZToActor(&partner->actor, &player->actor) > PARTNER_RECALL_DISTANCE ||
                 fabsf(partner->actor.world.pos.y - player->actor.world.pos.y) > PARTNER_RECALL_HEIGHT;
    return isLinkGrounded && isFar && !partner->isCommanded;
}

static void PlaceBehindPlayer(Actor* actor, Player* player) {
    actor->world.pos = player->actor.world.pos;
    actor->world.pos.x -= Math_SinS(player->actor.shape.rot.y) * PARTNER_SPAWN_BEHIND;
    actor->world.pos.z -= Math_CosS(player->actor.shape.rot.y) * PARTNER_SPAWN_BEHIND;
    actor->prevPos = actor->world.pos;
    actor->velocity = (Vec3f){ 0.0f, 0.0f, 0.0f };
    WOLF_ACTOR_SPEED(actor) = 0.0f;
}

static void InitPartner(Actor* actor, PlayState* play) {
    WolfPartner* partner = (WolfPartner*)actor;
    actor->room = -1;
    ActorShape_Init(&actor->shape, 0.0f, DrawWolfShadow, PARTNER_SHADOW_SCALE);
    LoadAssets();
    ResetWolfState();
    FaceYaw(actor->shape.rot.y);
    partner->isCatchingUp = true;
    gEmerge = 0.0f;
    gPartner = partner;
}

static void DestroyPartner(Actor* actor, PlayState* play) {
    if (gPartner == (WolfPartner*)actor) {
        gPartner = NULL;
        gEmerge = 1.0f;
    }
}

static void UpdatePartner(Actor* actor, PlayState* play) {
    WolfPartner* partner = (WolfPartner*)actor;
    Player* player = GET_PLAYER(play);
    if (!gAssetsLoaded || gIsWolf || player == NULL) {
        Actor_Kill(actor);
        return;
    }
    SetVoiceEmitter(actor);
    if (ShouldRecallPartner(partner, player)) {
        PlaceBehindPlayer(actor, player);
    }
    gEmerge = MIN(1.0f, gEmerge + PARTNER_EMERGE_STEP);
    partner->biteCooldown = MAX(0, partner->biteCooldown - 1);

    WolfBody body = { 0 };
    body.actor = actor;
    WolfInput in;
    if (partner->isCommanded) {
        in = ReadCommandInput(partner);
    } else {
        body.focus = FindPrey(play, partner, player);
        in = body.focus != NULL ? ThinkHunt(partner, body.focus) : ThinkFollow(partner, player);
    }
    UpdateTimers();
    if (gWolf.proc == PROC_WOLF_GAME_DRIVEN) {
        StartFromCurrentPace(&body);
    }
    StepWolf(play, &body, &in);
    WOLF_ACTOR_SPEED(actor) = TpSpeed(gWolf.speedF);
    ApplyActorMotion(actor);
    Actor_MoveXZGravity(actor);
    Actor_UpdateBgCheckInfo(play, actor, PARTNER_WALL_HEIGHT, PARTNER_RADIUS, PARTNER_CEILING_HEIGHT,
                            PARTNER_BGCHECK_FLAGS);
    actor->focus.pos = actor->world.pos;
    actor->focus.pos.y += HEAD_HEIGHT * RenderScale();
    PlaceFeet(actor);
    FinishWolfFrame(play, &body, &in);
}

static void DrawPartner(Actor* actor, PlayState* play) {
    if (gAssetsLoaded) {
        DrawWolfMesh(play, actor);
    }
}

static Actor* GetCommandablePartner(PlayState* play) {
    return gPartner != NULL && IsLiveActor(play, &gPartner->actor) ? &gPartner->actor : NULL;
}

static bool BeginPartnerCommand(PlayState* play) {
    if (GetCommandablePartner(play) == NULL) {
        return false;
    }
    gPartner->isCommanded = true;
    memset(&gPartner->command, 0, sizeof(Input));
    return true;
}

static void EndPartnerCommand(PlayState* play) {
    if (GetCommandablePartner(play) != NULL) {
        gPartner->isCommanded = false;
    }
}

static void PassPartnerCommand(PlayState* play, const Input* input, s16 cameraYaw) {
    if (GetCommandablePartner(play) != NULL && gPartner->isCommanded) {
        gPartner->command = *input;
        gPartner->commandCameraYaw = cameraYaw;
    }
}

// The Command Melody mod publishes its registry late, so joining is retried until it answers.
static void JoinPartnerService(void) {
    if (sIsPartnerServiceJoined || !SOH_MOD_API_HAS(gApi, FindService)) {
        return;
    }
    NeiRegisterPartnerV1 join = (NeiRegisterPartnerV1)gApi->FindService(PARTNER_SERVICE);
    static const NeiPartnerV1 provider = { sizeof(provider),    PARTNER_ACTOR_KEY,
                                           "Wolf Link",         GetCommandablePartner,
                                           BeginPartnerCommand, EndPartnerCommand,
                                           PassPartnerCommand,  0 };
    if (join != NULL) {
        sIsPartnerServiceJoined = join(&provider);
    }
}

static bool IsPartnerWanted(void) {
    return gIsPartnerCalled && !gIsWolf && GetCrystalMode() == CRYSTAL_CALLS_PARTNER;
}

// TP's howl sequence holds its note for as long as it is asked for; the call lasts one breath of it.
static void HoldCallHowl(void) {
    if (sCallHowlFrames <= 0) {
        return;
    }
    sCallHowlFrames--;
    PlayVoiceLevel("WL_V_HOWL");
}

void UpdatePartnerPresence(void) {
    PlayState* play = gPlayState;
    HoldCallHowl();
    JoinPartnerService();
    if (play == NULL) {
        return;
    }
    if (gPartner != NULL && !IsLiveActor(play, &gPartner->actor)) {
        gPartner = NULL;
    }
    if (!IsPartnerWanted()) {
        if (gPartner != NULL) {
            Actor_Kill(&gPartner->actor);
        }
        return;
    }
    Player* player = GET_PLAYER(play);
    if (gPartner != NULL || sPartnerActorId < 0 || player == NULL || !LoadAssets()) {
        return;
    }
    if (gPartnerSpawnDelay > 0) {
        gPartnerSpawnDelay--;
        return;
    }
    if (!(player->actor.bgCheckFlags & BG_ON_GROUND)) {
        return;
    }
    Actor* spawned =
        Actor_Spawn(&play->actorCtx, play, sPartnerActorId, player->actor.world.pos.x, player->actor.world.pos.y,
                    player->actor.world.pos.z, 0, player->actor.shape.rot.y, 0, 0);
    if (spawned != NULL) {
        PlaceBehindPlayer(spawned, player);
    }
    gPartnerSpawnDelay = PARTNER_SPAWN_DELAY;
}

void RegisterPartnerActor(void) {
    if (!SOH_MOD_API_HAS(gApi, RegisterActor)) {
        return;
    }
    SOHActorDefinition actor = { 0 };
    actor.structSize = sizeof(actor);
    actor.key = PARTNER_ACTOR_KEY;
    actor.description = "Wolf Link partner";
    actor.category = ACTORCAT_NPC;
    actor.actorFlags = ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED | ACTOR_FLAG_FRIENDLY;
    actor.objectId = OBJECT_GAMEPLAY_KEEP;
    actor.instanceSize = sizeof(WolfPartner);
    actor.init = InitPartner;
    actor.destroy = DestroyPartner;
    actor.update = UpdatePartner;
    actor.draw = DrawPartner;
    sPartnerActorId = gApi->RegisterActor(&actor);
}

void TogglePartner(void) {
    gIsPartnerCalled = !gIsPartnerCalled;
    gPartnerSpawnDelay = 0;
    if (gIsPartnerCalled) {
        sCallHowlFrames = CALL_HOWL_FRAMES;
    }
}
