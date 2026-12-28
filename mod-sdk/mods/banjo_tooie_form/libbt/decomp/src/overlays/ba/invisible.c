#include "../../../../port/generated/entrypoints.h"
#undef _bainvisible_entrypoint_0
#define bainvisible_entrypoint_0 bainvisible_entrypoint_0_shared
#undef _bainvisible_entrypoint_1
#define bainvisible_entrypoint_1 bainvisible_entrypoint_1_shared
#undef _bainvisible_entrypoint_2
#define bainvisible_entrypoint_2 bainvisible_entrypoint_2_shared
#undef _bainvisible_entrypoint_3
#define bainvisible_entrypoint_3 bainvisible_entrypoint_3_shared
#undef _bainvisible_entrypoint_4
#define bainvisible_entrypoint_4 bainvisible_entrypoint_4_shared
#undef _bainvisible_entrypoint_5
#define bainvisible_entrypoint_5 bainvisible_entrypoint_5_shared
#undef _bainvisible_entrypoint_6
#define bainvisible_entrypoint_6 bainvisible_entrypoint_6_shared
#undef _bainvisible_entrypoint_7
#define bainvisible_entrypoint_7 bainvisible_entrypoint_7_shared
#undef _bainvisible_entrypoint_8
#define bainvisible_entrypoint_8 bainvisible_entrypoint_8_shared
#undef _bainvisible_entrypoint_9
#define bainvisible_entrypoint_9 bainvisible_entrypoint_9_shared

#include "../../../include/common.h"
#include "../../../include/ba/invisible.h"
#include "../../../include/ba/physics.h"
#include "../../../include/ba/statetimer.h"
#include "../../../include/ba/yaw.h"
#include "../../../include/bs.h"
#include "../../../include/ch/clockworkmouse.h"
#include "../../../include/core1/1E2B200.h"
#include "../../../include/core2/1E76CC0.h"
#include "../../../include/core2/1EB2840.h"
#include "../../../include/core2/1EC8070.h"
#include "../../../include/core2/1ECB9F0.h"

f32 func_800F214C(f32 value, f32 threshold);

#define BA_INVISIBLE_LAYER_COUNT 2
#define BA_INVISIBLE_MAX_SORTED_PLAYERS 8

static BaInvisible *bainvisible_get(PlayerState *self) {
    return self->invisible;
}

void func_80800000_bainvisible(PlayerState *self, BaInvisibleLayer *layer, u8 state) {
    BaInvisible *invisible = bainvisible_get(self);
    BaInvisibleLayer *body = &invisible->layers[0];
    BaInvisibleLayer *backpack = &invisible->layers[1];

    layer->state = state;
    switch (state) {
        case BA_INVISIBLE_STATE_0_VISIBLE:
            if (body->state == BA_INVISIBLE_STATE_0_VISIBLE && backpack->state == BA_INVISIBLE_STATE_0_VISIBLE) {
                func_8009ADF0(self, 0xC, 0);
            }
            break;

        case BA_INVISIBLE_STATE_1_APPEAR:
            layer->hasLimits = FALSE;
            layer->targetAlpha = 1.0f;
            break;

        case BA_INVISIBLE_STATE_2_START:
            if (func_8009AD78(self, 0xC)) {
                break;
            }
            func_8009ADF0(self, 0xC, 1);
            bainvisible_entrypoint_1(self, 750.0f, 135.0f);
            func_8009BC08(self, bainvisible_get(self)->lastPosition);
            bainvisible_get(self)->lastYaw = yaw_get(self);
            backpack->hasLimits = FALSE;
            backpack->alpha = 1.0f;
            backpack->delay = 0.67f;
            body->hasLimits = FALSE;
            body->alpha = 1.0f;
            body->delay = 0.67f;
            bainvisible_get(self)->motion = 0.0f;
            func_808001BC_bainvisible(self);
            break;

        case BA_INVISIBLE_STATE_3_INVISIBLE:
            if (layer == body) {
                func_8009DBF0(self, 0x65E, 1.0f);
            }
            break;

        case BA_INVISIBLE_STATE_4_FADE:
            if (!func_8009AD78(self, 0xC)) {
                func_8009ADF0(self, 0xC, 1);
                backpack->alpha = 1.0f;
                body->alpha = 1.0f;
            }
            layer->fadeStartAlpha = layer->alpha;
            layer->fadeElapsed = 0.0f;
            break;

        default:
            break;
    }
}

