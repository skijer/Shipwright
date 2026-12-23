#include "mario_render.h"

#include <math.h>
#include <stdbool.h>
#include <string.h>

#include "libsm64/libsm64.h"
#include "mario_config.h"
#include "mario_world.h"

#define ATLAS_TILE_COUNT (SM64_TEXTURE_WIDTH / 64)
#define WING_TILE_FIRST 9
#define WING_TILE_LAST 10
#define METAL_TEXTURE_WIDTH 64
#define METAL_TEXTURE_HEIGHT 32
#define VERTICES_PER_BATCH 30
#define VANISH_ALPHA 100
#define OPAQUE_ALPHA 255
#define TEXEL_FRACTION_BITS 32.0f
#define WING_VERTICES_MIN 2
// Above the red of his shoes and hair, which stay as they are.
#define CLOTH_RED_MIN 180
#define CLOTH_RED_DOMINANCE 3
#define OVERALLS_BLUE_MIN 0.9f
#define OVERALLS_REST_MAX 0.1f
// Vertex positions are whole numbers: this many per SM64 unit keeps the rounding far below a pixel.
#define VERTEX_STEPS_PER_SM64_UNIT 64.0f
#define SCENE_LIGHT_MAX 7
#define POLISHED_SHINE 70.0f
// Cycle 2's TEXEL0 is tile 1: it gets the atlas too, so the decal's alpha can be read there.
#define DECAL_ALPHA_TILE 1
#define ATLAS_TILE_LINE ((SM64_TEXTURE_WIDTH * G_IM_SIZ_32b_TILE_BYTES + 7) >> 3)
// SM64 lights each Mario material with half its colour as ambient and its full colour from one light.
#define SM64_AMBIENT 127.5f
#define SM64_DIFFUSE 255.0f
// The mean of a light's facing over every direction, and what SM64's light then leaves on a white surface.
#define MEAN_FACING 0.25f
#define SM64_MEAN_LIGHT ((SM64_AMBIENT + SM64_DIFFUSE * MEAN_FACING) / 255.0f)

// The metal's dark and bright ends once gilded.
static const uint8_t kGoldDark[3] = { 118, 62, 2 };
static const uint8_t kGoldBright[3] = { 255, 214, 74 };
static const uint8_t kGoldPaint[3] = { 255, 200, 50 };

_Static_assert(sizeof(((Vtx_t*)0)->ob[0]) >= 4, "Mario's vertex steps need 32-bit vertex positions");

typedef struct MarioLights {
    float ambient[3];
    float direction[SCENE_LIGHT_MAX][3];
    float color[SCENE_LIGHT_MAX][3];
    int32_t count;
} MarioLights;

// SM64's own light and the room's, blended by Ship Shading; `decalTint` lights the eyes, logo and buttons.
typedef struct MarioLighting {
    MarioLights sm64;
    MarioLights scene;
    float sceneWeight;
    uint8_t decalTint[3];
    float viewRight[3];
    float viewUp[3];
} MarioLighting;

typedef struct MarioPass {
    Gfx** displayList;
    const struct SM64MarioGeometryBuffers* geometry;
    const float* root;
    const MarioLighting* lighting;
    const MarioSuit* suit;
    bool isMetal;
    bool isWingSplit;
    bool isWingOnly;
} MarioPass;

typedef struct MarioDraw {
    const struct SM64MarioGeometryBuffers* geometry;
    const float* root;
    Vec3f position;
    Mtx* modelView;
    uint32_t marioFlags;
    bool isSceneLit;
    const MarioSuit* suit;
} MarioDraw;

static const uint8_t* sAtlas;

void MarioRender_SetTextureAtlas(const uint8_t* atlas) {
    sAtlas = atlas;
}

// UV (1, 1) is the untextured body's sentinel corner, where the atlas is transparent.
static bool IsUntexturedUv(const float* uv) {
    return uv[0] >= 0.999f && uv[1] >= 0.999f;
}

// Any textured UV in tiles 9 and 10 is a wing.
static bool IsWingUv(const float* uv) {
    const int32_t tile = (int32_t)(uv[0] * ATLAS_TILE_COUNT);

    return !IsUntexturedUv(uv) && tile >= WING_TILE_FIRST && tile <= WING_TILE_LAST;
}

