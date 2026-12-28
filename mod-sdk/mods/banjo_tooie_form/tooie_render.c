#include "tooie_render.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define VERTICES_PER_BATCH 30
#define TEXEL_FRACTION 32.0f
// Vertices stay in model space at four steps per unit; whole units would bend the face and the seams.
#define MODEL_PRECISION 4.0f
// Fast3D's TMEM holds 4 KiB: larger RGBA32 textures lost half their texels in Banjo Mask.
#define MAX_RGBA32_TEXELS 1024u
#define MAX_RGBA16_TEXELS 2048u
// Every model the menus, icons and effects ever show stays; one that found no room was drawn without its textures.
#define MODEL_CACHE_SIZE 512
#define ALPHA_TEST_THRESHOLD 0x40
#define PLAYER_LIGHT_STRENGTH 160.0f
// Game units around a view inside the model where its triangles stay hidden, as OoT hides Link's limbs there.
#define VIEW_CLEARANCE 30.0f
// Only Banjo's backpack is blue, on every form that wears it: this saturated, and this share of its textures.
#define BLUE_SATURATION 0.35f
#define BLUE_TEXTURE_SHARE 0.6f
// The backpack's red, green and blue add up to this where it is lit fully.
#define BACKPACK_FULL_LIGHT 1.6f

typedef enum TexelSize {
    TEXEL_SIZE_16,
    TEXEL_SIZE_32,
} TexelSize;

typedef struct TooieTexture {
    bool isLoaded;
    uint32_t width;
    uint32_t height;
    TexelSize texelSize;
    uint8_t clampS;
    uint8_t clampT;
    uint8_t maskS;
    uint8_t maskT;
    const void* pixels;
    // The backpack's texture as plain light, for a player's own colour over it; NULL for any other texture.
    const void* backpackLight;
} TooieTexture;

typedef struct ModelTextures {
    int32_t modelId;
    uint32_t count;
    TooieTexture* textures;
} ModelTextures;

typedef struct MeshStyle {
    // Paints Banjo's backpack, or NULL for its own blue.
    const Color_RGB8* backpackColor;
    float alpha;
    // A view inside the model: back faces and the triangles around it stay hidden.
    const Vec3f* insideView;
} MeshStyle;

typedef struct DrawPass {
    Gfx** displayList;
    bool isTranslucent;
    // Below 1 every triangle fades by it in the translucent pass (fading effect models).
    float alpha;
    MtxF* model;
    const Vec3f* insideView;
    // The view's axes in model space, for the shine (environment-mapped) triangles' UVs.
    Vec3f viewRight;
    Vec3f viewUp;
    Vec3f viewForward;
    const Color_RGB8* backpackColor;
} DrawPass;

static ModelTextures sModels[MODEL_CACHE_SIZE];
static uint32_t sModelCount;

static uint8_t CountMaskBits(uint32_t size) {
    uint8_t bits = 0;

    while ((1u << (bits + 1)) <= size) {
        bits++;
    }
    return bits;
}

static uint16_t PackRgba16(const uint8_t* rgba) {
    return (uint16_t)(((rgba[0] >> 3) << 11) | ((rgba[1] >> 3) << 6) | ((rgba[2] >> 3) << 1) | (rgba[3] >= 0x80));
}

// Big-endian RGBA5551, the byte order Fast3D reads raw texels in; every `step`-th texel when it must shrink to fit.
static void* ConvertToRgba16(const BtTexture* source, uint32_t width, uint32_t height, uint32_t step) {
    uint8_t* pixels = malloc(width * height * 2);

    if (pixels == NULL) {
        return NULL;
    }
    for (uint32_t y = 0; y < height; y++) {
        for (uint32_t x = 0; x < width; x++) {
            const uint16_t texel = PackRgba16(&source->rgba[((y * step) * source->width + x * step) * 4]);
            uint8_t* out = &pixels[(y * width + x) * 2];

            out[0] = (uint8_t)(texel >> 8);
            out[1] = (uint8_t)(texel & 0xFF);
        }
    }
    return pixels;
}

static uint8_t GetClampMode(uint32_t wrapFlags, uint32_t mirrorFlag, uint32_t clampFlag) {
    return (uint8_t)(((wrapFlags & mirrorFlag) ? G_TX_MIRROR : 0) | ((wrapFlags & clampFlag) ? G_TX_CLAMP : 0));
}

