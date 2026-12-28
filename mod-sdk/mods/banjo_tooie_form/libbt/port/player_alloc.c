#include "generated/entrypoints.h"

#include <stddef.h>
#include <stdlib.h>

#include "port.h"

typedef s32 (*SubStructSizeGetter)(void);

s32 _baalarm_get_size(void);
s32 baanim_get_size(void);
s32 _baattach_entrypoint_0(void);
s32 func_8008E4B0(void);
s32 _bababykaz_entrypoint_0(void);
s32 _babackpack_get_size(void);
s32 func_8008ED80(void);
s32 _babee_entrypoint_0(void);
s32 func_800908A0(void);
s32 _baboost_entrypoint_0(void);
s32 _babounce_entrypoint_0(void);
s32 func_80090B90(void);
s32 func_80090E40(void);
s32 _babuzz_entrypoint_0(void);
s32 func_800A3B70(void);
s32 bastatetimerList_getSize(void);
s32 bakey_getStructSize(void);
s32 _bacough_entrypoint_0(void);
s32 func_80091E10(void);
s32 func_80091EA0(void);
s32 func_80092010(void);
s32 _badrone_entrypoint_0(void);
s32 _baduo_entrypoint_0(void);
s32 _badust_entrypoint_0(void);
s32 _baeggaim_entrypoint_0(void);
s32 func_80094340(void);
s32 _baeggcursor_entrypoint_0(void);
s32 _baeggfire_entrypoint_0(void);
s32 _baeggsetup_entrypoint_0(void);
s32 func_80094E70(void);
s32 func_80094F80(void);
s32 func_80095380(void);
s32 baflag_getStuctSize(void);
s32 _baflameline_entrypoint_0(void);
s32 _baflamethrower_entrypoint_0(void);
s32 _bafly_entrypoint_0(void);
s32 _bafpctrl_entrypoint_0(void);
s32 func_80095790(void);
s32 func_800967C0(void);
s32 _bahold_entrypoint_0(void);
s32 func_800A3040(void);
s32 bainput_getStructSize(void);
s32 _bainvisible_entrypoint_0(void);
s32 func_80098210(void);
s32 _bakaztorpedo_entrypoint_0(void);
s32 func_800A21C0(void);
s32 func_80098BA0(void);
s32 func_80098890(void);
s32 func_800995B0(void);
s32 func_8009AD70(void);
s32 func_8009AE00(void);
s32 _bamoveledge_entrypoint_0(void);
s32 _bamum_entrypoint_0(void);
s32 func_8009BD30(void);
s32 _bapackctrl_entrypoint_0(void);
s32 func_8009BE20(void);
s32 func_80098530(void);
s32 func_8009C030(void);
s32 _bapulse_entrypoint_0(void);
s32 _bareact_entrypoint_0(void);
s32 func_8009CC10(void);
s32 baroll_getStructSize(void);
s32 yaw_size(void);
s32 func_8009CF90(void);
s32 _basetup_entrypoint_0(void);
s32 func_8009D3D0(void);
s32 func_800A1960(void);
s32 _bashoes_entrypoint_0(void);
s32 _basnowball_entrypoint_0(void);
s32 func_8009E130(void);
s32 _baspin_entrypoint_0(void);
s32 _basquash_entrypoint_0(void);
s32 func_8009E5C0(void);
s32 func_800A26B0(void);
s32 bastick_getStructSize(void);
s32 func_8009F300(void);
s32 _basub_entrypoint_0(void);
s32 _baswim_entrypoint_0(void);
s32 func_800A06E0(void);
s32 _batimer_get_size(void);
s32 _batranslate_entrypoint_0(void);
s32 _bavan_entrypoint_0(void);
s32 _bawandglow_entrypoint_0(void);
s32 _bawasher_entrypoint_0(void);
s32 func_800A0E50(void);
s32 _bawobble_entrypoint_0(void);

