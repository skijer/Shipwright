#include "mario_gear.h"

#include <math.h>

#include "mario_render.h"

#define FULL_TURN 6.28318531f
#define TANK_BOTTOM 9.5f
#define TANK_HEIGHT 11.0f
#define TANK_RADIUS 5.9f
#define TANK_STEPS 10
#define WATER_WIDTH 0.88f
#define WATER_FULL 0.85f
#define WATER_LEVELS 12
#define WATER_ALPHA 165
#define GLASS_ALPHA 80
#define PROPELLER_BLADES 3
#define CLOUD_LOBES 6
#define CLOUD_STEPS_PER_LOBE 4
#define CLOUD_SIDES (CLOUD_LOBES * CLOUD_STEPS_PER_LOBE)
#define CLOUD_RINGS 4
#define CLOUD_BOTTOM (-11.0f)

static const Color_RGB8 kYellow = { 255, 190, 0 };
static const Color_RGB8 kSilver = { 172, 178, 204 };
static const Color_RGB8 kBellInside = { 130, 134, 160 };
static const Color_RGB8 kBellThroat = { 40, 42, 58 };
static const Color_RGB8 kAccordion = { 62, 58, 222 };
static const Color_RGB8 kNeck = { 196, 198, 214 };
static const Color_RGB8 kPipe = { 70, 84, 214 };
static const Color_RGB8 kHandle = { 142, 62, 18 };
static const Color_RGB8 kSlot = { 38, 38, 52 };
static const Color_RGB8 kGlass = { 150, 190, 255 };
static const Color_RGB8 kWater = { 20, 120, 255 };
static const Color_RGB8 kWhite = { 255, 255, 255 };
static const Color_RGB8 kEye = { 20, 20, 30 };

static Vec3f At(float x, float y, float z) {
    return (Vec3f){ x, y, z };
}

static void ScaleRings(const MarioLatheRing* rings, int32_t count, float size, MarioLatheRing* out) {
    for (int32_t ring = 0; ring < count; ring++) {
        out[ring] = (MarioLatheRing){ rings[ring].along * size, rings[ring].radius * size };
    }
}

// A trumpet with a thick rolled lip: the water comes out of its wide end.
static void AddBell(MarioMesh* mesh, Vec3f base, Vec3f direction, float size) {
    static const MarioLatheRing kOutside[] = { { 0.0f, 1.5f }, { 1.6f, 1.4f }, { 3.4f, 2.0f }, { 5.0f, 3.4f },
                                               { 6.0f, 5.0f }, { 6.5f, 5.8f }, { 7.2f, 6.1f }, { 7.9f, 5.8f },
                                               { 8.1f, 5.2f }, { 7.7f, 4.6f } };
    static const MarioLatheRing kInside[] = { { 7.7f, 4.6f }, { 5.8f, 3.1f }, { 4.0f, 1.7f } };
    static const MarioLatheRing kThroat[] = { { 4.0f, 1.7f }, { 3.4f, 0.0f } };
    MarioLatheRing outside[ARRAY_COUNT(kOutside)];
    MarioLatheRing inside[ARRAY_COUNT(kInside)];
    MarioLatheRing throat[ARRAY_COUNT(kThroat)];

    ScaleRings(kOutside, ARRAY_COUNT(kOutside), size, outside);
    ScaleRings(kInside, ARRAY_COUNT(kInside), size, inside);
    ScaleRings(kThroat, ARRAY_COUNT(kThroat), size, throat);
    MarioMesh_AddLathe(mesh, base, direction, outside, ARRAY_COUNT(outside), kSilver);
    MarioMesh_AddLathe(mesh, base, direction, inside, ARRAY_COUNT(inside), kBellInside);
    MarioMesh_AddLathe(mesh, base, direction, throat, ARRAY_COUNT(throat), kBellThroat);
}

static void AddSpike(MarioMesh* mesh, Vec3f base, Vec3f direction, float length, float radius) {
    const MarioLatheRing rings[] = { { 0.0f, radius }, { length * 0.3f, radius * 0.55f }, { length, 0.0f } };

    MarioMesh_AddLathe(mesh, base, direction, rings, ARRAY_COUNT(rings), kSilver);
}