static bool IsBlue(float red, float green, float blue) {
    return blue >= green && blue > red && blue - fminf(red, green) >= blue * BLUE_SATURATION;
}

static float GetBackpackLight(float red, float green, float blue) {
    return fminf((red + green + blue) / BACKPACK_FULL_LIGHT, 1.0f);
}

static const void* MakeBackpackLight(const BtTexture* source) {
    const uint32_t texelCount = source->width * source->height;
    uint32_t blueCount = 0;

    for (uint32_t index = 0; index < texelCount; index++) {
        const uint8_t* texel = &source->rgba[index * 4];

        blueCount += IsBlue(texel[0], texel[1], texel[2]) ? 1 : 0;
    }

    uint8_t* light = (blueCount >= texelCount * BLUE_TEXTURE_SHARE) ? malloc(texelCount * 4) : NULL;

    for (uint32_t index = 0; index < texelCount && light != NULL; index++) {
        const uint8_t* texel = &source->rgba[index * 4];

        memset(&light[index * 4],
               (uint8_t)(GetBackpackLight(texel[0] / 255.0f, texel[1] / 255.0f, texel[2] / 255.0f) * 255.0f), 3);
        light[index * 4 + 3] = texel[3];
    }
    return light;
}

static void LoadModelTexture(int32_t modelId, uint32_t index, TooieTexture* texture) {
    BtTexture source;

    texture->isLoaded = true;
    texture->pixels = NULL;
    if (!bt_get_model_texture(modelId, index, &source) || source.width == 0 || source.height == 0) {
        return;
    }

    uint32_t width = source.width;
    uint32_t height = source.height;
    uint32_t step = 1;

    if (width * height <= MAX_RGBA32_TEXELS) {
        texture->texelSize = TEXEL_SIZE_32;
        texture->pixels = source.rgba;
        texture->backpackLight = MakeBackpackLight(&source);
    } else {
        while (width * height > MAX_RGBA16_TEXELS && width > 1 && height > 1) {
            width /= 2;
            height /= 2;
            step *= 2;
        }
        texture->texelSize = TEXEL_SIZE_16;
        texture->pixels = ConvertToRgba16(&source, width, height, step);
    }
    texture->width = width;
    texture->height = height;
    texture->clampS = GetClampMode(source.wrapFlags, BT_TEXTURE_MIRROR_S, BT_TEXTURE_CLAMP_S);
    texture->clampT = GetClampMode(source.wrapFlags, BT_TEXTURE_MIRROR_T, BT_TEXTURE_CLAMP_T);
    texture->maskS = CountMaskBits(width);
    texture->maskT = CountMaskBits(height);
}

static ModelTextures* FindModelTextures(int32_t modelId) {
    for (uint32_t index = 0; index < sModelCount; index++) {
        if (sModels[index].modelId == modelId) {
            return &sModels[index];
        }
    }
    if (sModelCount == MODEL_CACHE_SIZE) {
        return NULL;
    }

    ModelTextures* model = &sModels[sModelCount];

    model->modelId = modelId;
    model->count = bt_get_model_texture_count(modelId);
    model->textures = calloc(model->count > 0 ? model->count : 1, sizeof(TooieTexture));
    if (model->textures == NULL) {
        return NULL;
    }
    sModelCount++;
    return model;
}

static const TooieTexture* GetTexture(ModelTextures* model, int32_t index) {
    if (model == NULL || index < 0 || (uint32_t)index >= model->count) {
        return NULL;
    }

    TooieTexture* texture = &model->textures[index];

    if (!texture->isLoaded) {
        LoadModelTexture(model->modelId, (uint32_t)index, texture);
    }
    return texture->pixels != NULL ? texture : NULL;
}

