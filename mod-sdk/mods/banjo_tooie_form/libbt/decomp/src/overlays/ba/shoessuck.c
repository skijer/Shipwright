#include "../../../../port/generated/entrypoints.h"
#undef _bashoessuck_entrypoint_0
#define bashoessuck_entrypoint_0 bashoessuck_entrypoint_0_shared
#undef _bashoessuck_entrypoint_1
#define bashoessuck_entrypoint_1 bashoessuck_entrypoint_1_shared
#undef _bashoessuck_entrypoint_2
#define bashoessuck_entrypoint_2 bashoessuck_entrypoint_2_shared
#undef _bashoessuck_entrypoint_3
#define bashoessuck_entrypoint_3 bashoessuck_entrypoint_3_shared
#undef _bashoessuck_entrypoint_4
#define bashoessuck_entrypoint_4 bashoessuck_entrypoint_4_shared
#undef _bashoessuck_entrypoint_5
#define bashoessuck_entrypoint_5 bashoessuck_entrypoint_5_shared

#include "../../../include/common.h"
#include "../../../include/ba/shoessuck.h"
#include "../../../include/ba/move/spline.h"
#include "../../../include/ba/physics.h"
#include "../../../include/ba/roll.h"
#include "../../../include/ba/shoes.h"
#include "../../../include/ba/yaw.h"
#include "../../../include/bs.h"
#include "../../../include/ch/clockworkmouse.h"
#include "../../../include/core1/1E2B200.h"
#include "../../../include/core2/1E6F080.h"
#include "../../../include/core2/1E75710.h"
#include "../../../include/core2/1E75920.h"
#include "../../../include/core2/1EA0210.h"
#include "../../../include/core2/1EA1270.h"
#include "../../../include/core2/1EAF950.h"
#include "../../../include/core2/1EC8070.h"
#include "../../../include/core2/1ECB0F0.h"
#include "../../../include/core2/1ECB9F0.h"
#include "../../../include/gc/cubesearch.h"
#include "../../../include/gl/splinefind.h"
#include "../../../include/gs/propctrl.h"

typedef struct {
    f32 start[3];
    f32 end[3];
} BaShoesSuckProbe;

extern BaShoesSuckProbe D_80800740_bashoessuck[8];
extern s32 D_80800800_bashoessuck[];

s32 func_80092BC4(PlayerState *self);
void func_800932BC(PlayerState *self, f32 pitch);
void func_800932CC(PlayerState *self, s32 is_sucked);
f32 func_800F1C98(f32 a[3], f32 b[3]);
f32 func_800C82CC(Unk800C7A68 *spline, f32 position[3]);
Prop *_gccubesearch_entrypoint_5(s32 *prop_ids, f32 position[3]);
s32 _bashoes_entrypoint_9(PlayerState *self);
void _bashoes_entrypoint_10(PlayerState *self, f32 arg1);
void _bashoes_entrypoint_11(PlayerState *self, s8 arg1);

static void bashoessuck_sampleSplinePoint(Unk800C7A68 *spline, f32 progress, f32 point[3]) {
    func_800C7A68(spline, progress, point);
}

s32 bashoessuck_entrypoint_0(PlayerState *self, f32 wall_normal[3]) {
    f32 position[3];
    f32 start[3];
    f32 end[3];
    f32 normal[3];
    BaShoesSuckProbe *probe;
    s32 i;

    player_getCoords(self, position);
    for (probe = D_80800740_bashoessuck; probe != D_80800740_bashoessuck + 8; probe++) {
        for (i = 0; i < 3; i++) {
            start[i] = probe->start[i] + position[i];
        }
        for (i = 0; i < 3; i++) {
            end[i] = probe->end[i] + position[i];
        }
        if (func_800C6A7C(start, end, normal, 0x20020) && normal[1] < 0.8f) {
            ml_vec3f_copy(wall_normal, normal);
            return TRUE;
        }
    }
    ml_vec3f_assign_value(wall_normal, 0.0f, 1.0f, 0.0f);
    return FALSE;
}

void bashoessuck_entrypoint_1(PlayerState *self, f32 position[3]) {
    Prop *prop;

    player_getCoords(self, position);
    prop = _gccubesearch_entrypoint_1(0x16D, position);
    if (prop != NULL) {
        _gspropctrl_entrypoint_11(prop, position);
    }
}

void bashoessuck_entrypoint_2(PlayerState *self) {
    func_800932CC(self, FALSE);
    func_8009BF5C(self, 0.0f);
    baroll_setIdeal(self, 0.0f);
    func_800961AC(self, 1);
}

void bashoessuck_entrypoint_3(PlayerState *self) {
    func_800961AC(self, 0xA);
}

