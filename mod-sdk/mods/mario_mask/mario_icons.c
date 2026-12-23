#include "mario_icons.h"

#include <stdlib.h>

#include "mario_gear.h"
#include "mario_models.h"
#include "mario_painter.h"
#include "mario_render.h"

#define ICON_PATH(name) "__OTR__textures/icon_item_custom/gItemIconMario" name "Tex"
#define TRIANGLE_MAX 1700
#define VANISH_ALPHA_SHARE 0.5f

// The renderer takes an odd address for an N64 segment: the pixels lead, on an aligned one.
typedef struct RenderedIcon {
    _Alignas(16) uint8_t pixels[MARIO_ICON_SIZE * MARIO_ICON_SIZE * 4];
    bool isMade;
} RenderedIcon;

static const ALIGN_ASSET(2) char sWingCapTex[] = ICON_PATH("WingCap");
static const ALIGN_ASSET(2) char sMetalCapTex[] = ICON_PATH("MetalCap");
static const ALIGN_ASSET(2) char sFireFlowerTex[] = ICON_PATH("FireFlower");
static const ALIGN_ASSET(2) char sIceFlowerTex[] = ICON_PATH("IceFlower");
static const ALIGN_ASSET(2) char sGoldFlowerTex[] = ICON_PATH("GoldFlower");

static const char* const kPaths[MARIO_ICON_COUNT] = {
    [MARIO_ICON_WING_CAP] = sWingCapTex,
    [MARIO_ICON_METAL_CAP] = sMetalCapTex,
    [MARIO_ICON_FIRE_FLOWER] = sFireFlowerTex,
    [MARIO_ICON_ICE_FLOWER] = sIceFlowerTex,
};

static const MarioPaintView kFrontView = { 0.0f, 0.0f };
static const MarioPaintView kCapView = { 0.4f, 0.2f };
static const MarioPaintView kPropView = { 0.6f, 0.9f };
static const MarioPaintView kSquirtView = { 1.0f, 0.15f };
static const MarioPaintView kHoverView = { 0.35f, -0.1f };
static const MarioPaintView kRocketView = { 1.2f, 0.0f };
static const MarioPaintView kTurboView = { 2.4f, 0.2f };

static RenderedIcon sRendered[MARIO_ICON_COUNT];

static int32_t CollectNozzle(MarioNozzle nozzle, MarioPaintTriangle* out) {
    int32_t count = MarioPainter_FromMesh(MarioGear_GetNozzle(nozzle), out, TRIANGLE_MAX);

    if (nozzle != MARIO_NOZZLE_TURBO) {
        return count;
    }

    const int32_t first = count;

    count += MarioPainter_FromMesh(MarioGear_GetPropeller(), &out[count], TRIANGLE_MAX - count);
    for (int32_t corner = first * 3; corner < count * 3; corner++) {
        out[corner / 3].positions[corner % 3][1] += MARIO_PROPELLER_HEIGHT;
        out[corner / 3].positions[corner % 3][2] += MARIO_PROPELLER_BACK;
    }
    return count;
}

static int32_t CollectGoldFlower(MarioPaintTriangle* out) {
    const int32_t count = MarioPainter_FromGoldMesh(MarioGear_GetGoldFlower(), out, TRIANGLE_MAX);

    return count + MarioPainter_FromMesh(MarioGear_GetFlowerEyes(), &out[count], TRIANGLE_MAX - count);
}

