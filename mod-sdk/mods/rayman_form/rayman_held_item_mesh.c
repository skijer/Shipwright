#include "rayman_held_item_mesh.h"

#include <libultraship/bridge/resourcebridge.h>

#include "soh/ResourceManagerHelpers.h"

#define MAX_HAND_COMMANDS 1024

// Link's skin and gauntlet textures: his hand's triangles are the ones drawn with them. The child's first-person
// slingshot arm is drawn with the seed texture.
static const char* const kLinkHandTextures[] = {
    "objects/object_link_boy/gLinkAdultDefaultGauntlet1Tex", "objects/object_link_boy/gLinkAdultDefaultGauntlet2Tex",
    "objects/object_link_boy/gLinkAdultClosedHandThumbTex",  "objects/object_link_boy/gLinkAdultClosedHandSideTex",
    "objects/object_link_boy/gLinkAdultHandTex",             "objects/object_link_child/gLinkChildHandTex",
    "objects/object_link_child/gLinkChildSlingshotSeedTex",
};

static uint64_t sHandTextureCrcs[ARRAY_COUNT(kLinkHandTextures)];
static bool sHasHandTextureCrcs;

static uint8_t GetOpcode(const Gfx* command) {
    return (uint8_t)(command->words.w0 >> 24);
}

// The OTR commands carrying a resource hash, and the marker, take a second Gfx (DisplayListFactory.cpp).
static uint32_t GetLength(uint8_t opcode) {
    switch (opcode) {
        case G_SETTIMG_OTR_HASH:
        case G_DL_OTR_HASH:
        case G_VTX_OTR_HASH:
        case G_BRANCH_Z_OTR:
        case G_MARKER:
        case G_MTX_OTR:
        case G_MOVEMEM_OTR:
            return 2;
        default:
            return 1;
    }
}

static bool IsTriangle(uint8_t opcode) {
    return opcode == G_TRI1 || opcode == G_TRI2 || opcode == G_QUAD || opcode == G_TRI1_OTR;
}

static uint64_t GetResourceCrc(const Gfx* command) {
    const Gfx* hash = command + 1;

    return ((uint64_t)(uint32_t)hash->words.w0 << 32) | (uint32_t)hash->words.w1;
}

// A palette is set as the texture image too, and loaded with LOADTLUT before any texture load follows.
static bool IsPaletteImage(const Gfx* command) {
    for (const Gfx* next = command + 2; GetOpcode(next) != G_ENDDL; next += GetLength(GetOpcode(next))) {
        switch (GetOpcode(next)) {
            case G_LOADTLUT:
                return true;
            case G_LOADBLOCK:
            case G_LOADTILE:
            case G_SETTIMG_OTR_HASH:
                return false;
            default:
                break;
        }
    }
    return false;
}

static bool IsLinkHandTexture(uint64_t crc) {
    if (!sHasHandTextureCrcs) {
        for (int32_t index = 0; index < ARRAY_COUNT(kLinkHandTextures); index++) {
            sHandTextureCrcs[index] = ResourceGetCrcByName(kLinkHandTextures[index]);
        }
        sHasHandTextureCrcs = true;
    }
    for (int32_t index = 0; index < ARRAY_COUNT(kLinkHandTextures); index++) {
        if (sHandTextureCrcs[index] == crc) {
            return true;
        }
    }
    return false;
}

// Commands up to and with the G_ENDDL; zero when there is none within MAX_HAND_COMMANDS.
static uint32_t CountCommands(const Gfx* list) {
    for (uint32_t count = 0; count < MAX_HAND_COMMANDS; count += GetLength(GetOpcode(&list[count]))) {
        if (GetOpcode(&list[count]) == G_ENDDL) {
            return count + 1;
        }
    }
    return 0;
}

Gfx* RaymanHeldItemMesh_RemoveLinkHand(PlayState* play, Gfx* handList) {
    Gfx* source = (handList != NULL && ResourceMgr_OTRSigCheck((char*)handList))
                      ? ResourceMgr_LoadGfxByName((const char*)handList)
                      : handList;

    if (source == NULL) {
        return NULL;
    }
    const uint32_t count = CountCommands(source);

    if (count == 0) {
        return handList;
    }
    Gfx* item = Graph_Alloc(play->state.gfxCtx, count * sizeof(Gfx));
    uint32_t written = 0;
    bool isHand = false;

    for (uint32_t index = 0; index < count;) {
        const Gfx* command = &source[index];
        const uint8_t opcode = GetOpcode(command);
        const uint32_t length = GetLength(opcode);

        if (opcode == G_SETTIMG_OTR_HASH && !IsPaletteImage(command)) {
            isHand = IsLinkHandTexture(GetResourceCrc(command));
        }
        if (!(isHand && IsTriangle(opcode))) {
            memcpy(&item[written], command, length * sizeof(Gfx));
            written += length;
        }
        index += length;
    }
    return item;
}
