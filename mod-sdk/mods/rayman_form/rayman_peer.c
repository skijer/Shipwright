#include "rayman_peer.h"

#include <math.h>

#include "rayman_model.h"
#include "rayman_net.h"
#include "rayman_retarget.h"
#include "rayman_rom.h"

#define PEER_MAX 32
// Without news for longer than this the animation stops instead of running away.
#define EXTRAPOLATE_FRAMES 10
#define LAST_FRAME_MARGIN 0.01f

typedef struct PeerRayman {
    const Player* player;
    RaymanNetAnim shown;
    uint32_t receivedFrame;
    uint32_t drawnFrame;
} PeerRayman;

static PeerRayman sPeers[PEER_MAX];

// The peer's own slot, or the one drawn longest ago.
static PeerRayman* ClaimPeer(const Player* player) {
    PeerRayman* oldest = &sPeers[0];

    for (int32_t index = 0; index < PEER_MAX; index++) {
        if (sPeers[index].player == player) {
            return &sPeers[index];
        }
        if (sPeers[index].drawnFrame < oldest->drawnFrame) {
            oldest = &sPeers[index];
        }
    }
    *oldest = (PeerRayman){ .player = player };
    return oldest;
}

// The frame he sent, played on until his next message.
static float GetShownFrame(PeerRayman* peer, const RaymanNetAnim* shown, uint32_t gameFrame) {
    const uint16_t frameCount = RaymanAnim_GetFrameCount(shown->anim);

    if (memcmp(&peer->shown, shown, sizeof(*shown)) != 0) {
        peer->shown = *shown;
        peer->receivedFrame = gameFrame;
    }
    peer->drawnFrame = gameFrame;

    const uint32_t elapsed = MIN(gameFrame - peer->receivedFrame, EXTRAPOLATE_FRAMES);
    const float frame = shown->frame + shown->framesPerTick * elapsed;

    if (frameCount == 0) {
        return 0.0f;
    }
    return shown->loops ? fmodf(fmaxf(frame, 0.0f), frameCount) : CLAMP(frame, 0.0f, frameCount - LAST_FRAME_MARGIN);
}

void RaymanPeer_Draw(PlayState* play, Player* player) {
    static RaymanPose sPose;
    RaymanNetAnim shown = { .followsLink = true };
    Color_RGB8 color;

    // Whoever watches may never have been Rayman, so nothing else has read the ROM.
    if (!RaymanRom_LoadOnce() || !RaymanModel_LoadOnce()) {
        return;
    }
    RaymanNet_ReadPeer(player, &shown);

    const bool isPosed = shown.followsLink
                             ? RaymanRetarget_BuildPeerPose(play, player, &sPose)
                             : RaymanAnim_EvaluatePose(
                                   shown.anim, GetShownFrame(ClaimPeer(player), &shown, play->state.frames), &sPose);

    if (!isPosed) {
        return;
    }

    const RaymanLook look = { .alpha = 1.0f,
                              .hasGoldenGloves = shown.hasGoldenGloves != 0,
                              .chestColor = RaymanNet_GetPlayerColor(player, &color) ? &color : NULL };

    RaymanModel_DrawPose(play, &sPose, player->actor.world.pos, player->actor.shape.rot.y, &look);
}
