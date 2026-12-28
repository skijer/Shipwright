#include "tooie_body.h"

#include <math.h>
#include <stdlib.h>

#include "tooie_ailments.h"
#include "tooie_attacks.h"
#include "tooie_audio.h"
#include "tooie_blaster_walk.h"
#include "tooie_character.h"
#include "tooie_clamber.h"
#include "tooie_collision.h"
#include "tooie_concert.h"
#include "tooie_controls.h"
#include "tooie_crawl.h"
#include "tooie_drops.h"
#include "tooie_eggs.h"
#include "tooie_form_traits.h"
#include "tooie_fx.h"
#include "tooie_gimmicks.h"
#include "tooie_health.h"
#include "tooie_move_locks.h"
#include "tooie_input.h"
#include "tooie_mirror_shield.h"
#include "tooie_mumbo_pads.h"
#include "tooie_net.h"
#include "tooie_peer.h"
#include "tooie_platforms.h"
#include "tooie_poses.h"
#include "tooie_render.h"
#include "tooie_taxi.h"
#include "tooie_shock_pads.h"
#include "tooie_claw_trail.h"
#include "tooie_story_gates.h"
#include "tooie_story_wind.h"
#include "tooie_transform.h"

#define NO_SCENE (-1)
#define FOOT_SPREAD 6.0f
#define EXIT_SPEED_MIN 0.1f
#define LOGIC_FRAMES_PER_SECOND 20.0f
// Link flickers through hits for this many frames; renewing it each frame keeps a form that cannot be hurt untouched.
#define INVULNERABLE_FRAMES 2
// The game's relative stick (PadUtils_UpdateRelXY) tops out here on each axis.
#define STICK_FULL 60.0f
#define RADIANS_TO_DEGREES (180.0f / 3.14159265f)
#define MIN_LOOK_LENGTH 0.001f
// Link moved further than Banjo can in a frame: a void out, a respawn or a warp put him there.
#define TELEPORT_DISTANCE 60.0f
#define INFINITE_EGGS 100
#define INFINITE_RED_FEATHERS 50
#define INFINITE_GOLD_FEATHERS 10
#define SHOE_SECONDS 20.0f
#define FIRST_PERSON_LOOK_DISTANCE 100.0f
// Link walks straight up walls lower than this (Player_UpdateCommon's wall check height); OoT stairs assume it.
#define LINK_STEP_HEIGHT 26.0f
// The game's inventory id of proximity eggs, which only its multiplayer hands out.
#define ITEM_PROXIMITY_EGGS 0x45
// A Banjo-Tooie blast's shake (its amount is the game's camera shake in its units) as an OoT quake.
#define QUAKE_SPEED 20000
#define QUAKE_UNITS_PER_SHAKE 0.25f
#define QUAKE_FRAMES 12
#define QUAKE_TYPE 3

typedef struct ShoeButton {
    uint32_t button;
    BtPickup pickup;
} ShoeButton;

static const ShoeButton kShoeButtons[] = {
    { BTN_DUP, BT_PICKUP_TURBO_TRAINERS },
    { BTN_DDOWN, BT_PICKUP_WADING_BOOTS },
    { BTN_DLEFT, BT_PICKUP_SPRINGY_STEP_SHOES },
    { BTN_DRIGHT, BT_PICKUP_CLAW_CLAMBER_BOOTS },
};

static const BtItem kEggItems[] = {
    BT_ITEM_BLUE_EGGS,   BT_ITEM_FIRE_EGGS, BT_ITEM_ICE_EGGS, BT_ITEM_GRENADE_EGGS, BT_ITEM_CLOCKWORK_KAZOOIE_EGGS,
    ITEM_PROXIMITY_EGGS,
};

// Share of Banjo's height at each of Link's body parts, in PlayerBodyPart order.
static const float kBodyPartHeights[] = {
    0.5f, 0.4f, 0.2f, 0.0f, 0.4f, 0.2f, 0.0f, 0.85f, 0.95f, 0.75f, 0.7f, 0.6f, 0.5f, 0.7f, 0.6f, 0.5f, 0.5f, 0.65f,
};
_Static_assert(ARRAY_COUNT(kBodyPartHeights) == PLAYER_BODYPART_MAX, "one height per body part");