static bool IsWingTriangle(const float* uv, uint32_t triangle) {
    int32_t wingVertices = 0;

    for (uint32_t corner = 0; corner < 3; corner++) {
        wingVertices += IsWingUv(&uv[(triangle * 3 + corner) * 2]);
    }
    return wingVertices >= WING_VERTICES_MIN;
}

static s16 ToTexelCoordinate(float facing, int32_t size) {
    const float share = fminf(fmaxf((facing + 1.0f) * 0.5f, 0.0f), 1.0f);

    return (s16)(share * (size - 1) * TEXEL_FRACTION_BITS);
}

// The metal cap is SM64's sphere map: the normal as the camera sees it picks the place in tile 0.
static void MapChrome(const float* right, const float* up, const float* normal, s16* outTexel) {
    outTexel[0] =
        ToTexelCoordinate(normal[0] * right[0] + normal[1] * right[1] + normal[2] * right[2], METAL_TEXTURE_WIDTH);
    outTexel[1] = ToTexelCoordinate(normal[0] * up[0] + normal[1] * up[1] + normal[2] * up[2], METAL_TEXTURE_HEIGHT);
}

// The cap and shirt are SM64's pure red material.
static bool IsClothRed(const float* material) {
    return material[0] * 255.0f > CLOTH_RED_MIN && material[1] * CLOTH_RED_DOMINANCE < material[0] &&
           material[2] * CLOTH_RED_DOMINANCE < material[0];
}

static bool IsOverallsBlue(const float* material) {
    return material[2] > OVERALLS_BLUE_MIN && material[0] < OVERALLS_REST_MAX && material[1] < OVERALLS_REST_MAX;
}

static const Color_RGB8* PickCloth(const MarioSuit* suit, const float* material) {
    if (IsOverallsBlue(material)) {
        return &suit->overalls;
    }
    if (!IsClothRed(material)) {
        return NULL;
    }
    return (material[2] >= SM64_CAP_RED_MARK * 0.5f) ? &suit->cap : &suit->shirt;
}

// libsm64 gives each vertex its material's colour unlit, 0 to 1.
static void GetMaterialColor(const float* bakedColor, const MarioSuit* suit, float* outColor) {
    const Color_RGB8* cloth = (suit != NULL) ? PickCloth(suit, bakedColor) : NULL;

    if (cloth == NULL) {
        memcpy(outColor, bakedColor, 3 * sizeof(float));
        return;
    }
    outColor[0] = cloth->r / 255.0f;
    outColor[1] = cloth->g / 255.0f;
    outColor[2] = cloth->b / 255.0f;
}

static void AddLight(MarioLights* lights, const float* direction, const float* color) {
    const float length = sqrtf(direction[0] * direction[0] + direction[1] * direction[1] + direction[2] * direction[2]);

    if (lights->count == SCENE_LIGHT_MAX || length <= 0.0f) {
        return;
    }
    for (int32_t axis = 0; axis < 3; axis++) {
        lights->direction[lights->count][axis] = direction[axis] / length;
        lights->color[lights->count][axis] = color[axis];
    }
    lights->count++;
}

// Lights_BindPoint: a fire within its radius lights the actor from its direction, fading with distance.
static void AddPointLight(MarioLights* lights, const LightPoint* point, Vec3f position) {
    const float toLight[3] = { point->x - position.x, point->y - position.y, point->z - position.z };
    const float distanceSquared = toLight[0] * toLight[0] + toLight[1] * toLight[1] + toLight[2] * toLight[2];
    const float radius = point->radius;

    if (distanceSquared >= radius * radius) {
        return;
    }

    const float reach = sqrtf(distanceSquared) / radius;
    const float falloff = 1.0f - reach * reach;
    const float color[3] = { point->color[0] * falloff, point->color[1] * falloff, point->color[2] * falloff };

    AddLight(lights, toLight, color);
}

// Lights_BindAll for an actor at `position`, as Actor_Draw binds Link's lights.
static void GatherSceneLights(PlayState* play, Vec3f position, MarioLights* lights) {
    *lights = (MarioLights){ 0 };
    for (int32_t channel = 0; channel < 3; channel++) {
        lights->ambient[channel] = play->lightCtx.ambientColor[channel];
    }
    for (LightNode* node = play->lightCtx.listHead; node != NULL; node = node->next) {
        const LightInfo* info = node->info;

        if (info->type == LIGHT_DIRECTIONAL) {
            const float direction[3] = { info->params.dir.x, info->params.dir.y, info->params.dir.z };
            const float color[3] = { info->params.dir.color[0], info->params.dir.color[1], info->params.dir.color[2] };

            AddLight(lights, direction, color);
        } else {
            AddPointLight(lights, &info->params.point, position);
        }
    }
}

