#ifndef TOOIE_CONCERT_H
#define TOOIE_CONCERT_H

#include "tooie_host.h"
#include "tooie_pose_table.h"

typedef enum TooieInstrument {
    TOOIE_INSTRUMENT_NONE,
    TOOIE_INSTRUMENT_BANJO,
    TOOIE_INSTRUMENT_KAZOO,
    TOOIE_INSTRUMENT_BANJO_AND_KAZOO,
    TOOIE_INSTRUMENT_XYLOPHONE,
    TOOIE_INSTRUMENT_VIOLIN,
    TOOIE_INSTRUMENT_SAXOPHONE,
} TooieInstrument;

// With the Banjo-Kazooie ROM, poses the form as Banjo-Kazooie's opening concert while Link plays the ocarina: Banjo
// with his banjo, Kazooie with her kazoo, Mumbo with one instrument per song. False leaves the pose to the table.
bool TooieConcert_Follow(Player* player, BtBanjo* banjo, TooieConcertCue cue);
// Draws the instruments with the posed body; true when it drew the whole body itself (Mumbo), so the form's mesh
// must not be drawn. A frame without TooieConcert_Follow ends the performance.
bool TooieConcert_Draw(PlayState* play, Player* player);
void TooieConcert_Reset(void);
// What the performer plays Link's ocarina notes on, the concert's instruments (Mumbo's of this song, the pair's draw
// of this song); NONE for the other transformations, which keep the ocarina.
TooieInstrument TooieConcert_GetInstrument(const BtBanjo* banjo);
// The instrument the concert shows now, for probes; TOOIE_INSTRUMENT_NONE while it poses nothing.
int32_t TooieConcert_GetShownInstrument(void);

#endif