static const SOHModApi* sApi;
static BtBanjo* sBanjo;
static BtPlayerState sState;
static BtView sView;
static BtMesh sMesh;
static bool sHasMesh;
// The Sack, Shack and Snooze Packs and the pack whack draw the backpack as a model of its own.
static BtMesh sBackpackMesh;
static bool sHasBackpackMesh;
// Clockwork Kazooie or the split-up half: a second instance libbt hands the controller to.
static BtPlayerState sPartnerState;
static BtMesh sPartnerMesh;
static bool sHasPartner;
static bool sIsPartnerControlled;
static bool sHasPartnerMesh;
static int16_t sSceneId = NO_SCENE;
static Vec3f sPlacedPosition;
static PlayState* sStepPlay;
static TooiePoseState sPose;
// The game drove Link this frame and the draw still has to pose Banjo after him.
static bool sIsPoseDue;
// The meshes wear bones the host posed, not a clip of Banjo's.
static bool sIsHostPosed;
// Set by a new instance (scene, respawn, mode switch) until the transformation is put back on it.
static bool sIsFreshBanjo;
// Buttons still down from while the game drove Link (the B that closed a textbox): Banjo ignores them until released.
static uint16_t sStaleButtons;
static TooieRider sRider;
static TooieRider sPartnerRider;

static void ShakeCamera(void* userData, BtCameraHint hint, float amount) {
    if (hint != BT_CAMERA_HINT_SHAKE || sStepPlay == NULL) {
        return;
    }

    const int16_t quake = Quake_Add(GET_ACTIVE_CAM(sStepPlay), QUAKE_TYPE);

    Quake_SetSpeed(quake, QUAKE_SPEED);
    Quake_SetQuakeValues(quake, (int16_t)(amount * QUAKE_UNITS_PER_SHAKE), 0, 0, 0);
    Quake_SetCountdown(quake, QUAKE_FRAMES);
}

static void LogFromLibrary(void* userData, BtLogLevel level, const char* message) {
    if (level >= BT_LOG_WARNING) {
        sApi->Log(message);
    }
}

static bool EnsureMeshCapacity(BtMesh* mesh) {
    if (mesh->triangles != NULL) {
        return true;
    }
    mesh->triangles = malloc(BT_MESH_MAX_TRIANGLES * sizeof(BtMeshTriangle));
    mesh->capacity = (mesh->triangles != NULL) ? BT_MESH_MAX_TRIANGLES : 0;
    return mesh->triangles != NULL;
}

// A void out reloads the same scene: Banjo starts over where the game respawns Link instead of falling on.
static void ForgetSceneOnLoad(int16_t sceneNum) {
    sSceneId = NO_SCENE;
}

void TooieBody_Register(const SOHModApi* api) {
    BtHostCallbacks callbacks = { 0 };

    sApi = api;
    callbacks.hintCamera = ShakeCamera;
    callbacks.log = LogFromLibrary;
    bt_set_host_callbacks(&callbacks);
    bt_set_all_abilities(true);
    bt_set_step_height(LINK_STEP_HEIGHT * TOOIE_BT_UNITS_PER_GAME_UNIT);
    SOH_REGISTER_HOOK(api, OnSceneInit, ForgetSceneOnLoad);
}

static void DestroyBanjo(void) {
    if (sBanjo != NULL) {
        BtBanjo* partner = bt_banjo_get_partner(sBanjo);

        if (partner != NULL) {
            bt_banjo_destroy(partner);
        }
        bt_banjo_destroy(sBanjo);
        sBanjo = NULL;
    }
    TooieEggs_Clear();
    TooieAttacks_Clear();
    sHasMesh = false;
    sHasBackpackMesh = false;
    sHasPartner = false;
    sIsPartnerControlled = false;
    sHasPartnerMesh = false;
    sSceneId = NO_SCENE;
    TooiePlatforms_Forget(&sRider);
    TooiePlatforms_Forget(&sPartnerRider);
    TooiePoses_Reset(&sPose);
    sView = (BtView){ 0 };
    sView.thirdPersonBlend = 1.0f;
}

void TooieBody_Reset(PlayState* play, Player* player) {
    TooieTaxi_PutDown(play);
    DestroyBanjo();
    TooieNet_Withdraw();
    TooieConcert_Reset();
    TooieAilments_Reset();
    TooieCollision_ClearActorColliders();
}

