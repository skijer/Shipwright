#include "tooie_portraits.h"

#include <assert.h>
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "tooie_render.h"
#include "tooie_transform.h"

#define UPDATES_PER_SECOND 60.0f
#define FIELD_OF_VIEW_DEGREES 30.0f
#define CAMERA_YAW_DEGREES 28.0f
#define CAMERA_PITCH_DEGREES 8.0f
// The model fills this share of the shorter side of its portrait; an icon leaves room inside its round button.
#define PORTRAIT_FILL 0.92f
#define ICON_FILL 0.8f
#define DEPTH_MARGIN 1.6f
#define SLOT_COUNT 40
// The HUD's move icons take the slots past the pause page's, so each keeps its own sizes.
#define ICON_FIRST_SLOT 32

// The LUS framebuffer calls the game makes for the pause screen's Link (game.c), exported by the host.
extern int gfx_create_framebuffer(uint32_t width, uint32_t height, uint32_t nativeWidth, uint32_t nativeHeight,
                                  uint8_t resize, bool forceFixedAspect);
extern void gfx_register_fb_texture(const void* cpuAddress, int frameBuffer);

typedef struct LookModel {
    TooieUnlockForm form;
    BtModelPortrait pose;
    // How long its own game takes to play the idle once (the drone tables of ba's data and BK's idle states).
    float loopSeconds;
} LookModel;

// The model's box: its centre, half its height and the farthest reach of its footprint from the centre.
typedef struct Framing {
    Vec3f centre;
    float halfHeight;
    float halfWidth;
} Framing;

typedef struct Still {
    bool isReady;
    BtMesh mesh;
    Framing framing;
} Still;

typedef struct Slot {
    int frameBuffer;
    int16_t width;
    int16_t height;
    // The address the slot's texture loads name; LUS binds the framebuffer in its place.
    uint16_t* texels;
} Slot;

// Model and idle animation of each look, read off libbt's own players (test probe, 2026-12-17). The pair's idle
// shows Kazooie peeking out of the backpack a third of the way through.
static const LookModel kLooks[TOOIE_LOOK_COUNT] = {
    [TOOIE_LOOK_PAIR] = { TOOIE_UNLOCK_FORM_PAIR, { 0x62A, 0x6F, 0.34f, true }, 5.5f },
    [TOOIE_LOOK_PAIR_DRAGON] = { TOOIE_UNLOCK_FORM_PAIR, { 0x838, 0x6F, 0.34f, true }, 5.5f },
    [TOOIE_LOOK_BANJO] = { TOOIE_UNLOCK_FORM_BANJO, { 0x62A, 0x6F, 0.0f, false }, 5.5f },
    [TOOIE_LOOK_KAZOOIE] = { TOOIE_UNLOCK_FORM_KAZOOIE, { 0x61C, 0xA4, 0.0f, false }, 6.5f },
    [TOOIE_LOOK_DRAGON_KAZOOIE] = { TOOIE_UNLOCK_FORM_DRAGON_KAZOOIE, { 0x83A, 0xA4, 0.0f, false }, 6.5f },
    [TOOIE_LOOK_MUMBO] = { TOOIE_UNLOCK_FORM_MUMBO, { 0x665, 0xB5, 0.0f, false }, 6.03f },
    [TOOIE_LOOK_GOLDEN_GOLIATH] = { TOOIE_UNLOCK_FORM_GOLDEN_GOLIATH, { 0x673, 0x1EE, 0.0f, false }, 6.5f },
    [TOOIE_LOOK_STONY] = { TOOIE_UNLOCK_FORM_STONY, { 0x61D, 0x63, 0.0f, false }, 6.1f },
    [TOOIE_LOOK_DETONATOR] = { TOOIE_UNLOCK_FORM_DETONATOR, { 0x623, 0xE5, 0.0f, false }, 6.5f },
    [TOOIE_LOOK_MONEY_VAN] = { TOOIE_UNLOCK_FORM_MONEY_VAN, { 0x624, 0xEE, 0.0f, false }, 1.0f },
    [TOOIE_LOOK_SNOWBALL] = { TOOIE_UNLOCK_FORM_SNOWBALL, { 0x60B, 0x5E, 0.0f, false }, 1.2f },
    [TOOIE_LOOK_BEE] = { TOOIE_UNLOCK_FORM_BEE, { 0x613, 0x1DE, 0.0f, false }, 3.0f },
    [TOOIE_LOOK_WASHING_MACHINE] = { TOOIE_UNLOCK_FORM_WASHING_MACHINE, { 0x60C, 0x356, 0.0f, false }, 3.9f },
    [TOOIE_LOOK_SUBMARINE] = { TOOIE_UNLOCK_FORM_SUBMARINE, { 0x626, 0x12E, 0.0f, false }, 6.0f },
    [TOOIE_LOOK_DADDY_TREX] = { TOOIE_UNLOCK_FORM_DADDY_TREX, { 0x60D, 0x1D2, 0.0f, false }, 8.5f },
    [TOOIE_LOOK_BK_TERMITE] = { TOOIE_UNLOCK_FORM_BK_TERMITE, { BT_BK_MODEL_BASE + 0x34F, 0x5E, 0.0f, false }, 1.2f },
    [TOOIE_LOOK_BK_PUMPKIN] = { TOOIE_UNLOCK_FORM_BK_PUMPKIN, { BT_BK_MODEL_BASE + 0x36F, 0xA0, 0.0f, false }, 0.8f },
    [TOOIE_LOOK_BK_WALRUS] = { TOOIE_UNLOCK_FORM_BK_WALRUS, { BT_BK_MODEL_BASE + 0x359, 0x11F, 0.0f, false }, 4.0f },
    [TOOIE_LOOK_BK_CROCODILE] = { TOOIE_UNLOCK_FORM_BK_CROCODILE,
                                  { BT_BK_MODEL_BASE + 0x374, 0xE1, 0.0f, false },
                                  1.0f },
};

