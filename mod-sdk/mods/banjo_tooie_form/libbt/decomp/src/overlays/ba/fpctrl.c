#include "../../../../port/generated/entrypoints.h"
#undef _bafpctrl_entrypoint_0
#define bafpctrl_entrypoint_0 bafpctrl_entrypoint_0_shared
#undef _bafpctrl_entrypoint_1
#define bafpctrl_entrypoint_1 bafpctrl_entrypoint_1_shared
#undef _bafpctrl_entrypoint_2
#define bafpctrl_entrypoint_2 bafpctrl_entrypoint_2_shared
#undef _bafpctrl_entrypoint_3
#define bafpctrl_entrypoint_3 bafpctrl_entrypoint_3_shared
#undef _bafpctrl_entrypoint_4
#define bafpctrl_entrypoint_4 bafpctrl_entrypoint_4_shared
#undef _bafpctrl_entrypoint_5
#define bafpctrl_entrypoint_5 bafpctrl_entrypoint_5_shared
#undef _bafpctrl_entrypoint_6
#define bafpctrl_entrypoint_6 bafpctrl_entrypoint_6_shared
#undef _bafpctrl_entrypoint_7
#define bafpctrl_entrypoint_7 bafpctrl_entrypoint_7_shared
#undef _bafpctrl_entrypoint_8
#define bafpctrl_entrypoint_8 bafpctrl_entrypoint_8_shared
#undef _bafpctrl_entrypoint_9
#define bafpctrl_entrypoint_9 bafpctrl_entrypoint_9_shared
#undef _bafpctrl_entrypoint_10
#define bafpctrl_entrypoint_10 bafpctrl_entrypoint_10_shared
#undef _bafpctrl_entrypoint_11
#define bafpctrl_entrypoint_11 bafpctrl_entrypoint_11_shared
#undef _bafpctrl_entrypoint_12
#define bafpctrl_entrypoint_12 bafpctrl_entrypoint_12_shared
#undef _bafpctrl_entrypoint_13
#define bafpctrl_entrypoint_13 bafpctrl_entrypoint_13_shared
#undef _bafpctrl_entrypoint_14
#define bafpctrl_entrypoint_14 bafpctrl_entrypoint_14_shared
#undef _bafpctrl_entrypoint_15
#define bafpctrl_entrypoint_15 bafpctrl_entrypoint_15_shared
#undef _bafpctrl_entrypoint_16
#define bafpctrl_entrypoint_16 bafpctrl_entrypoint_16_shared
#undef _bafpctrl_entrypoint_17
#define bafpctrl_entrypoint_17 bafpctrl_entrypoint_17_shared
#undef _bafpctrl_entrypoint_18
#define bafpctrl_entrypoint_18 bafpctrl_entrypoint_18_shared
#undef _bafpctrl_entrypoint_19
#define bafpctrl_entrypoint_19 bafpctrl_entrypoint_19_shared

#include "../../../include/common.h"
#include "../../../include/ba/egg/aim.h"
#include "../../../include/ba/flag.h"
#include "../../../include/ba/fpctrl.h"
#include "../../../include/ba/key.h"
#include "../../../include/ba/physics.h"
#include "../../../include/ba/roll.h"
#include "../../../include/ba/stick.h"
#include "../../../include/ba/yaw.h"
#include "../../../include/ba/drone.h"
#include "../../../include/bs/drone/look.h"
#include "../../../include/core2/1E66990.h"
#include "../../../include/core2/1E691A0.h"
#include "../../../include/core2/1E6B900.h"
#include "../../../include/core2/1E72EA0.h"
#include "../../../include/core2/1E75710.h"
#include "../../../include/core2/1E76500.h"
#include "../../../include/core2/1E77A20.h"
#include "../../../include/core2/1E7D460.h"
#include "../../../include/core2/1E7E9A0.h"
#include "../../../include/core2/1EA0690.h"
#include "../../../include/core2/1EB2840.h"
#include "../../../include/core2/1EC8070.h"
#include "../../../include/core2/1ECA640.h"
#include "../../../include/core2/1ECD170.h"
#include "../../../include/core2/1ECE0B0.h"
#include "../../../include/core2/1EE7080.h"
#include "../../../include/core2/1EE9AB0.h"
#include "../../../include/nc/ba/1p.h"

#define FPCTRL_FLAG_KEEP_ROTATION 0x1
#define FPCTRL_FLAG_BLOCK_EXIT 0x2
#define FPCTRL_FLAG_BLOCK_AIM 0x4
#define FPCTRL_FLAG_SNAP_VIEW 0x8

