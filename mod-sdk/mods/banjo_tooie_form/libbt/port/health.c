#include "generated/entrypoints.h"
#undef _bsbwhirl_entrypoint_28
#define bsbwhirl_entrypoint_28 bsbwhirl_entrypoint_28_shared
#undef _bsvan_entrypoint_8
#define bsvan_entrypoint_8 bsvan_entrypoint_8_shared
#undef _bsvan_entrypoint_9
#define bsvan_entrypoint_9 bsvan_entrypoint_9_shared

#include <math.h>

#include "port.h"
#include "../bk/bk.h"
#include "../decomp/include/core2/1E72EA0.h"
#include "../decomp/include/core2/1E76360.h"
#include "../decomp/include/core2/1E77A20.h"
#include "../decomp/include/core2/1E7AB30.h"

/* The game's knockback message: away from a position, a honeycomb lost and the hurt state. */
#define MESSAGE_HURT_FROM_POSITION 0x2E
/* D_808000B0_bareact's lightest knockback, as an enemy's touch sends it. */
#define REACTION_LIGHT_KNOCKBACK 1
#define ICY_WATER_HURT_SECONDS 4.0f

void player_setCurrentHealth(PlayerState* self, s32 health);
int player_inWater(PlayerState* self);
void bsbwhirl_entrypoint_28(PlayerState* self);
void bsvan_entrypoint_8(PlayerState* self);
void bsvan_entrypoint_9(PlayerState* self);
void func_8080024C_bstrexlarge(PlayerState* self);
void func_80800270_bstrexlarge(PlayerState* self);
void func_808003B4_bsstatue(PlayerState* self);
void func_80800A34_bskaztorpedo(PlayerState* self);

/* The message handlers that answer an enemy's hit (messages 0x51/0x52) with neither a hurt state nor a lost honeycomb. */
static void (*const hitProofHandlers[])(PlayerState*) = {
    bsbwhirl_entrypoint_28,
    bsvan_entrypoint_8,
    bsvan_entrypoint_9,
    func_8080024C_bstrexlarge,
    func_80800270_bstrexlarge,
    func_808003B4_bsstatue,
    func_80800A34_bskaztorpedo,
};

/* At one honeycomb the message would pick the death state, so the hurt plays from full health. */
void bt_banjo_hurt(BtBanjo* banjo, const float sourcePosition[3])
{
    if (bt_banjo_is_invulnerable(banjo)) {
        return;
    }
    if (IsInBkForm(banjo)) {
        HurtBkForm(banjo, sourcePosition);
        return;
    }
    PlayerState* player = banjo->player;
    s32 health = player_getCurrentHealth(player);
    float position[3] = { sourcePosition[0], sourcePosition[1], sourcePosition[2] };
    SetActivePlayer(player, GetCameraYaw());
    SetActiveCharacter(player);
    player_setCurrentHealth(player, player_getMaxHealth(player));
    func_8009AD44(player, position);
    func_8009AD20(player, REACTION_LIGHT_KNOCKBACK);
    func_8009E7C8(player, MESSAGE_HURT_FROM_POSITION);
    player_setCurrentHealth(player, health);
}

static bool IsChilledByWater(const BtBanjo* banjo)
{
    if (IsInBkForm(banjo)) {
        return IsBkFormChilledByWater(banjo);
    }
    BtAirMeter air;
    bt_get_air(&air);
    return player_inWater(banjo->player) && !air.isUnderwater;
}

/* Banjo-Kazooie's hazards_update in Freezeezy Peak: a honeycomb on entering, another every few seconds. */
void UpdateIcyWater(BtBanjo* banjo, float deltaSeconds)
{
    banjo->icyWaterHurtSeconds = fmaxf(0.0f, banjo->icyWaterHurtSeconds - deltaSeconds);
    if (banjo->icyWaterHurtSeconds > 0.0f || !IsChilledByWater(banjo) || bt_banjo_is_invulnerable(banjo)) {
        return;
    }
    float position[3];
    player_getCoords(banjo->player, position);
    if (!IsInsideIcyWater(position)) {
        return;
    }
    banjo->icyWaterHurtSeconds = ICY_WATER_HURT_SECONDS;
    s32 health = player_getCurrentHealth(banjo->player) - 1;
    player_setCurrentHealth(banjo->player, health > 0 ? health : 0);
    bt_banjo_hurt(banjo, position);
}

void bt_banjo_set_health(BtBanjo* banjo, int32_t health)
{
    player_setCurrentHealth(banjo->player, health);
}

bool bt_banjo_is_invulnerable(const BtBanjo* banjo)
{
    if (banjo == NULL || IsInBkForm(banjo)) {
        return false;
    }
    PlayerState* player = banjo->player;
    void (*handler)(PlayerState*) = func_8009CB44(player, bs_getCurrentState(player));
    for (size_t index = 0; index < sizeof(hitProofHandlers) / sizeof(hitProofHandlers[0]); index++) {
        if (handler == hitProofHandlers[index]) {
            return true;
        }
    }
    return false;
}