// A new scene restarts Banjo where the game put Link.
static bool EnsureSpawnedInScene(PlayState* play, Player* player) {
    float position[3];

    if (sBanjo != NULL && sSceneId == play->sceneNum) {
        return true;
    }
    DestroyBanjo();
    Tooie_ToTooieUnits(player->actor.world.pos, position);
    sBanjo = bt_banjo_create(position, player->actor.shape.rot.y / TOOIE_BINANG_PER_DEGREE);
    if (sBanjo == NULL) {
        return false;
    }
    TooieHealth_FillBanjo(sBanjo);
    sIsFreshBanjo = true;
    bt_banjo_get_state(sBanjo, &sState);
    sPlacedPosition = player->actor.world.pos;
    sSceneId = play->sceneNum;
    TooieCollision_ClearActorColliders();
    return true;
}

static void FollowLink(Player* player) {
    float position[3];

    Tooie_ToTooieUnits(player->actor.world.pos, position);
    bt_banjo_set_position(sBanjo, position);
    bt_banjo_set_facing(sBanjo, player->actor.shape.rot.y / TOOIE_BINANG_PER_DEGREE);
    sPlacedPosition = player->actor.world.pos;
    TooiePlatforms_Forget(&sRider);
}

static bool HasLinkBeenMoved(Player* player) {
    return Math_Vec3f_DistXYZ(&player->actor.world.pos, &sPlacedPosition) > TELEPORT_DISTANCE;
}

static void RefillInfiniteItems(void) {
    if (TooieDrops_IsAmmoLimited()) {
        return;
    }
    for (int32_t index = 0; index < ARRAY_COUNT(kEggItems); index++) {
        bt_set_item_count(kEggItems[index], INFINITE_EGGS);
    }
    bt_set_item_count(BT_ITEM_RED_FEATHERS, INFINITE_RED_FEATHERS);
    bt_set_item_count(BT_ITEM_GOLD_FEATHERS, INFINITE_GOLD_FEATHERS);
}

// Shoe boxes stand on the ground: touched while swimming or in the air, the game would drop Banjo into a fall.
static void PutOnShoe(PlayState* play, BtPickup pickup) {
    BtPickup worn;
    const bool wasWorn = bt_banjo_get_footwear(sBanjo, &worn) && worn == pickup;

    bt_banjo_touch_pickup(sBanjo, pickup, SHOE_SECONDS);
    if (pickup == BT_PICKUP_TURBO_TRAINERS && !wasWorn) {
        TooieStoryGates_CastDinsFire(play);
    }
    if (pickup == BT_PICKUP_SPRINGY_STEP_SHOES && wasWorn) {
        TooieStoryWind_Call(play);
    }
    if (pickup == BT_PICKUP_CLAW_CLAMBER_BOOTS) {
        TooieClawTrail_Start(play, &sState);
    }
}

static void PutOnPressedShoes(PlayState* play) {
    const Input* controller = TooieInput_Read();
    const uint32_t pressed = controller->press.button;

    if (!sState.isGrounded || !TooieControls_AreItemButtonsBanjos(controller)) {
        return;
    }
    for (int32_t index = 0; index < ARRAY_COUNT(kShoeButtons); index++) {
        const BtPickup pickup = kShoeButtons[index].pickup;

        if ((pressed & kShoeButtons[index].button) && TooieFormTraits_CanWearShoe(&sState, pickup)) {
            PutOnShoe(play, pickup);
        }
    }
}

// libbt's camera yaw is the heading from the look target back to the eye; positive pitch looks up.
static void ReadCamera(PlayState* play, float position[3], float rotation[3]) {
    const Camera* camera = GET_ACTIVE_CAM(play);
    const Vec3f look = { camera->at.x - camera->eye.x, camera->at.y - camera->eye.y, camera->at.z - camera->eye.z };
    const float horizontal = fmaxf(sqrtf(look.x * look.x + look.z * look.z), MIN_LOOK_LENGTH);

    Tooie_ToTooieUnits(camera->eye, position);
    rotation[0] = atan2f(look.y, horizontal) * RADIANS_TO_DEGREES;
    rotation[1] = atan2f(-look.x, -look.z) * RADIANS_TO_DEGREES;
    rotation[2] = 0.0f;
}

static uint16_t ReadButtons(PlayState* play) {
    return TooieControls_ReadTooieButtons(TooieInput_Read());
}