// The domed screw set in that side of a ball, with its cross cut in it.
static void AddScrew(MarioMesh* mesh, Vec3f center, float radius, float side) {
    const MarioLatheRing dome[] = { { radius * 0.70f, radius * 0.72f },
                                    { radius * 0.88f, radius * 0.66f },
                                    { radius * 1.02f, radius * 0.4f },
                                    { radius * 1.05f, 0.0f } };
    const float near = center.x + side * radius * 0.9f;
    const float far = center.x + side * radius * 1.08f;
    const float reach = radius * 0.4f;
    const float width = radius * 0.09f;

    MarioMesh_AddLathe(mesh, center, At(side, 0.0f, 0.0f), dome, ARRAY_COUNT(dome), kSilver);
    MarioMesh_AddBox(mesh, At(fminf(near, far), center.y - reach, center.z - width),
                     At(fmaxf(near, far), center.y + reach, center.z + width), kSlot);
    MarioMesh_AddBox(mesh, At(fminf(near, far), center.y - width, center.z - reach),
                     At(fmaxf(near, far), center.y + width, center.z + reach), kSlot);
}

static void AddHeadBall(MarioMesh* mesh, Vec3f center, float radius, int32_t detail) {
    MarioMesh_AddBall(mesh, center, At(radius, radius, radius), kYellow, detail);
}

static void AddHead(MarioMesh* mesh, Vec3f center, float radius) {
    AddHeadBall(mesh, center, radius, 2);
    AddScrew(mesh, center, radius, -1.0f);
    AddScrew(mesh, center, radius, 1.0f);
}

// A yellow cup open to the side around a silver ball, then the arm down to the grip Mario holds.
static void AddArm(MarioMesh* mesh, float side) {
    static const MarioLatheRing kCup[] = { { -2.8f, 0.0f }, { -2.4f, 1.9f }, { -0.9f, 3.0f }, { 0.8f, 3.1f },
                                           { 1.8f, 2.7f },  { 1.6f, 2.2f },  { 0.2f, 2.0f } };
    static const MarioLatheRing kGrip[] = { { 0.0f, 0.0f }, { 0.0f, 1.5f }, { 0.8f, 2.0f }, { 5.4f, 2.0f },
                                            { 6.6f, 2.5f }, { 8.2f, 2.6f }, { 9.6f, 1.8f }, { 10.2f, 0.0f } };
    const Vec3f cup = { side * 9.0f, 21.5f, MARIO_PUMP_BACK + 1.5f };
    const Vec3f elbow = { side * 10.8f, 17.5f, MARIO_PUMP_BACK + 3.5f };
    const Vec3f grip = { side * 10.2f, 14.5f, MARIO_PUMP_BACK + 6.5f };

    MarioMesh_AddTube(mesh, At(side * 1.5f, 23.0f, MARIO_PUMP_BACK), cup, 1.4f, 0.9f, kSilver);
    MarioMesh_AddLathe(mesh, cup, At(side, -0.15f, 0.2f), kCup, ARRAY_COUNT(kCup), kYellow);
    MarioMesh_AddBall(mesh, At(cup.x + side * 0.6f, cup.y, cup.z), At(2.1f, 2.1f, 2.1f), kSilver, 1);
    MarioMesh_AddTube(mesh, At(cup.x + side * 1.4f, cup.y - 0.6f, cup.z + 0.4f), elbow, 1.0f, 1.1f, kNeck);
    MarioMesh_AddTube(mesh, elbow, grip, 1.1f, 1.2f, kNeck);
    MarioMesh_AddLathe(mesh, grip, At(side * -0.05f, -0.30f, 0.95f), kGrip, ARRAY_COUNT(kGrip), kHandle);
}

