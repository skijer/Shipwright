// What the senses modules share: their fade, their per-TP-frame world step and their particle quads.
#ifndef WOLF_SENSES_INTERNAL_H
#define WOLF_SENSES_INTERNAL_H

#include "wolf_senses.h"

// Alpha always multiplies the vertex alpha; DARKEN is black at (1 - texel), GRAIN at texel squared.
typedef enum {
    SENSE_COMBINE_SHADE,
    SENSE_COMBINE_DARKEN,
    SENSE_COMBINE_GRAIN,
    SENSE_COMBINE_PRIM_ENV,
    SENSE_COMBINE_FLAT,
} SenseCombine;

// TP multiplies by these textures' intensity; Fast3D can only blend, so it is baked into alpha.
typedef enum {
    SENSE_BAKE_FLASH,
    SENSE_BAKE_SMUDGE,
    SENSE_BAKE_COUNT,
} SenseBake;

typedef struct {
    SenseCombine combine;
    bool isZTested;
    Color_RGBA8 prim;
    Color_RGBA8 env;
} SenseLook;

typedef struct {
    const WolfTexture* texture;
    Vtx* vertices;
    u32 count;
    u32 capacity;
    bool isOnScreen;
    Vec3f anchor;
    f32 units;
} SenseQuads;

typedef struct {
    Vec3f corners[4];
    f32 uvs[4][2];
    Color_RGBA8 color;
} SenseQuad;

// TP's senses_effect_strength.
f32 GetWolfSensesStrength(void);
// TP's cLib_addCalc, one TP frame.
f32 StepAddCalc(f32* value, f32 target, f32 scale, f32 maxStep, f32 minStep);
// An additive TP blend's amount, as the colour and alpha a source-over blend lerps toward.
Color_RGBA8 ToAdditiveBlend(f32 r, f32 g, f32 b);

bool BeginSenseQuads(PlayState* play, SenseQuads* quads, const WolfTexture* texture, u32 capacity);
// Above the world, under the HUD; corners are clip-space x, y.
bool BeginScreenQuads(PlayState* play, SenseQuads* quads, const WolfTexture* texture, u32 capacity);
void AddSenseQuad(SenseQuads* quads, const SenseQuad* quad);
const WolfTexture* GetBakedSenseTexture(SenseBake bake);
void DrawSenseQuads(PlayState* play, const SenseQuads* quads, const SenseLook* look);

void InitWolfSensesWorld(void);
void StepWolfSensesWorld(PlayState* play);
void DrawWolfSensesWorld(PlayState* play);
void ReleaseWolfSensesWorld(PlayState* play);
void ForgetWolfSensesWorld(void);

#endif