static f32 bainvisible_getNormalizedRate(f32 rate, f32 max_rate) {
    return (max_rate < rate) ? 1.0f : rate / max_rate;
}

void func_808001BC_bainvisible(PlayerState *self) {
    BaInvisible *invisible = bainvisible_get(self);
    f32 inverse_delta = 1.0f / time_getDelta();
    f32 position[3];
    f32 speed_factor;
    f32 turn_factor;
    f32 yaw;
    f32 motion;
    BaInvisibleLayer *layer;

    func_8009BC08(self, position);
    speed_factor = func_800EFB8C(position, invisible->lastPosition) * inverse_delta;
    ml_vec3f_copy(invisible->lastPosition, position);
    speed_factor = bainvisible_getNormalizedRate(speed_factor, invisible->maxSpeed);
    yaw = yaw_get(self);
    turn_factor = mlAbsF(ml_absNormalizeAngle_f(yaw - invisible->lastYaw));
    invisible->lastYaw = yaw;
    turn_factor = bainvisible_getNormalizedRate(turn_factor * inverse_delta, invisible->maxTurnRate);
    motion = (turn_factor < speed_factor) ? speed_factor : turn_factor;
    invisible->motion = motion;
    if (invisible->layers[0].state == BA_INVISIBLE_STATE_3_INVISIBLE) {
        invisible->layers[0].targetAlpha = (0.255f * motion) + 0.074999996f;
    }
    if (invisible->layers[1].state == BA_INVISIBLE_STATE_3_INVISIBLE) {
        invisible->layers[1].targetAlpha = (0.19999999f * motion) + 0.39999998f;
    }
    for (layer = invisible->layers; layer != invisible->layers + BA_INVISIBLE_LAYER_COUNT; layer++) {
        if (!layer->hasLimits) {
            continue;
        }
        if (layer->targetAlpha < layer->minAlpha) {
            layer->targetAlpha = layer->minAlpha;
        }
        if (layer->maxAlpha < layer->targetAlpha) {
            layer->targetAlpha = layer->maxAlpha;
        }
    }
}

s32 func_808003AC_bainvisible(BaInvisibleLayer *layer) {
    f32 difference = layer->targetAlpha - layer->alpha;

    layer->alpha += difference * 0.25f;
    return func_800F214C(difference, 0.01f) == 0.0f;
}

s32 bainvisible_entrypoint_0(void) {
    return sizeof(BaInvisible);
}

void bainvisible_entrypoint_1(PlayerState *self, f32 max_speed, f32 max_turn_rate) {
    bainvisible_get(self)->maxSpeed = max_speed;
    bainvisible_get(self)->maxTurnRate = max_turn_rate;
}

f32 bainvisible_entrypoint_2(PlayerState *self, u8 layer_index) {
    return bainvisible_get(self)->layers[layer_index].alpha;
}

static void bainvisible_setAllLayersState(PlayerState *self, u8 state) {
    BaInvisibleLayer *layers = bainvisible_get(self)->layers;

    func_80800000_bainvisible(self, &layers[0], state);
    func_80800000_bainvisible(self, &layers[1], state);
}

void bainvisible_entrypoint_3(PlayerState *self) {
    bainvisible_setAllLayersState(self, BA_INVISIBLE_STATE_1_APPEAR);
    bastatetimer_clear(self, BA_STATE_TIMER_ID_9_UNKNOWN);
}

void bainvisible_entrypoint_4(PlayerState *self) {
    bainvisible_setAllLayersState(self, BA_INVISIBLE_STATE_0_VISIBLE);
    bastatetimer_clear(self, BA_STATE_TIMER_ID_9_UNKNOWN);
}

void bainvisible_entrypoint_5(PlayerState *self, f32 duration) {
    bainvisible_setAllLayersState(self, BA_INVISIBLE_STATE_2_START);
    bastatetimer_set(self, BA_STATE_TIMER_ID_9_UNKNOWN, duration);
}