static Still sStills[TOOIE_LOOK_COUNT];
static Slot sSlots[SLOT_COUNT];
static int32_t sNextSlot;
static BtMesh sScratch;
static float sPreviewSeconds;
static Gfx* sWork;
static Gfx* sWorkSkip;

static bool EnsureScratch(void) {
    if (sScratch.triangles == NULL) {
        sScratch.triangles = malloc(BT_MESH_MAX_TRIANGLES * sizeof(BtMeshTriangle));
        sScratch.capacity = (sScratch.triangles != NULL) ? BT_MESH_MAX_TRIANGLES : 0;
    }
    return sScratch.triangles != NULL;
}

static bool CanReadModel(TooieLook look) {
    if (kLooks[look].pose.modelId < BT_BK_MODEL_BASE) {
        return bt_is_rom_loaded();
    }
    return TooieTransform_IsBkFormReady(TooieTransform_FindChoice(kLooks[look].form));
}

static bool PoseLook(TooieLook look, float progress, BtMesh* outMesh) {
    BtModelPortrait pose = kLooks[look].pose;

    pose.progress = progress;
    return CanReadModel(look) && bt_get_posed_model_mesh(&pose, outMesh) && outMesh->triangleCount > 0;
}

static Framing MeasureFraming(const BtMesh* mesh) {
    Vec3f low = { FLT_MAX, FLT_MAX, FLT_MAX };
    Vec3f high = { -FLT_MAX, -FLT_MAX, -FLT_MAX };

    for (uint32_t index = 0; index < mesh->triangleCount; index++) {
        for (int32_t corner = 0; corner < 3; corner++) {
            const float* position = mesh->triangles[index].vertices[corner].position;

            low = (Vec3f){ fminf(low.x, position[0]), fminf(low.y, position[1]), fminf(low.z, position[2]) };
            high = (Vec3f){ fmaxf(high.x, position[0]), fmaxf(high.y, position[1]), fmaxf(high.z, position[2]) };
        }
    }

    const Vec3f size = { high.x - low.x, high.y - low.y, high.z - low.z };
    const Framing framing = {
        { (low.x + high.x) * 0.5f, (low.y + high.y) * 0.5f, (low.z + high.z) * 0.5f },
        size.y * 0.5f,
        0.5f * sqrtf(size.x * size.x + size.z * size.z),
    };

    return framing;
}

// A failed read stays untried: the player may pick the Banjo-Kazooie ROM later.
static const Still* GetStill(TooieLook look) {
    Still* still = &sStills[look];

    if (still->isReady || !EnsureScratch() || !PoseLook(look, kLooks[look].pose.progress, &sScratch)) {
        return still->isReady ? still : NULL;
    }
    still->mesh = sScratch;
    still->mesh.capacity = sScratch.triangleCount;
    still->mesh.triangles = malloc(sScratch.triangleCount * sizeof(BtMeshTriangle));
    if (still->mesh.triangles == NULL) {
        return NULL;
    }
    memcpy(still->mesh.triangles, sScratch.triangles, sScratch.triangleCount * sizeof(BtMeshTriangle));
    still->framing = MeasureFraming(&still->mesh);
    still->isReady = true;
    return still;
}

