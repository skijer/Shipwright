#include "generated/entrypoints.h"
#undef _baeggcursor_entrypoint_1
#define baeggcursor_entrypoint_1 baeggcursor_entrypoint_1_shared

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "port.h"
#include "font.h"
#include "../decomp/include/core2/1E7BFA0.h"
#include "../decomp/include/core2/1EABAC0.h"

/*
 * Banjo-Tooie's HUD: an item display (core2/1EABAC0) claims a screen slot (core2/1ED3900) that slides in and
 * opens a scinfobar bar, inside which sccustom/sccustom_banjo draw the counter and fxdialog the bar and icon.
 * Coordinates are the game's 304x228 framebuffer pixels.
 */
#define FIRST_DISPLAY_ID 0xC0
#define DISPLAY_COUNT 0x5B
#define GROUP_COUNT 26
#define MAX_GROUP_SLOTS 4
#define SLOT_COUNT 0x30
#define SLIDE_STEP_COUNT 10
#define ICON_COUNT 99
#define STYLE_COUNT 9
#define NO_DISPLAY -1
#define NO_ICON -1
#define SHOW_SECONDS 2.0f
#define DEFAULT_BAR_WIDTH 0xD8
#define BAR_OPEN_PIXELS_PER_SECOND 250.0f
#define FULL_ALPHA 255
#define DIM_ALPHA 0x78
#define DIM_GREY 0x80
#define MAX_DRAWS 256
#define MAX_TEXT 16
#define HEALTH_DISPLAY 0xCF
#define AIR_DISPLAY 0xCD
#define LOW_HEALTH 3
#define LOTS_VALUE 999
#define HONEYCOMB_SPRITE 0xB4D
#define AIR_BUBBLE_SPRITE 0x9DA
#define AIM_CURSOR_SPRITE 0x64E
#define BAR_MODEL 0x9F1
#define BAR_MAX_TRIANGLES 16
#define BAR_PART_COUNT 3
/* fxdialog_3 moves bone 42 by (length / 24 / scale - 2) bar units: the body's right edge and cap follow. */
#define BAR_UNIT 24.0f
#define BAR_REST_LENGTH (2.0f * BAR_UNIT)
#define BAR_PIVOT_Y (-BAR_UNIT)
/* Slots in the bottom row that stay up while the game is busy (func_800FA508). */
#define BUSY_SLOT_A 10
#define BUSY_SLOT_B 11
#define BUSY_SLOT_C 45
#define PI_F 3.14159265f

enum BarState { BAR_CLOSED = 0x64, BAR_OPENING = 0x65, BAR_OPEN = 0x66, BAR_CLOSING = 0x67 };
enum SlotState { SLOT_HIDDEN, SLOT_SLIDING_IN, SLOT_SHOWN, SLOT_SLIDING_OUT };
enum BarTint { TINT_NONE, TINT_DIMMED, TINT_PULSING };
enum Side { SIDE_RIGHTWARD, SIDE_UPWARD, SIDE_LEFTWARD, SIDE_DOWNWARD };
enum HoneycombMode { HONEYCOMBS_FILLED, HONEYCOMBS_ONE_LIT, HONEYCOMBS_ALL_DIM };

typedef struct DisplayInfo {
    u8 group;
    u8 icon;
    u8 style;
} DisplayInfo;

typedef struct Display {
    s16 value;
    s16 max;
    f32 shownValue;
    u8 icon;
} Display;

typedef struct SlotGroup {
    u8 count;
    u8 slots[MAX_GROUP_SLOTS];
} SlotGroup;

typedef struct SlotPlace {
    s16 x;
    s16 y;
    u8 slideDirection;
    u8 side;
} SlotPlace;

typedef struct HudIcon {
    s16 assetId;
    s8 offsetX;
    s8 offsetY;
    s16 scale;
    s16 animationSpeed;
    bool isMirrored;
} HudIcon;

/* core2/1EC2350's sprite flipbook: phase loops once per period over the frames. */
typedef struct IconAnimation {
    bool isAnimated;
    f32 phase;
    f32 period;
} IconAnimation;

/* scinfobar's bar; the pending fields hold what a queued icon swap applies. */
typedef struct Bar {
    u8 state;
    u8 side;
    u8 pendingState;
    s16 icon;
    s16 nextIcon;
    s16 width;
    u8 tint;
    f32 scale;
    f32 openness;
    f32 openSpeed;
    s32 style;
    s32 value;
    s32 max;
    s32 mode;
    s16 pendingValue;
    s16 pendingMax;
    s16 pendingStyle;
    IconAnimation animation;
} Bar;

/* D_80123880 at run time: where the slot is now and what it shows. */
typedef struct Slot {
    s16 x;
    s16 y;
    s8 stepX;
    s8 stepY;
    u8 state;
    s8 stepIndex;
    s8 icon;
    bool isWanted;
    bool isHeldClosed;
    u8 style;
    f32 secondsLeft;
    bool hasBar;
    Bar bar;
} Slot;

typedef void (*DrawCounter)(const Bar* bar, s32 x, s32 y);
typedef s32 (*MeasureCounter)(const Bar* bar);

typedef struct CounterStyle {
    DrawCounter draw;
    MeasureCounter measure;
    f32 scale;
} CounterStyle;

typedef struct BarPart {
    int32_t textureIndex;
    f32 left;
    f32 right;
    f32 top;
    f32 bottom;
    f32 texelRect[4];
    uint8_t color[4];
} BarPart;

/* D_8011AFB0: the group of slots, icon and counter style of item displays 0xC0 on. */
static const DisplayInfo kDisplayInfos[DISPLAY_COUNT] = {
    { 9, 64, 0 }, { 9, 91, 0 }, { 9, 88, 0 }, { 12, 0, 0 }, { 13, 0, 0 }, { 14, 0, 0 },
    { 15, 0, 0 }, { 9, 65, 0 }, { 9, 66, 0 }, { 0, 55, 0 }, { 9, 47, 0 }, { 0, 95, 0 },
    { 11, 14, 0 }, { 1, 1, 3 }, { 0, 53, 0 }, { 0, 1, 2 }, { 2, 2, 0 }, { 4, 3, 8 },
    { 5, 4, 8 }, { 7, 5, 8 }, { 6, 6, 8 }, { 8, 7, 8 }, { 10, 8, 0 }, { 3, 9, 8 },
    { 3, 10, 8 }, { 9, 13, 0 }, { 9, 12, 0 }, { 9, 59, 0 }, { 9, 56, 0 }, { 9, 60, 0 },
    { 9, 42, 0 }, { 9, 43, 0 }, { 9, 61, 0 }, { 10, 24, 1 }, { 10, 23, 1 }, { 10, 11, 1 },
    { 10, 26, 1 }, { 10, 22, 1 }, { 10, 20, 1 }, { 10, 19, 1 }, { 10, 21, 1 }, { 10, 25, 1 },
    { 9, 30, 0 }, { 9, 8, 0 }, { 9, 67, 0 }, { 9, 44, 0 }, { 9, 62, 0 }, { 9, 0, 0 },
    { 14, 72, 0 }, { 13, 73, 0 }, { 12, 74, 0 }, { 9, 68, 0 }, { 11, 14, 0 }, { 9, 18, 0 },
    { 16, 14, 0 }, { 9, 91, 0 }, { 9, 88, 0 }, { 9, 39, 0 }, { 9, 40, 0 }, { 9, 69, 0 },
    { 9, 47, 0 }, { 9, 70, 0 }, { 9, 71, 0 }, { 9, 18, 0 }, { 11, 14, 0 }, { 9, 75, 0 },
    { 9, 76, 0 }, { 9, 77, 0 }, { 11, 14, 0 }, { 3, 41, 0 }, { 11, 85, 0 }, { 11, 84, 0 },
    { 9, 63, 0 }, { 9, 78, 0 }, { 9, 86, 0 }, { 9, 80, 0 }, { 9, 79, 0 }, { 9, 81, 0 },
    { 9, 8, 0 }, { 17, 82, 0 }, { 18, 83, 0 }, { 19, 91, 0 }, { 20, 17, 0 }, { 21, 51, 0 },
    { 22, 30, 0 }, { 23, 91, 0 }, { 24, 57, 0 }, { 25, 58, 0 }, { 18, 29, 0 }, { 0, 1, 7 },
    { 8, 0, 0 },
};

