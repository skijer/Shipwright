#ifndef __NC_BA_1P_H__
#define __NC_BA_1P_H__

#include "../../../../port/include/ultra64.h"
#include "../../player.h"

typedef enum ba1p_mode_e {
    BA1P_MODE_0_OFF,
    BA1P_MODE_1_ENTERING,
    BA1P_MODE_2_ACTIVE,
    BA1P_MODE_3_LEAVING,
    BA1P_MODE_4_LEFT
} Ba1pMode;

/* The first-person camera mode's state (entrypoint_0 reports its 0x54-byte size). */
typedef struct ba1p_s {
    /* 0x00 */ f32 position[3];
    /* 0x0C */ f32 rotation[3];
    /* 0x18 */ f32 targetPosition[3];
    /* 0x24 */ f32 targetRotation[3];
    /* 0x30 */ f32 startPosition[3];
    /* 0x3C */ f32 startRotation[3];
    /* 0x48 */ f32 transition; // counts down from 1 while entering or leaving
    /* 0x4C */ Ba1pMode mode;
    /* 0x50 */ u8 isSmoothed;
    /* 0x51 */ u8 hasNotifiedPlayer;
} Ba1p;

/* The player camera (core2/1EE9AB0) that owns the mode; the mode only reads its first word. */
typedef struct ba1p_camera_s {
    /* 0x00 */ Ba1p *firstPerson;
} Ba1pCamera;

extern void _ncba1p_entrypoint_6(PlayerState *self, f32[3]);
extern void _ncba1p_entrypoint_7(PlayerState *self, f32[3]);
void _ncba1p_entrypoint_8(PlayerState*, f32*);
extern s32 _ncba1p_entrypoint_10(PlayerState* self);

void ncba1p_entrypoint_1(Ba1pCamera *camera);
void ncba1p_entrypoint_3(Ba1pCamera *camera, f32 position[3], f32 rotation[3]);
void ncba1p_entrypoint_5(Ba1pCamera *camera, Ba1pMode mode);
void ncba1p_entrypoint_6(Ba1pCamera *camera, f32 position[3]);
void ncba1p_entrypoint_7(Ba1pCamera *camera, f32 rotation[3]);
Ba1pMode ncba1p_entrypoint_10(Ba1pCamera *camera);
void ncba1p_entrypoint_13(Ba1pCamera *camera, f32 position[3], f32 rotation[3]);

#endif // __NC_BA_1P_H__