void bashoessuck_entrypoint_4(PlayerState *self) {
    s32 is_upside_down = func_80092BC4(self);
    f32 yaw_vector[3];
    f32 spline_normal[3];
    f32 wall_normal[3];
    f32 projected[3];
    f32 along_wall[3];
    f32 up[3];
    f32 flat_normal[3];
    f32 wall_axis[3];
    f32 rotated[3];
    f32 pitch;
    f32 roll;
    f32 yaw;

    func_800932CC(self, FALSE);
    if (!_bamovespline_entrypoint_4(self)) {
        ml_vec3f_assign_value(yaw_vector, 0.0f, func_8009BB18(self), 0.0f);
        yaw_setIdeal(self, yaw_vector[1]);
        return;
    }
    _bamovespline_entrypoint_0(self, spline_normal);
    if (!bashoessuck_entrypoint_0(self, wall_normal)) {
        return;
    }
    func_800932CC(self, TRUE);
    _bashoes_entrypoint_10(self, 1.0f);
    ml_getScaledVec3f(projected, wall_normal, ml_vec3f_dot_product(spline_normal, wall_normal));
    ml_getdiff_vec3f(along_wall, spline_normal, projected);
    // libbt: a trail running straight into the wall it climbed (over the top edge) leaves no direction along the
    // wall, and the yaw below would divide zero by zero; the player then stands upright facing along the trail.
    if (ml_vec3f_dot_product(along_wall, along_wall) < 0.0001f) {
        f32 origin[3] = { 0.0f, 0.0f, 0.0f };

        func_800932CC(self, FALSE);
        func_800932BC(self, 0.0f);
        func_8009BF5C(self, 0.0f);
        func_800F1E6C(origin, spline_normal, &yaw);
        yaw_setIdeal(self, yaw);
        return;
    }
    ml_vec3f_assign_value(up, 0.0f, 1.0f, 0.0f);
    if (wall_normal[1] > 0.99f) {
        yaw = 0.0f;
        pitch = 0.0f;
        roll = 0.0f;
    } else {
        ml_vec3f_assign_value(flat_normal, wall_normal[0], 0.0f, wall_normal[2]);
        func_800F1EA4(flat_normal, &pitch);
        roll = func_80013AAC(func_800F1C98(up, wall_normal));
        ml_vec3f_cross_product(wall_axis, up, flat_normal);
        yaw = (func_80013AAC(func_800F1C98(along_wall, wall_axis)) - 90.0f) + 180.0f;
        if (along_wall[1] < 0.0f) {
            yaw = 180.0f - yaw;
        }
        func_800EF934(rotated, along_wall, -pitch);
        if (rotated[0] < 0.0f) {
            yaw = 360.0f - yaw;
        }
    }
    if (is_upside_down && func_8009BB18(self) > 180.0f) {
        yaw += 180.0f;
    }
    func_800932BC(self, pitch);
    func_8009BF5C(self, roll);
    yaw_setIdeal(self, yaw);
    baroll_setIdeal(self, 0.0f);
    if (!is_upside_down) {
        yaw_applyIdeal(self);
    }
}

s32 bashoessuck_entrypoint_5(PlayerState *self, f32 spline_end[3]) {
    f32 velocity[3];
    f32 yaw;
    f32 prop_position[3];
    f32 position[3];
    f32 closest_point[3];
    f32 progress;
    f32 target_yaw;
    f32 height_difference;
    Prop *prop;
    Unk800C7A68 *spline;
    s32 spline_id;

    if (_bashoes_entrypoint_9(self)) {
        return FALSE;
    }
    func_8009BB24(self, velocity);
    velocity[1] = 0.0f;
    if (ml_vec3f_magnitude_sq(velocity) < 1.0f) {
        return FALSE;
    }
    yaw = yaw_get(self);
    prop = _gccubesearch_entrypoint_5(D_80800800_bashoessuck, spline_end);
    if (prop == NULL) {
        return FALSE;
    }
    _gspropctrl_entrypoint_11(prop, prop_position);
    spline_id = _glsplinefind_entrypoint_3(prop_position);
    bashoessuck_sampleSplinePoint(func_800D7520(spline_id), 1.0f, spline_end);
    prop = _gccubesearch_entrypoint_5(D_80800800_bashoessuck, spline_end);
    if (prop == NULL) {
        return FALSE;
    }
    switch (prop->PropID) {
        case 0x16B:
            _bashoes_entrypoint_11(self, 1);
            break;

        case 0x16C:
            _bashoes_entrypoint_11(self, 2);
            break;

        default:
            break;
    }
    player_getCoords(self, position);
    spline = func_800D7520(spline_id);
    progress = func_800C82CC(spline, position);
    bashoessuck_sampleSplinePoint(spline, progress, closest_point);
    if (ml_vec3f_distance_sq(position, closest_point) < 1764.0f) {
        baphysics_set_type(self, 0x12);
        _bamovespline_entrypoint_7(self, spline_id);
        _bamovespline_entrypoint_9(self, progress);
        return TRUE;
    }
    func_800F1E6C(position, prop_position, &target_yaw);
    if (mlAbsF(func_800F1DCC(target_yaw, yaw)) > 45.0f) {
        return FALSE;
    }
    height_difference = position[1] - prop_position[1];
    if (mlAbsF(height_difference) > 20.0f) {
        return FALSE;
    }
    if (func_800EFB8C(position, prop_position) < height_difference) {
        return FALSE;
    }
    baphysics_set_type(self, 0x12);
    _bamovespline_entrypoint_7(self, spline_id);
    _bamovespline_entrypoint_8(self);
    return TRUE;
}
