#include "rayman_mask.h"

#include <libultraship/bridge/consolevariablebridge.h>

#include "objects/object_link_child/object_link_child.h"
#include "rayman_model.h"
#include "rayman_parts.h"
#include "soh/Enhancements/randomizer/randomizerTypes.h"

// The mask display lists load Link's head matrix from segment 0x0D at 0x1C0: the eighth limb with a display list.
#define HEAD_MATRIX_COUNT 8
#define BUNNY_EAR_COUNT 2
// SoH's BunnyHoodMode: anything but its first, vanilla, value speeds the run by half.
#define BUNNY_HOOD_VANILLA 0
#define BUNNY_HOOD_RUN_FACTOR 1.5f
#define BUNNY_HOOD_CVAR "gEnhancements.MMBunnyHood"
#define HIDE_BUNNY_HOOD_CVAR "gEnhancements.HideBunnyHood"

u8 Randomizer_GetSettingValue(RandomizerSettingKey key);

static const char* const kMaskDisplayLists[PLAYER_MASK_MAX - 1] = {
    gLinkChildKeatonMaskDL, gLinkChildSkullMaskDL, gLinkChildSpookyMaskDL, gLinkChildBunnyHoodDL,
    gLinkChildGoronMaskDL,  gLinkChildZoraMaskDL,  gLinkChildGerudoMaskDL, gLinkChildMaskOfTruthDL,
};

typedef enum HeadFit {
    HEAD_FIT_FACE,
    HEAD_FIT_HOOD,
    HEAD_FIT_COUNT,
} HeadFit;

// Link's child head-limb vertex units to Rayman's head channel metres: Link's head at rest scaled onto Rayman's at
// rest, both facing ahead (rayman2-spike/tools/mk_mask_render.py, out/mask/mk_profile_*.png). A face mask stands clear
// of his nose, which would poke through it; the hood sits back over his skull.
static const float kHeadFits[HEAD_FIT_COUNT][3][4] = {
    {
        { 0.0000223f, -0.0000012f, 0.0005395f, -0.0018604f },
        { -0.0005388f, -0.0000289f, 0.0000222f, -0.1597696f },
        { 0.0000288f, -0.0005392f, -0.0000024f, 0.0742550f },
    },
    {
        { 0.0000198f, -0.0000011f, 0.0004796f, -0.0016514f },
        { -0.0004789f, -0.0000257f, 0.0000197f, 0.1090859f },
        { 0.0000256f, -0.0004793f, -0.0000022f, 0.1271878f },
    },
};

// Metres a face mask sits back toward Rayman's face, along his head's facing: the Skull Mask juts far out of Link's.
static const float kMaskSetbacks[PLAYER_MASK_MAX] = { [PLAYER_MASK_SKULL] = 0.12f };

// Player_DrawGameplay's ears at rest, in the hood's own units.
static const Vec3f kEarPositions[BUNNY_EAR_COUNT] = { { 97.0f, -1203.0f, -240.0f }, { 97.0f, -1203.0f, 240.0f } };
static const Vec3s kEarRotations[BUNNY_EAR_COUNT] = { { 0x3E2, 0xDBE, -0x348A }, { -0x3E2, -0xDBE, -0x348A } };

static const SOHModApi* sApi;

// The head channel faces -Y, so a setback adds to Y.
static Vec3f FitToHead(HeadFit fit, uint8_t mask, Vec3f linkPoint) {
    const float(*rows)[4] = kHeadFits[fit];
    float out[3];

    for (int32_t row = 0; row < 3; row++) {
        out[row] = rows[row][0] * linkPoint.x + rows[row][1] * linkPoint.y + rows[row][2] * linkPoint.z + rows[row][3];
    }
    return (Vec3f){ out[0], out[1] + kMaskSetbacks[mask], out[2] };
}

static int32_t FindHeadChannel(const RaymanPose* pose) {
    for (uint32_t channel = 0; channel < pose->channelCount; channel++) {
        const int16_t object = pose->objectIndex[channel];

        if (object != RAYMAN_NO_OBJECT && RaymanParts_GetGroup(object) == RAYMAN_PART_HEAD &&
            RaymanParts_IsAnchor(object)) {
            return (int32_t)channel;
        }
    }
    return -1;
}

static Vec3f Subtract(Vec3f a, Vec3f b) {
    return (Vec3f){ a.x - b.x, a.y - b.y, a.z - b.z };
}

// Where a mask sits on Rayman's head, in the channel the head is drawn on.
typedef struct HeadPlacement {
    const RaymanPose* pose;
    uint32_t channel;
    Vec3f position;
    int16_t yaw;
    uint8_t mask;
} HeadPlacement;

static HeadFit ChooseFit(uint8_t mask) {
    return (mask == PLAYER_MASK_BUNNY) ? HEAD_FIT_HOOD : HEAD_FIT_FACE;
}