extern s32 D_808010A0_bafpctrl[];
extern s32 D_808010B0_bafpctrl[];
extern s32 D_808010C0_bafpctrl[];
extern s32 D_808010D0_bafpctrl[];

s32 func_8008FF94(void);
f32 func_800139F8(f32 degrees);
void func_800C51A4(s32 camera, f32 scale);
void func_800F3E84(PlayerState* self, f32 rotation[3]);
void func_800A3544(PlayerState* self, s32 arg1);
void func_800A4EC8(PlayerState* self);
f32 _ncba1p_entrypoint_11(PlayerState* self);
void _ncba1p_entrypoint_12(PlayerState* self, f32 arg1);
void _baeggaim_entrypoint_3(PlayerState* self);
u8 _baeggcursor_entrypoint_2(PlayerState* self);
void _baeggcursor_entrypoint_6(PlayerState* self, s32 enabled);
void _plcamera_entrypoint_0(s32 playerId);

s32 bafpctrl_entrypoint_4(PlayerState* self);
u8 bafpctrl_entrypoint_6(PlayerState* self);
void bafpctrl_entrypoint_9(PlayerState* self, s32 arg1);
void bafpctrl_entrypoint_10(PlayerState* self, s32 arg1);
void bafpctrl_entrypoint_13(PlayerState* self, s32 enabled);
void bafpctrl_entrypoint_14(PlayerState* self, s32 mode);
f32 bafpctrl_entrypoint_3(PlayerState* self);

s32 bafpctrl_entrypoint_0()
{
    return 0x1C;
}

s32 func_80800008_bafpctrl(PlayerState* self)
{
    if (bakey_pressed(self, BUTTON_C_UP) && bafpctrl_entrypoint_6(self) && !(BAFPCTRL_STATE(self)->flags & FPCTRL_FLAG_BLOCK_EXIT))
    {
        return 1;
    }
    if (player_inWater(self))
    {
        return activePlayer_getTransformation() == TRANSFORM_1_BK && func_8008FF94() == 0;
    }
    if (func_8008DF8C(self, 0x19))
    {
        return 0;
    }
    return bafpctrl_entrypoint_4(self) == 1;
}

void func_808000DC_bafpctrl(PlayerState* self, f32 scale, f32 fov)
{
    BAFPCTRL_STATE(self)->fov = fov;
    func_800C51A4(func_800A4C68(self), scale);
}

void func_80800114_bafpctrl(PlayerState* self)
{
    f32 fov;

    if (baflag_isTrue(self, 0x3A) || baflag_isTrue(self, 0x2E) || !ability_getValue(ABILITY_2B_AMAZE_O_GAZE_GOGGLES))
    {
        return;
    }
    fov = BAFPCTRL_STATE(self)->fov;
    if (bakey_held(self, BUTTON_C_LEFT) && fov < 40.0f)
    {
        fov += 1.5f;
    }
    if (bakey_held(self, BUTTON_C_RIGHT) && fov > 5.21f)
    {
        fov -= 1.5f;
    }
    func_808000DC_bafpctrl(self, 0.36397022f / func_800139F8(fov * 0.5f), fov);
}

void func_8080022C_bafpctrl(PlayerState* self)
{
    f32 rotation[3];

    func_800F3E84(self, rotation);
    rotation[0] = -func_8009BFCC(self);
    rotation[1] = yaw_getIdeal(self) + 180.0f;
    rotation[2] = -baroll_get(self);
    _ncba1p_entrypoint_7(func_800A4CA8(self), rotation);
}

void func_808002A4_bafpctrl(PlayerState* self)
{
    f32 rotation[3];
    f32 delta;
    f32 speed;

    if (_ncba1p_entrypoint_10(func_800A4CA8(self)) != 2)
    {
        return;
    }
    _ncba1p_entrypoint_8(func_800A4CA8(self), rotation);
    if (!baflag_isTrue(self, 0x25))
    {
        delta = time_getDelta();
        speed = bafpctrl_entrypoint_3(self) * 90.0f;
        rotation[0] -= bastick_getY(self) * speed * delta;
        rotation[1] -= bastick_getX(self) * speed * delta;
        rotation[2] = 0.0f;
        rotation[0] = _bsdronelook_entrypoint_2(rotation[0]);
    }
    _ncba1p_entrypoint_7(func_800A4CA8(self), rotation);
    yaw_setIdeal(self, rotation[1] + 180.0f);
}

