#include "../../../../port/generated/entrypoints.h"
#undef _bahitspline_entrypoint_0
#define bahitspline_entrypoint_0 bahitspline_entrypoint_0_shared
#undef _bahitspline_entrypoint_1
#define bahitspline_entrypoint_1 bahitspline_entrypoint_1_shared
#undef _bahitspline_entrypoint_2
#define bahitspline_entrypoint_2 bahitspline_entrypoint_2_shared

#include "../../../include/ba/hitspline.h"
#include "../../../include/bs.h"
#include "../../../include/core2/1E6F080.h"
#include "../../../include/core2/1E75920.h"
#include "../../../include/core2/1EA0210.h"
#include "../../../include/core2/1EC8070.h"

s32 func_800FAB50(f32 start[3], f32 end[3], f32 normal[3], s32 surface_flags, f32 radius);

void bahitspline_entrypoint_0(PlayerState *self) {
    f32 height_offset;
    f32 radius;
    f32 position[3];
    f32 center[3];
    f32 normal[3];
    f32 probe_end[3];
    f32 resolved_center[3];
    s32 surface_flags;
    f32 offset[3];

    func_80095870(self, &height_offset, &radius);
    player_getCoords(self, position);
    ml_vec3f_assign_value(center, position[0], position[1] + height_offset, position[2]);
    ml_vec3f_copy(resolved_center, center);
    surface_flags = func_8009588C(self);
    if (!func_800C6C94(resolved_center, radius, normal, surface_flags)) {
        return;
    }
    ml_getScaledVec3f(offset, normal, radius * 1.01f);
    ml_vec3f_sum(probe_end, resolved_center, offset);
    if (func_800FAB50(probe_end, resolved_center, normal, surface_flags, radius)) {
        ml_getdiff_vec3f(offset, resolved_center, center);
        ml_vec3f_add(position, offset);
        player_setCoords(self, position);
        func_8009C21C(self);
    }
}

void bahitspline_entrypoint_1(PlayerState *self) {}

void bahitspline_entrypoint_2(PlayerState *self) {}