static void AddBody(MarioMesh* mesh) {
    static const MarioLatheRing kFoot[] = {
        { -1.4f, 0.0f }, { -1.3f, 2.6f }, { -0.4f, 4.4f }, { 1.0f, 5.3f }, { 1.4f, 5.0f }
    };
    static const MarioLatheRing kFunnel[] = { { 0.0f, 1.8f }, { 0.4f, 2.5f }, { 3.4f, 3.2f }, { 3.8f, 2.4f } };
    static const MarioLatheRing kFolds[] = {
        { 0.0f, 2.4f }, { 1.0f, 4.0f }, { 2.0f, 2.6f }, { 3.0f, 4.0f }, { 4.0f, 2.6f }
    };
    static const MarioLatheRing kDome[] = {
        { 0.0f, 2.4f }, { 0.1f, 3.9f }, { 1.4f, 3.9f }, { 2.9f, 3.1f }, { 3.5f, 1.6f }
    };
    static const MarioLatheRing kLid[] = { { 0.0f, 3.2f }, { 0.5f, 3.5f }, { 1.0f, 2.9f }, { 1.1f, 1.0f } };
    const Vec3f up = { 0.0f, 1.0f, 0.0f };

    MarioMesh_AddLathe(mesh, At(0.0f, TANK_BOTTOM, MARIO_PUMP_BACK), up, kFoot, ARRAY_COUNT(kFoot), kYellow);
    MarioMesh_AddTube(mesh, At(0.0f, TANK_BOTTOM, MARIO_PUMP_BACK), At(0.0f, 21.5f, MARIO_PUMP_BACK), 0.9f, 0.9f,
                      kPipe);
    MarioMesh_AddLathe(mesh, At(0.0f, TANK_BOTTOM + TANK_HEIGHT - 0.4f, MARIO_PUMP_BACK), up, kLid, ARRAY_COUNT(kLid),
                       kNeck);
    MarioMesh_AddLathe(mesh, At(0.0f, 21.0f, MARIO_PUMP_BACK), up, kFunnel, ARRAY_COUNT(kFunnel), kYellow);
    MarioMesh_AddLathe(mesh, At(0.0f, 24.6f, MARIO_PUMP_BACK), up, kFolds, ARRAY_COUNT(kFolds), kAccordion);
    MarioMesh_AddLathe(mesh, At(0.0f, 28.4f, MARIO_PUMP_BACK), up, kDome, ARRAY_COUNT(kDome), kYellow);
    AddArm(mesh, -1.0f);
    AddArm(mesh, 1.0f);
}

// The white neck widens in a step below the head.
static void AddNeck(MarioMesh* mesh, float top) {
    const float length = top - 31.0f;
    const MarioLatheRing rings[] = {
        { 0.0f, 1.6f }, { length * 0.5f, 1.6f }, { length * 0.55f, 1.9f }, { length, 2.4f }
    };

    MarioMesh_AddLathe(mesh, At(0.0f, 31.0f, MARIO_PUMP_BACK), At(0.0f, 1.0f, 0.0f), rings, ARRAY_COUNT(rings), kNeck);
}

static void AddSquirtHead(MarioMesh* mesh) {
    const Vec3f center = { 0.0f, MARIO_SQUIRT_HEAD_HEIGHT, MARIO_PUMP_BACK };

    AddHead(mesh, center, 4.8f);
    AddBell(mesh, At(0.0f, MARIO_SQUIRT_HEAD_HEIGHT + 0.6f, MARIO_PUMP_BACK + 4.0f), At(0.0f, 0.14f, 0.99f), 1.12f);
    AddSpike(mesh, At(0.0f, MARIO_SQUIRT_HEAD_HEIGHT, MARIO_PUMP_BACK - 4.4f), At(0.0f, 0.0f, -1.0f), 4.6f, 1.7f);
}

static void AddHoverHead(MarioMesh* mesh) {
    AddNeck(mesh, 36.5f);
    AddHeadBall(mesh, At(0.0f, 37.0f, MARIO_PUMP_BACK), 2.4f, 1);
    for (int32_t side = -1; side <= 1; side += 2) {
        const Vec3f center = { side * 11.5f, 39.5f, MARIO_PUMP_BACK };

        MarioMesh_AddTube(mesh, At(0.0f, 37.0f, MARIO_PUMP_BACK), center, 1.4f, 1.0f, kSilver);
        AddHeadBall(mesh, center, 3.7f, 1);
        AddScrew(mesh, center, 3.7f, (float)side);
        AddBell(mesh, At(center.x, center.y - 2.8f, center.z), At(side * 0.10f, -1.0f, 0.0f), 0.8f);
    }
}

static void AddRocketHead(MarioMesh* mesh) {
    const Vec3f center = { 0.0f, MARIO_SQUIRT_HEAD_HEIGHT - 1.0f, MARIO_PUMP_BACK - 5.0f };

    MarioMesh_AddTube(mesh, At(0.0f, 30.5f, MARIO_PUMP_BACK), center, 1.8f, 2.2f, kNeck);
    AddHead(mesh, center, 5.6f);
    AddSpike(mesh, At(center.x, center.y + 4.9f, center.z), At(0.0f, 1.0f, 0.0f), 7.5f, 2.6f);
    for (int32_t fin = 0; fin < 3; fin++) {
        const float angle = (fin + 0.5f) * FULL_TURN / 3.0f;
        const float x = sinf(angle);
        const float z = cosf(angle);

        AddSpike(mesh, At(x * 4.2f, center.y - 2.0f, center.z + z * 4.2f), At(x * 0.5f, -0.86f, z * 0.5f), 7.0f, 2.0f);
    }
    AddBell(mesh, At(center.x, center.y - 4.6f, center.z), At(0.0f, -1.0f, 0.0f), 0.92f);
}

