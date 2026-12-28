#ifndef TOOIE_HOST_H
#define TOOIE_HOST_H

#include "align_asset_macro.h"
#include "functions.h"
#include "macros.h"
#include "variables.h"
#include "soh/ModApi/ModApi.h"
#include "soh/ModApi/ModMenu/ModUI.h"
#include "libbt.h"

#define TOOIE_FORM_KEY "banjo_tooie_form.banjo"
// Banjo stands about 122 Banjo-Tooie units tall; at this scale he matches Link.
#define TOOIE_GAME_UNITS_PER_BT_UNIT 0.4f
#define TOOIE_BT_UNITS_PER_GAME_UNIT 2.5f
#define TOOIE_BINANG_PER_DEGREE (65536.0f / 360.0f)
#define TOOIE_RADIANS_PER_DEGREE (3.14159265f / 180.0f)

static inline float Tooie_GetDeltaSeconds(void) {
    const int32_t updateRate = (R_UPDATE_RATE > 0) ? R_UPDATE_RATE : 3;

    return updateRate / 60.0f;
}

static inline Vec3f Tooie_ToGameUnits(const float position[3]) {
    const Vec3f game = { position[0] * TOOIE_GAME_UNITS_PER_BT_UNIT, position[1] * TOOIE_GAME_UNITS_PER_BT_UNIT,
                         position[2] * TOOIE_GAME_UNITS_PER_BT_UNIT };

    return game;
}

static inline void Tooie_ToTooieUnits(Vec3f position, float out[3]) {
    out[0] = position.x * TOOIE_BT_UNITS_PER_GAME_UNIT;
    out[1] = position.y * TOOIE_BT_UNITS_PER_GAME_UNIT;
    out[2] = position.z * TOOIE_BT_UNITS_PER_GAME_UNIT;
}

#endif