// SM64 lights Mario from the viewer's upper right, in view space.
static void GatherSm64Light(MarioLighting* lighting) {
    const float* right = lighting->viewRight;
    const float* up = lighting->viewUp;
    const float toViewer[3] = { right[1] * up[2] - right[2] * up[1], right[2] * up[0] - right[0] * up[2],
                                right[0] * up[1] - right[1] * up[0] };
    const float direction[3] = { right[0] + up[0] + toViewer[0], right[1] + up[1] + toViewer[1],
                                 right[2] + up[2] + toViewer[2] };
    const float color[3] = { SM64_DIFFUSE, SM64_DIFFUSE, SM64_DIFFUSE };

    lighting->sm64 = (MarioLights){ { SM64_AMBIENT, SM64_AMBIENT, SM64_AMBIENT } };
    AddLight(&lighting->sm64, direction, color);
}

// The F3DEX2 light sum, before the RSP's clamp.
static void SumLights(const MarioLights* lights, const float* normal, float* outLight) {
    memcpy(outLight, lights->ambient, 3 * sizeof(float));
    for (int32_t index = 0; index < lights->count; index++) {
        const float* direction = lights->direction[index];
        const float facing = normal[0] * direction[0] + normal[1] * direction[1] + normal[2] * direction[2];

        if (facing <= 0.0f) {
            continue;
        }
        for (int32_t channel = 0; channel < 3; channel++) {
            outLight[channel] += lights->color[index][channel] * facing;
        }
    }
}

// SM64 clamps its material-coloured light sum; the room's clamped light multiplies the material, as on Link.
// A full weight skips the other light's sum: it is most of Mario's draw time.
static void ShadeVertex(const MarioLighting* lighting, const float* normal, const float* material, uint8_t* outShade) {
    const float weight = lighting->sceneWeight;
    float own[3] = { 0.0f, 0.0f, 0.0f };
    float room[3] = { 0.0f, 0.0f, 0.0f };

    if (weight < 1.0f) {
        SumLights(&lighting->sm64, normal, own);
    }
    if (weight > 0.0f) {
        SumLights(&lighting->scene, normal, room);
    }
    for (int32_t channel = 0; channel < 3; channel++) {
        const float ownShade = fminf(material[channel] * own[channel], 255.0f);
        const float roomShade = material[channel] * fminf(room[channel], 255.0f);

        outShade[channel] = (uint8_t)(ownShade + (roomShade - ownShade) * weight);
    }
}

// SM64 draws its decals and its chrome unlit; in the room they take the average light falling on them.
static void SetDecalTint(const struct SM64MarioGeometryBuffers* geometry, MarioLighting* lighting) {
    float total[3] = { 0.0f, 0.0f, 0.0f };
    uint32_t decalVertices = 0;

    for (uint32_t vertex = 0; vertex < geometry->numTrianglesUsed * 3u; vertex++) {
        float scene[3];

        if (IsUntexturedUv(&geometry->uv[vertex * 2])) {
            continue;
        }
        SumLights(&lighting->scene, &geometry->normal[vertex * 3], scene);
        for (int32_t channel = 0; channel < 3; channel++) {
            total[channel] += fminf(scene[channel], 255.0f);
        }
        decalVertices++;
    }
    for (int32_t channel = 0; channel < 3; channel++) {
        const float room = decalVertices > 0 ? total[channel] / decalVertices : 255.0f;

        lighting->decalTint[channel] = (uint8_t)(255.0f + (room - 255.0f) * lighting->sceneWeight);
    }
}

