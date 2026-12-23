#include "mario_gauge.h"

#include <math.h>

#include "mario_painter.h"

#define PICTURE_SIZE 96
#define LEVELS 32
#define TALL 2.3f
#define FACE_TRIANGLES 2
#define FACE_MAX 8
#define PRISM_SIZE 40
#define PRISM_TOP 13
#define PLATE_TOP 11
#define NOZZLE_SIZE 20
#define GLASS_ALPHA 70

typedef struct Picture {
    _Alignas(16) uint8_t pixels[PICTURE_SIZE * PICTURE_SIZE * 4];
    bool isMade;
} Picture;

typedef enum PrismFace { FACE_AHEAD, FACE_LEFT, FACE_BEHIND, FACE_RIGHT, FACE_LEVEL } PrismFace;

// Seen by a corner, from a little above.
static const MarioPaintView kPrismView = { 0.785f, 0.42f };
static const MarioPaintView kPlateView = { 0.0f, 0.0f };

// A side of the prism from the bottom up to `height`, or its flat cut there.
static int32_t AddFace(MarioPaintTriangle* out, PrismFace face, float height, float width, Color_RGB8 color) {
    static const int8_t kSides[4][2][2] = {
        { { -1, 1 }, { 1, 1 } }, { { -1, -1 }, { -1, 1 } }, { { 1, -1 }, { -1, -1 } }, { { 1, 1 }, { 1, -1 } }
    };
    float corners[4][3];

    for (int32_t corner = 0; corner < 4; corner++) {
        const int8_t* side = (face == FACE_LEVEL) ? kSides[corner][0] : kSides[face][(corner == 1 || corner == 2)];

        corners[corner][0] = side[0] * width;
        corners[corner][1] = (face == FACE_LEVEL || corner >= 2) ? height : 0.0f;
        corners[corner][2] = side[1] * width;
    }
    for (int32_t triangle = 0; triangle < FACE_TRIANGLES; triangle++) {
        const int32_t order[3] = { 0, 1 + triangle, 2 + triangle };

        out[triangle] = (MarioPaintTriangle){ 0 };
        for (int32_t corner = 0; corner < 3; corner++) {
            for (int32_t axis = 0; axis < 3; axis++) {
                out[triangle].positions[corner][axis] = corners[order[corner]][axis];
            }
            out[triangle].shades[corner][0] = color.r;
            out[triangle].shades[corner][1] = color.g;
            out[triangle].shades[corner][2] = color.b;
        }
    }
    return FACE_TRIANGLES;
}

// The far walls, the floor and the water. The walls always bound the picture, so every level lines up.
static const void* GetInside(int32_t level) {
    static Picture sLevels[LEVELS + 1];
    Picture* picture = &sLevels[level];
    MarioPaintTriangle triangles[FACE_MAX * FACE_TRIANGLES];
    const float height = TALL * level / LEVELS;
    int32_t count = 0;

    if (picture->isMade) {
        return picture->pixels;
    }
    count += AddFace(&triangles[count], FACE_BEHIND, TALL, 1.0f, (Color_RGB8){ 96, 112, 160 });
    count += AddFace(&triangles[count], FACE_RIGHT, TALL, 1.0f, (Color_RGB8){ 122, 140, 188 });
    count += AddFace(&triangles[count], FACE_LEVEL, 0.0f, 1.0f, (Color_RGB8){ 70, 84, 130 });
    if (level > 0) {
        count += AddFace(&triangles[count], FACE_AHEAD, height, 0.98f, (Color_RGB8){ 40, 190, 245 });
        count += AddFace(&triangles[count], FACE_LEFT, height, 0.98f, (Color_RGB8){ 20, 150, 225 });
        count += AddFace(&triangles[count], FACE_LEVEL, height, 0.98f, (Color_RGB8){ 165, 240, 255 });
    }
    MarioPainter_Paint(triangles, count, kPrismView, PICTURE_SIZE, picture->pixels);
    picture->isMade = true;
    return picture->pixels;
}

static const void* GetGlass(void) {
    static Picture sGlass;
    MarioPaintTriangle triangles[FACE_MAX * FACE_TRIANGLES];
    int32_t count = 0;

    if (sGlass.isMade) {
        return sGlass.pixels;
    }
    count += AddFace(&triangles[count], FACE_AHEAD, TALL, 1.0f, (Color_RGB8){ 255, 255, 255 });
    count += AddFace(&triangles[count], FACE_LEFT, TALL, 1.0f, (Color_RGB8){ 190, 205, 235 });
    count += AddFace(&triangles[count], FACE_LEVEL, TALL, 1.0f, (Color_RGB8){ 235, 245, 255 });
    MarioPainter_Paint(triangles, count, kPrismView, PICTURE_SIZE, sGlass.pixels);
    sGlass.isMade = true;
    return sGlass.pixels;
}

// The dark blue blot behind it.
static const void* GetPlate(void) {
    static Picture sPlate;
    static MarioMesh sBlot = { .isGlowing = true };
    static MarioPaintTriangle sTriangles[400];

    if (!sPlate.isMade) {
        MarioMesh_AddBall(&sBlot, (Vec3f){ 0.0f, 0.0f, 0.0f }, (Vec3f){ 1.0f, 1.25f, 0.2f },
                          (Color_RGB8){ 30, 44, 190 }, 2);
        MarioPainter_Paint(sTriangles, MarioPainter_FromMesh(&sBlot, sTriangles, ARRAY_COUNT(sTriangles)), kPlateView,
                           PICTURE_SIZE, sPlate.pixels);
        sPlate.isMade = true;
    }
    return sPlate.pixels;
}

void MarioGauge_Draw(Gfx** gfx, int32_t left, int32_t top, MarioIcon nozzle, float water) {
    const Color_RGBA8 white = { 255, 255, 255, 255 };
    const int32_t level = CLAMP((int32_t)ceilf(water * LEVELS), 0, LEVELS);
    const MarioBox prism = { left + (MARIO_GAUGE_WIDTH - PRISM_SIZE) / 2, top + PRISM_TOP, PRISM_SIZE, PRISM_SIZE };
    const MarioBox plate = { left - 10, top + PLATE_TOP - 3, MARIO_GAUGE_WIDTH + 20, MARIO_GAUGE_WIDTH + 20 };
    const MarioLabel label = { "WATER",
                               left + (MARIO_GAUGE_WIDTH - MarioHud_GetTextWidth("WATER", 0.55f)) * 0.5f,
                               top + MARIO_GAUGE_HEIGHT - 9.0f,
                               0.55f,
                               { 130, 235, 255, 255 } };

    MarioHud_Picture(gfx, GetPlate(), PICTURE_SIZE, plate, (Color_RGBA8){ 255, 255, 255, 190 });
    MarioHud_Picture(gfx, GetInside(level), PICTURE_SIZE, prism, white);
    MarioHud_Picture(gfx, GetGlass(), PICTURE_SIZE, prism, (Color_RGBA8){ 255, 255, 255, GLASS_ALPHA });
    MarioHud_Icon(gfx, MarioIcons_Get(nozzle),
                  (MarioBox){ left + (MARIO_GAUGE_WIDTH - NOZZLE_SIZE) / 2, top, NOZZLE_SIZE, NOZZLE_SIZE }, white);
    MarioHud_Text(gfx, &label);
}