static int32_t CollectGear(MarioIcon icon, MarioPaintTriangle* out) {
    switch (icon) {
        case MARIO_ICON_SQUIRT:
        case MARIO_ICON_MODE_SUNSHINE:
            return CollectNozzle(MARIO_NOZZLE_SQUIRT, out);
        case MARIO_ICON_HOVER:
            return CollectNozzle(MARIO_NOZZLE_HOVER, out);
        case MARIO_ICON_ROCKET:
            return CollectNozzle(MARIO_NOZZLE_ROCKET, out);
        case MARIO_ICON_TURBO:
            return CollectNozzle(MARIO_NOZZLE_TURBO, out);
        case MARIO_ICON_GOLD_FLOWER:
            return CollectGoldFlower(out);
        case MARIO_ICON_CLOUD_FLOWER:
            return MarioPainter_FromMesh(MarioGear_GetCloudFlower(), out, TRIANGLE_MAX);
        case MARIO_ICON_MODE_GALAXY:
            return MarioPainter_FromMesh(MarioGear_GetStar(), out, TRIANGLE_MAX);
        case MARIO_ICON_LINK:
            return MarioPainter_FromMesh(MarioGear_GetLinkFace(), out, TRIANGLE_MAX);
        case MARIO_ICON_SHELL:
            return MarioModels_Collect(MARIO_MODEL_SHELL, out, TRIANGLE_MAX);
        case MARIO_ICON_VANISH_CAP:
        case MARIO_ICON_MODE_SM64:
            return MarioModels_Collect(MARIO_MODEL_CAP, out, TRIANGLE_MAX);
        case MARIO_ICON_MODE_ODYSSEY: {
            const int32_t count = MarioModels_Collect(MARIO_MODEL_CAP, out, TRIANGLE_MAX);

            return count + MarioPainter_FromMesh(MarioGear_GetCapEyes(), &out[count], TRIANGLE_MAX - count);
        }
        default:
            return 0;
    }
}

static MarioPaintView GetView(MarioIcon icon) {
    switch (icon) {
        case MARIO_ICON_CLOUD_FLOWER:
        case MARIO_ICON_GOLD_FLOWER:
        case MARIO_ICON_MODE_GALAXY:
        case MARIO_ICON_LINK:
            return kFrontView;
        case MARIO_ICON_VANISH_CAP:
        case MARIO_ICON_MODE_SM64:
        case MARIO_ICON_MODE_ODYSSEY:
            return kCapView;
        case MARIO_ICON_SQUIRT:
        case MARIO_ICON_MODE_SUNSHINE:
            return kSquirtView;
        case MARIO_ICON_HOVER:
            return kHoverView;
        case MARIO_ICON_ROCKET:
            return kRocketView;
        case MARIO_ICON_TURBO:
            return kTurboView;
        default:
            return kPropView;
    }
}

static void Fade(uint8_t* pixels) {
    for (int32_t pixel = 0; pixel < MARIO_ICON_SIZE * MARIO_ICON_SIZE; pixel++) {
        pixels[pixel * 4 + 3] = (uint8_t)(pixels[pixel * 4 + 3] * VANISH_ALPHA_SHARE);
    }
}

static bool Render(MarioIcon icon) {
    MarioPaintTriangle* triangles = malloc(TRIANGLE_MAX * sizeof(MarioPaintTriangle));
    const int32_t count = (triangles != NULL) ? CollectGear(icon, triangles) : 0;

    if (count > 0) {
        MarioPainter_Paint(triangles, count, GetView(icon), MARIO_ICON_SIZE, sRendered[icon].pixels);
    }
    if (icon == MARIO_ICON_VANISH_CAP) {
        Fade(sRendered[icon].pixels);
    }
    free(triangles);
    return count > 0;
}

const void* MarioIcons_Get(MarioIcon icon) {
    if (icon <= MARIO_ICON_NONE || icon >= MARIO_ICON_COUNT) {
        return NULL;
    }
    if (kPaths[icon] != NULL) {
        return kPaths[icon];
    }
    // Painted before the ROM is read, it would stay without its metal.
    if (icon == MARIO_ICON_GOLD_FLOWER && MarioRender_GetGoldTexture() == NULL) {
        return sGoldFlowerTex;
    }
    if (!sRendered[icon].isMade) {
        sRendered[icon].isMade = Render(icon);
    }
    return sRendered[icon].isMade ? sRendered[icon].pixels : NULL;
}