// A get-item figure has no camera: its model axes stand in for the view.
static void GatherView(PlayState* play, bool hasCamera, float* outRight, float* outUp) {
    const float worldRight[3] = { 1.0f, 0.0f, 0.0f };
    const float worldUp[3] = { 0.0f, 1.0f, 0.0f };

    memcpy(outRight, worldRight, sizeof(worldRight));
    memcpy(outUp, worldUp, sizeof(worldUp));
    if (!hasCamera) {
        return;
    }

    const Camera* camera = GET_ACTIVE_CAM(play);
    float forward[3] = { camera->at.x - camera->eye.x, camera->at.y - camera->eye.y, camera->at.z - camera->eye.z };
    const float length = sqrtf(forward[0] * forward[0] + forward[1] * forward[1] + forward[2] * forward[2]);
    const float flat = sqrtf(forward[0] * forward[0] + forward[2] * forward[2]);

    if (length <= 0.0f || flat <= 0.0f) {
        return;
    }
    for (int32_t axis = 0; axis < 3; axis++) {
        forward[axis] /= length;
    }
    outRight[0] = -forward[2] * length / flat;
    outRight[1] = 0.0f;
    outRight[2] = forward[0] * length / flat;
    outUp[0] = outRight[1] * forward[2] - outRight[2] * forward[1];
    outUp[1] = outRight[2] * forward[0] - outRight[0] * forward[2];
    outUp[2] = outRight[0] * forward[1] - outRight[1] * forward[0];
}

static float GetSceneWeight(void) {
    return fminf(fmaxf(MarioConfig_GetShipShading(), 0.0f), 1.0f);
}

void MarioRender_GetPropTint(PlayState* play, Vec3f position, uint8_t* outTint) {
    const float weight = GetSceneWeight();
    MarioLights scene;

    GatherSceneLights(play, position, &scene);
    for (int32_t channel = 0; channel < 3; channel++) {
        float light = scene.ambient[channel];

        for (int32_t index = 0; index < scene.count; index++) {
            light += scene.color[index][channel] * MEAN_FACING;
        }
        outTint[channel] = (uint8_t)(255.0f + (fminf(light / SM64_MEAN_LIGHT, 255.0f) - 255.0f) * weight);
    }
}

// Ship Shading blends SM64's own light (0) into the room's (1).
static void GatherLighting(PlayState* play, const MarioDraw* draw, MarioLighting* lighting) {
    GatherView(play, draw->isSceneLit, lighting->viewRight, lighting->viewUp);
    lighting->sceneWeight = draw->isSceneLit ? GetSceneWeight() : 0.0f;
    GatherSm64Light(lighting);
    if (lighting->sceneWeight > 0.0f) {
        GatherSceneLights(play, draw->position, &lighting->scene);
    } else {
        lighting->scene = lighting->sm64;
    }
    SetDecalTint(draw->geometry, lighting);
}

static int32_t RoundToStep(float sm64Units) {
    const float steps = sm64Units * VERTEX_STEPS_PER_SM64_UNIT;

    return (int32_t)(steps + (steps < 0.0f ? -0.5f : 0.5f));
}

static void WriteVertex(Vtx* vertex, const MarioPass* pass, uint32_t at) {
    const float* position = &pass->geometry->position[at * 3];
    const float* normal = &pass->geometry->normal[at * 3];
    const float* uv = &pass->geometry->uv[at * 2];

    for (int32_t axis = 0; axis < 3; axis++) {
        vertex->v.ob[axis] = RoundToStep(position[axis] - pass->root[axis]);
    }
    vertex->v.flag = 0;
    vertex->v.tc[0] = (s16)(uv[0] * SM64_TEXTURE_WIDTH * TEXEL_FRACTION_BITS);
    vertex->v.tc[1] = (s16)(uv[1] * SM64_TEXTURE_HEIGHT * TEXEL_FRACTION_BITS);
    if (pass->isMetal) {
        MapChrome(pass->lighting->viewRight, pass->lighting->viewUp, normal, vertex->v.tc);
    } else {
        float material[3];

        GetMaterialColor(&pass->geometry->color[at * 3], pass->suit, material);
        ShadeVertex(pass->lighting, normal, material, vertex->v.cn);
    }
    vertex->v.cn[3] = OPAQUE_ALPHA;
}

static void FlushBatch(Gfx** displayList, Vtx* vertices, uint32_t count) {
    gSPVertex((*displayList)++, (uintptr_t)vertices, count, 0);
    for (uint32_t first = 0; first < count; first += 3) {
        gSP1Triangle((*displayList)++, first, first + 1, first + 2, 0);
    }
}