/* D_8011B45C: the slots a display may take, in the order it tries them. */
static const SlotGroup kSlotGroups[GROUP_COUNT] = {
    { 1, { 0 } }, { 1, { 1 } }, { 1, { 2 } }, { 1, { 3 } },
    { 1, { 4 } }, { 1, { 5 } }, { 1, { 6 } }, { 1, { 7 } },
    { 2, { 8, 9 } }, { 4, { 9, 8, 11, 46 } }, { 1, { 10 } }, { 4, { 11, 46, 9, 8 } },
    { 1, { 12 } }, { 1, { 13 } }, { 1, { 14 } }, { 1, { 15 } },
    { 1, { 16 } }, { 1, { 35 } }, { 1, { 36 } }, { 1, { 37 } },
    { 1, { 38 } }, { 1, { 39 } }, { 1, { 40 } }, { 1, { 41 } },
    { 1, { 42 } }, { 1, { 45 } },
};

/* D_80123880: each slot's resting place, the edge it slides in from and the side its bar opens to. */
static const SlotPlace kSlotPlaces[SLOT_COUNT] = {
    { 22, 24, 0, 0 }, { 22, 24, 3, 3 }, { 282, 24, 2, 2 }, { 282, 50, 2, 2 },
    { 282, 76, 2, 2 }, { 282, 102, 2, 2 }, { 282, 128, 2, 2 }, { 282, 154, 2, 2 },
    { 282, 180, 2, 2 }, { 282, 206, 2, 2 }, { 135, 206, 1, 0 }, { 22, 206, 0, 0 },
    { 22, 24, 3, 0 }, { 97, 24, 3, 0 }, { 172, 24, 3, 0 }, { 247, 24, 3, 0 },
    { 134, 115, 0, 0 }, { 22, 63, 0, 0 }, { 22, 89, 0, 0 }, { 22, 115, 0, 0 },
    { 22, 141, 0, 0 }, { 22, 167, 0, 0 }, { 282, 63, 2, 2 }, { 282, 89, 2, 2 },
    { 282, 115, 2, 2 }, { 282, 141, 2, 2 }, { 282, 167, 2, 2 }, { 28, 63, 0, 0 },
    { 28, 99, 0, 0 }, { 28, 135, 0, 0 }, { 28, 171, 0, 0 }, { 276, 63, 2, 2 },
    { 276, 99, 2, 2 }, { 276, 135, 2, 2 }, { 276, 171, 2, 2 }, { 247, 206, 1, 0 },
    { 22, 206, 1, 0 }, { 134, 206, 1, 0 }, { 22, 206, 1, 0 }, { 247, 206, 1, 0 },
    { 97, 206, 1, 0 }, { 172, 206, 1, 0 }, { 278, 170, 2, 2 }, { 22, 206, 0, 0 },
    { 282, 206, 2, 2 }, { 22, 170, 0, 0 }, { 22, 180, 0, 0 }, { 135, 115, 3, 0 },
};

/* D_80123DC0: pixels moved per frame while a slot slides in; the last two settle a small overshoot. */
static const s8 kSlideSteps[SLIDE_STEP_COUNT] = { 21, 17, 13, 10, 7, 5, 3, 2, -1, -1 };

/* D_808008B0_scinfobar: sprite, offset, scale and flipbook speed (both /256; 0 = the bar's) and mirroring. */
static const HudIcon kHudIcons[ICON_COUNT] = {
    { 0x0, 0, 0, 0, 0, 0 }, { 0xB50, 0, 0, 0, 0, 0 }, { 0xBE9, 0, 0, 0, 0, 0 },
    { 0xB81, 0, 0, 0, 0, 0 }, { 0xB83, 0, 0, 0, 0, 0 }, { 0xB82, 0, 0, 0, 0, 0 },
    { 0xB84, 0, 0, 0, 0, 0 }, { 0xB85, 0, 0, 0, 0, 0 }, { 0xBE6, 0, 0, 0, 0, 0 },
    { 0xB4A, 0, 0, 0, 256, 0 }, { 0xB4B, 0, 0, 0, 256, 0 }, { 0xBD0, 0, 0, 0, 0, 0 },
    { 0xBEA, 0, 0, 0, 0, 0 }, { 0xC06, 0, 0, 0, 0, 0 }, { 0xB4F, 0, 0, 0, 512, 0 },
    { 0xBAE, 0, 0, 0, 0, 0 }, { 0xB89, 0, 0, 0, 0, 0 }, { 0xBD9, 0, 0, 0, 0, 0 },
    { 0xB99, 0, 0, 0, 0, 0 }, { 0xBD3, 0, 0, 0, 0, 0 }, { 0xBD7, 0, 0, 0, 0, 0 },
    { 0xBD6, 0, 0, 0, 0, 0 }, { 0xBD4, 0, 0, 0, 0, 0 }, { 0xBD5, 0, 0, 0, 0, 0 },
    { 0xBD8, 0, 0, 0, 0, 0 }, { 0xBD2, 0, 0, 0, 0, 0 }, { 0xBD1, 0, 0, 0, 0, 0 },
    { 0xB98, 0, 0, 0, 256, 0 }, { 0xB86, 0, 0, 0, 0, 0 }, { 0xBA2, 0, 0, 0, 0, 0 },
    { 0xBAB, 0, 0, 0, 0, 0 }, { 0xC0D, 0, 0, 0, 0, 0 }, { 0xC0C, 0, 0, 0, 0, 0 },
    { 0xBBF, 0, 0, 0, 0, 0 }, { 0xC0E, 0, 0, 0, 0, 0 }, { 0xBE1, 0, 0, 0, 0, 0 },
    { 0xBC8, 0, 0, 0, 0, 0 }, { 0xBC7, 0, 0, 0, 0, 0 }, { 0xBC9, 0, 0, 0, 0, 0 },
    { 0xBDF, 0, 0, 0, 0, 0 }, { 0xBDE, 0, 0, 0, 0, 0 }, { 0x9C3, 0, 0, 0, 0, 0 },
    { 0xB6D, 0, 0, 0, 0, 0 }, { 0xB6C, 0, 0, 0, 0, 0 }, { 0xB6B, 0, 0, 0, 0, 0 },
    { 0xC04, 0, 0, 0, 0, 0 }, { 0xC02, 0, 0, 0, 0, 0 }, { 0xC03, 0, 0, 0, 0, 0 },
    { 0xC09, 0, 0, 0, 0, 0 }, { 0xC05, 0, 0, 0, 0, 0 }, { 0xBFF, 0, 0, 0, 0, 0 },
    { 0xBA4, 0, 0, 0, 0, 0 }, { 0xBAE, 0, 0, 0, 0, 0 }, { 0xB9E, 0, 0, 0, 0, 0 },
    { 0xC00, 0, 0, 0, 0, 0 }, { 0xC14, 0, 0, 0, 0, 0 }, { 0xB6E, 0, 0, 0, 0, 0 },
    { 0xB4E, 0, 0, 281, 0, 0 }, { 0xB4C, 0, 0, 281, 0, 0 }, { 0xBE7, 0, 0, 0, 0, 0 },
    { 0xBC6, 0, 0, 0, 0, 0 }, { 0xC07, 0, 0, 0, 0, 0 }, { 0xC08, 0, 0, 0, 0, 0 },
    { 0xC0B, 0, 0, 0, 0, 0 }, { 0xBED, 0, 0, 0, 0, 0 }, { 0xBCD, 0, 0, 128, 0, 1 },
    { 0xBDA, 0, 0, 128, 0, 1 }, { 0xBA8, 0, 0, 128, 0, 1 }, { 0xBA7, 0, 0, 128, 0, 1 },
    { 0xBE5, 0, 0, 0, 0, 0 }, { 0xBAA, 0, 0, 128, 0, 1 }, { 0xBA9, 0, 0, 128, 0, 1 },
    { 0xC1A, 0, 0, 0, 0, 0 }, { 0xC1C, 0, 0, 0, 0, 0 }, { 0xC1B, 0, 0, 0, 0, 0 },
    { 0xC16, 0, 0, 0, 0, 0 }, { 0xC15, 0, 0, 0, 0, 0 }, { 0xC13, 0, 0, 0, 0, 0 },
    { 0xC19, 0, 0, 0, 0, 0 }, { 0xC18, 0, 0, 0, 0, 0 }, { 0xC17, 0, 0, 0, 0, 0 },
    { 0xC06, 0, 0, 0, 0, 0 }, { 0xBA3, 0, 0, 0, 0, 0 }, { 0xBA1, -10, 0, 0, 0, 0 },
    { 0xBE8, 0, 0, 0, 0, 0 }, { 0xC11, 0, 0, 0, 0, 0 }, { 0xBA2, 0, 0, 0, 0, 1 },
    { 0xB89, 0, 0, 0, 0, 1 }, { 0xB8B, 0, 0, 0, 0, 1 }, { 0xBD9, 0, 0, 0, 0, 1 },
    { 0xC00, 0, 0, 0, 0, 1 }, { 0xB50, 0, 0, 115, 0, 0 }, { 0xB51, 0, 0, 115, 0, 0 },
    { 0xB52, 0, 0, 115, 0, 0 }, { 0xB53, 0, 0, 115, 0, 0 }, { 0xB8B, 0, 0, 0, 0, 0 },
    { 0xB54, 0, 0, 0, 0, 0 }, { 0xB55, 0, 0, 0, 0, 0 }, { 0xB56, 0, 0, 0, 0, 0 },
};

