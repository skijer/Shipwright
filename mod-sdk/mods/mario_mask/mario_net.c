#include "mario_net.h"

#define MARIO_NET_CHANNEL "mario_mask.pose"
#define MARIO_NET_VERSION 1
// The host sends ten mod messages a second for every mod together.
#define SEND_INTERVAL_FRAMES 3

static const SOHModApi* sApi;
static bool sIsRegistered;
static bool sIsPublished;
static uint32_t sFramesSinceSend;
static uint32_t sPendingParticles;
static uint8_t sParticleSerial;

// Peer states are kept by the host; nothing needs to happen when one arrives.
static void IgnoreMessage(const SOHNetMessage* message) {
}

void MarioNet_Register(const SOHModApi* api) {
    sApi = api;
    sIsRegistered = SOH_MOD_API_HAS(api, GetNetPeerState) &&
                    api->RegisterNetChannel(MARIO_NET_CHANNEL, MARIO_NET_VERSION, IgnoreMessage);
}

static bool CanSend(void) {
    return sIsRegistered && sApi->IsNetConnected();
}

void MarioNet_Publish(int16_t animation, int16_t frame, uint32_t capFlags, uint32_t particleFlags) {
    if (!CanSend()) {
        return;
    }
    sPendingParticles |= particleFlags;
    if (++sFramesSinceSend < SEND_INTERVAL_FRAMES && sIsPublished) {
        return;
    }

    MarioNetPose pose = { 0 };

    if (sPendingParticles != 0) {
        sParticleSerial++;
    }
    pose.capFlags = capFlags;
    pose.particleFlags = sPendingParticles;
    pose.animation = animation;
    pose.frame = frame;
    pose.particleSerial = sParticleSerial;
    if (sApi->SetNetPeerState(MARIO_NET_CHANNEL, &pose, sizeof(pose))) {
        sIsPublished = true;
        sFramesSinceSend = 0;
        sPendingParticles = 0;
    }
}

void MarioNet_Withdraw(void) {
    if (!sIsPublished) {
        return;
    }
    sApi->ClearNetPeerState(MARIO_NET_CHANNEL);
    sIsPublished = false;
    sPendingParticles = 0;
}

bool MarioNet_ReadPeer(Player* player, MarioNetPose* out) {
    if (!sIsRegistered) {
        return false;
    }

    const uint32_t peerId = sApi->GetNetPeerIdForActor(&player->actor);

    return peerId != 0 && sApi->GetNetPeerState(peerId, MARIO_NET_CHANNEL, out, sizeof(*out)) == sizeof(*out);
}
