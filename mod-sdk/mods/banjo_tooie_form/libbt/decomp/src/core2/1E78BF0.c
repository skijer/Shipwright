#include "../../../port/generated/entrypoints.h"

#include "../../include/core2/1E78BF0.h"
#include "../../include/bs/jig.h"
#include "../../include/core2/1ECB0F0.h"
#include "../../include/core2/1ED4E30.h"
#include "../../include/core2/1E75710.h"

s32 func_8009F300(void) 
{
    return 0x4;
}

#ifndef NONMATCHING
#else
f32 func_8009F308(PlayerState *arg0) {
    f32 player_position[3];
    f32 camera_position[3];
    f32 yaw;

    player_getCoords(arg0, player_position);
    func_800CA7E4(func_800A4C48(arg0), camera_position);
    func_800F1E6C(player_position, camera_position, &yaw);
    return yaw;
}
#endif

#ifndef NONMATCHING
#else
s32 _badata_entrypoint_24(PlayerState *self);

BanjoStateId func_8009F354(PlayerState *self) {
    BanjoStateId nextState;

    if (baflag_isTrue(self, BA_FLAG_F)) {
        return BS_STATE_0_INVALID;
    }
    baflag_set(self, BA_FLAG_F);
    nextState = _badata_entrypoint_24(self);
    if (bs_getCurrentState(self) != nextState) {
        return nextState;
    }
    return BS_STATE_0_INVALID;
}
#endif











void func_8009FE58(PlayerState* arg0)
{
    func_800A2E18(arg0);
}

#ifndef NONMATCHING
#else
void func_8009FE78(PlayerState *arg0) {
    *arg0->unk12C = 0;
}
#endif

#ifndef NONMATCHING
#else
enum bs_state_e bs_getTypeOfJump(PlayerState *self) {
    if ((bakey_held(self, BUTTON_Z) != 0) && (player_canFlapFlip(self) != 0)) {
        return BS_STATE_12_FLAP_FLIP;
    }
    if ((baflag_isTrue(self, BA_FLAG_2_ON_SPRING_PAD) == 0) && (player_canFly(self) != 0)) {
        return BS_STATE_23_FLIGHT_LAUNCH;
    }
    return BS_STATE_5_JUMP;
}
#endif


#ifndef NONMATCHING
#else
void func_8009FF44(PlayerState *arg0, AssetId arg1, f32 arg2, f32 arg3, f32 arg4, f32 arg5) {
    AnimCtrl *anctrl;

    anctrl = baanim_getAnimCtrlPtr(arg0);
    if (anctrl_getIndex(anctrl) != arg1) {
        anctrl_setIndex(anctrl, arg1);
        anctrl_start(anctrl);
    }
    func_8008CA4C(arg0, BAANIM_UPDATE_2_SCALE_HORZ);
    baanim_setDurationRange(arg0, 0.2345f, 3.9876f);
    func_8008C9F0(arg0, arg2, arg3, arg4, arg5);
}
#endif

#ifndef NONMATCHING
#else
void func_8009FFD8(PlayerState *arg0, enum baanim_update_type_e anim_update_type, enum yaw_type_e yaw_state, s32 arg2, enum ba_physics_type_e arg3) {
    func_8008CA4C(arg0, anim_update_type);
    yaw_setUpdateType(arg0, yaw_state);
    func_8009D2D8(arg0, arg2);
    baphysics_set_type(arg0, arg3);
}
#endif







#ifndef NONMATCHING
#else
/* A landing's last frames: grounded presses take over from the state the move picked. */
BanjoStateId func_800A01F8(PlayerState *self, BanjoStateId next_state) {
    if (baflag_isTrue(self, BA_FLAG_F)) {
        return next_state;
    }
    if (bakey_pressed(self, BUTTON_A)) {
        next_state = bs_getTypeOfJump(self);
    }
    if (bakey_pressed(self, BUTTON_B)) {
        next_state = bs_getTypeOfGroundedAttack(self, next_state);
    }
    if (bakey_held(self, BUTTON_Z) && bainput_should_beak_barge(self)) {
        next_state = BS_STATE_13_BBARGE;
    }
    if (bainput_should_enter_first_person(self)) {
        next_state = _badrone_entrypoint_24(self);
    }
    if (func_8008E148(self)) {
        next_state = _badrone_entrypoint_25(self);
    }
    return next_state;
}
#endif