// The propeller itself turns, so it is apart.
static void AddTurboHead(MarioMesh* mesh) {
    static const MarioLatheRing kRing[] = { { 0.0f, 5.2f }, { 0.4f, 6.4f }, { 1.6f, 6.9f }, { 2.8f, 6.4f },
                                            { 3.0f, 5.6f }, { 1.4f, 5.0f }, { 0.0f, 5.2f } };
    static const MarioLatheRing kShaft[] = { { 0.0f, 3.4f }, { 1.6f, 2.0f }, { 5.0f, 1.8f }, { 5.4f, 0.0f } };
    const Vec3f back = { 0.0f, 0.0f, -1.0f };

    AddNeck(mesh, MARIO_PROPELLER_HEIGHT - 3.5f);
    AddHead(mesh, At(0.0f, MARIO_PROPELLER_HEIGHT, MARIO_PUMP_BACK), 4.8f);
    MarioMesh_AddLathe(mesh, At(0.0f, MARIO_PROPELLER_HEIGHT, MARIO_PUMP_BACK - 3.6f), back, kShaft,
                       ARRAY_COUNT(kShaft), kSilver);
    MarioMesh_AddLathe(mesh, At(0.0f, MARIO_PROPELLER_HEIGHT, MARIO_PUMP_BACK - 5.2f), back, kRing, ARRAY_COUNT(kRing),
                       kSilver);
    for (int32_t spoke = 0; spoke < 3; spoke++) {
        const float angle = spoke * FULL_TURN / 3.0f;

        MarioMesh_AddTube(mesh, At(0.0f, MARIO_PROPELLER_HEIGHT, MARIO_PUMP_BACK - 6.2f),
                          At(sinf(angle) * 5.4f, MARIO_PROPELLER_HEIGHT + cosf(angle) * 5.4f, MARIO_PUMP_BACK - 6.4f),
                          0.7f, 0.7f, kSilver);
    }
}

MarioMesh* MarioGear_GetPumpBody(void) {
    static MarioMesh sBody = { .isPolished = true };

    if (sBody.count == 0) {
        AddBody(&sBody);
    }
    return &sBody;
}

MarioMesh* MarioGear_GetNozzle(MarioNozzle nozzle) {
    static MarioMesh sNozzles[MARIO_NOZZLE_COUNT];
    static void (*const kAdders[MARIO_NOZZLE_COUNT])(MarioMesh*) = {
        [MARIO_NOZZLE_SQUIRT] = AddSquirtHead,
        [MARIO_NOZZLE_HOVER] = AddHoverHead,
        [MARIO_NOZZLE_ROCKET] = AddRocketHead,
        [MARIO_NOZZLE_TURBO] = AddTurboHead,
    };
    MarioMesh* mesh = &sNozzles[nozzle];

    if (mesh->count == 0 && kAdders[nozzle] != NULL) {
        mesh->isPolished = true;
        kAdders[nozzle](mesh);
    }
    return mesh;
}

MarioMesh* MarioGear_GetPropeller(void) {
    static const MarioLatheRing kHub[] = { { -1.0f, 1.6f }, { 1.0f, 1.7f }, { 2.0f, 1.2f }, { 2.4f, 0.0f } };
    static const MarioLatheRing kLeaf[] = { { 1.0f, 0.7f }, { 3.0f, 1.5f }, { 6.0f, 1.9f }, { 7.8f, 1.6f } };
    static const MarioLatheRing kTip[] = { { 7.8f, 1.6f }, { 8.8f, 1.0f }, { 9.4f, 0.0f } };
    static MarioMesh sPropeller = { .isPolished = true };

    if (sPropeller.count > 0) {
        return &sPropeller;
    }
    MarioMesh_AddLathe(&sPropeller, At(0.0f, 0.0f, 0.0f), At(0.0f, 0.0f, -1.0f), kHub, ARRAY_COUNT(kHub), kSilver);
    for (int32_t blade = 0; blade < PROPELLER_BLADES; blade++) {
        const float angle = blade * FULL_TURN / PROPELLER_BLADES;
        const Vec3f out = { sinf(angle), cosf(angle), 0.0f };

        MarioMesh_AddLathe(&sPropeller, At(0.0f, 0.0f, 0.0f), out, kLeaf, ARRAY_COUNT(kLeaf), kSilver);
        MarioMesh_AddLathe(&sPropeller, At(0.0f, 0.0f, 0.0f), out, kTip, ARRAY_COUNT(kTip), kYellow);
    }
    return &sPropeller;
}

