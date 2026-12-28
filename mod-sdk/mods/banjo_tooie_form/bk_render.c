#include "bk_render.h"

#include <math.h>

#define VERTICES_PER_BATCH 30
#define TEXEL_FRACTION 32.0f
#define CUTOUT_ALPHA_THRESHOLD 0x80

static void WriteVertex(Vtx* vertex, const BkVertex* source, const uint8_t* tint) {
    for (int32_t axis = 0; axis < 3; axis++) {
        vertex->v.ob[axis] = (s16)lroundf(source->position[axis] * BK_RENDER_PRECISION);
    }
    vertex->v.flag = 0;
    vertex->v.tc[0] = (s16)(source->uv[0] * TEXEL_FRACTION);
    vertex->v.tc[1] = (s16)(source->uv[1] * TEXEL_FRACTION);
    for (int32_t channel = 0; channel < 3; channel++) {
        vertex->v.cn[channel] = (uint8_t)(source->color[channel] * tint[channel] / 255);
    }
    vertex->v.cn[3] = source->color[3];
}

static void FlushBatch(Gfx** displayList, Vtx* vertices, uint32_t count) {
    gSPVertex((*displayList)++, (uintptr_t)vertices, count, 0);
    for (uint32_t first = 0; first < count; first += 3) {
        gSP1Triangle((*displayList)++, first, first + 1, first + 2, 0);
    }
}

// The ROM's formats fit TMEM; decoded to RGBA32 the larger textures would lose half their texels.
static void LoadTexture(Gfx** displayList, const BkTexture* texture, const BkMaterial* material) {
    const uint32_t width = texture->width;
    const uint32_t height = texture->height;

    switch (texture->format) {
        case BK_TEXTURE_CI4:
            gDPSetTextureLUT((*displayList)++, G_TT_RGBA16);
            gDPLoadTLUT_pal16((*displayList)++, 0, texture->palette);
            gDPLoadTextureBlock_4b((*displayList)++, texture->pixels, G_IM_FMT_CI, width, height, 0, material->clampS,
                                   material->clampT, material->maskS, material->maskT, G_TX_NOLOD, G_TX_NOLOD);
            break;
        case BK_TEXTURE_CI8:
            gDPSetTextureLUT((*displayList)++, G_TT_RGBA16);
            gDPLoadTLUT_pal256((*displayList)++, texture->palette);
            gDPLoadTextureBlock((*displayList)++, texture->pixels, G_IM_FMT_CI, G_IM_SIZ_8b, width, height, 0,
                                material->clampS, material->clampT, material->maskS, material->maskT, G_TX_NOLOD,
                                G_TX_NOLOD);
            break;
        case BK_TEXTURE_RGBA16:
            gDPSetTextureLUT((*displayList)++, G_TT_NONE);
            gDPLoadTextureBlock((*displayList)++, texture->pixels, G_IM_FMT_RGBA, G_IM_SIZ_16b, width, height, 0,
                                material->clampS, material->clampT, material->maskS, material->maskT, G_TX_NOLOD,
                                G_TX_NOLOD);
            break;
        case BK_TEXTURE_RGBA32:
            gDPSetTextureLUT((*displayList)++, G_TT_NONE);
            gDPLoadTextureBlock((*displayList)++, texture->pixels, G_IM_FMT_RGBA, G_IM_SIZ_32b, width, height, 0,
                                material->clampS, material->clampT, material->maskS, material->maskT, G_TX_NOLOD,
                                G_TX_NOLOD);
            break;
        case BK_TEXTURE_IA8:
            gDPSetTextureLUT((*displayList)++, G_TT_NONE);
            gDPLoadTextureBlock((*displayList)++, texture->pixels, G_IM_FMT_IA, G_IM_SIZ_8b, width, height, 0,
                                material->clampS, material->clampT, material->maskS, material->maskT, G_TX_NOLOD,
                                G_TX_NOLOD);
            break;
        default:
            gDPSetTextureLUT((*displayList)++, G_TT_NONE);
            break;
    }
}

