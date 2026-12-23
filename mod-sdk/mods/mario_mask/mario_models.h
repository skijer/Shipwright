#ifndef MARIO_MODELS_H
#define MARIO_MODELS_H

#include <stdbool.h>

#include "mario_host.h"
#include "mario_painter.h"

typedef enum MarioModel {
    MARIO_MODEL_WING_CAP_BOX,
    MARIO_MODEL_METAL_CAP_BOX,
    MARIO_MODEL_VANISH_CAP_BOX,
    MARIO_MODEL_CAP,
    MARIO_MODEL_SHELL,
    MARIO_MODEL_COUNT
} MarioModel;

// A model of the player's SM64 ROM at the current matrix, in SM64 units; false without the ROM.
bool MarioModels_Draw(PlayState* play, MarioModel model);
// The same, centred and as large as a native get-item.
bool MarioModels_DrawGetItem(PlayState* play, MarioModel model);
// Its triangles for the icon painter; 0 without the ROM.
int32_t MarioModels_Collect(MarioModel model, MarioPaintTriangle* out, int32_t capacity);

#endif