static uint16_t ReadFreshButtons(PlayState* play) {
    const uint16_t held = ReadButtons(play);

    sStaleButtons &= held;
    return held & ~sStaleButtons;
}

// A full tilt is a full Banjo-Tooie stick whichever way it leans, or a straight push would only walk.
static void ReadStick(const Input* controller, BtInput* input) {
    const float x = controller->rel.stick_x / STICK_FULL;
    const float y = controller->rel.stick_y / STICK_FULL;
    const float length = sqrtf(x * x + y * y);
    const float scale = (length > 1.0f) ? 1.0f / length : 1.0f;

    input->stickX = x * scale;
    input->stickY = y * scale;
}

static void ReadInput(PlayState* play, BtBanjo* banjo, BtInput* input) {
    float cameraPosition[3];
    float cameraRotation[3];

    ReadCamera(play, cameraPosition, cameraRotation);
    bt_banjo_set_camera(banjo, cameraPosition, cameraRotation);
    ReadStick(TooieInput_Read(), input);
    input->buttonsHeld = ReadFreshButtons(play);
    input->cameraYaw = cameraRotation[1];
    TooieClamber_FaceTrail(input);
}

// Link carries no speed of his own: the rest of the player update would move him again after Banjo did.
static void MoveLinkToBanjo(Player* player) {
    player->actor.world.pos = Tooie_ToGameUnits(sState.position);
    player->actor.shape.rot.y = (s16)(TooieClamber_FindLinkYaw(&sState) * TOOIE_BINANG_PER_DEGREE);
    player->actor.world.rot.y = player->actor.shape.rot.y;
    player->actor.velocity = (Vec3f){ 0.0f, 0.0f, 0.0f };
    player->linearVelocity = 0.0f;
    sPlacedPosition = player->actor.world.pos;
}

// The pair waits, frozen, while the controller drives its partner; the owner steps first so libbt can retire her.
static void StepPartner(PlayState* play, const BtInput* input) {
    const BtInput waiting = { 0.0f, 0.0f, 0, input->cameraYaw };
    BtBanjo* partner = bt_banjo_get_partner(sBanjo);

    sHasPartner = partner != NULL;
    sIsPartnerControlled = sHasPartner && bt_banjo_is_controlled(partner);
    if (!sHasPartner) {
        sHasPartnerMesh = false;
        TooiePlatforms_Forget(&sPartnerRider);
        return;
    }
    TooiePlatforms_Carry(play, partner, &sPartnerRider);
    if (sIsPartnerControlled) {
        BtInput driving = { 0 };

        ReadInput(play, partner, &driving);
        bt_banjo_step(partner, &driving, Tooie_GetDeltaSeconds(), &sPartnerState);
    } else {
        bt_banjo_step(partner, &waiting, Tooie_GetDeltaSeconds(), &sPartnerState);
    }
    TooiePlatforms_Board(play, &sPartnerRider, &sPartnerState);
    sHasPartnerMesh = EnsureMeshCapacity(&sPartnerMesh) && bt_banjo_get_mesh(partner, &sPartnerMesh);
}

// Kazooie the torpedo hits for the Banjo waiting behind; her body alone hurts nothing.
static uint32_t AppendPartnerHits(BtHitSphere* spheres, uint32_t capacity) {
    const BtBanjo* partner = bt_banjo_get_partner(sBanjo);
    BtHitSphere partnerSpheres[BT_HIT_SPHERE_CAPACITY];
    uint32_t count = 0;

    if (partner == NULL) {
        return 0;
    }

    const uint32_t partnerCount = bt_banjo_get_hit_spheres(partner, partnerSpheres, BT_HIT_SPHERE_CAPACITY);

    for (uint32_t index = 0; index < partnerCount && count < capacity; index++) {
        if (partnerSpheres[index].hitType != BT_HIT_NONE) {
            spheres[count++] = partnerSpheres[index];
        }
    }
    return count;
}