#ifndef NONMATCHING
#else
enum bs_state_e func_800A02DC(PlayerState *arg0, enum bs_state_e arg1) {
    enum transform_e sp24;
    enum bs_state_e var_s1;

    var_s1 = arg1;
    sp24 = player_getTransformation(arg0);
    if (player_isStable(arg0) == 0) {

    } else {
        if (baflag_isTrue(arg0, BA_FLAG_19) != 0) {
            var_s1 = _badrone_entrypoint_28(arg0);
        }
        if (baflag_isTrue(arg0, BA_FLAG_1A) != 0) {
            var_s1 = 0x34;
        }
        if (baflag_isTrue(arg0, BA_FLAG_E_TOUCHING_WADING_BOOTS) != 0) {
            var_s1 = 0x25;
            if (sp24 == TRANSFORM_B_KAZOOIE) {
                var_s1 = 0x47;
            }
        }
        if (((baflag_isTrue(arg0, BA_FLAG_10_TOUCHING_TURBO_TRAINERS) != 0) || (baflag_isTrue(arg0, 0x37) != 0) || (baflag_isTrue(arg0, 0x38) != 0)) && (sp24 != TRANSFORM_B_KAZOOIE) && (func_8009E674(arg0, 0x40) == 0)) {
            var_s1 = BS_STATE_14_TTROT_ENTER;
        }
        if (baflag_isTrue(arg0, BA_FLAG_6) != 0) {
            var_s1 = 0x53;
        }
        if (baflag_isTrue(arg0, BA_FLAG_7) != 0) {
            var_s1 = 0x44;
        }
        if (baflag_isTrue(arg0, BA_FLAG_14_LOSE_BOGGY_RACE) != 0) {
            var_s1 = 0x53;
        }
        baflag_clear(arg0, BA_FLAG_F);
    }
    return var_s1;
}
#endif

#ifndef NONMATCHING
#else
void func_800A042C(PlayerState *arg0) {
    func_8009BF5C(arg0, 0.0f);
    func_8009BFBC(arg0);
    baroll_setIdeal(arg0, 0.0f);
    baroll_applyIdeal(arg0);
}
#endif

#ifndef NONMATCHING
#else
void func_800A046C(PlayerState *arg0) {
    if (baflag_isFalse(arg0, BA_FLAG_7) == 0) {
        if ((baflag_isTrue(arg0, BA_FLAG_F) != 0) && (baflag_isFalse(arg0, BA_FLAG_6) != 0) && (baflag_isFalse(arg0, BA_FLAG_14_LOSE_BOGGY_RACE) != 0)) {
            baflag_clear(arg0, BA_FLAG_F);
        }
        baflag_clear(arg0, BA_FLAG_7);
        _bsjig_entrypoint_4(arg0);
        func_800FC660(5);
    }
}
#endif

#ifndef NONMATCHING
#else
enum bs_state_e func_800A04F4(PlayerState *arg0, enum bs_state_e arg1) {
    if (player_isSplitUp(arg0) != 0) {
        if (player_canPackWhack(arg0) != 0) {
            return BS_STATE_E4_PACK_WHACK;
        }
        return arg1;
    }
    if (player_canRoll(arg0) != 0) {
        return 0x31;
    }
    return arg1;
}
#endif

BanjoStateId bs_getTypeOfGroundedAttack(PlayerState* arg0, BanjoStateId arg1)
{
	if (player_isSplitUp(arg0))
	{
		if (player_canPackWhack(arg0) != 0)
		{
			return BS_STATE_E4_PACK_WHACK;
		}

		return arg1;
	}
	//We Can Peck
	if (player_canPeck(arg0) != 0)
	{
		//Is Dragon Kazooie
		if (bs_getDragonKazooieState())
		{
			return BS_STATE_18A_FLAMETHROWER;
		}
		return BS_STATE_6_PECK;
	}
	return arg1;
}