static void EmitTriangles(PlayState* play, const MarioPass* pass) {
    Vtx* batch = MARIO_ALLOC_GFX(play->state.gfxCtx, VERTICES_PER_BATCH * sizeof(Vtx));
    uint32_t count = 0;

    for (uint32_t triangle = 0; triangle < pass->geometry->numTrianglesUsed; triangle++) {
        if (pass->isWingSplit && IsWingTriangle(pass->geometry->uv, triangle) != pass->isWingOnly) {
            continue;
        }
        for (uint32_t corner = 0; corner < 3; corner++) {
            WriteVertex(&batch[count++], pass, triangle * 3 + corner);
        }
        if (count == VERTICES_PER_BATCH) {
            FlushBatch(pass->displayList, batch, count);
            batch = MARIO_ALLOC_GFX(play->state.gfxCtx, VERTICES_PER_BATCH * sizeof(Vtx));
            count = 0;
        }
    }
    if (count > 0) {
        FlushBatch(pass->displayList, batch, count);
    }
}

// Cycle 1 tints the decal texel; cycle 2 lays it over the shaded material by its alpha, as SM64's combiner does.
// LUS reads COMBINED_ALPHA in cycle 2 as noise, hence the second atlas tile.
static void SetCombiner(Gfx** displayList, bool isMetal, bool isTranslucent, bool isWingOnly) {
    if (isMetal) {
        gDPSetCombineLERP((*displayList)++, TEXEL0, 0, ENVIRONMENT, 0, 0, 0, 0, PRIMITIVE, 0, 0, 0, COMBINED, 0, 0, 0,
                          COMBINED);
    } else if (isWingOnly) {
        gDPSetCombineLERP((*displayList)++, TEXEL0, 0, ENVIRONMENT, 0, 0, 0, 0, TEXEL0, COMBINED, SHADE, TEXEL0_ALPHA,
                          SHADE, 0, 0, 0, COMBINED);
    } else if (isTranslucent) {
        gDPSetCombineLERP((*displayList)++, TEXEL0, 0, ENVIRONMENT, 0, 0, 0, 0, TEXEL0, COMBINED, SHADE, TEXEL0_ALPHA,
                          SHADE, 0, 0, 0, PRIMITIVE);
    } else {
        gDPSetCombineLERP((*displayList)++, TEXEL0, 0, ENVIRONMENT, 0, 0, 0, 0, TEXEL0, COMBINED, SHADE, TEXEL0_ALPHA,
                          SHADE, 0, 0, 0, 1);
    }
}

// SM64's metal is grey: its brightness runs from dark to bright gold.
static void SetGoldCombiner(Gfx** displayList, const uint8_t* tint, uint8_t alpha) {
    uint8_t dark[3];
    uint8_t bright[3];

    // Gold shines: it takes only half of the room's dimness.
    for (int32_t channel = 0; channel < 3; channel++) {
        const int32_t light = (tint[channel] + 255) / 2;

        dark[channel] = (uint8_t)(kGoldDark[channel] * light / 255);
        bright[channel] = (uint8_t)(kGoldBright[channel] * light / 255);
    }
    gDPSetPrimColor((*displayList)++, 0, 0, bright[0], bright[1], bright[2], alpha);
    gDPSetEnvColor((*displayList)++, dark[0], dark[1], dark[2], 255);
    gDPSetCombineLERP((*displayList)++, PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT, 0, 0, 0, PRIMITIVE, 0, 0, 0,
                      COMBINED, 0, 0, 0, COMBINED);
}

