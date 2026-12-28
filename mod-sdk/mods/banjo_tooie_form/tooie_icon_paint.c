#include "tooie_icon_paint.h"

#include <stdlib.h>
#include <string.h>

#define ICONS_PER_FRAME 4
#define SAMPLES_PER_TEXEL (TOOIE_ICON_RENDER_SIZE / TOOIE_ICON_TEXELS)
#define RGBA5551_ALPHA 0x1

typedef struct IconMeshes {
    bool isReady;
    BtMesh meshes[TOOIE_ICON_MAX_PARTS];
} IconMeshes;

// Each icon renders once: the GPU fills readback while drawing the frame that asked, and the next frame turns it into
// the icon's texels. A frame the GPU dropped leaves readback untouched, and the icon asks again.
typedef struct PaintedIcon {
    const TooieModelIcon* model;
    IconMeshes meshes;
    bool isPainted;
    bool isRequested;
    uint16_t readback[TOOIE_ICON_RENDER_SIZE * TOOIE_ICON_RENDER_SIZE];
    uint8_t rgba[TOOIE_ICON_TEXELS * TOOIE_ICON_TEXELS * 4];
} PaintedIcon;

static PaintedIcon* sIcons[TOOIE_ICON_SLOTS];
static BtMesh sScratch;

const void* TooieIconPaint_FindSprite(int32_t spriteId) {
    BtTexture sprite;

    if (!bt_get_sprite(spriteId, 0, &sprite) || sprite.width != TOOIE_ICON_TEXELS ||
        sprite.height != TOOIE_ICON_TEXELS) {
        return NULL;
    }
    return sprite.rgba;
}

static bool PosePart(const TooieModelPart* part, BtMesh* outMesh) {
    if (part->pose.animationId == 0) {
        return bt_get_model_mesh(part->pose.modelId, outMesh) && outMesh->triangleCount > 0;
    }
    return bt_get_posed_model_mesh(&part->pose, outMesh) && outMesh->triangleCount > 0;
}

static bool KeepScratch(BtMesh* outMesh) {
    *outMesh = sScratch;
    outMesh->capacity = sScratch.triangleCount;
    outMesh->triangles = malloc(sScratch.triangleCount * sizeof(BtMeshTriangle));
    if (outMesh->triangles == NULL) {
        return false;
    }
    memcpy(outMesh->triangles, sScratch.triangles, sScratch.triangleCount * sizeof(BtMeshTriangle));
    return true;
}

// Posed once: a part that cannot be read yet (no ROM) is tried again on the next frame.
static bool PoseIcon(PaintedIcon* icon) {
    if (icon->meshes.isReady) {
        return true;
    }
    if (sScratch.triangles == NULL) {
        sScratch.triangles = malloc(BT_MESH_MAX_TRIANGLES * sizeof(BtMeshTriangle));
        sScratch.capacity = (sScratch.triangles != NULL) ? BT_MESH_MAX_TRIANGLES : 0;
    }
    for (uint32_t part = 0; part < icon->model->partCount; part++) {
        if (sScratch.triangles == NULL || !PosePart(&icon->model->parts[part], &sScratch) ||
            !KeepScratch(&icon->meshes.meshes[part])) {
            return false;
        }
    }
    icon->meshes.isReady = true;
    return true;
}

static uint8_t ExpandChannel(uint32_t value5) {
    return (uint8_t)(value5 * 255 / 31);
}