static void bainvisible_updateLayer(PlayerState *self, BaInvisibleLayer *layer) {
    f32 fade_progress;

    switch (layer->state) {
        case BA_INVISIBLE_STATE_1_APPEAR:
            if (func_808003AC_bainvisible(layer)) {
                func_80800000_bainvisible(self, layer, BA_INVISIBLE_STATE_0_VISIBLE);
            }
            break;

        case BA_INVISIBLE_STATE_2_START:
            layer->delay -= time_getDelta();
            if (layer->delay < 0.0f) {
                func_80800000_bainvisible(self, layer, BA_INVISIBLE_STATE_3_INVISIBLE);
            }
            break;

        case BA_INVISIBLE_STATE_3_INVISIBLE:
            func_808003AC_bainvisible(layer);
            if (bastatetimer_isDone(self, BA_STATE_TIMER_ID_9_UNKNOWN)) {
                func_80800000_bainvisible(self, layer, BA_INVISIBLE_STATE_1_APPEAR);
                func_8009DBF0(self, 0x65D, 1.0f);
            }
            if (layer->hasLimits) {
                layer->limitTimer -= time_getDelta();
                if (layer->limitTimer <= 0.0f) {
                    layer->hasLimits = FALSE;
                }
            }
            break;

        case BA_INVISIBLE_STATE_4_FADE:
            layer->fadeElapsed += time_getDelta();
            fade_progress = (layer->fadeElapsed < layer->fadeDuration) ? layer->fadeElapsed / layer->fadeDuration : 1.0f;
            layer->alpha = layer->fadeStartAlpha + (layer->fadeTargetAlpha - layer->fadeStartAlpha) * fade_progress;
            break;

        default:
            break;
    }
}

void bainvisible_entrypoint_6(PlayerState *self) {
    s32 i;

    if (bainvisible_get(self)->layers[0].state == BA_INVISIBLE_STATE_3_INVISIBLE) {
        func_808001BC_bainvisible(self);
    }
    for (i = 0; i < BA_INVISIBLE_LAYER_COUNT; i++) {
        bainvisible_updateLayer(self, &bainvisible_get(self)->layers[i]);
    }
}

static void bainvisible_setLayerLimits(BaInvisibleLayer *layer, f32 min_alpha, f32 max_alpha, f32 duration) {
    layer->hasLimits = duration != 0.0f;
    layer->limitTimer = duration;
    layer->minAlpha = min_alpha;
    layer->maxAlpha = max_alpha;
}

void bainvisible_entrypoint_7(PlayerState *self, s32 layer_mask, f32 min_alpha, f32 max_alpha, f32 duration) {
    if (layer_mask & 1) {
        bainvisible_setLayerLimits(&bainvisible_get(self)->layers[0], min_alpha, max_alpha, duration);
    }
    if (layer_mask & 2) {
        bainvisible_setLayerLimits(&bainvisible_get(self)->layers[1], min_alpha, max_alpha, duration);
    }
}

void func_808007CC_bainvisible(PlayerState *self, BaInvisibleLayer *layer, f32 target_alpha, f32 duration) {
    func_80800000_bainvisible(self, layer, BA_INVISIBLE_STATE_4_FADE);
    layer->fadeTargetAlpha = target_alpha;
    layer->fadeDuration = duration;
}

void bainvisible_entrypoint_8(PlayerState *self, s32 layer_mask, f32 target_alpha, f32 duration) {
    if (layer_mask & 1) {
        func_808007CC_bainvisible(self, &bainvisible_get(self)->layers[0], target_alpha, duration);
    }
    if (layer_mask & 2) {
        func_808007CC_bainvisible(self, &bainvisible_get(self)->layers[1], target_alpha, duration);
    }
}

void bainvisible_entrypoint_9(PlayerState **players, s32 count, f32 origin[3]) {
    f32 distances[BA_INVISIBLE_MAX_SORTED_PLAYERS];
    f32 position[3];
    f32 distance;
    PlayerState *player;
    s32 i;
    s32 j;

    for (i = 0; i < count; i++) {
        func_8009BC08(players[i], position);
        distance = func_800EFC7C(position, origin);
        player = players[i];
        for (j = i; j > 0 && distances[j - 1] < distance; j--) {
            players[j] = players[j - 1];
            distances[j] = distances[j - 1];
        }
        players[j] = player;
        distances[j] = distance;
    }
}
