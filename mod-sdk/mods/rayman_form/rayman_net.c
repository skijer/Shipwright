#include "rayman_net.h"

#define NET_CHANNEL "rayman_form.anim"
#define NET_VERSION 1
// The host sends ten mod messages a second for every mod together.
#define SEND_INTERVAL_FRAMES 3

static const SOHModApi* sApi;
static bool sIsRegistered;
static bool sIsPublished;
static uint32_t sFramesSinceSend;

// Peer states are kept by the host; nothing needs to happen when one arrives.
static void IgnoreMessage(const SOHNetMessage* message) {
}

void RaymanNet_Register(const SOHModApi* api) {
    sApi = api;
    sIsRegistered = SOH_MOD_API_HAS(api, GetNetPeerState) && SOH_MOD_API_HAS(api, GetNetPeerIdForActor) &&
                    api->RegisterNetChannel(NET_CHANNEL, NET_VERSION, IgnoreMessage);
}

void RaymanNet_Publish(const RaymanNetAnim* shown) {
    if (!sIsRegistered || !sApi->IsNetConnected()) {
        return;
    }
    if (++sFramesSinceSend < SEND_INTERVAL_FRAMES) {
        return;
    }
    if (sApi->SetNetPeerState(NET_CHANNEL, shown, sizeof(*shown))) {
        sIsPublished = true;
        sFramesSinceSend = 0;
    }
}

void RaymanNet_Withdraw(void) {
    if (!sIsPublished) {
        return;
    }
    sApi->ClearNetPeerState(NET_CHANNEL);
    sIsPublished = false;
}

bool RaymanNet_ReadPeer(const Player* player, RaymanNetAnim* outShown) {
    if (!sIsRegistered) {
        return false;
    }

    const uint32_t peerId = sApi->GetNetPeerIdForActor(&player->actor);

    return peerId != 0 &&
           sApi->GetNetPeerState(peerId, NET_CHANNEL, outShown, sizeof(*outShown)) == sizeof(*outShown);
}

bool RaymanNet_GetPlayerColor(const Player* player, Color_RGB8* outColor) {
    return SOH_MOD_API_HAS(sApi, GetNetPlayerColor) && sApi->GetNetPlayerColor(&player->actor, outColor);
}