static void DrawNumber(const Bar* bar, s32 x, s32 y);
static s32 MeasureNumber(const Bar* bar);
static void DrawFraction(const Bar* bar, s32 x, s32 y);
static s32 MeasureFraction(const Bar* bar);
static void DrawHoneycombs(const Bar* bar, s32 x, s32 y);
static s32 MeasureHoneycombs(const Bar* bar);
static void DrawAirBubbles(const Bar* bar, s32 x, s32 y);
static s32 MeasureAirBubbles(const Bar* bar);
static void DrawCount(const Bar* bar, s32 x, s32 y);
static s32 MeasureCount(const Bar* bar);

/*
 * D_80800D54_scinfobar. Style 4 (sccustom's clock), 5 and 6 (sccustom_big) belong to minigames and 7 draws
 * chhoneyb's boss health: not ported, their bars open empty.
 */
static const CounterStyle kCounterStyles[STYLE_COUNT] = {
    { DrawNumber, MeasureNumber, 0.65f },
    { DrawFraction, MeasureFraction, 0.65f },
    { DrawHoneycombs, MeasureHoneycombs, 0.65f },
    { DrawAirBubbles, MeasureAirBubbles, 0.65f },
    { NULL, NULL, 0.9f },
    { NULL, NULL, 0.9f },
    { NULL, NULL, 0.9f },
    { NULL, MeasureHoneycombs, 0.65f },
    { DrawCount, MeasureCount, 0.65f },
};

static Display displays[DISPLAY_COUNT];
static s16 slotDisplayIds[SLOT_COUNT];
static Slot slots[SLOT_COUNT];
static BtHudDraw draws[MAX_DRAWS];
static uint32_t drawCount;
static BtHudAnchor drawAnchor;
static uint32_t frameCount;
static bool isHudReady;
static BarPart barParts[BAR_PART_COUNT];
static bool areBarPartsLoaded;
static bool hasHostHealth;
static s32 hostHealth;
static s32 hostMaxHealth;
static s32 lastHealth;
static s32 lastTransformation;

s32 func_800CEA84(s32 id);
s32 func_800CF6D0(void);
void func_800A1240(TransformationId transformation);

static void AddDraw(const BtHudDraw* draw)
{
    if (drawCount >= MAX_DRAWS) {
        LogMessage(BT_LOG_WARNING, "HUD: more than %d draws in a frame", MAX_DRAWS);
        return;
    }
    draws[drawCount] = *draw;
    draws[drawCount].anchor = drawAnchor;
    drawCount++;
}

/* draw_2D_Image: the sprite's canvas centred on (x, y); a negative scaleX mirrors it (fxdialog_4). */
static void DrawSprite(int32_t assetId, uint32_t frame, f32 x, f32 y, f32 scaleX, f32 scaleY, const u8 color[4])
{
    BtTexture texture;
    if (!bt_get_sprite(assetId, frame, &texture)) {
        return;
    }
    BtHudDraw draw = { 0 };
    draw.imageKind = BT_HUD_IMAGE_SPRITE;
    draw.assetId = assetId;
    draw.index = frame;
    draw.texelRect[0] = scaleX < 0.0f ? (f32)texture.width : 0.0f;
    draw.texelRect[2] = scaleX < 0.0f ? 0.0f : (f32)texture.width;
    draw.texelRect[3] = (f32)texture.height;
    draw.center[0] = x;
    draw.center[1] = y;
    draw.size[0] = texture.width * fabsf(scaleX);
    draw.size[1] = texture.height * scaleY;
    memcpy(draw.color, color, sizeof(draw.color));
    AddDraw(&draw);
}

/* graphics_drawChar at text scale 1: the ink centred on x, its texel cell centred on y. */
static void DrawCharacter(char character, s32 x, s32 y, const u8 color[4])
{
    BtTexture glyph;
    uint32_t inkWidth = 0;
    uint32_t cellHeight = 0;
    if (!bt_get_font_glyph(BT_FONT_TEXT, character, &glyph) ||
        !GetFontGlyphMetrics(BT_FONT_TEXT, character, &inkWidth, &cellHeight)) {
        return;
    }
    f32 top = y - cellHeight * 0.5f;
    BtHudDraw draw = { 0 };
    draw.imageKind = BT_HUD_IMAGE_GLYPH;
    draw.assetId = BT_FONT_TEXT;
    draw.index = (u8)character;
    draw.texelRect[2] = (f32)inkWidth;
    draw.texelRect[3] = (f32)glyph.height;
    draw.center[0] = (f32)x;
    draw.center[1] = top + glyph.height * 0.5f;
    draw.size[0] = (f32)inkWidth;
    draw.size[1] = (f32)glyph.height;
    memcpy(draw.color, color, sizeof(draw.color));
    AddDraw(&draw);
}