// A player light (Wonderwing's gold glow) adds to the room's light the way the game lights vertices; the model's own
// tint (the detonator flushing red) multiplies the result.
// Point lights (torches, the game-over lights that keep the dying player lit while the room goes black) reach Banjo
// fading with distance.
static void AddPointLights(PlayState* play, Vec3f position, float* outLight) {
    for (LightNode* node = play->lightCtx.listHead; node != NULL; node = node->next) {
        const LightInfo* info = node->info;

        if (info == NULL || (info->type != LIGHT_POINT_NOGLOW && info->type != LIGHT_POINT_GLOW) ||
            info->params.point.radius <= 0) {
            continue;
        }

        const LightPoint* point = &info->params.point;
        const float deltaX = point->x - position.x;
        const float deltaY = point->y - position.y;
        const float deltaZ = point->z - position.z;
        const float reach = 1.0f - sqrtf(deltaX * deltaX + deltaY * deltaY + deltaZ * deltaZ) / point->radius;

        for (int32_t channel = 0; channel < 3 && reach > 0.0f; channel++) {
            outLight[channel] += point->color[channel] * reach;
        }
    }
}

void TooieRender_ComputeTint(PlayState* play, Vec3f position, const BtModelTransform* transform, uint8_t* outTint) {
    const float glow = transform->lightColor[3] * PLAYER_LIGHT_STRENGTH;
    float pointLight[3] = { 0.0f, 0.0f, 0.0f };

    AddPointLights(play, position, pointLight);
    for (int32_t channel = 0; channel < 3; channel++) {
        const float lit = fminf(
            play->lightCtx.ambientColor[channel] + pointLight[channel] +
                (play->envCtx.dirLight1.params.dir.color[channel] + play->envCtx.dirLight2.params.dir.color[channel]) *
                    0.5f +
                transform->lightColor[channel] * glow,
            255.0f);

        outTint[channel] = (uint8_t)(lit * CLAMP(transform->tintColor[channel], 0.0f, 1.0f));
    }
}

void TooieRender_MakeFacingTransform(float facingYaw, BtModelTransform* transform) {
    const float yaw = facingYaw * TOOIE_RADIANS_PER_DEGREE;

    *transform = (BtModelTransform){ 0 };
    transform->scale = 1.0f;
    for (int32_t channel = 0; channel < 4; channel++) {
        transform->tintColor[channel] = 1.0f;
    }
    transform->matrix[0] = cosf(yaw);
    transform->matrix[2] = -sinf(yaw);
    transform->matrix[5] = 1.0f;
    transform->matrix[8] = sinf(yaw);
    transform->matrix[10] = cosf(yaw);
    transform->matrix[15] = 1.0f;
}

// MtxF and BtModelTransform.matrix are both column-major.
void TooieRender_MakeModelMatrix(Vec3f position, const BtModelTransform* transform, float unitsPerVertex,
                                 MtxF* matrix) {
    const float vertexScale = TOOIE_GAME_UNITS_PER_BT_UNIT * unitsPerVertex;
    const float* origin = &position.x;

    for (int32_t axis = 0; axis < 3; axis++) {
        for (int32_t column = 0; column < 3; column++) {
            matrix->mf[column][axis] = transform->matrix[column * 4 + axis] * vertexScale;
        }
        matrix->mf[axis][3] = 0.0f;
        matrix->mf[3][axis] = origin[axis] + transform->matrix[12 + axis] * TOOIE_GAME_UNITS_PER_BT_UNIT;
    }
    matrix->mf[3][3] = 1.0f;
}

static bool IsBackpack(const BtMeshVertex* source, const TooieTexture* texture) {
    return (texture != NULL) ? texture->backpackLight != NULL
                             : IsBlue(source->color[0], source->color[1], source->color[2]);
}

static void PaintBackpack(Vtx* vertex, const BtMeshVertex* source, const Color_RGB8* color, const uint8_t* tint) {
    const float light = GetBackpackLight(source->color[0], source->color[1], source->color[2]) / 255.0f;

    vertex->v.cn[0] = (uint8_t)(color->r * light * tint[0]);
    vertex->v.cn[1] = (uint8_t)(color->g * light * tint[1]);
    vertex->v.cn[2] = (uint8_t)(color->b * light * tint[2]);
}