// One read of the step's hit spheres serves the form's body size and what its moves hurt.
static void FollowHits(PlayState* play, Player* player) {
    BtHitSphere spheres[BT_HIT_SPHERE_CAPACITY];
    uint32_t count = bt_banjo_get_hit_spheres(sBanjo, spheres, BT_HIT_SPHERE_CAPACITY);

    TooieTransform_Follow(sBanjo, &sState, spheres, count);
    count += TooieFormTraits_AppendHitSpheres(&sState, spheres + count, BT_HIT_SPHERE_CAPACITY - count);
    count += AppendPartnerHits(spheres + count, BT_HIT_SPHERE_CAPACITY - count);
    TooieAttacks_Update(play, spheres, count, &sState);
    if (TooieAttacks_IsInvulnerable(sBanjo, &sState)) {
        player->invincibilityTimer = MAX(player->invincibilityTimer, INVULNERABLE_FRAMES);
    }
}

static void ReadMeshes(void) {
    sHasMesh = EnsureMeshCapacity(&sMesh) && bt_banjo_get_mesh(sBanjo, &sMesh);
    TooieFormTraits_ShapeMesh(&sMesh);
    sHasBackpackMesh = EnsureMeshCapacity(&sBackpackMesh) && bt_banjo_get_backpack_mesh(sBanjo, &sBackpackMesh);
}

// Where Banjo stands now: the game's push-outs may have shifted Link off him since the last step.
static Vec3f ReadBanjoFeet(void) {
    BtPlayerState state;

    bt_banjo_get_state(sBanjo, &state);
    return Tooie_ToGameUnits(state.position);
}

static void StepBanjo(PlayState* play, Player* player) {
    BtInput input = { 0 };
    BtBanjo* partner = bt_banjo_get_partner(sBanjo);
    const bool isPairWaiting = partner != NULL && bt_banjo_is_controlled(partner);

    TooiePlatforms_Carry(play, sBanjo, &sRider);
    TooieCollision_Update(play, ReadBanjoFeet());
    RefillInfiniteItems();
    if (!isPairWaiting) {
        PutOnPressedShoes(play);
    }
    ReadInput(play, sBanjo, &input);
    TooieCrawl_ShapeInput(play, sBanjo, &input);
    TooieFormTraits_ShapeInput(play, sBanjo, &input);
    TooieMumboPads_ShapeInput(play, sBanjo, &sState, &input);
    TooieBlasterWalk_ShapeInput(play, sBanjo, &input);
    TooieClawTrail_ShapeInput(&sState, &input);
    TooieShockPads_Arm(sBanjo, &sState);
    TooieCharacter_Apply(play, player, sBanjo, sIsFreshBanjo);
    sIsFreshBanjo = false;
    TooieMoveLocks_Apply(sBanjo);
    bt_banjo_set_body_scale(sBanjo, TooieTransform_GetSizeScale(sState.transformation));
    TooieHealth_PlayPendingHurt(sBanjo);
    TooieGimmicks_PrepareStep(play, sBanjo);
    TooieHealth_PrepareStep(sBanjo);
    sStepPlay = play;
    if (isPairWaiting) {
        const BtInput waiting = { 0.0f, 0.0f, 0, input.cameraYaw };

        bt_banjo_step(sBanjo, &waiting, Tooie_GetDeltaSeconds(), &sState);
    } else {
        bt_banjo_step(sBanjo, &input, Tooie_GetDeltaSeconds(), &sState);
    }
    // A transformation that ended in this step takes its Hyrule size before its body is measured and drawn.
    bt_banjo_set_body_scale(sBanjo, TooieTransform_GetSizeScale(sState.transformation));
    TooiePlatforms_Board(play, &sRider, &sState);
    StepPartner(play, &input);
    TooieEggs_Update(play);
    FollowHits(play, player);
    TooieTaxi_Follow(play, sBanjo, &sState);
    TooieMumboPads_Follow(play, sBanjo, &sState);
    sStepPlay = NULL;
    TooieGimmicks_Follow(play, sBanjo, &sState);
    TooieFormTraits_Follow(play, &sState);
    TooieBlasterWalk_Follow(play, sBanjo, &sState);
    TooieHealth_TakeTooieDamage(play, sBanjo, &sState);
    TooieAudio_PlayQueued(play);
    MoveLinkToBanjo(player);
    bt_banjo_get_view(sBanjo, &sView);
    TooieFx_FollowFootwear(sBanjo, &sState);
    TooiePoses_ReturnToPlay(play, player, sBanjo);
    sIsHostPosed = false;
    ReadMeshes();
}