static bool IsMovingBarEdge(f32 modelX)
{
    return modelX >= BAR_REST_LENGTH;
}

/* Splits model 0x9F1 into its left cap, body and right cap by where each triangle lies. */
static void LoadBarParts(void)
{
    BtMeshTriangle triangles[BAR_MAX_TRIANGLES];
    BtMesh mesh = { 0 };
    mesh.capacity = BAR_MAX_TRIANGLES;
    mesh.triangles = triangles;
    areBarPartsLoaded = true;
    if (!bt_get_model_mesh(BAR_MODEL, &mesh)) {
        LogMessage(BT_LOG_WARNING, "HUD: the bar model 0x%X did not load", BAR_MODEL);
        return;
    }
    for (u32 part = 0; part < BAR_PART_COUNT; part++) {
        barParts[part].textureIndex = -1;
        barParts[part].left = INFINITY;
        barParts[part].right = -INFINITY;
        barParts[part].top = -INFINITY;
        barParts[part].bottom = INFINITY;
    }
    for (u32 index = 0; index < mesh.triangleCount; index++) {
        const BtMeshTriangle* triangle = &triangles[index];
        f32 centerX = (triangle->vertices[0].position[0] + triangle->vertices[1].position[0] +
                       triangle->vertices[2].position[0]) / 3.0f;
        BarPart* part = &barParts[centerX < 0.0f ? 0 : (centerX < BAR_REST_LENGTH ? 1 : 2)];
        BtTexture texture = { 1, 1, 0, NULL };
        bt_get_model_texture(BAR_MODEL, (u32)triangle->textureIndex, &texture);
        part->textureIndex = triangle->textureIndex;
        for (u32 corner = 0; corner < 3; corner++) {
            const BtMeshVertex* vertex = &triangle->vertices[corner];
            f32 u = vertex->uv[0] * texture.width;
            f32 v = vertex->uv[1] * texture.height;
            if (vertex->position[0] < part->left) {
                part->left = vertex->position[0];
                part->texelRect[0] = u;
            }
            if (vertex->position[0] > part->right) {
                part->right = vertex->position[0];
                part->texelRect[2] = u;
            }
            if (vertex->position[1] > part->top) {
                part->top = vertex->position[1];
                part->texelRect[1] = v;
            }
            if (vertex->position[1] < part->bottom) {
                part->bottom = vertex->position[1];
                part->texelRect[3] = v;
            }
            for (u32 channel = 0; channel < 4; channel++) {
                part->color[channel] = (u8)lroundf(vertex->color[channel] * 255.0f);
            }
        }
    }
}

/* fxdialog_3 via func_800DF944: model 0x9F1 turned side * 90 degrees, pixels = model units * scale. */
static void DrawBarBackground(s32 x, s32 y, f32 scale, f32 length, u8 side)
{
    if (!areBarPartsLoaded) {
        LoadBarParts();
    }
    f32 stretch = length / scale - BAR_REST_LENGTH;
    f32 clockwiseDegrees = (f32)((4 - side) % 4) * 90.0f;
    f32 radians = clockwiseDegrees * (PI_F / 180.0f);
    f32 cosine = cosf(radians);
    f32 sine = sinf(radians);
    for (u32 index = 0; index < BAR_PART_COUNT; index++) {
        const BarPart* part = &barParts[index];
        if (part->textureIndex < 0) {
            continue;
        }
        f32 left = part->left + (IsMovingBarEdge(part->left) ? stretch : 0.0f);
        f32 right = part->right + (IsMovingBarEdge(part->right) ? stretch : 0.0f);
        f32 alongX = (left + right) * 0.5f * scale;
        f32 alongY = -((part->top + part->bottom) * 0.5f - BAR_PIVOT_Y) * scale;
        BtHudDraw draw = { 0 };
        draw.imageKind = BT_HUD_IMAGE_MODEL_TEXTURE;
        draw.assetId = BAR_MODEL;
        draw.index = (u32)part->textureIndex;
        memcpy(draw.texelRect, part->texelRect, sizeof(draw.texelRect));
        draw.center[0] = x + alongX * cosine - alongY * sine;
        draw.center[1] = y + alongX * sine + alongY * cosine;
        draw.size[0] = (right - left) * scale;
        draw.size[1] = (part->top - part->bottom) * scale;
        draw.rotation = clockwiseDegrees;
        memcpy(draw.color, part->color, sizeof(draw.color));
        AddDraw(&draw);
    }
}

/* func_800E8C58 */
static u32 GetIconFrame(const IconAnimation* animation, int32_t assetId)
{
    u32 frames = bt_get_sprite_frame_count(assetId);
    if (animation == NULL || !animation->isAnimated || frames == 0) {
        return 0;
    }
    u32 frame = (u32)(animation->phase * frames);
    return frame >= frames ? frames - 1 : frame;
}

/* func_800E8DE4 */
static void AdvanceIconAnimation(IconAnimation* animation, f32 deltaSeconds)
{
    if (!animation->isAnimated) {
        return;
    }
    animation->phase += deltaSeconds / animation->period;
    animation->phase -= (f32)(s32)animation->phase;
}

/* func_80800608_scinfobar + fxdialog_4 */
static void DrawIcon(s16 icon, s32 x, s32 y, f32 barScale, s32 alpha, const IconAnimation* animation)
{
    if (icon <= 0 || icon >= ICON_COUNT) {
        return;
    }
    const HudIcon* entry = &kHudIcons[icon];
    f32 scale = entry->scale != 0 ? entry->scale / 256.0f : barScale;
    f32 scaleX = entry->isMirrored ? -scale : scale;
    u8 color[4] = { FULL_ALPHA, FULL_ALPHA, FULL_ALPHA, (u8)alpha };
    DrawSprite(entry->assetId, GetIconFrame(animation, entry->assetId), x + entry->offsetX * scaleX,
               y + entry->offsetY * scale, scaleX, scale, color);
}

/* scinfobar_entrypoint_11 */
static s32 GetBarLength(const Bar* bar)
{
    return (s32)(bar->openness * bar->width);
}

/* func_80800000_sccustom: the counter's text appears from under the icon as the bar opens. */
static void DrawBarText(const Bar* bar, s32 x, s32 y, const char* text, f32 spacing)
{
    s32 length = GetBarLength(bar);
    u8 color[4] = { FULL_ALPHA, FULL_ALPHA, FULL_ALPHA, FULL_ALPHA };
    switch (bar->tint) {
        case TINT_NONE:
            break;
        case TINT_DIMMED:
            color[0] = color[1] = color[2] = DIM_GREY;
            break;
        case TINT_PULSING: {
            s32 phase = (s32)((frameCount << 5) & 0x1FF);
            s32 level = phase >= 0x100 ? 0x200 - phase : phase;
            color[0] = color[1] = color[2] = (u8)((s32)(level * 0.5f) + 0x7F);
            break;
        }
        default:
            LogMessage(BT_LOG_WARNING, "HUD: unknown bar tint %d", bar->tint);
            break;
    }
    f32 start = 24.0f * bar->scale + 4.0f;
    if (length < start) {
        color[3] = (u8)((1.0f - (start - length) / start) * 255.0f);
    }
    s32 last = (s32)strlen(text) - 1;
    for (s32 index = last; index >= 0; index--) {
        f32 offset = fminf(start + spacing * index, (f32)length);
        char character = text[index];
        if (bar->side == SIDE_LEFTWARD) {
            offset = -offset;
            character = text[last - index];
        }
        DrawCharacter(character, (s32)(x + offset), y, color);
    }
}