static void WriteVertex(Vtx* vertex, const BtMeshVertex* source, const TooieTexture* texture, const uint8_t* tint) {
    const float width = texture != NULL ? (float)texture->width : 0.0f;
    const float height = texture != NULL ? (float)texture->height : 0.0f;

    for (int32_t axis = 0; axis < 3; axis++) {
        vertex->v.ob[axis] = (s16)lroundf(source->position[axis] * MODEL_PRECISION);
    }
    vertex->v.flag = 0;
    vertex->v.tc[0] = (s16)(source->uv[0] * width * TEXEL_FRACTION);
    vertex->v.tc[1] = (s16)(source->uv[1] * height * TEXEL_FRACTION);
    for (int32_t channel = 0; channel < 3; channel++) {
        vertex->v.cn[channel] = (uint8_t)(fminf(source->color[channel], 1.0f) * tint[channel]);
    }
    vertex->v.cn[3] = (uint8_t)(fminf(source->color[3], 1.0f) * 255.0f);
}

// The game's G_TEXTURE_GEN: a shiny triangle samples its texture where its normal points on screen. Its vertex
// colours are normals for the RSP's lighting, and the shine is the light: the texture shows at full strength.
static void WriteShine(Vtx* vertex, const BtMeshVertex* source, const TooieTexture* texture, const DrawPass* pass) {
    const float* normal = source->normal;
    const float x = normal[0] * pass->viewRight.x + normal[1] * pass->viewRight.y + normal[2] * pass->viewRight.z;
    const float y = normal[0] * pass->viewUp.x + normal[1] * pass->viewUp.y + normal[2] * pass->viewUp.z;
    const float z = normal[0] * pass->viewForward.x + normal[1] * pass->viewForward.y + normal[2] * pass->viewForward.z;
    const float length = fmaxf(sqrtf(x * x + y * y + z * z), 0.000001f);

    vertex->v.tc[0] = (s16)((0.5f + 0.5f * x / length) * texture->width * TEXEL_FRACTION);
    vertex->v.tc[1] = (s16)((0.5f - 0.5f * y / length) * texture->height * TEXEL_FRACTION);
    for (int32_t channel = 0; channel < 4; channel++) {
        vertex->v.cn[channel] = 255;
    }
}

static void FlushBatch(Gfx** displayList, Vtx* vertices, uint32_t count) {
    gSPVertex((*displayList)++, (uintptr_t)vertices, count, 0);
    for (uint32_t first = 0; first < count; first += 3) {
        gSP1Triangle((*displayList)++, first, first + 1, first + 2, 0);
    }
}

static void LoadTexture(Gfx** displayList, const TooieTexture* texture) {
    if (texture->texelSize == TEXEL_SIZE_32) {
        gDPLoadTextureBlock((*displayList)++, texture->pixels, G_IM_FMT_RGBA, G_IM_SIZ_32b, texture->width,
                            texture->height, 0, texture->clampS, texture->clampT, texture->maskS, texture->maskT,
                            G_TX_NOLOD, G_TX_NOLOD);
        return;
    }
    gDPLoadTextureBlock((*displayList)++, texture->pixels, G_IM_FMT_RGBA, G_IM_SIZ_16b, texture->width, texture->height,
                        0, texture->clampS, texture->clampT, texture->maskS, texture->maskT, G_TX_NOLOD, G_TX_NOLOD);
}

static void SetupFadedMaterial(Gfx** displayList, const TooieTexture* texture, float alpha) {
    gDPPipeSync((*displayList)++);
    gDPSetRenderMode((*displayList)++, G_RM_AA_ZB_XLU_SURF, G_RM_AA_ZB_XLU_SURF2);
    gDPSetAlphaCompare((*displayList)++, G_AC_NONE);
    gDPSetPrimColor((*displayList)++, 0, 0, 255, 255, 255, (uint8_t)(CLAMP(alpha, 0.0f, 1.0f) * 255.0f));
    if (texture == NULL) {
        gSPTexture((*displayList)++, 0, 0, 0, G_TX_RENDERTILE, G_OFF);
        gDPSetCombineLERP((*displayList)++, 0, 0, 0, SHADE, 0, 0, 0, PRIMITIVE, 0, 0, 0, SHADE, 0, 0, 0, PRIMITIVE);
        return;
    }
    gSPTexture((*displayList)++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON);
    LoadTexture(displayList, texture);
    gDPSetCombineLERP((*displayList)++, TEXEL0, 0, SHADE, 0, TEXEL0, 0, PRIMITIVE, 0, TEXEL0, 0, SHADE, 0, TEXEL0, 0,
                      PRIMITIVE, 0);
}

