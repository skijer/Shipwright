#include "generated/entrypoints.h"

#include <string.h>

#include "port.h"
#include "../decomp/include/ba/anim.h"
#include "../decomp/include/ba/packctrl.h"
#include "../decomp/include/core2/1E77A20.h"

#if defined(_MSC_VER)

#endif

/*
 * The Taxi Pack's passengers (su/baddie/taxi, core2/1EA4CD0): the game's are props of its own maps, the host's are
 * whatever it lets Banjo scoop up. The host watches for the scoop, says what it caught, hides it, and puts it back
 * where Banjo tips it out.
 */
#define BS_TAXI_SCOOP 0x124
#define SCOOP_SUBSTATE_SWING 1
#define SCOOP_SUBSTATE_LIFT 2
#define SCOOP_FIRST_PROGRESS 0.1f
#define SCOOP_LAST_PROGRESS 0.35f
#define TAXI_CAUGHT_MESSAGE 0x48
#define PACK_EMPTY 0
#define PACK_LOADED 1
#define PLACE_ANYWHERE 1

static s32 passengerToken;
static BtTaxiRelease release;
static bool hasRelease;
static BtTaxiLift lift;

static void ReleasePassenger(const f32 position[3], f32 yaw, bool isTipped)
{
    memcpy(release.position, position, sizeof(release.position));
    release.yaw = yaw;
    release.isTipped = isTipped;
    hasRelease = true;
}

/* A hit, a fall or the pack's own delivery drops the passenger. */
void func_800CB598(s32 packType, f32 position[3], f32 yaw)
{
    ReleasePassenger(position, yaw, false);
}

void func_800CB5D4(s32 packType, f32 position[3], f32 yaw)
{
    ReleasePassenger(position, yaw, true);
}

void func_800CB698(s32 packType, s32 progress)
{
}

/* The game asks its map whether the passenger may leave the pack here: Hyrule lets Banjo tip it out anywhere. */
s32 func_800CB7C4(s32 packType, f32* from, f32* outPlace)
{
    return PLACE_ANYWHERE;
}

void _subaddietaxi_entrypoint_7(Unk80132ED0* passenger)
{
    lift.toPack = 0.0f;
    lift.scale = 1.0f;
}

void _subaddietaxi_entrypoint_8(Unk80132ED0* passenger, f32 position[3], f32 travelLeft, f32 scale, s32 packType)
{
    memcpy(lift.packPosition, position, sizeof(lift.packPosition));
    lift.toPack = 1.0f - travelLeft;
    lift.scale = scale;
}

static bool IsScooping(PlayerState* player, s32 substate)
{
    return bs_getCurrentState(player) == BS_TAXI_SCOOP && player->unk15C.bytes[0] == substate;
}

bool bt_banjo_is_taxi_scooping(const BtBanjo* banjo)
{
    if (banjo == NULL || !IsScooping(banjo->player, SCOOP_SUBSTATE_SWING)) {
        return false;
    }
    f32 progress = baanim_getTimer(banjo->player);
    return progress >= SCOOP_FIRST_PROGRESS && progress <= SCOOP_LAST_PROGRESS;
}

bool bt_banjo_load_taxi(BtBanjo* banjo)
{
    if (!bt_banjo_is_taxi_scooping(banjo)) {
        return false;
    }
    PlayerState* player = banjo->player;
    SetActivePlayer(player, GetCameraYaw());
    SetActiveCharacter(player);
    player->unkC0->unk14 = (Unk80132ED0*)&passengerToken;
    player->unkC0->unk18 = PACK_LOADED;
    hasRelease = false;
    func_8009E7C8(player, TAXI_CAUGHT_MESSAGE);
    return IsScooping(player, SCOOP_SUBSTATE_LIFT);
}

bool bt_banjo_is_taxi_loaded(const BtBanjo* banjo)
{
    return banjo != NULL && _bapackctrl_entrypoint_1(banjo->player) != PACK_EMPTY;
}

void bt_banjo_empty_taxi(BtBanjo* banjo)
{
    if (banjo != NULL) {
        _bapackctrl_entrypoint_4(banjo->player, PACK_EMPTY);
    }
    hasRelease = false;
}

bool bt_banjo_get_taxi_lift(const BtBanjo* banjo, BtTaxiLift* outLift)
{
    *outLift = lift;
    return banjo != NULL && IsScooping(banjo->player, SCOOP_SUBSTATE_LIFT);
}

bool bt_take_taxi_release(BtTaxiRelease* outRelease)
{
    if (!hasRelease) {
        return false;
    }
    *outRelease = release;
    hasRelease = false;
    return true;
}