// The tank is a globe cut flat at both ends, `share` of the way up.
static MarioLatheRing GetTankRing(float share, float width) {
    const float bulge = share * 1.7f - 0.85f;

    return (MarioLatheRing){ TANK_HEIGHT * share, TANK_RADIUS * width * sqrtf(1.0f - bulge * bulge) };
}

static void AddTank(MarioMesh* mesh, float height, float width, Color_RGB8 color) {
    MarioLatheRing rings[TANK_STEPS + 1];

    for (int32_t ring = 0; ring <= TANK_STEPS; ring++) {
        rings[ring] = GetTankRing(height * ring / TANK_STEPS, width);
    }
    MarioMesh_AddLathe(mesh, At(0.0f, TANK_BOTTOM, MARIO_PUMP_BACK), At(0.0f, 1.0f, 0.0f), rings, ARRAY_COUNT(rings),
                       color);
}

MarioMesh* MarioGear_GetTankGlass(void) {
    static MarioMesh sGlass = { .isPolished = true, .isOneSided = true };

    if (sGlass.count == 0) {
        AddTank(&sGlass, 1.0f, 1.0f, kGlass);
    }
    return &sGlass;
}

// One mesh per level, since the globe narrows towards its ends; NULL when empty.
MarioMesh* MarioGear_GetTankWater(float water) {
    static MarioMesh sLevels[WATER_LEVELS + 1];
    const int32_t level = CLAMP((int32_t)ceilf(water * WATER_LEVELS), 0, WATER_LEVELS);
    const float height = WATER_FULL * level / WATER_LEVELS;
    MarioMesh* mesh = &sLevels[level];

    if (level == 0) {
        return NULL;
    }
    if (mesh->count == 0) {
        const MarioLatheRing edge = GetTankRing(height, WATER_WIDTH);
        const MarioLatheRing surface[] = { edge, { edge.along, 0.0f } };

        mesh->isGlowing = true;
        mesh->isOneSided = true;
        AddTank(mesh, height, WATER_WIDTH, kWater);
        MarioMesh_AddLathe(mesh, At(0.0f, TANK_BOTTOM, MARIO_PUMP_BACK), At(0.0f, 1.0f, 0.0f), surface,
                           ARRAY_COUNT(surface), kGlass);
    }
    return mesh;
}

MarioMesh* MarioGear_GetSquirtNeck(void) {
    static MarioMesh sNeck = { .isPolished = true };

    if (sNeck.count == 0) {
        AddNeck(&sNeck, MARIO_SQUIRT_HEAD_HEIGHT - 3.0f);
    }
    return &sNeck;
}

static void DrawPart(PlayState* play, MarioMesh* mesh, const uint8_t* tint, uint8_t alpha) {
    if (tint == NULL) {
        MarioRender_DrawLitMesh(play, mesh, alpha);
    } else {
        MarioMesh_Draw(play, mesh, tint, alpha);
    }
}

static void DrawNozzle(PlayState* play, const MarioPumpLook* look, const uint8_t* tint) {
    if (look->nozzle != MARIO_NOZZLE_SQUIRT) {
        DrawPart(play, MarioGear_GetNozzle(look->nozzle), tint, 255);
        return;
    }
    DrawPart(play, MarioGear_GetSquirtNeck(), tint, 255);
    Matrix_Push();
    Matrix_Translate(0.0f, MARIO_SQUIRT_HEAD_HEIGHT, MARIO_PUMP_BACK, MTXMODE_APPLY);
    MARIO_ROTATE_X_BINANG(look->headPitch);
    Matrix_Translate(0.0f, -MARIO_SQUIRT_HEAD_HEIGHT, -MARIO_PUMP_BACK, MTXMODE_APPLY);
    DrawPart(play, MarioGear_GetNozzle(look->nozzle), tint, 255);
    Matrix_Pop();
}

void MarioGear_DrawPump(PlayState* play, const MarioPumpLook* look, const uint8_t* tint) {
    MarioMesh* level = MarioGear_GetTankWater(look->water);

    DrawPart(play, MarioGear_GetPumpBody(), tint, 255);
    DrawNozzle(play, look, tint);
    if (look->nozzle == MARIO_NOZZLE_TURBO) {
        Matrix_Push();
        Matrix_Translate(0.0f, MARIO_PROPELLER_HEIGHT, MARIO_PROPELLER_BACK, MTXMODE_APPLY);
        MARIO_ROTATE_Z_BINANG(look->propellerSpin);
        DrawPart(play, MarioGear_GetPropeller(), tint, 255);
        Matrix_Pop();
    }
    if (level != NULL) {
        DrawPart(play, level, tint, WATER_ALPHA);
    }
    DrawPart(play, MarioGear_GetTankGlass(), tint, GLASS_ALPHA);
}