// Box-filters the render down to the icon: the key colour becomes coverage, the rest averages into the texel.
static void PaintFromReadback(PaintedIcon* icon) {
    for (int32_t y = 0; y < TOOIE_ICON_TEXELS; y++) {
        for (int32_t x = 0; x < TOOIE_ICON_TEXELS; x++) {
            uint32_t sum[3] = { 0 };
            uint32_t covered = 0;

            for (int32_t sy = 0; sy < SAMPLES_PER_TEXEL; sy++) {
                const uint16_t* row =
                    &icon->readback[(y * SAMPLES_PER_TEXEL + sy) * TOOIE_ICON_RENDER_SIZE + x * SAMPLES_PER_TEXEL];

                for (int32_t sx = 0; sx < SAMPLES_PER_TEXEL; sx++) {
                    if (row[sx] == TOOIE_ICON_KEY_RGBA5551) {
                        continue;
                    }
                    sum[0] += ExpandChannel((row[sx] >> 11) & 0x1F);
                    sum[1] += ExpandChannel((row[sx] >> 6) & 0x1F);
                    sum[2] += ExpandChannel((row[sx] >> 1) & 0x1F);
                    covered++;
                }
            }

            uint8_t* texel = &icon->rgba[(y * TOOIE_ICON_TEXELS + x) * 4];

            for (int32_t channel = 0; channel < 3; channel++) {
                texel[channel] = (covered > 0) ? (uint8_t)(sum[channel] / covered) : 0;
            }
            texel[3] = (uint8_t)(covered * 255 / (SAMPLES_PER_TEXEL * SAMPLES_PER_TEXEL));
        }
    }
    icon->isPainted = true;
}

// Every framebuffer texel reads back with its alpha bit set, so a set first texel means the copy happened.
static bool HasReadBack(const PaintedIcon* icon) {
    return (icon->readback[0] & RGBA5551_ALPHA) != 0;
}

static bool RequestRender(PlayState* play, PaintedIcon* icon) {
    const TooieModelIcon* model = icon->model;
    TooieIconScene scene = { .partCount = model->partCount,
                             .bandLow = model->bandLow,
                             .bandHigh = model->bandHigh,
                             .yawDegrees = model->yawDegrees,
                             .pitchDegrees = model->pitchDegrees };

    if (!PoseIcon(icon)) {
        return false;
    }
    for (uint32_t part = 0; part < model->partCount; part++) {
        scene.parts[part].mesh = &icon->meshes.meshes[part];
        scene.parts[part].scale = model->parts[part].scale;
    }
    return TooiePortraits_RenderIcon(play, &scene, icon->readback);
}

const uint8_t* TooieIconPaint_Find(uint32_t slot, const TooieModelIcon* model) {
    if (slot >= TOOIE_ICON_SLOTS) {
        return NULL;
    }
    if (sIcons[slot] == NULL) {
        sIcons[slot] = calloc(1, sizeof(PaintedIcon));
        if (sIcons[slot] == NULL) {
            return NULL;
        }
        sIcons[slot]->model = model;
    }
    return sIcons[slot]->isPainted ? sIcons[slot]->rgba : NULL;
}

// Renders the asked icons not painted yet, a few a frame, on the frame's work list.
static void PaintAskedIcons(void) {
    PlayState* play = gPlayState;
    int32_t requests = 0;

    // The pause pages render their portraits on the same frames' work list.
    if (play == NULL || !bt_is_rom_loaded() || play->pauseCtx.state != 0 || play->pauseCtx.debugState != 0) {
        return;
    }
    for (uint32_t slot = 0; slot < TOOIE_ICON_SLOTS; slot++) {
        PaintedIcon* icon = sIcons[slot];

        if (icon == NULL || icon->isPainted) {
            continue;
        }
        if (icon->isRequested && HasReadBack(icon)) {
            PaintFromReadback(icon);
            continue;
        }
        if (requests == ICONS_PER_FRAME) {
            continue;
        }
        if (requests == 0) {
            TooiePortraits_BeginIconFrame(play);
        }
        icon->isRequested = RequestRender(play, icon);
        requests++;
    }
    if (requests > 0) {
        TooiePortraits_EndFrame(play);
    }
}

void TooieIconPaint_Register(const SOHModApi* api) {
    SOH_REGISTER_HOOK(api, OnPlayDrawEnd, PaintAskedIcons);
}