void func_808003BC_bafpctrl(PlayerState* self)
{
    f32 rotation[3];

    if (_ncba1p_entrypoint_10(func_800A4CA8(self)) != 2)
    {
        return;
    }
    _ncba1p_entrypoint_8(func_800A4CA8(self), rotation);
    yaw_setIdeal(self, rotation[1] + 180.0f);
}

static void bafpctrl_playAimSfx(PlayerState* self, s32* sfx)
{
    func_8010D930(0xC, func_8009E674(self, 2), NULL, sfx);
}

static s32 bafpctrl_canStartAim(PlayerState* self)
{
    s32 airborne = func_8009E71C(self, 9);
    s32 submerged = func_8009E71C(self, 0xB);
    s32 grounded = !airborne && !submerged;
    s32 hasAirborneAim = ability_getValue(ABILITY_1B_AIRBORNE_EGG_AIM);
    s32 hasSubAquaAim = ability_getValue(ABILITY_1F_SUB_AQUA_EGG_AIM);
    s32 hasEggAim = ability_getValue(ABILITY_16_EGG_AIM);

    if (airborne && hasAirborneAim)
    {
        return TRUE;
    }
    if (submerged && hasSubAquaAim)
    {
        return TRUE;
    }
    return grounded && hasEggAim;
}

void func_80800424_bafpctrl(PlayerState* self, s32 aimState)
{
    BaFpCtrl* fpctrl = BAFPCTRL_STATE(self);
    s32 previousState = fpctrl->aimState;
    s32 canStartAim;

    switch (previousState)
    {
        case 0:
            fpctrl->aimCount = 0;
            break;
        case 2:
            if (aimState == 1)
            {
                bafpctrl_playAimSfx(self, D_808010D0_bafpctrl);
            }
            _baeggaim_entrypoint_1(self);
            break;
        default:
            break;
    }
    BAFPCTRL_STATE(self)->aimState = aimState;
    switch (aimState)
    {
        case 1:
            canStartAim = bafpctrl_canStartAim(self);
            BAFPCTRL_STATE(self)->canAim = previousState == 0 && canStartAim && !(BAFPCTRL_STATE(self)->flags & FPCTRL_FLAG_BLOCK_AIM);
            break;
        case 2:
            fpctrl = BAFPCTRL_STATE(self);
            if (fpctrl->aimCount != 0)
            {
                bafpctrl_playAimSfx(self, D_808010C0_bafpctrl);
            }
            else
            {
                fpctrl->aimCount++;
            }
            _baeggaim_entrypoint_2(self);
            break;
        default:
            break;
    }
}

void func_808005FC_bafpctrl(PlayerState* self, f32 position[3])
{
    f32 offset[3];

    func_800F3BD0(self, 5, position);
    ml_vec3f_getVecFromYaw(offset, yaw_get(self), 5.0f);
    ml_vec3f_add(position, offset);
}

void func_8080064C_bafpctrl(PlayerState* self)
{
    if (!func_8009CC68(self))
    {
        func_8010D930(0xC, func_8009E674(self, 2), NULL, D_808010B0_bafpctrl);
    }
    func_80110C2C(func_800A4CA8(self));
    baflag_clear(self, 0x24);
    baflag_clear(self, 0x25);
    baflag_clear(self, 0x2E);
    baflag_clear(self, BA_FLAG_17_FIRST_PERSON_VIEW);
    baflag_clear(self, 0x3A);
    func_80800424_bafpctrl(self, 0);
    func_808000DC_bafpctrl(self, 1.0f, 40.0f);
}

void func_80800704_bafpctrl(PlayerState* self)
{
    f32 position[3];
    f32 rotation[3];
    f32 target[3];

    if (!(BAFPCTRL_STATE(self)->flags & FPCTRL_FLAG_SNAP_VIEW))
    {
        func_8010D930(0xC, func_8009E674(self, 2), NULL, D_808010A0_bafpctrl);
    }
    func_80110BF0(func_800A4CA8(self));
    func_808005FC_bafpctrl(self, position);
    _ncba1p_entrypoint_6(func_800A4CA8(self), position);
    if (baflag_isTrue(self, 0x25))
    {
        func_80099A7C(self, target);
        _badrone_entrypoint_33(self, target);
        func_800A516C(rotation, target, position);
    }
    else
    {
        func_800F3E84(self, rotation);
        rotation[0] = 0.0f;
        rotation[2] = 0.0f;
        rotation[1] += 180.0f;
    }
    _ncba1p_entrypoint_7(func_800A4CA8(self), rotation);
    yaw_setIdeal(self, rotation[1] + 180.0f);
    if (BAFPCTRL_STATE(self)->flags & FPCTRL_FLAG_SNAP_VIEW)
    {
        yaw_applyIdeal(self);
        _ncba1p_entrypoint_12(func_800A4CA8(self), 0.01f);
    }
    baflag_set(self, BA_FLAG_17_FIRST_PERSON_VIEW);
    BAFPCTRL_STATE(self)->aimState = 0;
    func_80800424_bafpctrl(self, 1);
}

