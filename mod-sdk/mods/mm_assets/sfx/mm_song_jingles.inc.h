// The six single-channel Ocarina of Time song jingles, extracted from oot.o2r (sequences 068..073).
// Semitones count from C4 like OcarinaPitch; delay is in sequence ticks before the next event.

#define JINGLE_REST 127

typedef struct {
    s8 semitone;
    u16 delay;
    u8 velocity;
    // The note is released once the remaining delay reaches (gate * delay) >> 8; 0 is fully legato.
    u8 gate;
} JingleNote;

static const JingleNote sJingleSaria[] = {
    { 5, 24, 120, 171 }, { 9, 24, 127, 182 },       { 11, 48, 120, 43 },  { 5, 24, 111, 203 },  { 9, 24, 120, 171 },
    { 11, 48, 123, 43 }, { 5, 24, 111, 96 },        { 9, 24, 105, 203 },  { 11, 24, 126, 192 }, { 16, 24, 117, 171 },
    { 14, 48, 117, 38 }, { 11, 24, 111, 214 },      { 12, 24, 126, 203 }, { 11, 24, 111, 43 },  { 7, 24, 120, 171 },
    { 4, 115, 120, 0 },  { JINGLE_REST, 29, 0, 0 },
};

static const JingleNote sJingleEpona[] = {
    { 14, 24, 108, 0 }, { 11, 24, 122, 0 },        { 9, 96, 124, 6 },          { 14, 48, 127, 128 },
    { 9, 96, 120, 24 }, { 14, 48, 118, 123 },      { 9, 48, 120, 0 },          { 11, 48, 112, 16 },
    { 9, 108, 124, 0 }, { JINGLE_REST, 36, 0, 0 }, { JINGLE_REST, 168, 0, 0 }, { 11, 144, 114, 214 },
    { 11, 23, 116, 0 }, { JINGLE_REST, 1, 0, 0 },
};

static const JingleNote sJingleZelda[] = {
    { 11, 96, 123, 24 }, { 14, 48, 125, 64 }, { 9, 144, 115, 34 }, { 11, 96, 125, 27 },
    { 14, 48, 127, 64 }, { 9, 144, 115, 24 }, { 11, 96, 122, 16 }, { 14, 48, 120, 86 },
    { 21, 96, 124, 11 }, { 19, 48, 127, 70 }, { 14, 135, 122, 0 }, { JINGLE_REST, 3, 0, 0 },
};

static const JingleNote sJingleSuns[] = {
    { 9, 12, 99, 150 },  { 5, 12, 93, 128 },   { 14, 36, 124, 200 },       { 9, 12, 99, 150 },
    { 5, 12, 93, 128 },  { 14, 42, 124, 208 }, { 9, 12, 107, 107 },        { 14, 12, 120, 86 },
    { 17, 7, 127, 110 }, { 19, 8, 127, 128 },  { 19, 8, 118, 160 },        { 19, 8, 110, 160 },
    { 19, 8, 102, 160 }, { 19, 8, 98, 160 },   { 19, 8, 88, 192 },         { 19, 7, 76, 147 },
    { 19, 8, 66, 160 },  { 19, 4, 58, 0 },     { JINGLE_REST, 106, 0, 0 }, { JINGLE_REST, 132, 0, 0 },
    { 12, 12, 116, 64 }, { 16, 6, 118, 0 },    { JINGLE_REST, 4, 0, 0 },
};

static const JingleNote sJingleTime[] = {
    { 9, 48, 110, 0 },        { 2, 96, 127, 0 },          { 5, 48, 112, 64 },   { 9, 48, 112, 0 },
    { 2, 96, 122, 0 },        { 5, 48, 95, 0 },           { 9, 24, 117, 22 },   { 12, 72, 127, 143 },
    { 7, 72, 91, 86 },        { 7, 72, 119, 153 },        { 2, 72, 109, 72 },   { 4, 29, 109, 0 },
    { JINGLE_REST, 1, 0, 0 }, { JINGLE_REST, 432, 0, 0 }, { 11, 96, 121, 123 }, { 5, 48, 103, 107 },
    { 9, 96, 113, 128 },      { 0, 48, 117, 123 },        { 2, 142, 106, 0 },   { JINGLE_REST, 2, 0, 0 },
};

static const JingleNote sJingleStorm[] = {
    { 2, 12, 127, 0 },   { 5, 12, 119, 0 },    { 14, 48, 127, 32 }, { 2, 12, 125, 0 },         { 5, 12, 119, 22 },
    { 14, 48, 127, 32 }, { 16, 36, 120, 86 },  { 17, 12, 120, 0 },  { 16, 12, 114, 64 },       { 17, 12, 112, 86 },
    { 16, 12, 120, 86 }, { 12, 12, 120, 107 }, { 9, 54, 112, 0 },   { JINGLE_REST, 42, 0, 0 },
};

typedef struct {
    const JingleNote* notes;
    u16 count;
    u8 tempo; // the sequence's own `tempo` command, in quarter notes per minute
} Jingle;

#define JINGLE_ROW(name, tempo) \
    { name, (u16)(sizeof(name) / sizeof(name[0])), tempo }

// Indexed by OcarinaSongId: the warp songs (0..5) are orchestral and hold no row.
static const Jingle sJingles[] = {
    { NULL, 0, 0 },
    { NULL, 0, 0 },
    { NULL, 0, 0 },
    { NULL, 0, 0 },
    { NULL, 0, 0 },
    { NULL, 0, 0 },
    JINGLE_ROW(sJingleSaria, 135), // OCARINA_SONG_SARIAS
    JINGLE_ROW(sJingleEpona, 110), // OCARINA_SONG_EPONAS
    JINGLE_ROW(sJingleZelda, 145), // OCARINA_SONG_ZELDAS
    JINGLE_ROW(sJingleSuns, 70),   // OCARINA_SONG_SUNS
    JINGLE_ROW(sJingleTime, 125),  // OCARINA_SONG_TIME
    JINGLE_ROW(sJingleStorm, 105), // OCARINA_SONG_STORMS
};