static Vec3f PlaceOnHead(const HeadPlacement* head, Vec3f linkPoint) {
    const Vec3f onHead = FitToHead(ChooseFit(head->mask), head->mask, linkPoint);

    return RaymanModel_GetChannelPoint(head->pose, head->channel, onHead, head->position, head->yaw);
}

// The head channel's placement is affine, so Link's head axes and origin carried through it give the whole matrix.
static void BuildHeadMatrix(const HeadPlacement* head, MtxF* out) {
    static const Vec3f kAxes[3] = { { 1.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f } };
    const Vec3f origin = PlaceOnHead(head, (Vec3f){ 0.0f, 0.0f, 0.0f });

    for (int32_t column = 0; column < 3; column++) {
        const Vec3f tip = PlaceOnHead(head, kAxes[column]);
        const Vec3f axis = Subtract(tip, origin);

        out->mf[column][0] = axis.x;
        out->mf[column][1] = axis.y;
        out->mf[column][2] = axis.z;
        out->mf[column][3] = 0.0f;
    }
    out->mf[3][0] = origin.x;
    out->mf[3][1] = origin.y;
    out->mf[3][2] = origin.z;
    out->mf[3][3] = 1.0f;
}

static bool IsMaskHidden(uint8_t mask) {
    return mask == PLAYER_MASK_BUNNY && CVarGetInteger(HIDE_BUNNY_HOOD_CVAR, 0);
}

static Mtx* AllocateEars(PlayState* play) {
    Mtx* ears = Graph_Alloc(play->state.gfxCtx, BUNNY_EAR_COUNT * sizeof(Mtx));

    for (int32_t ear = 0; ear < BUNNY_EAR_COUNT; ear++) {
        Matrix_SetTranslateRotateYXZ(kEarPositions[ear].x, kEarPositions[ear].y, kEarPositions[ear].z,
                                     (Vec3s*)&kEarRotations[ear]);
        MATRIX_TOMTX(&ears[ear]);
    }
    return ears;
}

void RaymanMask_Draw(PlayState* play, const Player* player, const RaymanPose* pose, Vec3f position, int16_t yaw) {
    const uint8_t mask = player->currentMask;
    const int32_t channel = FindHeadChannel(pose);

    if (mask == PLAYER_MASK_NONE || mask >= PLAYER_MASK_MAX || channel < 0 || IsMaskHidden(mask)) {
        return;
    }

    const HeadPlacement head = { pose, (uint32_t)channel, position, yaw, mask };
    MtxF headMatrix;
    Mtx* heads = Graph_Alloc(play->state.gfxCtx, HEAD_MATRIX_COUNT * sizeof(Mtx));

    BuildHeadMatrix(&head, &headMatrix);
    Matrix_Push();
    for (int32_t index = 0; index < HEAD_MATRIX_COUNT; index++) {
        Matrix_Put(&headMatrix);
        MATRIX_TOMTX(&heads[index]);
    }

    Mtx* ears = (mask == PLAYER_MASK_BUNNY) ? AllocateEars(play) : NULL;

    Matrix_Pop();
    Gfx_SetupDL_25Opa(play->state.gfxCtx);
    OPEN_DISPS(play->state.gfxCtx);
    gSPSegment(POLY_OPA_DISP++, 0x0D, (uintptr_t)heads);
    if (ears != NULL) {
        gSPSegment(POLY_OPA_DISP++, 0x0B, (uintptr_t)ears);
    }
    gSPDisplayList(POLY_OPA_DISP++, (Gfx*)kMaskDisplayLists[mask - 1]);
    CLOSE_DISPS(play->state.gfxCtx);
}

// Ship_GetBunnyHoodRunFactor, which a C mod cannot call: rando's Bunny Hood setting forces SoH's own on.
float RaymanMask_GetRunFactor(const Player* player) {
    const bool isSpeedOn = (IS_RANDO && Randomizer_GetSettingValue(RSK_BUNNY_HOOD)) ||
                           CVarGetInteger(BUNNY_HOOD_CVAR, BUNNY_HOOD_VANILLA) != BUNNY_HOOD_VANILLA;

    return (isSpeedOn && player->currentMask == PLAYER_MASK_BUNNY) ? BUNNY_HOOD_RUN_FACTOR : 1.0f;
}

// Link's own mask would be drawn on his hidden head whenever Rayman's draw runs Player_Draw for a held item.
static void HideLinkMask(bool* should, va_list args) {
    if (sApi->IsFormActive(RAYMAN_FORM_KEY)) {
        *should = false;
    }
}

void RaymanMask_Register(const SOHModApi* api) {
    sApi = api;
    if (SOH_MOD_API_HAS(api, RegisterVB)) {
        api->RegisterVB(VB_DRAW_PLAYER_MASK, HideLinkMask);
    }
}