// Link's action func runs after the form's update, so the frame's animation is only there by the draw.
static void PoseAsLink(PlayState* play, Player* player) {
    if (!sIsPoseDue || sBanjo == NULL) {
        return;
    }
    sIsPoseDue = false;
    FollowLink(player);
    TooiePoses_Follow(&sPose, play, player, sBanjo);
    sIsHostPosed = true;
    ReadMeshes();
}

// A loading zone walks Link on at the speed he came with, into the next scene too; Banjo's play leaves Link's at zero.
static void KeepSpeedThroughExit(Player* player) {
    const float speed = sqrtf(sState.velocity[0] * sState.velocity[0] + sState.velocity[2] * sState.velocity[2]) *
                        TOOIE_GAME_UNITS_PER_BT_UNIT / LOGIC_FRAMES_PER_SECOND;

    if ((player->stateFlags1 & PLAYER_STATE1_LOADING) && gSaveContext.entranceSpeed < EXIT_SPEED_MIN) {
        gSaveContext.entranceSpeed = fminf(speed, R_RUN_SPEED_LIMIT / 100.0f);
        player->linearVelocity = gSaveContext.entranceSpeed;
    }
}

void TooieBody_Update(PlayState* play, Player* player) {
    if (!bt_is_rom_loaded() || !EnsureSpawnedInScene(play, player)) {
        return;
    }
    TooieHealth_StopLinkDrowning(player);
    if (sApi->IsFormSuspended() || HasLinkBeenMoved(player)) {
        sStaleButtons = ReadButtons(play);
        FollowLink(player);
        KeepSpeedThroughExit(player);
        sIsPoseDue = true;
        return;
    }
    if (TooieAilments_IsHeld(player)) {
        TooieAilments_Hold(play, player);
        sStaleButtons = ReadButtons(play);
        FollowLink(player);
        sIsPoseDue = true;
        return;
    }
    TooieAilments_React(play, player);
    StepBanjo(play, player);
}

// Player_Draw sets these from Link's limbs and the takeover skips it, so Navi, the feet shadow and targeting
// would stay where Link transformed; the form's height also sizes Link's collider, and its width the collider's radius.
static void PlaceLinkBodyParts(Player* player) {
    const Vec3f base = player->actor.world.pos;
    const float height = TooieTransform_GetBodyHeight();
    const float yaw = player->actor.shape.rot.y * (3.14159265f / 32768.0f);
    const float sideX = cosf(yaw) * FOOT_SPREAD;
    const float sideZ = -sinf(yaw) * FOOT_SPREAD;

    for (int32_t part = 0; part < PLAYER_BODYPART_MAX; part++) {
        player->bodyPartsPos[part] = (Vec3f){ base.x, base.y + height * kBodyPartHeights[part], base.z };
    }
    player->cylinder.dim.radius = (int16_t)TooieTransform_GetBodyRadius();
    player->actor.shape.feetPos[FOOT_LEFT] = (Vec3f){ base.x + sideX, base.y, base.z + sideZ };
    player->actor.shape.feetPos[FOOT_RIGHT] = (Vec3f){ base.x - sideX, base.y, base.z - sideZ };
    if (sBanjo != NULL) {
        player->leftHandPos = TooiePoses_GetHands(player, sBanjo);
    }
    if (sBanjo != NULL && sApi->IsFormSuspended()) {
        TooiePoses_ReadFeet(sBanjo, &player->actor.shape.feetPos[FOOT_LEFT], &player->actor.shape.feetPos[FOOT_RIGHT]);
    }
    player->actor.focus.pos = player->bodyPartsPos[PLAYER_BODYPART_HEAD];
}

static void ShareLook(const Player* player) {
    const TooieShownBody body = { sBanjo, &sMesh, sHasBackpackMesh ? &sBackpackMesh : NULL, sIsHostPosed };

    if (sBanjo != NULL && sHasMesh) {
        TooieNet_Publish(player, &body);
    }
}

