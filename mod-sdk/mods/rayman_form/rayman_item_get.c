#include "rayman_item_get.h"

#include "rayman_model.h"
#include "rayman_parts.h"

// Link's close-up sits about half his height from his raised hands; Rayman's hair spreads wider than that, so the view
// stands this many times further back to show him from the chest up with the item over his hair.
#define CLOSE_UP_PULL_BACK 2.5f
// How far short of a wall the pulled-back view stops.
#define WALL_MARGIN 0.9f

// functions.h declares only the wrapper, which places the item at Link's hands.
void Player_DrawGetItemImpl(PlayState* play, Player* player, Vec3f* refPos, s32 drawIdPlusOne);

static const SOHModApi* sApi;

static bool IsCloseUpOnRayman(const Camera* camera) {
    PlayState* play = gPlayState;

    if (play == NULL || camera != Play_GetCamera(play, CAM_ID_MAIN) || !sApi->IsFormActive(RAYMAN_FORM_KEY)) {
        return false;
    }
    return camera->setting == CAM_SET_TURN_AROUND;
}

// The close-up places its eye and look point by Player_GetHeight, which is Link's height for his age: on a child
// file it looks out of Rayman's hair, on an adult one over his head.
static void SizeCloseUpForRayman(Player* player, float* height) {
    if (gPlayState != NULL && player == GET_PLAYER(gPlayState) &&
        IsCloseUpOnRayman(Play_GetCamera(gPlayState, CAM_ID_MAIN))) {
        *height = RAYMAN_HEIGHT;
    }
}

void RaymanItemGet_PullCloseUpBack(Camera* camera, Vec3f* eye, Vec3f* at, Vec3f* up) {
    if (!IsCloseUpOnRayman(camera)) {
        return;
    }

    Vec3f wanted = { at->x + (eye->x - at->x) * CLOSE_UP_PULL_BACK, at->y + (eye->y - at->y) * CLOSE_UP_PULL_BACK,
                     at->z + (eye->z - at->z) * CLOSE_UP_PULL_BACK };
    Vec3f wall;
    CollisionPoly* poly;
    s32 bgId;

    if (BgCheck_CameraLineTest1(&gPlayState->colCtx, at, &wanted, &wall, &poly, true, true, true, true, &bgId)) {
        wanted = (Vec3f){ at->x + (wall.x - at->x) * WALL_MARGIN, at->y + (wall.y - at->y) * WALL_MARGIN,
                          at->z + (wall.z - at->z) * WALL_MARGIN };
    }
    if (Math_Vec3f_DistXYZ(at, &wanted) > Math_Vec3f_DistXYZ(at, eye)) {
        *eye = wanted;
    }
}

void RaymanItemGet_Register(const SOHModApi* api) {
    sApi = api;
    SOH_REGISTER_HOOK(api, OnPlayerResolveHeight, SizeCloseUpForRayman);
}

// Between his two hands, as Player_PostLimbDrawGameplay places it between Link's; over his hair when a hand is missing.
static Vec3f GetHoldPosition(const Player* player, const RaymanPose* pose, int16_t yaw) {
    Vec3f hands = { 0.0f, 0.0f, 0.0f };
    int32_t handCount = 0;

    for (uint32_t channel = 0; channel < pose->channelCount; channel++) {
        const RaymanPartGroup group = RaymanParts_GetGroup(pose->objectIndex[channel]);

        if (group == RAYMAN_PART_RIGHT_HAND || group == RAYMAN_PART_LEFT_HAND) {
            const Vec3f hand = RaymanModel_GetChannelPosition(pose, channel, player->actor.world.pos, yaw);

            hands = (Vec3f){ hands.x + hand.x, hands.y + hand.y, hands.z + hand.z };
            handCount++;
        }
    }
    if (handCount != 2) {
        return (Vec3f){ player->actor.world.pos.x, player->actor.world.pos.y + RAYMAN_HEIGHT,
                        player->actor.world.pos.z };
    }
    return (Vec3f){ hands.x * 0.5f, hands.y * 0.5f, hands.z * 0.5f };
}

void RaymanItemGet_DrawHeldItem(PlayState* play, Player* player, const RaymanPose* pose, int16_t yaw) {
    if (player->unk_862 <= 0) {
        return;
    }

    Vec3f holdPosition = GetHoldPosition(player, pose, yaw);

    player->giObjectLoading = false;
    Player_DrawGetItemImpl(play, player, &holdPosition, player->unk_862);
}
