#include "../../../../../port/generated/entrypoints.h"
#undef _ncba1p_entrypoint_0
#define ncba1p_entrypoint_0 ncba1p_entrypoint_0_shared
#undef _ncba1p_entrypoint_1
#define ncba1p_entrypoint_1 ncba1p_entrypoint_1_shared
#undef _ncba1p_entrypoint_2
#define ncba1p_entrypoint_2 ncba1p_entrypoint_2_shared
#undef _ncba1p_entrypoint_3
#define ncba1p_entrypoint_3 ncba1p_entrypoint_3_shared
#undef _ncba1p_entrypoint_4
#define ncba1p_entrypoint_4 ncba1p_entrypoint_4_shared
#undef _ncba1p_entrypoint_5
#define ncba1p_entrypoint_5 ncba1p_entrypoint_5_shared
#undef _ncba1p_entrypoint_6
#define ncba1p_entrypoint_6 ncba1p_entrypoint_6_shared
#undef _ncba1p_entrypoint_7
#define ncba1p_entrypoint_7 ncba1p_entrypoint_7_shared
#undef _ncba1p_entrypoint_8
#define ncba1p_entrypoint_8 ncba1p_entrypoint_8_shared
#undef _ncba1p_entrypoint_9
#define ncba1p_entrypoint_9 ncba1p_entrypoint_9_shared
#undef _ncba1p_entrypoint_10
#define ncba1p_entrypoint_10 ncba1p_entrypoint_10_shared
#undef _ncba1p_entrypoint_11
#define ncba1p_entrypoint_11 ncba1p_entrypoint_11_shared
#undef _ncba1p_entrypoint_12
#define ncba1p_entrypoint_12 ncba1p_entrypoint_12_shared
#undef _ncba1p_entrypoint_13
#define ncba1p_entrypoint_13 ncba1p_entrypoint_13_shared

#include "../../../../include/nc/ba/1p.h"
#include "../../../../include/core2/1EB2840.h"
#include "../../../../include/core2/1EC8070.h"
#include "../../../../include/core2/1ECA640.h"
#include "../../../../include/core2/1ECB0F0.h"

s32 func_80110840(Ba1pCamera *camera);
void func_80110728(Ba1pCamera *camera, s32 isFirstPerson);
void func_801107F0(Ba1pCamera *camera, f32 position[3]);
void func_80110818(Ba1pCamera *camera, f32 rotation[3]);
void func_80111410(Ba1pCamera *camera, f32 target[3], f32 rotation[3], f32 rollSpeed);
void func_80111590(Ba1pCamera *camera, f32 arg1, f32 arg2, f32 pitchSpeed, f32 yawSpeed);
void func_8011607C(Ba1pCamera *camera, s16 arg1);
void func_801163A0(Ba1pCamera *camera, f32 blend);
s32 _plcamera_entrypoint_1(s32 playerId);
s32 func_800F7B9C(s32 playerId, u32 message);
f32 ml_normalizeAngle_f(f32 angle);

s32 ncba1p_entrypoint_0()
{
    return 0x54;
}

#ifndef NONMATCHING

















#else
static s32 func_80800008_ncba1p(Ba1pCamera *camera, f32 first[3], f32 second[3])
{
    return ml_vec3f_distance(first, second) < 40.0f;
}

static void func_8080004C_ncba1p(Ba1pCamera *camera, u32 message)
{
    s32 playerId = func_80110840(camera);

    if (camera->firstPerson->hasNotifiedPlayer) {
        return;
    }
    func_800F7B9C(playerId, message);
    camera->firstPerson->hasNotifiedPlayer = TRUE;
}