static void SetupMaterial(Gfx** displayList, const BkModel* model, const BkMaterial* material) {
    gDPPipeSync((*displayList)++);
    if (material->texture == BK_NO_TEXTURE || material->texture >= model->textureCount) {
        gSPTexture((*displayList)++, 0, 0, 0, G_TX_RENDERTILE, G_OFF);
        gDPSetCombineMode((*displayList)++, G_CC_SHADE, G_CC_SHADE);
        return;
    }
    gSPTexture((*displayList)++, 0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON);
    LoadTexture(displayList, &model->textures[material->texture], material);
    gDPSetCombineMode((*displayList)++, G_CC_MODULATEIDECALA, G_CC_MODULATEIDECALA);
}

static void SetupDraw(PlayState* play, Gfx** displayList, const MtxF* matrix) {
    gDPPipeSync((*displayList)++);
    gDPSetCycleType((*displayList)++, G_CYC_1CYCLE);
    // BK draws its models as cutouts: feathers and fur edges are texels with alpha 0, black in their palettes.
    gDPSetRenderMode((*displayList)++, G_RM_AA_ZB_TEX_EDGE, G_RM_AA_ZB_TEX_EDGE2);
    gDPSetAlphaCompare((*displayList)++, G_AC_THRESHOLD);
    gDPSetBlendColor((*displayList)++, 0, 0, 0, CUTOUT_ALPHA_THRESHOLD);
    gSPClearGeometryMode((*displayList)++, G_LIGHTING | G_FOG | G_TEXTURE_GEN | G_TEXTURE_GEN_LINEAR | G_CULL_BOTH);
    gSPSetGeometryMode((*displayList)++, G_ZBUFFER | G_SHADE | G_SHADING_SMOOTH);
    Matrix_Push();
    Matrix_Put((MtxF*)matrix);
    gSPMatrix((*displayList)++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    Matrix_Pop();
    gDPSetTexturePersp((*displayList)++, G_TP_PERSP);
    gDPSetTextureFilter((*displayList)++, G_TF_BILERP);
}

static void DrawMaterialTriangles(PlayState* play, Gfx** displayList, const BkMesh* mesh, uint32_t material,
                                  const uint8_t* tint) {
    Vtx* batch = Graph_Alloc(play->state.gfxCtx, VERTICES_PER_BATCH * sizeof(Vtx));
    uint32_t count = 0;

    for (uint32_t index = 0; index < mesh->triangleCount; index++) {
        const BkTriangle* triangle = &mesh->triangles[index];

        if (triangle->material != material) {
            continue;
        }
        for (int32_t corner = 0; corner < 3; corner++) {
            WriteVertex(&batch[count++], &triangle->corners[corner], tint);
        }
        if (count == VERTICES_PER_BATCH) {
            FlushBatch(displayList, batch, count);
            batch = Graph_Alloc(play->state.gfxCtx, VERTICES_PER_BATCH * sizeof(Vtx));
            count = 0;
        }
    }
    if (count > 0) {
        FlushBatch(displayList, batch, count);
    }
}

void BkRender_DrawMesh(PlayState* play, const BkMesh* mesh, const BkModel* model, const BkRenderPlacement* placement) {
    if (mesh->triangleCount == 0) {
        return;
    }

    OPEN_DISPS(play->state.gfxCtx);

    Gfx** displayList = &POLY_OPA_DISP;

    SetupDraw(play, displayList, placement->matrix);
    for (uint32_t material = 0; material < mesh->materialCount; material++) {
        SetupMaterial(displayList, model, &mesh->materials[material]);
        DrawMaterialTriangles(play, displayList, mesh, material, placement->tint);
    }
    gDPPipeSync((*displayList)++);
    gDPSetTextureLUT((*displayList)++, G_TT_NONE);

    CLOSE_DISPS(play->state.gfxCtx);
}