static void SetupMaterial(Gfx** displayList, const TooieTexture* texture, uint32_t flags, bool isTranslucent) {
    gDPPipeSync((*displayList)++);
    if (isTranslucent) {
        gDPSetRenderMode((*displayList)++, G_RM_AA_ZB_XLU_SURF, G_RM_AA_ZB_XLU_SURF2);
        gDPSetAlphaCompare((*displayList)++, G_AC_NONE);
    } else if (flags & BT_MESH_ALPHA_TEST) {
        gDPSetRenderMode((*displayList)++, G_RM_AA_ZB_TEX_EDGE, G_RM_AA_ZB_TEX_EDGE2);
        gDPSetAlphaCompare((*displayList)++, G_AC_THRESHOLD);
        gDPSetBlendColor((*displayList)++, 0, 0, 0, ALPHA_TEST_THRESHOLD);
    } else {
        gDPSetRenderMode((*displayList)++, G_RM_AA_ZB_OPA_SURF, G_RM_AA_ZB_OPA_SURF2);
        gDPSetAlphaCompare((*displayList)++, G_AC_NONE);
    }
    if (texture == NULL) {
        gSPTexture((*displayList)++, 0, 0, 0, G_TX_RENDERTILE, G_OFF);
        gDPSetCombineMode((*displayList)++, G_CC_SHADE, G_CC_SHADE);
        return;
    }
    gSPTexture((*displayList)++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON);
    LoadTexture(displayList, texture);
    gDPSetCombineMode((*displayList)++, G_CC_MODULATEIA, G_CC_MODULATEIA);
}