// A window-scaled slot renders at the window's resolution; an icon's keeps its native size for the readback.
static Slot* TakeSlot(const TooiePortraitDraw* draw, bool isWindowScaled) {
    assert(sNextSlot < SLOT_COUNT);

    Slot* slot = &sSlots[sNextSlot++];

    if (slot->texels != NULL) {
        assert(slot->width == draw->width && slot->height == draw->height);
        return slot;
    }
    slot->texels = calloc((size_t)draw->width * draw->height, sizeof(uint16_t));
    if (slot->texels == NULL) {
        return NULL;
    }
    slot->width = draw->width;
    slot->height = draw->height;
    // Fixed aspect: a widescreen window would squeeze the model and leave the clear short of the edges.
    slot->frameBuffer =
        gfx_create_framebuffer(draw->width, draw->height, draw->width, draw->height, isWindowScaled, true);
    gfx_register_fb_texture(slot->texels, slot->frameBuffer);
    return slot;
}

static void ClearSlot(Gfx** work, const Slot* slot, uint32_t fill) {
    gDPPipeSync((*work)++);
    // The game draws with a fixed depth after a pause, which would hide the whole model.
    gDPSetDepthSource((*work)++, G_ZS_PIXEL);
    gDPSetScissor((*work)++, G_SC_NON_INTERLACE, 0, 0, slot->width, slot->height);
    gDPSetColorImage((*work)++, G_IM_FMT_RGBA, G_IM_SIZ_16b, slot->width, slot->texels);
    gDPSetCycleType((*work)++, G_CYC_FILL);
    gDPSetRenderMode((*work)++, G_RM_NOOP, G_RM_NOOP2);
    gDPSetFillColor((*work)++, (fill << 16) | fill);
    gDPFillRectangle((*work)++, 0, 0, slot->width - 1, slot->height - 1);
    gDPPipeSync((*work)++);
}

typedef struct CameraAim {
    float yawDegrees;
    float pitchDegrees;
    float fill;
} CameraAim;

// The camera stands round from the model's front and a little above, far enough for its box to fit.
static void AimCamera(PlayState* play, Gfx** work, const Slot* slot, const Framing* framing, CameraAim aim) {
    Vp* viewport = Graph_Alloc(play->state.gfxCtx, sizeof(Vp));
    Mtx* projection = Graph_Alloc(play->state.gfxCtx, sizeof(Mtx));
    Mtx* view = Graph_Alloc(play->state.gfxCtx, sizeof(Mtx));
    const float aspect = (float)slot->width / slot->height;
    const float halfHeightFov = FIELD_OF_VIEW_DEGREES * 0.5f * TOOIE_RADIANS_PER_DEGREE;
    const float halfWidthFov = atanf(tanf(halfHeightFov) * aspect);
    const float reach = framing->halfHeight + framing->halfWidth;
    const float distance =
        fmaxf(framing->halfHeight / tanf(halfHeightFov), framing->halfWidth / tanf(halfWidthFov)) / aim.fill +
        framing->halfWidth;
    const float yaw = aim.yawDegrees * TOOIE_RADIANS_PER_DEGREE;
    const float pitch = (CAMERA_PITCH_DEGREES + aim.pitchDegrees) * TOOIE_RADIANS_PER_DEGREE;
    const Vec3f at = framing->centre;
    const Vec3f eye = { at.x + distance * sinf(yaw) * cosf(pitch), at.y + distance * sinf(pitch),
                        at.z + distance * cosf(yaw) * cosf(pitch) };
    u16 perspectiveNormal;

    viewport->vp.vscale[0] = viewport->vp.vtrans[0] = slot->width * 2;
    viewport->vp.vscale[1] = viewport->vp.vtrans[1] = slot->height * 2;
    viewport->vp.vscale[2] = viewport->vp.vtrans[2] = G_MAXZ / 2;
    viewport->vp.vscale[3] = viewport->vp.vtrans[3] = 0;
    guPerspective(projection, &perspectiveNormal, FIELD_OF_VIEW_DEGREES, aspect,
                  fmaxf(distance - reach * DEPTH_MARGIN, 1.0f), distance + reach * DEPTH_MARGIN, 1.0f);
    guLookAt(view, eye.x, eye.y, eye.z, at.x, at.y, at.z, 0.0f, 1.0f, 0.0f);

    gSPViewport((*work)++, viewport);
    gSPPerspNormalize((*work)++, perspectiveNormal);
    gSPMatrix((*work)++, projection, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_PROJECTION);
    gSPMatrix((*work)++, view, G_MTX_NOPUSH | G_MTX_MUL | G_MTX_PROJECTION);
}