static void func_808000A0_ncba1p(Ba1pCamera *camera, f32 position[3], f32 rotation[3])
{
    Ba1p *view = camera->firstPerson;
    s32 axis;

    timer_reachedZero(&view->transition);
    func_801163A0(camera, view->transition * 1.0f);
    for (axis = 0; axis < 3; axis++) {
        view->position[axis] = func_800F130C(view->transition, 1.0f, 0.0f, view->startPosition[axis], view->targetPosition[axis]);
        view->rotation[axis] = ml_normalizeAngle_f(
            func_800F130C(view->transition, 0.5f, 0.0f, 0.0f, func_800F1DCC(view->targetRotation[axis], view->startRotation[axis]))
            + view->startRotation[axis]);
    }
    if (view->transition == 0.0f) {
        ncba1p_entrypoint_5(camera, BA1P_MODE_2_ACTIVE);
    }
    if (func_80800008_ncba1p(camera, view->position, view->targetPosition)) {
        func_8080004C_ncba1p(camera, 0x62);
    }
    ml_vec3f_copy(position, view->position);
    ml_vec3f_copy(rotation, view->rotation);
}

static void func_80800230_ncba1p(Ba1pCamera *camera, f32 position[3], f32 rotation[3])
{
    Ba1p *view = camera->firstPerson;
    s32 axis;

    timer_reachedZero(&view->transition);
    func_801163A0(camera, 1.0f - view->transition * 1.0f);
    for (axis = 0; axis < 3; axis++) {
        view->position[axis] = func_800F130C(view->transition, 1.0f, 0.0f, view->targetPosition[axis], position[axis]);
        view->rotation[axis] = ml_normalizeAngle_f(
            func_800F130C(view->transition, 1.0f, 0.5f, 0.0f, func_800F1DCC(rotation[axis], view->targetRotation[axis]))
            + view->targetRotation[axis]);
    }
    if (view->transition == 0.0f) {
        ncba1p_entrypoint_5(camera, BA1P_MODE_4_LEFT);
    }
    if (!func_80800008_ncba1p(camera, view->targetPosition, view->position)) {
        func_8080004C_ncba1p(camera, 0x63);
    }
    ml_vec3f_copy(position, camera->firstPerson->position);
    ml_vec3f_copy(rotation, camera->firstPerson->rotation);
}

static void func_808003DC_ncba1p(Ba1pCamera *camera, f32 position[3], f32 rotation[3])
{
    Ba1p *view;

    func_801163A0(camera, 0.0f);
    view = camera->firstPerson;
    ml_vec3f_copy(view->position, view->targetPosition);
    view = camera->firstPerson;
    if (view->isSmoothed) {
        func_80111410(camera, view->targetRotation, view->rotation, 120.0f);
    } else {
        ml_vec3f_copy(view->rotation, view->targetRotation);
    }
    ml_vec3f_copy(position, camera->firstPerson->position);
    ml_vec3f_copy(rotation, camera->firstPerson->rotation);
}

void ncba1p_entrypoint_1(Ba1pCamera *camera)
{
    Ba1p *view;

    if (_plcamera_entrypoint_1(func_80110840(camera)) != 0) {
        return;
    }
    view = camera->firstPerson;
    ml_vec3f_clear(view->position);
    ml_vec3f_clear(view->rotation);
    ml_vec3f_clear(view->targetPosition);
    ml_vec3f_clear(view->targetRotation);
    ml_vec3f_clear(view->startPosition);
    ml_vec3f_clear(view->startRotation);
    view->mode = BA1P_MODE_0_OFF;
    view->isSmoothed = TRUE;
    view->hasNotifiedPlayer = FALSE;
    func_80111590(camera, 10.0f, 20.0f, 120.0f, 300.0f);
}

void ncba1p_entrypoint_2(Ba1pCamera *camera)
{
    f32 position[3];
    f32 rotation[3];

    camera->firstPerson->mode = BA1P_MODE_2_ACTIVE;
    camera->firstPerson->isSmoothed = FALSE;
    ncba1p_entrypoint_3(camera, position, rotation);
}