// Puffs around a nearly flat top: a circle whose rim swells once per lobe, no two lobes alike.
static MarioCorner GetCloudCorner(int32_t ring, int32_t side) {
    static const float kReach[CLOUD_RINGS] = { 0.5f, 0.84f, 1.0f, 0.62f };
    static const float kHeight[CLOUD_RINGS] = { -1.0f, -1.5f, -6.0f, -10.0f };
    static const float kPuff[CLOUD_RINGS] = { 1.5f, 5.0f, 1.5f, 0.0f };
    static const float kLobeSize[CLOUD_LOBES] = { 1.0f, 0.6f, 1.2f, 0.75f, 1.1f, 0.5f };
    static const uint8_t kCrest[CLOUD_RINGS] = { 255, 255, 236, 200 };
    static const uint8_t kCrease[CLOUD_RINGS] = { 244, 212, 190, 176 };
    const int32_t step = side % CLOUD_SIDES;
    const float inLobe = (float)(step % CLOUD_STEPS_PER_LOBE) / CLOUD_STEPS_PER_LOBE;
    const float swell = sinf(inLobe * FULL_TURN * 0.5f);
    const float size = kLobeSize[step / CLOUD_STEPS_PER_LOBE];
    const float angle = step * FULL_TURN / CLOUD_SIDES;
    const float radius = (23.5f + swell * 7.5f * size) * kReach[ring];
    const uint8_t shade = (uint8_t)(kCrease[ring] + (kCrest[ring] - kCrease[ring]) * swell);

    return (MarioCorner){ { sinf(angle) * radius, kHeight[ring] + kPuff[ring] * swell * size, cosf(angle) * radius },
                          { 0.0f, 1.0f, 0.0f },
                          { shade, (uint8_t)MIN(shade + 5, 255), (uint8_t)MIN(shade + 20, 255) } };
}

static Vec3f GetFaceNormal(const MarioCorner* corners) {
    const Vec3f* a = &corners[0].position;
    const Vec3f* b = &corners[1].position;
    const Vec3f* c = &corners[2].position;
    const Vec3f u = { b->x - a->x, b->y - a->y, b->z - a->z };
    const Vec3f v = { c->x - a->x, c->y - a->y, c->z - a->z };

    return (Vec3f){ u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x };
}

// Soft light: every corner leans outwards from the cloud's heart instead of following its face.
static void AddCloudFace(MarioMesh* mesh, MarioCorner a, MarioCorner b, MarioCorner c) {
    MarioCorner corners[3] = { a, b, c };
    const Vec3f facing = GetFaceNormal(corners);
    const Vec3f middle = { a.position.x + b.position.x + c.position.x,
                           a.position.y + b.position.y + c.position.y - 3.0f * CLOUD_BOTTOM * 0.5f,
                           a.position.z + b.position.z + c.position.z };

    if (facing.x * middle.x + facing.y * middle.y + facing.z * middle.z < 0.0f) {
        corners[1] = c;
        corners[2] = b;
    }
    for (int32_t index = 0; index < 3; index++) {
        const Vec3f* position = &corners[index].position;
        const Vec3f out = { position->x * 0.5f, position->y - CLOUD_BOTTOM * 0.7f, position->z * 0.5f };
        const float length = fmaxf(sqrtf(SQ(out.x) + SQ(out.y) + SQ(out.z)), 0.001f);

        corners[index].normal = (Vec3f){ out.x / length, out.y / length, out.z / length };
    }
    MarioMesh_AddTriangle(mesh, corners);
}

