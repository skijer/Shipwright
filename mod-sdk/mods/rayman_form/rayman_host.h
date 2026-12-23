#ifndef RAYMAN_HOST_H
#define RAYMAN_HOST_H

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "align_asset_macro.h"
#include "functions.h"
#include "macros.h"
#include "variables.h"
#include "soh/ModApi/ModApi.h"
#include "soh/ModApi/ModMenu/ModUI.h"

#define RAYMAN_FORM_KEY "rayman_form.rayman"
#define RAYMAN_IS_RANDO IS_RANDO
#define RAYMAN_LINK_HEALTH (gSaveContext.health)
#define RAYMAN_LINK_CAPACITY (gSaveContext.healthCapacity)
// Rayman stands 2.18 Rayman 2 units (metres) to the tips of his hair; at this scale he is a head taller than Link.
#define RAYMAN_GAME_UNITS_PER_METRE 25.0f
#define RAYMAN_HEIGHT 55.0f
#define RAYMAN_PI 3.14159265f
#define RAYMAN_BINANG_PER_RADIAN (32768.0f / RAYMAN_PI)
#define RAYMAN_GAME_FPS 20.0f
// Actor_UpdatePos moves an actor by 1.5 times its velocity each 20 fps frame, so velocities are game units per 1/30 s;
// gravity and speed steps are added once a frame.
#define METRES_PER_SECOND(speed) ((speed) * RAYMAN_GAME_UNITS_PER_METRE / 30.0f)
#define METRES_PER_SECOND_SQUARED(acceleration) ((acceleration) * RAYMAN_GAME_UNITS_PER_METRE / 600.0f)

static inline float Rayman_GetDeltaSeconds(void) {
    const int32_t updateRate = (R_UPDATE_RATE > 0) ? R_UPDATE_RATE : 3;

    return updateRate / 60.0f;
}

static inline uint16_t Rayman_ReadU16(const uint8_t* bytes) {
    return (uint16_t)((bytes[0] << 8) | bytes[1]);
}

static inline int16_t Rayman_ReadS16(const uint8_t* bytes) {
    return (int16_t)Rayman_ReadU16(bytes);
}

static inline uint32_t Rayman_ReadU32(const uint8_t* bytes) {
    return ((uint32_t)bytes[0] << 24) | ((uint32_t)bytes[1] << 16) | ((uint32_t)bytes[2] << 8) | bytes[3];
}

static inline float Rayman_ReadF32(const uint8_t* bytes) {
    const uint32_t raw = Rayman_ReadU32(bytes);
    float value;

    memcpy(&value, &raw, sizeof(value));
    return value;
}

#endif