static void SetupDraw(PlayState* play, const DrawPass* pass) {
    Gfx** displayList = pass->displayList;

    gDPPipeSync((*displayList)++);
    gDPSetCycleType((*displayList)++, G_CYC_1CYCLE);
    gDPSetTextureLUT((*displayList)++, G_TT_NONE);
    gSPClearGeometryMode((*displayList)++, G_LIGHTING | G_FOG | G_TEXTURE_GEN | G_TEXTURE_GEN_LINEAR | G_CULL_BOTH);
    gSPSetGeometryMode((*displayList)++, G_ZBUFFER | G_SHADE | G_SHADING_SMOOTH);
    Matrix_Push();
    Matrix_Put(pass->model);
    gSPMatrix((*displayList)++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    Matrix_Pop();
    gDPSetTexturePersp((*displayList)++, G_TP_PERSP);
    gDPSetTextureFilter((*displayList)++, G_TF_BILERP);
}

// The game culls back faces but where a list turns culling off: Kazooie's wings are two layers back to back, and
// drawing the dark underside over the top darkened them. A view inside the model hides every back face.
static void SetupCulling(Gfx** displayList, uint32_t flags, const DrawPass* pass) {
    if ((flags & BT_MESH_DOUBLE_SIDED) && pass->insideView == NULL) {
        gSPClearGeometryMode((*displayList)++, G_CULL_BACK);
        return;
    }
    gSPSetGeometryMode((*displayList)++, G_CULL_BACK);
}

static bool IsFaded(const DrawPass* pass) {
    return pass->alpha < 1.0f;
}

static bool IsNearInsideView(const BtMeshTriangle* triangle, const DrawPass* pass) {
    Vec3f centre = { 0.0f, 0.0f, 0.0f };
    Vec3f world;

    for (int32_t corner = 0; corner < 3; corner++) {
        centre.x += triangle->vertices[corner].position[0] * (MODEL_PRECISION / 3.0f);
        centre.y += triangle->vertices[corner].position[1] * (MODEL_PRECISION / 3.0f);
        centre.z += triangle->vertices[corner].position[2] * (MODEL_PRECISION / 3.0f);
    }
    SkinMatrix_Vec3fMtxFMultXYZ(pass->model, &centre, &world);
    return Math_Vec3f_DistXYZ(&world, (Vec3f*)pass->insideView) < VIEW_CLEARANCE;
}

static bool IsInPass(const BtMeshTriangle* triangle, const DrawPass* pass) {
    if (pass->insideView != NULL && IsNearInsideView(triangle, pass)) {
        return false;
    }
    if (IsFaded(pass)) {
        return pass->isTranslucent;
    }
    return ((triangle->flags & BT_MESH_TRANSLUCENT) != 0) == pass->isTranslucent;
}

// The mesh comes in the model's display-list order, so a material change starts a new batch only between its runs.
static void DrawPassTriangles(PlayState* play, const BtMesh* mesh, ModelTextures* model, const uint8_t* tint,
                              const DrawPass* pass) {
    Vtx* batch = Graph_Alloc(play->state.gfxCtx, VERTICES_PER_BATCH * sizeof(Vtx));
    uint32_t count = 0;
    int32_t textureIndex = INT32_MIN;
    uint32_t flags = 0;
    const TooieTexture* texture = NULL;
    TooieTexture backpackTexture;

    for (uint32_t index = 0; index < mesh->triangleCount; index++) {
        const BtMeshTriangle* triangle = &mesh->triangles[index];

        if (!IsInPass(triangle, pass)) {
            continue;
        }
        if (triangle->textureIndex != textureIndex || triangle->flags != flags) {
            if (count > 0) {
                FlushBatch(pass->displayList, batch, count);
                batch = Graph_Alloc(play->state.gfxCtx, VERTICES_PER_BATCH * sizeof(Vtx));
                count = 0;
            }
            textureIndex = triangle->textureIndex;
            flags = triangle->flags;
            texture = GetTexture(model, textureIndex);
            if (pass->backpackColor != NULL && texture != NULL && texture->backpackLight != NULL) {
                backpackTexture = *texture;
                backpackTexture.pixels = texture->backpackLight;
                texture = &backpackTexture;
            }
            if (IsFaded(pass)) {
                SetupFadedMaterial(pass->displayList, texture, pass->alpha);
            } else {
                SetupMaterial(pass->displayList, texture, flags, pass->isTranslucent);
            }
            SetupCulling(pass->displayList, flags, pass);
        }
        for (int32_t corner = 0; corner < 3; corner++) {
            WriteVertex(&batch[count], &triangle->vertices[corner], texture, tint);
            if (pass->backpackColor != NULL && IsBackpack(&triangle->vertices[corner], texture)) {
                PaintBackpack(&batch[count], &triangle->vertices[corner], pass->backpackColor, tint);
            }
            if ((triangle->flags & BT_MESH_ENVIRONMENT_MAPPED) && texture != NULL) {
                WriteShine(&batch[count], &triangle->vertices[corner], texture, pass);
            }
            count++;
        }
        if (count == VERTICES_PER_BATCH) {
            FlushBatch(pass->displayList, batch, count);
            batch = Graph_Alloc(play->state.gfxCtx, VERTICES_PER_BATCH * sizeof(Vtx));
            count = 0;
        }
    }
    if (count > 0) {
        FlushBatch(pass->displayList, batch, count);
    }
    gDPPipeSync((*pass->displayList)++);
}

static Vec3f ReadViewForward(PlayState* play) {
    Vec3f forward = { play->view.lookAt.x - play->view.eye.x, play->view.lookAt.y - play->view.eye.y,
                      play->view.lookAt.z - play->view.eye.z };
    const float length = fmaxf(sqrtf(forward.x * forward.x + forward.y * forward.y + forward.z * forward.z), 0.001f);

    forward.x /= length;
    forward.y /= length;
    forward.z /= length;
    return forward;
}

static Vec3f ReadViewRight(PlayState* play) {
    const Vec3f forward = ReadViewForward(play);
    const Vec3f up = play->view.up;
    Vec3f right = { forward.y * up.z - forward.z * up.y, forward.z * up.x - forward.x * up.z,
                    forward.x * up.y - forward.y * up.x };
    const float length = fmaxf(sqrtf(right.x * right.x + right.y * right.y + right.z * right.z), 0.001f);

    right.x /= length;
    right.y /= length;
    right.z /= length;
    return right;
}

static Vec3f ReadViewUp(PlayState* play) {
    const Vec3f forward = ReadViewForward(play);
    const Vec3f right = ReadViewRight(play);
    const Vec3f up = { right.y * forward.z - right.z * forward.y, right.z * forward.x - right.x * forward.z,
                       right.x * forward.y - right.y * forward.x };

    return up;
}

// A world axis seen from the model: dotted with a model-space normal it gives the world normal's component.
static Vec3f ToModelAxis(const MtxF* model, Vec3f axis) {
    const Vec3f modelAxis = { model->mf[0][0] * axis.x + model->mf[0][1] * axis.y + model->mf[0][2] * axis.z,
                              model->mf[1][0] * axis.x + model->mf[1][1] * axis.y + model->mf[1][2] * axis.z,
                              model->mf[2][0] * axis.x + model->mf[2][1] * axis.y + model->mf[2][2] * axis.z };

    return modelAxis;
}

static void DrawPlacedMesh(PlayState* play, const BtMesh* mesh, Vec3f position, const BtModelTransform* transform,
                           const MeshStyle* style) {
    ModelTextures* model = FindModelTextures(mesh->modelId);
    uint8_t tint[3];
    MtxF matrix;

    if (mesh->triangleCount == 0) {
        return;
    }
    TooieRender_ComputeTint(play, position, transform, tint);
    TooieRender_MakeModelMatrix(position, transform, 1.0f / MODEL_PRECISION, &matrix);

    OPEN_DISPS(play->state.gfxCtx);

    const Vec3f viewRight = ToModelAxis(&matrix, ReadViewRight(play));
    const Vec3f viewUp = ToModelAxis(&matrix, ReadViewUp(play));
    const Vec3f viewForward = ToModelAxis(&matrix, ReadViewForward(play));
    const DrawPass opaque = { &POLY_OPA_DISP,    false,     style->alpha, &matrix,
                              style->insideView, viewRight, viewUp,       viewForward, style->backpackColor };
    const DrawPass translucent = { &POLY_XLU_DISP,    true,      style->alpha, &matrix,
                                   style->insideView, viewRight, viewUp,       viewForward, style->backpackColor };

    if (!IsFaded(&opaque)) {
        SetupDraw(play, &opaque);
        DrawPassTriangles(play, mesh, model, tint, &opaque);
    }
    SetupDraw(play, &translucent);
    DrawPassTriangles(play, mesh, model, tint, &translucent);

    CLOSE_DISPS(play->state.gfxCtx);
}

void TooieRender_DrawMesh(PlayState* play, const BtMesh* mesh, Vec3f position, float facingYaw,
                          const Color_RGB8* backpackColor) {
    const MeshStyle style = { backpackColor, 1.0f, NULL };
    BtModelTransform transform = mesh->transform;

    if (transform.scale == 0.0f) {
        TooieRender_MakeFacingTransform(facingYaw, &transform);
    }
    DrawPlacedMesh(play, mesh, position, &transform, &style);
}

void TooieRender_DrawMeshAroundView(PlayState* play, const BtMesh* mesh, Vec3f position, Vec3f view) {
    const MeshStyle style = { NULL, 1.0f, &view };

    DrawPlacedMesh(play, mesh, position, &mesh->transform, &style);
}

void TooieRender_DrawMeshInList(PlayState* play, Gfx** displayList, const BtMesh* mesh,
                                const TooieListPlacement* placement) {
    const Vec3f viewRight = { 1.0f, 0.0f, 0.0f };
    const Vec3f viewUp = { 0.0f, 1.0f, 0.0f };
    const Vec3f viewForward = { 0.0f, 0.0f, -1.0f };
    ModelTextures* textures = FindModelTextures(mesh->modelId);
    MtxF matrix = placement->model;

    for (int32_t column = 0; column < 3; column++) {
        for (int32_t axis = 0; axis < 3; axis++) {
            matrix.mf[column][axis] /= MODEL_PRECISION;
        }
    }

    const DrawPass opaque = { displayList, false, 1.0f, &matrix, NULL, viewRight, viewUp, viewForward };
    const DrawPass translucent = { displayList, true, 1.0f, &matrix, NULL, viewRight, viewUp, viewForward };

    SetupDraw(play, &opaque);
    DrawPassTriangles(play, mesh, textures, placement->tint, &opaque);
    SetupDraw(play, &translucent);
    DrawPassTriangles(play, mesh, textures, placement->tint, &translucent);
}

void TooieRender_DrawFadedMesh(PlayState* play, const BtMesh* mesh, Vec3f position, const BtModelTransform* transform,
                               float alpha) {
    const MeshStyle style = { NULL, alpha, NULL };

    DrawPlacedMesh(play, mesh, position, transform, &style);
}