static void LoadAtlas(Gfx** displayList) {
    gSPTexture((*displayList)++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON);
    gDPSetTexturePersp((*displayList)++, G_TP_PERSP);
    gDPSetTextureFilter((*displayList)++, G_TF_BILERP);
    gDPSetTextureLUT((*displayList)++, G_TT_NONE);
    gDPSetTileCustom((*displayList)++, G_IM_FMT_RGBA, G_IM_SIZ_32b, SM64_TEXTURE_WIDTH, SM64_TEXTURE_HEIGHT, 0,
                     G_TX_CLAMP, G_TX_CLAMP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
    gDPSetTile((*displayList)++, G_IM_FMT_RGBA, G_IM_SIZ_32b, ATLAS_TILE_LINE, 0, DECAL_ALPHA_TILE, 0, G_TX_CLAMP,
               G_TX_NOMASK, G_TX_NOLOD, G_TX_CLAMP, G_TX_NOMASK, G_TX_NOLOD);
    gDPSetTileSize((*displayList)++, DECAL_ALPHA_TILE, 0, 0, (SM64_TEXTURE_WIDTH - 1) << G_TEXTURE_IMAGE_FRAC,
                   (SM64_TEXTURE_HEIGHT - 1) << G_TEXTURE_IMAGE_FRAC);
    gDPSetTextureImage((*displayList)++, G_IM_FMT_RGBA, G_IM_SIZ_32b, SM64_TEXTURE_WIDTH, sAtlas);
    gDPLoadSync((*displayList)++);
    gDPLoadTile((*displayList)++, G_TX_LOADTILE, 0, 0, (SM64_TEXTURE_WIDTH - 1) << 2, (SM64_TEXTURE_HEIGHT - 1) << 2);
}

// Fog is the room's, as on Link; a get-item figure can be drawn where no room fog is set, so it has none.
static void SetupMaterial(Gfx** displayList, const MarioDraw* draw, const MarioPass* pass, bool isTranslucent) {
    const uint32_t fogMode = draw->isSceneLit ? G_RM_FOG_SHADE_A : G_RM_PASS;

    gDPPipeSync((*displayList)++);
    gDPSetCycleType((*displayList)++, G_CYC_2CYCLE);
    if (isTranslucent) {
        gDPSetRenderMode((*displayList)++, fogMode, G_RM_AA_ZB_XLU_SURF2);
    } else {
        gDPSetRenderMode((*displayList)++, fogMode, G_RM_AA_ZB_OPA_SURF2);
    }
    gDPSetAlphaCompare((*displayList)++, G_AC_NONE);
    gSPClearGeometryMode((*displayList)++, G_LIGHTING | G_CULL_BOTH | G_FOG | G_TEXTURE_GEN);
    gSPSetGeometryMode((*displayList)++, G_ZBUFFER | G_SHADE | G_SHADING_SMOOTH | (draw->isSceneLit ? G_FOG : 0));
    gSPMatrix((*displayList)++, draw->modelView, G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    LoadAtlas(displayList);
    gDPSetPrimColor((*displayList)++, 0, 0, 255, 255, 255, isTranslucent ? VANISH_ALPHA : OPAQUE_ALPHA);
    gDPSetEnvColor((*displayList)++, pass->lighting->decalTint[0], pass->lighting->decalTint[1],
                   pass->lighting->decalTint[2], 255);
    if ((draw->marioFlags & MARIO_LOOK_GOLD) != 0) {
        SetGoldCombiner(displayList, pass->lighting->decalTint, isTranslucent ? VANISH_ALPHA : OPAQUE_ALPHA);
    } else {
        SetCombiner(displayList, pass->isMetal, isTranslucent, false);
    }
}

// The wings are cut out of their texture's alpha.
static void SetupWingCutout(Gfx** displayList, bool isFogged) {
    gDPPipeSync((*displayList)++);
    gDPSetRenderMode((*displayList)++, isFogged ? G_RM_FOG_SHADE_A : G_RM_PASS, G_RM_AA_ZB_TEX_EDGE2);
    gDPSetAlphaCompare((*displayList)++, G_AC_THRESHOLD);
    gDPSetBlendColor((*displayList)++, 0, 0, 0, 128);
    SetCombiner(displayList, false, false, true);
}

static void DrawTriangles(PlayState* play, const MarioDraw* draw) {
    MarioLighting lighting;

    if (draw->geometry->numTrianglesUsed == 0 || sAtlas == NULL) {
        return;
    }

    const bool isTranslucent = (draw->marioFlags & SM64_MARIO_VANISH_CAP) != 0;
    const bool isMetal = (draw->marioFlags & (SM64_MARIO_METAL_CAP | MARIO_LOOK_GOLD)) != 0;

    GatherLighting(play, draw, &lighting);

    OPEN_DISPS(play->state.gfxCtx);

    MarioPass pass = { isTranslucent ? &POLY_XLU_DISP : &POLY_OPA_DISP,
                       draw->geometry,
                       draw->root,
                       &lighting,
                       draw->suit,
                       isMetal,
                       !isTranslucent && !isMetal && (draw->marioFlags & SM64_MARIO_WING_CAP) != 0,
                       false };

    SetupMaterial(pass.displayList, draw, &pass, isTranslucent);
    EmitTriangles(play, &pass);
    if (pass.isWingSplit) {
        pass.isWingOnly = true;
        SetupWingCutout(pass.displayList, draw->isSceneLit);
        EmitTriangles(play, &pass);
    }

    CLOSE_DISPS(play->state.gfxCtx);
}

// One matrix per draw, made on the matrix stack: frame interpolation moves it between game frames.
// `position` is NULL to stay at the current matrix.
static Mtx* MakeModelView(PlayState* play, const Vec3f* position, float gameUnitsPerSm64Unit) {
    const float scale = gameUnitsPerSm64Unit / VERTEX_STEPS_PER_SM64_UNIT;
    Mtx* modelView;

    Matrix_Push();
    if (position != NULL) {
        Matrix_Translate(position->x, position->y, position->z, MTXMODE_NEW);
    }
    Matrix_Scale(scale, scale, scale, MTXMODE_APPLY);
    modelView = MARIO_FINALIZE_MATRIX(play->state.gfxCtx);
    Matrix_Pop();
    return modelView;
}

void MarioRender_DrawMeshAt(PlayState* play, const struct SM64MarioGeometryBuffers* geometry, const float* root,
                            Vec3f position, uint32_t marioFlags, const MarioSuit* suit) {
    Mtx* modelView = MakeModelView(play, &position, 1.0f / MARIO_WORLD_SCALE);
    const MarioDraw draw = { geometry, root, position, modelView, marioFlags, true, suit };

    DrawTriangles(play, &draw);
}

void MarioRender_DrawMesh(PlayState* play, const struct SM64MarioGeometryBuffers* geometry, Vec3f offset,
                          uint32_t marioFlags, const MarioSuit* suit) {
    static const float kOrigin[3] = { 0.0f, 0.0f, 0.0f };

    MarioRender_DrawMeshAt(play, geometry, kOrigin, offset, marioFlags, suit);
}

// A get-item keeps SM64's own light: like the game's get-item models it ignores the room's.
void MarioRender_DrawMeshHere(PlayState* play, const struct SM64MarioGeometryBuffers* geometry, uint32_t marioFlags,
                              float scale) {
    static const float kOrigin[3] = { 0.0f, 0.0f, 0.0f };
    Mtx* modelView = MakeModelView(play, NULL, scale / MARIO_WORLD_SCALE);
    const MarioDraw draw = { geometry, kOrigin, { 0.0f, 0.0f, 0.0f }, modelView, marioFlags, false, NULL };

    DrawTriangles(play, &draw);
}

static void TurnToWorld(const MtxF* matrix, const float* normal, float* outNormal) {
    float length = 0.0f;

    for (int32_t axis = 0; axis < 3; axis++) {
        outNormal[axis] =
            matrix->mf[0][axis] * normal[0] + matrix->mf[1][axis] * normal[1] + matrix->mf[2][axis] * normal[2];
        length += outNormal[axis] * outNormal[axis];
    }
    length = fmaxf(sqrtf(length), 0.0001f);
    for (int32_t axis = 0; axis < 3; axis++) {
        outNormal[axis] /= length;
    }
}

static void WriteGoldVertices(PlayState* play, const MarioMesh* mesh, Vtx* vertices) {
    float right[3];
    float up[3];
    MtxF matrix;

    GatherView(play, true, right, up);
    Matrix_Get(&matrix);
    for (int32_t index = 0; index < mesh->count; index++) {
        Vtx_t* vertex = &vertices[index].v;
        float normal[3];

        *vertex = (Vtx_t){ 0 };
        for (int32_t axis = 0; axis < 3; axis++) {
            vertex->ob[axis] = RoundToStep(mesh->positions[index][axis]);
            vertex->cn[axis] = OPAQUE_ALPHA;
        }
        vertex->cn[3] = OPAQUE_ALPHA;
        TurnToWorld(&matrix, mesh->normals[index], normal);
        MapChrome(right, up, normal, vertex->tc);
    }
}

// Polished paint glints where it faces the viewer's upper side, as bright as the light on it.
static float GetShine(const MarioLighting* lighting, const float* normal) {
    const float* toLight = lighting->sm64.direction[0];
    const float facing = fmaxf(normal[0] * toLight[0] + normal[1] * toLight[1] + normal[2] * toLight[2], 0.0f);
    const float squared = facing * facing;
    const float fourth = squared * squared;

    return fourth * fourth * fourth * POLISHED_SHINE / 255.0f;
}

static Color_RGB8 ShadeMeshVertex(const MarioLighting* lighting, const MarioMesh* mesh, int32_t index,
                                  const float* normal) {
    static const float kWhite[3] = { 1.0f, 1.0f, 1.0f };
    const Color_RGB8* paint = &mesh->materials[index];
    const float material[3] = { paint->r / 255.0f, paint->g / 255.0f, paint->b / 255.0f };
    const float shine = mesh->isPolished ? GetShine(lighting, normal) : 0.0f;
    uint8_t shade[3];
    uint8_t light[3];

    ShadeVertex(lighting, normal, material, shade);
    ShadeVertex(lighting, normal, kWhite, light);
    return (Color_RGB8){ (uint8_t)fminf(shade[0] + light[0] * shine, 255.0f),
                         (uint8_t)fminf(shade[1] + light[1] * shine, 255.0f),
                         (uint8_t)fminf(shade[2] + light[2] * shine, 255.0f) };
}

void MarioRender_DrawLitMesh(PlayState* play, const MarioMesh* mesh, uint8_t alpha) {
    static Color_RGB8 sShades[MARIO_MESH_VERTEX_MAX];
    MarioLighting lighting = { 0 };
    MtxF matrix;

    Matrix_Get(&matrix);
    GatherView(play, true, lighting.viewRight, lighting.viewUp);
    lighting.sceneWeight = GetSceneWeight();
    GatherSm64Light(&lighting);
    GatherSceneLights(play, (Vec3f){ matrix.xw, matrix.yw, matrix.zw }, &lighting.scene);
    for (int32_t index = 0; index < mesh->count; index++) {
        float normal[3];

        TurnToWorld(&matrix, mesh->normals[index], normal);
        sShades[index] = ShadeMeshVertex(&lighting, mesh, index, normal);
    }
    MarioMesh_DrawShaded(play, mesh, sShades, alpha);
}

void MarioRender_DrawGoldMesh(PlayState* play, MarioMesh* mesh, const uint8_t* tint) {
    if (sAtlas == NULL) {
        MarioMesh_Draw(play, mesh, kGoldPaint, OPAQUE_ALPHA);
        return;
    }

    Vtx* vertices = MARIO_ALLOC_GFX(play->state.gfxCtx, mesh->count * sizeof(Vtx));

    WriteGoldVertices(play, mesh, vertices);
    OPEN_DISPS(play->state.gfxCtx);

    Gfx* gfx = POLY_OPA_DISP;

    gDPPipeSync(gfx++);
    gDPSetCycleType(gfx++, G_CYC_2CYCLE);
    gDPSetRenderMode(gfx++, G_RM_PASS, G_RM_AA_ZB_OPA_SURF2);
    gDPSetAlphaCompare(gfx++, G_AC_NONE);
    gSPClearGeometryMode(gfx++, G_LIGHTING | G_CULL_BOTH | G_FOG | G_TEXTURE_GEN);
    gSPSetGeometryMode(gfx++, G_ZBUFFER | G_SHADE | G_SHADING_SMOOTH);
    gSPMatrix(gfx++, MakeModelView(play, NULL, 1.0f), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    LoadAtlas(&gfx);
    SetGoldCombiner(&gfx, tint, OPAQUE_ALPHA);
    for (int32_t first = 0; first < mesh->count; first += VERTICES_PER_BATCH) {
        FlushBatch(&gfx, &vertices[first], MIN(mesh->count - first, VERTICES_PER_BATCH));
    }
    POLY_OPA_DISP = gfx;
    CLOSE_DISPS(play->state.gfxCtx);
}

const uint8_t* MarioRender_GetGoldTexture(void) {
    static uint8_t sGold[MARIO_GOLD_TEXTURE_WIDTH * MARIO_GOLD_TEXTURE_HEIGHT * 2];
    static bool sIsMade;

    if (sIsMade || sAtlas == NULL) {
        return sIsMade ? sGold : NULL;
    }
    for (int32_t texel = 0; texel < MARIO_GOLD_TEXTURE_WIDTH * MARIO_GOLD_TEXTURE_HEIGHT; texel++) {
        const int32_t at = texel / MARIO_GOLD_TEXTURE_WIDTH * SM64_TEXTURE_WIDTH + texel % MARIO_GOLD_TEXTURE_WIDTH;
        uint16_t packed = 0;

        for (int32_t channel = 0; channel < 3; channel++) {
            const int32_t span = kGoldBright[channel] - kGoldDark[channel];
            const int32_t gilded = kGoldDark[channel] + span * sAtlas[at * 4 + channel] / 255;

            packed = (uint16_t)((packed << 5) | (gilded >> 3));
        }
        packed = (uint16_t)((packed << 1) | 1);
        sGold[texel * 2] = (uint8_t)(packed >> 8);
        sGold[texel * 2 + 1] = (uint8_t)packed;
    }
    sIsMade = true;
    return sGold;
}