void TooieBody_Draw(PlayState* play, Player* player) {
    if (player != GET_PLAYER(play)) {
        TooiePeer_Draw(play, player);
        return;
    }
    PoseAsLink(play, player);
    ShareLook(player);
    TooieCollision_CaptureActorColliders(play);
    PlaceLinkBodyParts(player);
    if (TooieConcert_Draw(play, player) || !sHasMesh || sView.thirdPersonBlend <= 0.0f) {
        return;
    }

    Color_RGB8 color;
    const Color_RGB8* backpackColor = TooieNet_GetPlayerColor(player, &color) ? &color : NULL;

    // A crawl the game drives looks out of Link's eyes, inside Banjo: as Link's limbs there, only his parts ahead of
    // it show.
    if (player->stateFlags2 & PLAYER_STATE2_CRAWLING) {
        TooieRender_DrawMeshAroundView(play, &sMesh, player->actor.world.pos, GET_ACTIVE_CAM(play)->eye);
    } else {
        TooieRender_DrawMesh(play, &sMesh, player->actor.world.pos, sState.facingYaw, backpackColor);
    }
    if (sHasBackpackMesh) {
        TooieRender_DrawMesh(play, &sBackpackMesh, player->actor.world.pos, sState.facingYaw, backpackColor);
    }
    TooieAilments_Draw(play, player);
    TooiePoses_PlaceHeldItems(play, player, sBanjo);
    TooieMirrorShield_Draw(play);
    if (sHasPartner && sHasPartnerMesh) {
        TooieRender_DrawMesh(play, &sPartnerMesh, Tooie_ToGameUnits(sPartnerState.position), sPartnerState.facingYaw,
                             backpackColor);
    }
}

int32_t TooieBody_GetPoseAnimation(void) {
    return (sBanjo != NULL && sApi->IsFormSuspended()) ? sPose.animation : -1;
}

bool TooieBody_IsPartnerControlled(void) {
    return sBanjo != NULL && sHasPartner && sIsPartnerControlled;
}

bool TooieBody_ReadPartnerState(BtPlayerState* outState) {
    *outState = sPartnerState;
    return sBanjo != NULL && sHasPartner;
}

// Where the controlled partner stands from Banjo, in game units: the view follows her there.
Vec3f TooieBody_GetControlledOffset(void) {
    if (!TooieBody_IsPartnerControlled()) {
        return (Vec3f){ 0.0f, 0.0f, 0.0f };
    }

    const Vec3f banjo = Tooie_ToGameUnits(sState.position);
    const Vec3f partner = Tooie_ToGameUnits(sPartnerState.position);

    return (Vec3f){ partner.x - banjo.x, partner.y - banjo.y, partner.z - banjo.z };
}

const BtBanjo* TooieBody_GetBanjo(void) {
    return sBanjo;
}

const BtMesh* TooieBody_GetMesh(void) {
    return (sBanjo != NULL && sHasMesh) ? &sMesh : NULL;
}

BtEggType TooieBody_GetSelectedEgg(void) {
    return (sBanjo != NULL) ? bt_banjo_get_selected_egg(sBanjo) : BT_EGG_BLUE;
}

bool TooieBody_ReadState(BtPlayerState* outState, BtView* outView) {
    *outState = sState;
    *outView = sView;
    return sBanjo != NULL;
}

static Vec3f Lerp(Vec3f from, Vec3f to, float amount) {
    const Vec3f mixed = { from.x + (to.x - from.x) * amount, from.y + (to.y - from.y) * amount,
                          from.z + (to.z - from.z) * amount };

    return mixed;
}

void TooieBody_ResolveView(Camera* camera, Vec3f* eye, Vec3f* at, Vec3f* up) {
    if (sBanjo == NULL || !sApi->IsFormActive(TOOIE_FORM_KEY) || sApi->IsFormSuspended() ||
        sView.mode == BT_VIEW_THIRD_PERSON) {
        return;
    }

    const Vec3f viewEye = Tooie_ToGameUnits(sView.position);
    const Vec3f viewAt = { viewEye.x + sView.forward[0] * FIRST_PERSON_LOOK_DISTANCE,
                           viewEye.y + sView.forward[1] * FIRST_PERSON_LOOK_DISTANCE,
                           viewEye.z + sView.forward[2] * FIRST_PERSON_LOOK_DISTANCE };
    const float blend = CLAMP(sView.thirdPersonBlend, 0.0f, 1.0f);

    *eye = Lerp(viewEye, *eye, blend);
    *at = Lerp(viewAt, *at, blend);
    // The game's up vector leans with its own camera (the right stick turns it); kept, it rolls Banjo's view.
    *up = Lerp((Vec3f){ 0.0f, 1.0f, 0.0f }, *up, blend);
}