void ncba1p_entrypoint_3(Ba1pCamera *camera, f32 position[3], f32 rotation[3])
{
    Ba1pMode mode = camera->firstPerson->mode;

    if (mode != BA1P_MODE_4_LEFT && mode != BA1P_MODE_0_OFF) {
        func_8011607C(camera, 0);
        mode = camera->firstPerson->mode;
    }
    switch (mode) {
        case BA1P_MODE_1_ENTERING:
            func_808000A0_ncba1p(camera, position, rotation);
            break;
        case BA1P_MODE_2_ACTIVE:
            func_808003DC_ncba1p(camera, position, rotation);
            break;
        case BA1P_MODE_3_LEAVING:
            func_80800230_ncba1p(camera, position, rotation);
            break;
        default:
            break;
    }
}

void ncba1p_entrypoint_4(Ba1pCamera *camera, s32 isSmoothed)
{
    camera->firstPerson->isSmoothed = isSmoothed;
}

void ncba1p_entrypoint_5(Ba1pCamera *camera, Ba1pMode mode)
{
    Ba1p *view = camera->firstPerson;

    switch (view->mode) {
        case BA1P_MODE_1_ENTERING:
            if (mode != BA1P_MODE_1_ENTERING) {
                func_8080004C_ncba1p(camera, 0x62);
            }
            break;
        case BA1P_MODE_3_LEAVING:
            if (mode != BA1P_MODE_3_LEAVING) {
                func_8080004C_ncba1p(camera, 0x63);
            }
            break;
        default:
            break;
    }
    switch (mode) {
        case BA1P_MODE_1_ENTERING:
            func_80110728(camera, TRUE);
            view = camera->firstPerson;
            if (view->mode == BA1P_MODE_3_LEAVING) {
                ml_vec3f_copy(view->startPosition, view->position);
                ml_vec3f_copy(camera->firstPerson->startRotation, camera->firstPerson->rotation);
            } else {
                func_801107F0(camera, view->position);
                func_80110818(camera, camera->firstPerson->rotation);
                func_801107F0(camera, camera->firstPerson->startPosition);
                func_80110818(camera, camera->firstPerson->startRotation);
            }
            camera->firstPerson->transition = 1.0f;
            camera->firstPerson->hasNotifiedPlayer = FALSE;
            break;
        case BA1P_MODE_3_LEAVING:
            camera->firstPerson->transition = 1.0f;
            camera->firstPerson->hasNotifiedPlayer = FALSE;
            break;
        case BA1P_MODE_4_LEFT:
            func_801163A0(camera, 1.0f);
            func_80110728(camera, FALSE);
            break;
        default:
            break;
    }
    camera->firstPerson->mode = mode;
}

void ncba1p_entrypoint_6(Ba1pCamera *camera, f32 position[3])
{
    ml_vec3f_copy(camera->firstPerson->targetPosition, position);
}

void ncba1p_entrypoint_7(Ba1pCamera *camera, f32 rotation[3])
{
    camera->firstPerson->targetRotation[0] = ml_normalizeAngle_f(rotation[0]);
    camera->firstPerson->targetRotation[1] = ml_normalizeAngle_f(rotation[1]);
    camera->firstPerson->targetRotation[2] = ml_normalizeAngle_f(rotation[2]);
}

void ncba1p_entrypoint_8(Ba1pCamera *camera, f32 rotation[3])
{
    ml_vec3f_copy(rotation, camera->firstPerson->targetRotation);
}

f32 ncba1p_entrypoint_9(Ba1pCamera *camera)
{
    return camera->firstPerson->rotation[1];
}

Ba1pMode ncba1p_entrypoint_10(Ba1pCamera *camera)
{
    return camera->firstPerson->mode;
}

f32 ncba1p_entrypoint_11(Ba1pCamera *camera)
{
    return camera->firstPerson->transition;
}

void ncba1p_entrypoint_12(Ba1pCamera *camera, f32 transition)
{
    camera->firstPerson->transition = transition;
}

void ncba1p_entrypoint_13(Ba1pCamera *camera, f32 position[3], f32 rotation[3])
{
    ml_vec3f_copy(position, camera->firstPerson->position);
    ml_vec3f_copy(rotation, camera->firstPerson->rotation);
}
#endif