/* Mirrors the ROM table at D_801235D0: entry i sizes the sub-struct behind PlayerState slot i. */
static const SubStructSizeGetter subStructSizeGetters[] = {
    _baalarm_get_size, baanim_get_size, _baattach_entrypoint_0, func_8008E4B0,
    _bababykaz_entrypoint_0, _babackpack_get_size, func_8008ED80, _babee_entrypoint_0,
    func_800908A0, _baboost_entrypoint_0, _babounce_entrypoint_0, func_80090B90,
    func_80090E40, _babuzz_entrypoint_0, func_800A3B70, bastatetimerList_getSize,
    bakey_getStructSize, _bacough_entrypoint_0, func_80091E10, func_80091EA0,
    func_80092010, _badrone_entrypoint_0, _baduo_entrypoint_0, _badust_entrypoint_0,
    _baeggaim_entrypoint_0, func_80094340, _baeggcursor_entrypoint_0, _baeggfire_entrypoint_0,
    _baeggsetup_entrypoint_0, func_80094E70, func_80094F80, func_80095380,
    baflag_getStuctSize, _baflameline_entrypoint_0, _baflamethrower_entrypoint_0, _bafly_entrypoint_0,
    _bafpctrl_entrypoint_0, func_80095790, func_800967C0, _bahold_entrypoint_0,
    func_800A3040, bainput_getStructSize, _bainvisible_entrypoint_0, func_80098210,
    _bakaztorpedo_entrypoint_0, func_800A21C0, func_80098BA0, func_80098890,
    func_800995B0, func_8009AD70, func_8009AE00, _bamoveledge_entrypoint_0,
    _bamum_entrypoint_0, func_8009BD30, _bapackctrl_entrypoint_0, func_8009BE20,
    func_80098530, func_8009C030, _bapulse_entrypoint_0, _bareact_entrypoint_0,
    func_8009CC10, baroll_getStructSize, yaw_size, func_8009CF90,
    _basetup_entrypoint_0, func_8009D3D0, func_800A1960, _bashoes_entrypoint_0,
    _basnowball_entrypoint_0, func_8009E130, _baspin_entrypoint_0, _basquash_entrypoint_0,
    func_8009E5C0, func_800A26B0, bastick_getStructSize, func_8009F300,
    _basub_entrypoint_0, _baswim_entrypoint_0, func_800A06E0, _batimer_get_size,
    _batranslate_entrypoint_0, _bavan_entrypoint_0, _bawandglow_entrypoint_0, _bawasher_entrypoint_0,
    func_800A0E50, _bawobble_entrypoint_0,
};

#define SUB_STRUCT_COUNT (sizeof(subStructSizeGetters) / sizeof(subStructSizeGetters[0]))

_Static_assert(offsetof(PlayerState, state) == 72 * sizeof(void*), "PlayerState slots must stay pointer-indexed");
_Static_assert(offsetof(PlayerState, wobble) == 85 * sizeof(void*), "PlayerState slots must stay pointer-indexed");

/*
 * Doubled plus a margin: some getters return N64 byte counts that do not grow with native
 * pointers, and stubbed overlays report 0 although their callers may still touch the slot.
 */
static size_t CalculateNativeSize(s32 romSize)
{
    size_t size = romSize > 0 ? (size_t)romSize : 0;
    return size * 2 + 0x200;
}

PlayerState* AllocatePlayerState(void)
{
    PlayerState* player = calloc(1, sizeof(PlayerState));
    if (player == NULL) {
        return NULL;
    }
    void** slots = (void**)player;
    for (size_t slot = 0; slot < SUB_STRUCT_COUNT; slot++) {
        slots[slot] = calloc(1, CalculateNativeSize(subStructSizeGetters[slot]()));
    }
    return player;
}

void FreePlayerState(PlayerState* player)
{
    if (player == NULL) {
        return;
    }
    void** slots = (void**)player;
    for (size_t slot = 0; slot < SUB_STRUCT_COUNT; slot++) {
        free(slots[slot]);
    }
    free(player);
}