/* func_808006C4_sccustom */
static s32 MeasureBarText(const Bar* bar, const char* text, f32 spacing, s32 minimumLength)
{
    s32 length = (s32)strlen(text);
    if (length < minimumLength) {
        length = minimumLength;
    }
    return (s32)(24.0f * bar->scale + 4.0f + spacing * (length - 1));
}

static void FormatNumber(const Bar* bar, char text[MAX_TEXT])
{
    snprintf(text, MAX_TEXT, "%d", bar->value);
}

/* sccustom_entrypoint_0 */
static void DrawNumber(const Bar* bar, s32 x, s32 y)
{
    char text[MAX_TEXT];
    FormatNumber(bar, text);
    DrawBarText(bar, x, y, text, 8.0f);
}

/* sccustom_entrypoint_3 */
static s32 MeasureNumber(const Bar* bar)
{
    char text[MAX_TEXT];
    FormatNumber(bar, text);
    return MeasureBarText(bar, text, 8.0f, 3);
}

static void FormatFraction(const Bar* bar, char text[MAX_TEXT])
{
    snprintf(text, MAX_TEXT, "%d/%d", bar->value, bar->max);
}

/* sccustom_entrypoint_2: a full set greys its count. */
static void DrawFraction(const Bar* bar, s32 x, s32 y)
{
    char text[MAX_TEXT];
    Bar shown = *bar;
    if (bar->value == bar->max) {
        shown.tint = TINT_DIMMED;
    }
    FormatFraction(bar, text);
    DrawBarText(&shown, x, y, text, 8.0f);
}

/* sccustom_entrypoint_5 */
static s32 MeasureFraction(const Bar* bar)
{
    char text[MAX_TEXT];
    FormatFraction(bar, text);
    return MeasureBarText(bar, text, 8.0f, 3);
}

/* sccustom_entrypoint_1: 999 (the infinite-ammo cheats) reads LOTS, spaced wider. */
static void DrawCount(const Bar* bar, s32 x, s32 y)
{
    if (bar->value == LOTS_VALUE) {
        DrawBarText(bar, x, y, "LOTS", 10.0f);
        return;
    }
    DrawNumber(bar, x, y);
}

/* sccustom_entrypoint_4 */
static s32 MeasureCount(const Bar* bar)
{
    if (bar->value == LOTS_VALUE) {
        return MeasureBarText(bar, "LOTS", 10.0f, 3);
    }
    return MeasureNumber(bar);
}

/* The row fades in over its first 40 units as the bar opens (sccustom_banjo). */
static s32 GetRowFade(const Bar* bar)
{
    s32 length = GetBarLength(bar);
    s32 fadeLength = (s32)(40.0f * bar->scale);
    if (length >= fadeLength) {
        return 0x100;
    }
    return (s32)((1.0f - (f32)(fadeLength - length) / fadeLength) * 256.0f);
}

static u8 GetHoneycombAlpha(const Bar* bar, s32 index)
{
    switch (bar->mode) {
        case HONEYCOMBS_ONE_LIT:
            return bar->value == index + 1 ? FULL_ALPHA : DIM_ALPHA;
        case HONEYCOMBS_ALL_DIM:
            return DIM_ALPHA;
        default:
            return index < bar->value ? FULL_ALPHA : DIM_ALPHA;
    }
}

/* sccustom_banjo_entrypoint_0: one honeycomb per point of max health, 20 units apart; lost ones stay dim. */
static void DrawHoneycombs(const Bar* bar, s32 x, s32 y)
{
    s32 length = GetBarLength(bar);
    s32 fade = GetRowFade(bar);
    s32 along = (bar->max - 1) * 20 + 40;
    for (s32 index = bar->max - 1; index >= 0; index--, along -= 20) {
        s32 offset = (s32)(along * bar->scale);
        if (offset > length) {
            offset = length;
        }
        u8 color[4] = { FULL_ALPHA, FULL_ALPHA, FULL_ALPHA, (u8)((GetHoneycombAlpha(bar, index) * fade) >> 8) };
        DrawSprite(HONEYCOMB_SPRITE, 0, (f32)(x + offset), (f32)y, bar->scale, bar->scale, color);
    }
}

/* sccustom_banjo_entrypoint_2 */
static s32 MeasureHoneycombs(const Bar* bar)
{
    return (s32)(((bar->max - 1) * 20 + 40) * bar->scale);
}

/* sccustom_banjo_entrypoint_1: the air gauge's own segments, a column of bubbles; the air left is tinted blue. */
static void DrawAirBubbles(const Bar* bar, s32 x, s32 y)
{
    s32 length = GetBarLength(bar);
    s32 fade = GetRowFade(bar);
    s32 litEnd = func_800CEA84(1) * 20 + 40;
    for (s32 along = (func_800CF6D0() - 1) * 20 + 40; along >= 40; along -= 20) {
        s32 offset = (s32)(along * bar->scale);
        if (offset > length) {
            offset = length;
        }
        bool isLit = along < litEnd;
        u8 shade = isLit ? DIM_GREY : FULL_ALPHA;
        u8 color[4] = { shade, shade, FULL_ALPHA, (u8)(((isLit ? FULL_ALPHA : DIM_ALPHA) * fade) >> 8) };
        DrawSprite(AIR_BUBBLE_SPRITE, 0, (f32)x, (f32)(y + offset), bar->scale, bar->scale, color);
    }
}

/* sccustom_banjo_entrypoint_3 */
static s32 MeasureAirBubbles(const Bar* bar)
{
    return (s32)(((func_800CF6D0() - 1) * 20 + 40) * bar->scale);
}

/* func_80800000_scinfobar */
static void StartIconAnimation(Bar* bar)
{
    IconAnimation* animation = &bar->animation;
    s16 speed = (bar->icon > 0 && bar->icon < ICON_COUNT) ? kHudIcons[bar->icon].animationSpeed : 0;
    animation->isAnimated = speed != 0;
    animation->phase = 0.0f;
    animation->period = speed / 256.0f;
}

/* scinfobar_entrypoint_3 */
static void SetBarStyle(Bar* bar, s16 style)
{
    if (bar->pendingState != 0) {
        bar->pendingStyle = style;
        return;
    }
    if (style < 0 || style >= STYLE_COUNT) {
        LogMessage(BT_LOG_WARNING, "HUD: unknown counter style %d", style);
        style = 0;
    }
    bar->style = style;
    bar->scale = kCounterStyles[style].scale;
}

/* scinfobar_entrypoint_8 */
static void SetBarValue(Bar* bar, s16 value)
{
    if (bar->pendingState != 0) {
        bar->pendingValue = value;
        return;
    }
    bar->value = value;
}