MarioMesh* MarioGear_GetCloud(void) {
    static MarioMesh sCloud = { .isGlowing = true, .isOneSided = true };
    const MarioCorner top = { { 0.0f, 1.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, kWhite };
    const MarioCorner bottom = { { 0.0f, CLOUD_BOTTOM, 0.0f }, { 0.0f, -1.0f, 0.0f }, { 190, 190, 204 } };

    if (sCloud.count > 0) {
        return &sCloud;
    }
    for (int32_t side = 0; side < CLOUD_SIDES; side++) {
        AddCloudFace(&sCloud, top, GetCloudCorner(0, side), GetCloudCorner(0, side + 1));
        for (int32_t ring = 0; ring + 1 < CLOUD_RINGS; ring++) {
            AddCloudFace(&sCloud, GetCloudCorner(ring, side), GetCloudCorner(ring + 1, side),
                         GetCloudCorner(ring + 1, side + 1));
            AddCloudFace(&sCloud, GetCloudCorner(ring, side), GetCloudCorner(ring + 1, side + 1),
                         GetCloudCorner(ring, side + 1));
        }
        AddCloudFace(&sCloud, bottom, GetCloudCorner(CLOUD_RINGS - 1, side), GetCloudCorner(CLOUD_RINGS - 1, side + 1));
    }
    return &sCloud;
}

MarioMesh* MarioGear_GetBall(void) {
    static MarioMesh sBall = { .isFaceted = true };

    if (sBall.count == 0) {
        MarioMesh_AddBall(&sBall, At(0.0f, 0.0f, 0.0f), At(1.0f, 1.0f, 1.0f), kWhite, 1);
    }
    return &sBall;
}

MarioMesh* MarioGear_GetSmoothBall(void) {
    static MarioMesh sBall;

    if (sBall.count == 0) {
        MarioMesh_AddBall(&sBall, At(0.0f, 0.0f, 0.0f), At(1.0f, 1.0f, 1.0f), kWhite, 1);
    }
    return &sBall;
}

MarioMesh* MarioGear_GetCoin(void) {
    static const MarioLatheRing kRings[] = { { -0.12f, 0.0f }, { -0.12f, 0.72f }, { -0.2f, 0.8f },  { -0.16f, 1.0f },
                                             { 0.16f, 1.0f },  { 0.2f, 0.8f },    { 0.12f, 0.72f }, { 0.12f, 0.0f } };
    static MarioMesh sCoin;

    if (sCoin.count == 0) {
        MarioMesh_AddLathe(&sCoin, At(0.0f, 0.0f, 0.0f), At(0.0f, 0.0f, 1.0f), kRings, ARRAY_COUNT(kRings), kWhite);
    }
    return &sCoin;
}

MarioMesh* MarioGear_GetGoldFlower(void) {
    static const MarioLatheRing kHead[] = { { -3.0f, 0.0f }, { -2.4f, 8.0f }, { 0.0f, 12.0f }, { 2.6f, 10.4f },
                                            { 2.2f, 7.6f },  { 3.4f, 6.4f },  { 4.2f, 0.0f } };
    static MarioMesh sFlower;

    if (sFlower.count == 0) {
        MarioMesh_AddTube(&sFlower, At(0.0f, -20.0f, -1.0f), At(0.0f, -6.0f, -1.0f), 1.5f, 1.5f, kWhite);
        MarioMesh_AddBall(&sFlower, At(-6.5f, -14.0f, -1.0f), At(6.0f, 2.6f, 2.0f), kWhite, 1);
        MarioMesh_AddBall(&sFlower, At(6.5f, -14.0f, -1.0f), At(6.0f, 2.6f, 2.0f), kWhite, 1);
        MarioMesh_AddLathe(&sFlower, At(0.0f, 4.0f, 0.0f), At(0.0f, 0.0f, 1.0f), kHead, ARRAY_COUNT(kHead), kWhite);
    }
    return &sFlower;
}

MarioMesh* MarioGear_GetFlowerEyes(void) {
    static MarioMesh sEyes;

    if (sEyes.count == 0) {
        MarioMesh_AddBall(&sEyes, At(-2.6f, 4.4f, 4.0f), At(1.1f, 2.8f, 0.9f), kEye, 0);
        MarioMesh_AddBall(&sEyes, At(2.6f, 4.4f, 4.0f), At(1.1f, 2.8f, 0.9f), kEye, 0);
    }
    return &sEyes;
}

MarioMesh* MarioGear_GetCloudFlower(void) {
    static const Color_RGB8 kHeart = { 255, 235, 150 };
    static const Color_RGB8 kLeaf = { 70, 190, 80 };
    static MarioMesh sFlower;

    if (sFlower.count == 0) {
        MarioMesh_AddTube(&sFlower, At(0.0f, -20.0f, -1.0f), At(0.0f, -4.0f, -1.0f), 1.4f, 1.4f, kLeaf);
        MarioMesh_AddBall(&sFlower, At(-6.0f, -14.0f, -1.0f), At(6.0f, 2.4f, 2.0f), kLeaf, 1);
        MarioMesh_AddBall(&sFlower, At(6.0f, -14.0f, -1.0f), At(6.0f, 2.4f, 2.0f), kLeaf, 1);
        for (int32_t side = -1; side <= 1; side += 2) {
            MarioMesh_AddBall(&sFlower, At(side * 9.0f, 3.0f, 0.0f), At(8.0f, 8.0f, 4.0f), kWhite, 1);
            MarioMesh_AddBall(&sFlower, At(0.0f, 3.0f + side * 9.0f, 0.0f), At(8.0f, 8.0f, 4.0f), kWhite, 1);
            MarioMesh_AddBall(&sFlower, At(side * 2.4f, 4.0f, 6.5f), At(1.0f, 2.2f, 0.8f), kEye, 0);
        }
        MarioMesh_AddBall(&sFlower, At(0.0f, 3.0f, 2.0f), At(6.5f, 6.5f, 5.0f), kHeart, 2);
    }
    return &sFlower;
}

MarioMesh* MarioGear_GetStar(void) {
    static const Color_RGB8 kStar = { 255, 220, 40 };
    static const Color_RGB8 kEye = { 25, 20, 15 };
    static MarioMesh sStar;

    if (sStar.count == 0) {
        MarioMesh_AddStar(&sStar, At(0.0f, 0.0f, 0.0f), 20.0f, 7.0f, kStar);
        MarioMesh_AddBall(&sStar, At(-3.4f, 2.0f, 6.4f), At(1.3f, 3.4f, 1.0f), kEye, 1);
        MarioMesh_AddBall(&sStar, At(3.4f, 2.0f, 6.4f), At(1.3f, 3.4f, 1.0f), kEye, 1);
    }
    return &sStar;
}

MarioMesh* MarioGear_GetLinkFace(void) {
    static const Color_RGB8 kSkin = { 250, 200, 150 };
    static const Color_RGB8 kHair = { 236, 184, 52 };
    static const Color_RGB8 kCap = { 46, 160, 52 };
    static const Color_RGB8 kIris = { 40, 90, 200 };
    static const MarioLatheRing kEar[] = { { 0.0f, 2.6f }, { 9.0f, 0.0f } };
    static const MarioLatheRing kCapRings[] = { { -1.0f, 10.8f }, { 1.5f, 11.4f }, { 6.0f, 10.0f },
                                                { 12.0f, 6.6f },  { 19.0f, 3.2f }, { 25.0f, 0.0f } };
    static MarioMesh sFace;

    if (sFace.count > 0) {
        return &sFace;
    }
    MarioMesh_AddBall(&sFace, At(0.0f, 0.0f, 0.0f), At(10.0f, 10.5f, 9.5f), kSkin, 2);
    MarioMesh_AddLathe(&sFace, At(0.0f, 4.0f, -1.0f), At(0.42f, 0.86f, -0.25f), kCapRings, ARRAY_COUNT(kCapRings),
                       kCap);
    for (int32_t side = -1; side <= 1; side += 2) {
        MarioMesh_AddLathe(&sFace, At(side * 9.0f, 0.5f, 0.0f), At(side * 0.92f, 0.36f, 0.0f), kEar, ARRAY_COUNT(kEar),
                           kSkin);
        MarioMesh_AddBall(&sFace, At(side * 5.6f, 5.6f, 6.4f), At(5.0f, 3.0f, 3.4f), kHair, 1);
        MarioMesh_AddBall(&sFace, At(side * 9.2f, -1.0f, 3.4f), At(1.8f, 6.0f, 2.6f), kHair, 1);
        MarioMesh_AddBall(&sFace, At(side * 3.9f, -0.4f, 8.6f), At(2.2f, 2.9f, 1.0f), kWhite, 1);
        MarioMesh_AddBall(&sFace, At(side * 3.6f, -0.6f, 9.5f), At(1.2f, 2.1f, 0.6f), kIris, 1);
    }
    return &sFace;
}

MarioMesh* MarioGear_GetCapEyes(void) {
    static const Color_RGB8 kPupil = { 20, 25, 40 };
    static MarioMesh sEyes;

    if (sEyes.count == 0) {
        for (int32_t side = -1; side <= 1; side += 2) {
            MarioMesh_AddBall(&sEyes, At(side * 34.0f, 82.0f, 128.0f), At(27.0f, 38.0f, 14.0f), kWhite, 1);
            MarioMesh_AddBall(&sEyes, At(side * 30.0f, 82.0f, 139.0f), At(11.0f, 21.0f, 8.0f), kPupil, 1);
        }
    }
    return &sEyes;
}