void func_80800880_bafpctrl(PlayerState* self)
{
    if (BAFPCTRL_STATE(self)->flags & FPCTRL_FLAG_KEEP_ROTATION)
    {
        _ncba1p_entrypoint_7(func_800A4CA8(self), BAFPCTRL_STATE(self)->rotation);
    }
}

void func_808008CC_bafpctrl(PlayerState* self)
{
    f32 position[3];

    func_808005FC_bafpctrl(self, position);
    _ncba1p_entrypoint_6(func_800A4CA8(self), position);
}

s32 func_80800904_bafpctrl(PlayerState* self)
{
    return bakey_pressed(self, BUTTON_C_DOWN)
        && ability_getValue(ABILITY_16_EGG_AIM)
        && bafpctrl_entrypoint_6(self)
        && !(BAFPCTRL_STATE(self)->flags & FPCTRL_FLAG_BLOCK_AIM);
}

static void bafpctrl_followView(PlayerState* self)
{
    if (BAFPCTRL_STATE(self)->unk11)
    {
        func_8080022C_bafpctrl(self);
    }
    else
    {
        func_808002A4_bafpctrl(self);
    }
    func_80800880_bafpctrl(self);
    func_808008CC_bafpctrl(self);
}

static void bafpctrl_followAim(PlayerState* self)
{
    if (BAFPCTRL_STATE(self)->unk11)
    {
        func_8080022C_bafpctrl(self);
    }
    else
    {
        func_808003BC_bafpctrl(self);
    }
    func_808008CC_bafpctrl(self);
    func_80800880_bafpctrl(self);
    _baeggaim_entrypoint_3(self);
}

s32 func_80800970_bafpctrl(PlayerState* self)
{
    s32 shouldExit = FALSE;

    switch (BAFPCTRL_STATE(self)->aimState)
    {
        case 1:
            if (func_80800904_bafpctrl(self) || baflag_isTrue(self, 0x24))
            {
                BAFPCTRL_STATE(self)->canAim = TRUE;
            }
            if (BAFPCTRL_STATE(self)->canAim && _baeggcursor_entrypoint_2(self) == 1 && _ncba1p_entrypoint_11(func_800A4CA8(self)) < 0.25f)
            {
                func_80800424_bafpctrl(self, 2);
            }
            else if (func_80800008_bafpctrl(self) && _ncba1p_entrypoint_10(func_800A4CA8(self)) == 2)
            {
                shouldExit = TRUE;
            }
            else if (bafpctrl_entrypoint_6(self))
            {
                bafpctrl_followView(self);
            }
            break;
        case 2:
            func_80094AB4(self);
            if (func_80800904_bafpctrl(self) && _baeggcursor_entrypoint_2(self) == 2)
            {
                if (baflag_isTrue(self, 0x24))
                {
                    shouldExit = TRUE;
                }
                else
                {
                    func_80800424_bafpctrl(self, 1);
                }
            }
            else if (func_80800008_bafpctrl(self))
            {
                shouldExit = TRUE;
            }
            else if (bafpctrl_entrypoint_6(self))
            {
                bafpctrl_followAim(self);
            }
            break;
        default:
            break;
    }
    func_80800114_bafpctrl(self);
    return shouldExit;
}

u8 bafpctrl_entrypoint_1(PlayerState* self)
{
    return BAFPCTRL_STATE(self)->unk11;
}

u8 bafpctrl_entrypoint_2(PlayerState* self)
{
    return BAFPCTRL_STATE(self)->unk12;
}

f32 bafpctrl_entrypoint_3(PlayerState* self)
{
    return ml_map_f(BAFPCTRL_STATE(self)->fov, 10.0f, 40.0f, 0.2f, 1.0f);
}

s32 bafpctrl_entrypoint_4(PlayerState* self)
{
    return BAFPCTRL_STATE(self)->mode;
}

s32 bafpctrl_entrypoint_5(PlayerState* self)
{
    return BAFPCTRL_STATE(self)->aimState == 2;
}

u8 bafpctrl_entrypoint_6(PlayerState* self)
{
    return BAFPCTRL_STATE(self)->enabled;
}

void bafpctrl_entrypoint_7(PlayerState* self)
{
}