/* scinfobar_entrypoint_9 */
static void SetBarMax(Bar* bar, s16 max)
{
    if (bar->pendingState != 0) {
        bar->pendingMax = max;
        return;
    }
    bar->max = max;
}

/* scinfobar_entrypoint_10: every bar opens in width / 250 seconds. */
static void SetBarWidth(Bar* bar, s16 width)
{
    bar->width = width;
    bar->openSpeed = BAR_OPEN_PIXELS_PER_SECOND / width;
}

/* func_808000C4_scinfobar */
static void SwapBarIcon(Bar* bar)
{
    bar->icon = bar->nextIcon;
    bar->nextIcon = NO_ICON;
    bar->pendingState = 0;
    StartIconAnimation(bar);
    SetBarValue(bar, bar->pendingValue);
    SetBarMax(bar, bar->pendingMax);
    SetBarStyle(bar, bar->pendingStyle);
    bar->pendingValue = 0;
    bar->pendingMax = 0;
    bar->pendingStyle = 0;
}

/* func_80800144_scinfobar: an icon swap queued for a state lands when the bar leaves that state. */
static void SetBarState(Bar* bar, u8 state)
{
    if (state == bar->state) {
        return;
    }
    if (bar->pendingState != 0 && bar->state == bar->pendingState) {
        SwapBarIcon(bar);
    }
    bar->state = state;
    switch (state) {
        case BAR_OPENING: {
            MeasureCounter measure = kCounterStyles[bar->style].measure;
            if (measure != NULL) {
                SetBarWidth(bar, (s16)measure(bar));
            }
            break;
        }
        case BAR_OPEN:
            bar->openness = 1.0f;
            break;
        case BAR_CLOSED:
            bar->openness = 0.0f;
            break;
        case BAR_CLOSING:
            break;
        default:
            LogMessage(BT_LOG_WARNING, "HUD: unknown bar state 0x%X", state);
            break;
    }
}

/* scinfobar_entrypoint_0 */
static void CreateBar(Bar* bar, s16 icon, u8 side, s16 style)
{
    memset(bar, 0, sizeof(*bar));
    bar->state = BAR_CLOSED;
    bar->nextIcon = NO_ICON;
    bar->icon = icon;
    bar->side = side;
    SetBarStyle(bar, style);
    SetBarWidth(bar, DEFAULT_BAR_WIDTH);
    StartIconAnimation(bar);
}

/* scinfobar_entrypoint_2, without the per-frame tint reset (ClearBarTints does it after the draw). */
static void UpdateBar(Bar* bar, f32 deltaSeconds)
{
    switch (bar->state) {
        case BAR_OPENING:
            bar->openness += deltaSeconds * bar->openSpeed;
            if (bar->openness > 1.0f) {
                SetBarState(bar, BAR_OPEN);
            }
            break;
        case BAR_CLOSING:
            bar->openness -= deltaSeconds * bar->openSpeed;
            if (bar->openness < 0.0f) {
                SetBarState(bar, BAR_CLOSED);
            }
            break;
        default:
            break;
    }
    AdvanceIconAnimation(&bar->animation, deltaSeconds);
}

/* scinfobar_entrypoint_6 */
static void ShowBar(Bar* bar, bool isShown)
{
    if (isShown) {
        if (bar->state != BAR_OPEN) {
            SetBarState(bar, BAR_OPENING);
        }
        return;
    }
    if (bar->state != BAR_CLOSED) {
        SetBarState(bar, BAR_CLOSING);
    }
}

/* scinfobar_entrypoint_7: a new icon cross-fades in while the bar closes, or while it opens if closed. */
static bool ChangeBarIcon(Bar* bar, s16 icon)
{
    if (bar->pendingState != 0) {
        return false;
    }
    if (icon == bar->icon || icon == bar->nextIcon) {
        return true;
    }
    bar->nextIcon = icon;
    bar->pendingState = (bar->state == BAR_OPEN || bar->state == BAR_OPENING) ? BAR_CLOSING : BAR_OPENING;
    return true;
}

/* scinfobar_entrypoint_24 */
static void DrawBar(const Bar* bar, s32 x, s32 y)
{
    DrawBarBackground(x, y, bar->scale, bar->openness * bar->width, bar->side);
    DrawCounter draw = kCounterStyles[bar->style].draw;
    if (bar->state != BAR_CLOSED && draw != NULL) {
        draw(bar, x, y);
    }
    if (bar->pendingState != 0 && bar->state == bar->pendingState) {
        s32 alpha = (s32)(bar->openness * 255.0f);
        if (bar->pendingState == BAR_OPENING) {
            alpha = 0xFF - alpha;
        }
        DrawIcon(bar->icon, x, y, bar->scale, alpha, &bar->animation);
        DrawIcon(bar->nextIcon, x, y, bar->scale, 0xFF - alpha, NULL);
        return;
    }
    DrawIcon(bar->icon, x, y, bar->scale, FULL_ALPHA, &bar->animation);
}

static Slot* GetSlot(s32 index)
{
    if (index < 0 || index >= SLOT_COUNT) {
        LogMessage(BT_LOG_WARNING, "HUD: slot %d does not exist", index);
        return NULL;
    }
    return &slots[index];
}

static s32 SumSlideSteps(void)
{
    s32 total = 0;
    for (s32 step = 0; step < SLIDE_STEP_COUNT; step++) {
        total += kSlideSteps[step];
    }
    return total;
}

/* func_800FA010: every slot waits off its edge. */
static void ResetSlots(void)
{
    s32 slideDistance = SumSlideSteps();
    memset(slots, 0, sizeof(slots));
    for (s32 index = 0; index < SLOT_COUNT; index++) {
        const SlotPlace* place = &kSlotPlaces[index];
        Slot* slot = &slots[index];
        bool isVertical = place->slideDirection & 1;
        slot->stepX = isVertical ? 0 : (s8)(1 - place->slideDirection);
        slot->stepY = isVertical ? (s8)(place->slideDirection - 2) : 0;
        slot->x = (s16)(place->x - slot->stepX * slideDistance);
        slot->y = (s16)(place->y - slot->stepY * slideDistance);
    }
}

/* func_800FA130 */
static void SetSlotState(s32 index, u8 state)
{
    Slot* slot = &slots[index];
    if (state == slot->state) {
        return;
    }
    slot->state = state;
    switch (state) {
        case SLOT_SLIDING_IN:
            if (!slot->hasBar) {
                CreateBar(&slot->bar, slot->icon, kSlotPlaces[index].side, slot->style);
                slot->hasBar = true;
            }
            break;
        case SLOT_SHOWN:
            slot->x = kSlotPlaces[index].x;
            slot->y = kSlotPlaces[index].y;
            if (!slot->isHeldClosed) {
                ShowBar(&slot->bar, true);
            }
            break;
        case SLOT_SLIDING_OUT:
            ShowBar(&slot->bar, false);
            break;
        case SLOT_HIDDEN:
            slot->hasBar = false;
            break;
        default:
            LogMessage(BT_LOG_WARNING, "HUD: unknown slot state %d", state);
            break;
    }
}

/* func_800FA240 */
static void WantSlot(s32 index, bool isWanted)
{
    Slot* slot = &slots[index];
    slot->isWanted = isWanted;
    if (!isWanted) {
        if (slot->state != SLOT_HIDDEN) {
            SetSlotState(index, SLOT_SLIDING_OUT);
        }
        return;
    }
    if (slot->state != SLOT_SHOWN) {
        SetSlotState(index, SLOT_SLIDING_IN);
    }
}