static void RenderSlot(PlayState* play, const Slot* slot, const BtMesh* mesh, const TooiePortraitDraw* draw) {
    TooieListPlacement placement = { .tint = { draw->tint.r, draw->tint.g, draw->tint.b } };

    assert(sWork != NULL);
    SkinMatrix_Clear(&placement.model);
    gsSPSetFB(sWork++, slot->frameBuffer);
    ClearSlot(&sWork, slot, GPACK_RGBA5551(draw->background.r, draw->background.g, draw->background.b, 1));
    AimCamera(play, &sWork, slot, &sStills[draw->look].framing, (CameraAim){ CAMERA_YAW_DEGREES, 0.0f, PORTRAIT_FILL });
    TooieRender_DrawMeshInList(play, &sWork, mesh, &placement);
    gsSPResetFB(sWork++);
}

static void DrawSlot(Gfx** overlay, const Slot* slot, const TooiePortraitDraw* draw) {
    gDPPipeSync((*overlay)++);
    gDPSetCycleType((*overlay)++, G_CYC_1CYCLE);
    gDPSetTexturePersp((*overlay)++, G_TP_NONE);
    gDPSetTextureFilter((*overlay)++, G_TF_BILERP);
    gDPSetTextureLUT((*overlay)++, G_TT_NONE);
    gDPSetRenderMode((*overlay)++, G_RM_OPA_SURF, G_RM_OPA_SURF2);
    gDPSetCombineMode((*overlay)++, G_CC_DECALRGB, G_CC_DECALRGB);
    gDPLoadTextureTile((*overlay)++, slot->texels, G_IM_FMT_RGBA, G_IM_SIZ_16b, slot->width, slot->height, 0, 0,
                       slot->width - 1, slot->height - 1, 0, G_TX_NOMIRROR | G_TX_CLAMP, G_TX_NOMIRROR | G_TX_CLAMP,
                       G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
    gSPWideTextureRectangle((*overlay)++, draw->left << 2, draw->top << 2, (draw->left + draw->width) << 2,
                            (draw->top + draw->height) << 2, G_TX_RENDERTILE, 0, 0, 1 << 10, 1 << 10);
}

static void BeginFrameAt(PlayState* play, int32_t firstSlot) {
    OPEN_DISPS(play->state.gfxCtx);
    sWorkSkip = POLY_OPA_DISP++;
    gSPDisplayList(WORK_DISP++, POLY_OPA_DISP);
    sWork = POLY_OPA_DISP;
    CLOSE_DISPS(play->state.gfxCtx);
    sNextSlot = firstSlot;
}

void TooiePortraits_BeginFrame(PlayState* play) {
    BeginFrameAt(play, 0);
    // The pause runs at another rate than play, so frames alone do not tell the time.
    sPreviewSeconds += R_UPDATE_RATE / UPDATES_PER_SECOND;
}

void TooiePortraits_BeginIconFrame(PlayState* play) {
    BeginFrameAt(play, ICON_FIRST_SLOT);
}

// The renders sit inside the opaque list's buffer, which the opaque list then branches over.
void TooiePortraits_EndFrame(PlayState* play) {
    assert(sWork != NULL);
    gSPEndDisplayList(sWork++);
    gSPBranchList(sWorkSkip, sWork);
    OPEN_DISPS(play->state.gfxCtx);
    POLY_OPA_DISP = sWork;
    CLOSE_DISPS(play->state.gfxCtx);
    sWork = NULL;
}

bool TooiePortraits_DrawStill(PlayState* play, Gfx** overlay, const TooiePortraitDraw* draw) {
    const Slot* slot = TakeSlot(draw, true);
    const Still* still = GetStill(draw->look);

    if (still == NULL || slot == NULL) {
        return false;
    }
    RenderSlot(play, slot, &still->mesh, draw);
    DrawSlot(overlay, slot, draw);
    return true;
}

bool TooiePortraits_DrawPreview(PlayState* play, Gfx** overlay, const TooiePortraitDraw* draw) {
    const Slot* slot = TakeSlot(draw, true);
    const Still* still = GetStill(draw->look);

    if (still == NULL || slot == NULL ||
        !PoseLook(draw->look, sPreviewSeconds / kLooks[draw->look].loopSeconds, &sScratch)) {
        return false;
    }
    RenderSlot(play, slot, &sScratch, draw);
    DrawSlot(overlay, slot, draw);
    return true;
}

static float FindIconHeightLimit(const TooieIconScene* scene, float sign) {
    float limit = -FLT_MAX;

    for (uint32_t part = 0; part < scene->partCount; part++) {
        const BtMesh* mesh = scene->parts[part].mesh;

        for (uint32_t index = 0; index < mesh->triangleCount; index++) {
            for (int32_t corner = 0; corner < 3; corner++) {
                limit =
                    fmaxf(limit, sign * mesh->triangles[index].vertices[corner].position[1] * scene->parts[part].scale);
            }
        }
    }
    return sign * limit;
}

// The band of the parts' height the icon shows, as wide as it reaches across the camera's view: the depth along the
// view never shrinks a side-on icon.
static Framing FrameIconBand(const TooieIconScene* scene) {
    const float low = FindIconHeightLimit(scene, -1.0f);
    const float high = FindIconHeightLimit(scene, 1.0f);
    const float bandLow = low + (high - low) * scene->bandLow;
    const float bandHigh = low + (high - low) * scene->bandHigh;
    const float yaw = scene->yawDegrees * TOOIE_RADIANS_PER_DEGREE;
    const Vec3f right = { cosf(yaw), 0.0f, -sinf(yaw) };
    const Vec3f toward = { sinf(yaw), 0.0f, cosf(yaw) };
    float across[2] = { FLT_MAX, -FLT_MAX };
    float along[2] = { FLT_MAX, -FLT_MAX };

    for (uint32_t part = 0; part < scene->partCount; part++) {
        const BtMesh* mesh = scene->parts[part].mesh;
        const float scale = scene->parts[part].scale;

        for (uint32_t index = 0; index < mesh->triangleCount; index++) {
            for (int32_t corner = 0; corner < 3; corner++) {
                const float* position = mesh->triangles[index].vertices[corner].position;
                const float y = position[1] * scale;

                if (y < bandLow || y > bandHigh) {
                    continue;
                }

                const float x = (position[0] * right.x + position[2] * right.z) * scale;
                const float z = (position[0] * toward.x + position[2] * toward.z) * scale;

                across[0] = fminf(across[0], x);
                across[1] = fmaxf(across[1], x);
                along[0] = fminf(along[0], z);
                along[1] = fmaxf(along[1], z);
            }
        }
    }

    const float midAcross = (across[0] + across[1]) * 0.5f;
    const float midAlong = (along[0] + along[1]) * 0.5f;
    const float pitch = scene->pitchDegrees * TOOIE_RADIANS_PER_DEGREE;
    const Framing framing = {
        { right.x * midAcross + toward.x * midAlong, (bandLow + bandHigh) * 0.5f,
          right.z * midAcross + toward.z * midAlong },
        ((bandHigh - bandLow) * cosf(pitch) + (along[1] - along[0]) * sinf(pitch)) * 0.5f,
        (across[1] - across[0]) * 0.5f,
    };

    return framing;
}

bool TooiePortraits_RenderIcon(PlayState* play, const TooieIconScene* scene, uint16_t* readback) {
    const TooiePortraitDraw square = { .width = TOOIE_ICON_RENDER_SIZE, .height = TOOIE_ICON_RENDER_SIZE };
    const Slot* slot = TakeSlot(&square, false);

    if (slot == NULL || scene->partCount == 0) {
        return false;
    }

    const Framing framing = FrameIconBand(scene);

    assert(sWork != NULL);
    gsSPSetFB(sWork++, slot->frameBuffer);
    ClearSlot(&sWork, slot, TOOIE_ICON_KEY_RGBA5551);
    AimCamera(play, &sWork, slot, &framing, (CameraAim){ scene->yawDegrees, scene->pitchDegrees, ICON_FILL });
    for (uint32_t part = 0; part < scene->partCount; part++) {
        TooieListPlacement placement = { .tint = { 255, 255, 255 } };

        SkinMatrix_SetScale(&placement.model, scene->parts[part].scale, scene->parts[part].scale,
                            scene->parts[part].scale);
        TooieRender_DrawMeshInList(play, &sWork, scene->parts[part].mesh, &placement);
    }
    gDPReadFB(sWork++, slot->frameBuffer, readback, 0, 0, TOOIE_ICON_RENDER_SIZE, TOOIE_ICON_RENDER_SIZE, false);
    gsSPResetFB(sWork++);
    return true;
}