void bafpctrl_entrypoint_8(PlayerState* self)
{
    BAFPCTRL_STATE(self)->mode = 0;
    bafpctrl_entrypoint_14(self, 1);
    ml_vec3f_clear(BAFPCTRL_STATE(self)->rotation);
    BAFPCTRL_STATE(self)->flags = 0;
    bafpctrl_entrypoint_9(self, 0);
    bafpctrl_entrypoint_10(self, 0);
    bafpctrl_entrypoint_13(self, 1);
    BAFPCTRL_STATE(self)->fov = 40.0f;
}

void bafpctrl_entrypoint_9(PlayerState* self, s32 arg1)
{
    BAFPCTRL_STATE(self)->unk11 = arg1;
}

void bafpctrl_entrypoint_10(PlayerState* self, s32 arg1)
{
    BAFPCTRL_STATE(self)->unk12 = arg1;
}

void bafpctrl_entrypoint_11(PlayerState* self, s32 flags, s32 set)
{
    if (set)
    {
        BAFPCTRL_STATE(self)->flags |= flags;
        return;
    }
    BAFPCTRL_STATE(self)->flags &= ~flags;
}

void bafpctrl_entrypoint_12(PlayerState* self, f32 rotation[3])
{
    ml_vec3f_copy(BAFPCTRL_STATE(self)->rotation, rotation);
}

void bafpctrl_entrypoint_13(PlayerState* self, s32 enabled)
{
    BAFPCTRL_STATE(self)->enabled = enabled;
    _baeggcursor_entrypoint_6(self, enabled);
}

void bafpctrl_entrypoint_14(PlayerState* self, s32 mode)
{
    switch (BAFPCTRL_STATE(self)->mode)
    {
        case 1:
            if (mode == 1)
            {
                return;
            }
            break;
        case 3:
            func_8080064C_bafpctrl(self);
            break;
        default:
            break;
    }
    BAFPCTRL_STATE(self)->mode = mode;
    switch (mode)
    {
        case 1:
            bafpctrl_entrypoint_9(self, 0);
            bafpctrl_entrypoint_10(self, 0);
            BAFPCTRL_STATE(self)->flags = 0;
            func_8009ADF0(self, 7, 0);
            break;
        case 2:
            func_8009ADF0(self, 7, 1);
            break;
        case 3:
            func_8009ADF0(self, 7, 1);
            func_80800704_bafpctrl(self);
            break;
        default:
            break;
    }
}

s32 func_80800E30_bafpctrl(PlayerState* self)
{
    return bakey_pressed(self, BUTTON_C_UP)
        && bafpctrl_entrypoint_6(self)
        && func_800F6774(self->unk184)
        && _ncba1p_entrypoint_10(func_800A4CA8(self)) != 3;
}

void bafpctrl_entrypoint_15(PlayerState* self)
{
    switch (BAFPCTRL_STATE(self)->mode)
    {
        case 2:
            if (func_80800E30_bafpctrl(self))
            {
                bafpctrl_entrypoint_14(self, 3);
            }
            break;
        case 3:
            if (func_80800970_bafpctrl(self))
            {
                bafpctrl_entrypoint_14(self, 2);
            }
            break;
        default:
            break;
    }
}

void bafpctrl_entrypoint_16(PlayerState* self, s32 mode)
{
    BaFpCtrl* fpctrl = BAFPCTRL_STATE(self);

    if (fpctrl->enabled && fpctrl->mode != 3)
    {
        bafpctrl_entrypoint_14(self, mode);
    }
}

void bafpctrl_entrypoint_17(PlayerState* self)
{
    if (BAFPCTRL_STATE(self)->enabled)
    {
        bafpctrl_entrypoint_14(self, 1);
    }
}

void bafpctrl_entrypoint_18(PlayerState* self, s32 enable)
{
    if (enable)
    {
        bafpctrl_entrypoint_14(self, 2);
        bafpctrl_entrypoint_9(self, 1);
        bafpctrl_entrypoint_10(self, 1);
        func_800947EC(self, 1, 1);
        func_800947EC(self, 2, 1);
        return;
    }
    bafpctrl_entrypoint_14(self, 1);
    func_800947EC(self, 1, 0);
    func_800947EC(self, 2, 0);
}

void bafpctrl_entrypoint_19(PlayerState* self)
{
    if (bafpctrl_entrypoint_4(self) != 3)
    {
        return;
    }
    bafpctrl_entrypoint_14(self, 1);
    func_800A3544(self, 0);
    func_8009337C(self, 1);
    func_800A4EC8(self);
    _plcamera_entrypoint_0(self->unk184);
}