static bool IsBarClosed(const Slot* slot)
{
    return slot->bar.state == BAR_CLOSED;
}

/* func_800FA874: the slot shows icon with its bar fully open. */
static bool IsSlotOpen(s32 index, s32 icon)
{
    const Slot* slot = &slots[index];
    return slot->hasBar && icon == slot->icon && slot->state == SLOT_SHOWN && slot->bar.state == BAR_OPEN;
}

/* func_800FA8E8: -1 when the slot shows something else, else whether it is out at all. */
static s32 GetSlotPresence(s32 index, s32 icon)
{
    const Slot* slot = &slots[index];
    if (!slot->hasBar || icon != slot->icon) {
        return -1;
    }
    return slot->state != SLOT_HIDDEN;
}

/* func_800FA2C0: shown slots hide once their seconds run out; slots slide a step per frame. */
static void UpdateSlots(f32 deltaSeconds)
{
    for (s32 index = 0; index < SLOT_COUNT; index++) {
        Slot* slot = &slots[index];
        if (!slot->isWanted || !IsSlotOpen(index, slot->icon) || slot->secondsLeft < 0.0f) {
            continue;
        }
        slot->secondsLeft -= deltaSeconds;
        if (slot->secondsLeft < 0.0f) {
            slot->secondsLeft = 0.0f;
            WantSlot(index, false);
        }
    }
    for (s32 index = 0; index < SLOT_COUNT; index++) {
        Slot* slot = &slots[index];
        if (slot->hasBar) {
            UpdateBar(&slot->bar, deltaSeconds);
        }
        switch (slot->state) {
            case SLOT_SLIDING_IN:
                if (slot->stepIndex < SLIDE_STEP_COUNT) {
                    s8 step = kSlideSteps[slot->stepIndex++];
                    slot->x += slot->stepX * step;
                    slot->y += slot->stepY * step;
                }
                if (slot->stepIndex >= SLIDE_STEP_COUNT) {
                    slot->stepIndex = SLIDE_STEP_COUNT;
                    SetSlotState(index, SLOT_SHOWN);
                }
                break;
            case SLOT_SHOWN:
                if (IsBarClosed(slot) && !slot->isHeldClosed) {
                    ShowBar(&slot->bar, true);
                }
                break;
            case SLOT_SLIDING_OUT:
                if (!IsBarClosed(slot)) {
                    break;
                }
                if (slot->stepIndex > 0) {
                    s8 step = kSlideSteps[--slot->stepIndex];
                    slot->x -= slot->stepX * step;
                    slot->y -= slot->stepY * step;
                }
                if (slot->stepIndex <= 0) {
                    slot->stepIndex = 0;
                    SetSlotState(index, SLOT_HIDDEN);
                }
                break;
            default:
                break;
        }
    }
}

/* func_800FA708: brings the slot out with icon and amount for two seconds; false while it cannot switch yet. */
static bool ShowInSlot(s32 amount, s32 index, s32 icon, s32 style)
{
    Slot* slot = &slots[index];
    if (icon != slot->icon || style != slot->style) {
        if (slot->hasBar && slot->bar.state == BAR_OPENING) {
            return false;
        }
        if (slot->hasBar && !ChangeBarIcon(&slot->bar, (s16)icon)) {
            return false;
        }
    }
    slot->isHeldClosed = false;
    slot->icon = (s8)icon;
    slot->style = (u8)style;
    WantSlot(index, true);
    slot->secondsLeft = SHOW_SECONDS;
    if (slot->bar.icon != icon && slot->bar.state == BAR_OPEN) {
        ShowBar(&slot->bar, false);
    }
    SetBarStyle(&slot->bar, (s16)style);
    SetBarValue(&slot->bar, (s16)amount);
    return true;
}

/* Where a host should pin the slot on a wider screen: the edge its bar grows from. */
static BtHudAnchor GetSlotAnchor(s32 index)
{
    const SlotPlace* place = &kSlotPlaces[index];
    if (place->side == SIDE_LEFTWARD) {
        return BT_HUD_ANCHOR_RIGHT;
    }
    if (place->x > BT_HUD_SCREEN_WIDTH / 3 && place->x < BT_HUD_SCREEN_WIDTH * 2 / 3) {
        return BT_HUD_ANCHOR_CENTER;
    }
    return place->x < BT_HUD_SCREEN_WIDTH / 2 ? BT_HUD_ANCHOR_LEFT : BT_HUD_ANCHOR_RIGHT;
}

/* func_800FA508: while the game is busy only the bottom row's timers stay. */
static void DrawSlots(bool isBusy)
{
    drawCount = 0;
    for (s32 index = 0; index < SLOT_COUNT; index++) {
        const Slot* slot = &slots[index];
        bool staysWhileBusy = index == BUSY_SLOT_A || index == BUSY_SLOT_B || index == BUSY_SLOT_C;
        if (!slot->hasBar || (isBusy && !staysWhileBusy)) {
            continue;
        }
        drawAnchor = GetSlotAnchor(index);
        DrawBar(&slot->bar, slot->x, slot->y);
    }
}

static void ClearBarTints(void)
{
    for (s32 index = 0; index < SLOT_COUNT; index++) {
        slots[index].bar.tint = TINT_NONE;
    }
}

static Display* GetDisplay(s32 id)
{
    if (!isHudReady) {
        bt_hud_reset();
    }
    if (id < FIRST_DISPLAY_ID || id >= FIRST_DISPLAY_ID + DISPLAY_COUNT) {
        LogMessage(BT_LOG_WARNING, "HUD: item display 0x%X does not exist", id);
        return NULL;
    }
    return &displays[id - FIRST_DISPLAY_ID];
}

static const DisplayInfo* GetDisplayInfo(s32 id)
{
    return &kDisplayInfos[id - FIRST_DISPLAY_ID];
}

/* func_800D21F0 */
static s32 FindSlotShowing(s32 id)
{
    const SlotGroup* group = &kSlotGroups[GetDisplayInfo(id)->group];
    for (u8 index = 0; index < group->count; index++) {
        if (slotDisplayIds[group->slots[index]] == id) {
            return group->slots[index];
        }
    }
    return -1;
}

/* func_800D225C */
static s32 FindFreeSlot(s32 id)
{
    const SlotGroup* group = &kSlotGroups[GetDisplayInfo(id)->group];
    for (u8 index = 0; index < group->count; index++) {
        if (slotDisplayIds[group->slots[index]] == NO_DISPLAY) {
            return group->slots[index];
        }
    }
    return -1;
}

/* func_800D22E0: the display's own slot, else a free one of its group, else the group's first. */
static bool ShowDisplay(Display* display, s32 id)
{
    s32 slot = FindSlotShowing(id);
    if (slot < 0) {
        slot = FindFreeSlot(id);
    }
    if (slot < 0) {
        slot = kSlotGroups[GetDisplayInfo(id)->group].slots[0];
    }
    if (!ShowInSlot((s32)display->shownValue, slot, display->icon, GetDisplayInfo(id)->style)) {
        return false;
    }
    if (slots[slot].hasBar) {
        SetBarMax(&slots[slot].bar, display->max);
    }
    slotDisplayIds[slot] = (s16)id;
    return true;
}

/* While the host owns health, the honeycomb meter shows the host's honeycombs whoever asks for it. */
static void ApplyHostHealth(s32 id, s32* value, s32* max)
{
    if (id != HEALTH_DISPLAY || !hasHostHealth) {
        return;
    }
    *value = hostHealth;
    *max = hostMaxHealth;
}

/* func_800D2498: shows the value at once. */
void func_800D2498(u32 id, u32 value, u32 max)
{
    Display* display = GetDisplay((s32)id);
    if (display == NULL) {
        return;
    }
    s32 shownValue = (s32)value;
    s32 shownMax = (s32)max;
    ApplyHostHealth((s32)id, &shownValue, &shownMax);
    display->value = (s16)shownValue;
    display->shownValue = (f32)shownValue;
    display->max = (s16)shownMax;
    ShowDisplay(display, (s32)id);
}

/* func_800D24E8: shows a changed value, which the counter then rolls to (func_800D2574). */
void func_800D24E8(s32 id, s32 value, s32 max)
{
    Display* display = GetDisplay(id);
    if (display == NULL) {
        return;
    }
    if (display->value < 0) {
        func_800D2498((u32)id, (u32)value, (u32)max);
        return;
    }
    ApplyHostHealth(id, &value, &max);
    display->max = (s16)max;
    display->value = (s16)value;
    if (!ShowDisplay(display, id)) {
        display->shownValue = display->value;
    }
}

/* func_800D2574: an open counter rolls a step a frame, 8 a second or faster for big rises. */
static void RollDisplays(f32 deltaSeconds)
{
    for (s32 index = 0; index < DISPLAY_COUNT; index++) {
        s32 id = FIRST_DISPLAY_ID + index;
        Display* display = &displays[index];
        s32 slot = FindSlotShowing(id);
        if (slot < 0) {
            continue;
        }
        if (GetSlotPresence(slot, display->icon) != 1) {
            slotDisplayIds[slot] = NO_DISPLAY;
            continue;
        }
        if (!IsSlotOpen(slot, display->icon) || display->value == (s32)display->shownValue) {
            continue;
        }
        f32 difference = display->value - display->shownValue;
        f32 rate = difference < 8.0f ? 8.0f : difference;
        f32 step = fminf(rate * deltaSeconds, 1.0f);
        display->shownValue += difference >= 0.0f ? step : -step;
        ShowDisplay(display, id);
    }
}

/* func_800D2748 */
void func_800D2748(s32 id, u8 icon)
{
    Display* display = GetDisplay(id);
    if (display != NULL) {
        display->icon = icon;
    }
}

/* func_800D2770: sets the value without showing it. */
void func_800D2770(s16 id, s32 value)
{
    Display* display = GetDisplay(id);
    if (display != NULL) {
        display->value = (s16)value;
        display->shownValue = (f32)value;
    }
}

/* func_800D27C8: the slot showing the display, or -1. */
s32 func_800D27C8(s32 id)
{
    return GetDisplay(id) != NULL ? FindSlotShowing(id) : -1;
}

/* func_800D27F4: the display is up with its bar open. */
s32 func_800D27F4(s32 id)
{
    Display* display = GetDisplay(id);
    if (display == NULL) {
        return 0;
    }
    s32 slot = FindSlotShowing(id);
    return slot >= 0 && IsSlotOpen(slot, display->icon);
}

/* func_800D284C */
void func_800D284C(u32 id)
{
    Display* display = GetDisplay((s32)id);
    if (display == NULL) {
        return;
    }
    s32 slot = FindSlotShowing((s32)id);
    if (slot >= 0 && slots[slot].hasBar && display->icon == slots[slot].icon) {
        WantSlot(slot, false);
    }
}

/* func_800FAA34: greys the slot's counter for this frame (the egg cycle dims the eggs not selected). */
void func_800FAA34(s32 index)
{
    Slot* slot = GetSlot(index);
    if (slot != NULL && slot->hasBar) {
        slot->bar.tint = TINT_DIMMED;
    }
}

/* func_800D2438 and func_800FA010, as a new map starts them. */
void bt_hud_reset(void)
{
    for (s32 index = 0; index < DISPLAY_COUNT; index++) {
        displays[index].value = -1;
        displays[index].max = 0;
        displays[index].shownValue = 0.0f;
        displays[index].icon = kDisplayInfos[index].icon;
    }
    for (s32 index = 0; index < SLOT_COUNT; index++) {
        slotDisplayIds[index] = NO_DISPLAY;
    }
    ResetSlots();
    drawCount = 0;
    lastHealth = -1;
    lastTransformation = -1;
    isHudReady = true;
}

/* func_800A1450's head icon: the meter's portrait follows the controlled character and transformation. */
static void UpdateHeadIcon(void)
{
    BtBanjo* banjo = bt_get_controlled_banjo();
    if (banjo == NULL || banjo->player == NULL) {
        return;
    }
    TransformationId transformation = player_getTransformation(banjo->player);
    if ((s32)transformation != lastTransformation) {
        lastTransformation = (s32)transformation;
        func_800A1240(transformation);
    }
}

/* player_affectCurrentHealth shows a change; func_800A1450 keeps the meter up below three honeycombs. */
static void UpdateHealthDisplay(const BtHudInput* input)
{
    hasHostHealth = true;
    hostHealth = input->health;
    hostMaxHealth = input->maxHealth;
    if (lastHealth < 0) {
        func_800D2770(HEALTH_DISPLAY, input->health);
        lastHealth = input->health;
        return;
    }
    bool isLow = input->health > 0 && input->health < LOW_HEALTH;
    if (input->health != lastHealth || input->hasHealthChanged || isLow) {
        func_800D24E8(HEALTH_DISPLAY, input->health, input->maxHealth);
    }
    lastHealth = input->health;
}

/* baeggcursor_entrypoint_1: the first-person egg cursor, after the counters as the player's draw runs later. */
static void DrawAimCursor(bool isBusy)
{
    BtBanjo* banjo = bt_get_controlled_banjo();
    if (isBusy || banjo == NULL || banjo->player == NULL || banjo->player->cursor == NULL) {
        return;
    }
    const BaCursor* cursor = banjo->player->cursor;
    if (cursor->unk8 == 0 || cursor->unkA == 0) {
        return;
    }
    u8 color[4] = { FULL_ALPHA, FULL_ALPHA, FULL_ALPHA, (u8)cursor->unk14 };
    drawAnchor = BT_HUD_ANCHOR_CENTER;
    DrawSprite(AIM_CURSOR_SPRITE, 0, cursor->unk0, cursor->unk4, cursor->unk18, cursor->unk18, color);
}

void bt_hud_step(const BtHudInput* input)
{
    if (input == NULL) {
        return;
    }
    if (!isHudReady) {
        bt_hud_reset();
    }
    frameCount++;
    UpdateHeadIcon();
    UpdateHealthDisplay(input);
    RollDisplays(input->deltaSeconds);
    UpdateSlots(input->deltaSeconds);
    DrawSlots(input->isBusy);
    DrawAimCursor(input->isBusy);
    ClearBarTints();
}

uint32_t bt_hud_get_draws(BtHudDraw* outDraws, uint32_t capacity)
{
    if (outDraws == NULL) {
        return drawCount;
    }
    uint32_t count = drawCount < capacity ? drawCount : capacity;
    memcpy(outDraws, draws, count * sizeof(BtHudDraw));
    return count;
}
