#include "rayman_music.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <libultraship/bridge/consolevariablebridge.h>

#include "rayman_audio.h"
#include "rayman_enemy_trace.h"
#include "rayman_menu.h"

// The music data of the USA cartridge (rayman2-spike/tools/m8_music_rom.py).
#define SEQUENCE_FILE 0x22D50Cu
#define MUSIC_CTL 0xD0B40u
#define MUSIC_TBL 0xD75B0u
#define EVENT_TABLE 0x1F7164u
#define EVENT_TABLE_END 0x208EDCu
#define EVENT_SIZE 0x38u
#define EVENT_TYPE_SEQUENCE 2u
#define MTHX_HEADER_SIZE 19u
#define MIDI_HEADER_SIZE 22u
#define PROGRAM_COUNT 128
#define CHANNEL_COUNT 16
#define VOICE_MAX 24
#define VOICE_RATE 22050.0f
#define HOST_OUTPUT_RATE 32000.0f
#define DEFAULT_TEMPO_MICROSECONDS 500000u
#define PITCH_BEND_CENTRE 8192
#define PAN_CENTRE 64
#define MIDI_MAX 127
#define SUSTAIN_PEDAL_DOWN 64
// The game frees a stopping music slot 5 frames later: 96 ms of game clock [EMU].
#define STOP_FADE_SAMPLES 3072u
#define CHUNK_FRAMES 256u
#define MIX_LEVEL 0.8f
#define SEQ_CMD_SET_PLAYER_VOLUME 0x4u
#define GAME_MUSIC_FADE_STEPS 1u
#define BGM_WATCH_FRAMES 40u
#define DUMP_ENV "RAYMAN_MUSIC_DUMP"
#define WAVE_HEADER_SIZE 44
#define MUSIC_SLIDER_CVAR "gSettings.Volume.MainMusic"

typedef enum MidiStatus {
    MIDI_NOTE_OFF = 0x80,
    MIDI_NOTE_ON = 0x90,
    MIDI_CONTROLLER = 0xB0,
    MIDI_PROGRAM = 0xC0,
    MIDI_CHANNEL_PRESSURE = 0xD0,
    MIDI_PITCH_BEND = 0xE0,
    MIDI_SYSEX = 0xF0,
    MIDI_SYSEX_CONTINUE = 0xF7,
    MIDI_META = 0xFF,
} MidiStatus;

typedef enum MidiController {
    CONTROLLER_VOLUME = 7,
    CONTROLLER_PAN = 10,
    CONTROLLER_EXPRESSION = 11,
    CONTROLLER_SUSTAIN = 64,
} MidiController;

typedef enum MetaKind {
    META_TEMPO = 0x51,
    META_END_OF_TRACK = 0x2F,
} MetaKind;

typedef enum EnvelopePhase {
    PHASE_ATTACK,
    PHASE_DECAY,
    PHASE_SUSTAIN,
    PHASE_RELEASE,
} EnvelopePhase;

typedef struct ThemeEvents {
    uint32_t channelStateEvent;
    uint32_t songEvent;
    // Takes over under the same channel state this long into the song, or 0 when the song starts over at its end.
    uint32_t followUpEvent;
    uint16_t followUpAfterMilliseconds;
    uint16_t requestDelayMilliseconds;
    uint16_t delayMilliseconds;
} ThemeEvents;

typedef struct MusicEvent {
    uint16_t sequence;
    uint8_t volume;
    bool isFound;
} MusicEvent;

typedef struct SequenceEntry {
    const uint8_t* data;
    uint32_t size;
} SequenceEntry;

typedef struct MidiEvent {
    uint32_t sample;
    uint8_t status;
    uint8_t data1;
    uint8_t data2;
} MidiEvent;

typedef struct Song {
    MidiEvent* events;
    uint32_t eventCount;
    uint32_t lengthSamples;
    uint32_t delaySamples;
    uint16_t muteMask;
    uint8_t eventVolume;
    float channelScale[CHANNEL_COUNT];
    const struct Song* next;
} Song;

typedef struct Wave {
    int16_t* samples;
    uint32_t count;
    uint32_t loopStart;
    uint32_t loopEnd;
} Wave;

typedef struct Sound {
    uint32_t waveOffset;
    Wave wave;
    uint32_t attackSamples;
    uint32_t decaySamples;
    uint32_t releaseSamples;
    bool holdsPeak;
    float peak;
    float sustain;
    float volume;
    uint8_t pan;
    uint8_t velocityMin;
    uint8_t velocityMax;
    uint8_t keyMin;
    uint8_t keyMax;
    uint8_t keyBase;
    int8_t detune;
} Sound;

typedef struct MusicInstrument {
    Sound* sounds;
    uint16_t soundCount;
    float volume;
    float bendRangeCents;
} MusicInstrument;

typedef struct Channel {
    uint8_t program;
    uint8_t volume;
    uint8_t expression;
    uint8_t pan;
    int16_t bend;
    bool isSustained;
    float gain;
} Channel;

typedef struct Voice {
    const Sound* sound;
    uint32_t index;
    float fraction;
    float step;
    float keyCents;
    float bendRangeCents;
    float noteGain;
    float left;
    float right;
    float level;
    float levelStep;
    uint32_t phaseSamplesLeft;
    EnvelopePhase phase;
    uint32_t age;
    uint8_t channel;
    uint8_t key;
    bool isKeyDown;
    bool isPedalHeld;
} Voice;

typedef struct MusicPlayer {
    const Song* song;
    uint32_t position;
    uint32_t nextEvent;
    uint32_t delayLeft;
    uint32_t fadeLeft;
    bool isFading;
    uint32_t voiceAge;
    Channel channels[CHANNEL_COUNT];
    Voice voices[VOICE_MAX];
} MusicPlayer;

typedef enum BgmWatch {
    BGM_WATCH_NONE,
    BGM_WATCH_DUCK,
    BGM_WATCH_RESTORE,
} BgmWatch;

// Each theme is the pair the game requests: an MTHX channel state, then the song [EMU]. The game requests the ninja's
// and barrel's 0.95 s after the ninja appears or the barrel spots Rayman, and requests the ninja's song 28 18.31 s into
// song 27, whatever Rayman's health (rayman2-spike/bizhawk/runs/j5 traces). The morb_00 spider's chase starts with the
// sparse layer song 233 as it lands to walk at Rayman, and the full song 139 4.87 s later (runs/sm/sm_release.log).
static const ThemeEvents kThemes[RAYMAN_THEME_COUNT] = {
    { 0x004F0000u, 0x004F0006u, 0, 0, 0, 105 },
    { 0x004C0014u, 0x004C0006u, 0, 0, 0, 130 },
    { 0x004C0014u, 0x004C0016u, 0x0053001Cu, 18310, 954, 137 },
    { 0x004C0014u, 0x004C0003u, 0, 0, 932, 63 },
    { 0x00550004u, 0x00550001u, 0x00550002u, 4874, 0, 93 },
};
static const uint8_t kGameMusicPlayers[] = { SEQ_PLAYER_BGM_MAIN, SEQ_PLAYER_BGM_SUB };

static const SOHModApi* sApi;
static MusicInstrument sInstruments[PROGRAM_COUNT];
static Song sSongs[RAYMAN_THEME_COUNT];
static Song sFollowUps[RAYMAN_THEME_COUNT];
static RaymanTheme sTheme = RAYMAN_THEME_NONE;
static RaymanTheme sPendingTheme = RAYMAN_THEME_NONE;
static float sPendingSeconds;
static uint32_t sRequestSerial;
static BgmWatch sBgmWatch;
static uint32_t sBgmWatchFrames;
// The game thread writes the request word only; the audio thread owns everything in sPlayer.
static volatile uint32_t sRequest;
static uint32_t sTakenRequest;
static MusicPlayer sPlayer;
static RaymanGainRamp sOutputGain = RAYMAN_GAIN_RAMP_UNITY;
static float sMixBuffer[CHUNK_FRAMES * 2];
static FILE* sDump;
static uint32_t sDumpedBytes;
static volatile double sRenderSeconds;
static volatile uint32_t sRenderedFrames;

static uint32_t ToHostSamples(double seconds) {
    return (uint32_t)(seconds * HOST_OUTPUT_RATE + 0.5);
}

static uint32_t MicrosecondsToHostSamples(int32_t microseconds) {
    return ToHostSamples(MAX(microseconds, 0) / 1e6);
}

static MusicEvent FindMusicEvent(const uint8_t* rom, uint32_t id) {
    for (uint32_t offset = EVENT_TABLE; offset < EVENT_TABLE_END; offset += EVENT_SIZE) {
        const uint8_t* record = rom + offset;

        if (Rayman_ReadU32(record) == id && Rayman_ReadU32(record + 4) == EVENT_TYPE_SEQUENCE) {
            return (MusicEvent){ Rayman_ReadU16(record + 0x2A), record[0x14], true };
        }
    }
    return (MusicEvent){ 0 };
}

static SequenceEntry GetSequence(const uint8_t* rom, uint16_t index) {
    const uint8_t* file = rom + SEQUENCE_FILE;

    if (index >= Rayman_ReadU16(file + 2)) {
        return (SequenceEntry){ NULL, 0 };
    }

    const uint8_t* entry = file + 4 + 8u * index;

    return (SequenceEntry){ file + Rayman_ReadU32(entry), Rayman_ReadU32(entry + 4) };
}

// MTHX VER1, as func_800B8F28 reads it: tempo %, mode, mute mask, then a volume mask whose set bits each carry a byte.
static bool ReadChannelState(SequenceEntry entry, Song* song, uint16_t* tempoPercent) {
    if (entry.size < MTHX_HEADER_SIZE || memcmp(entry.data, "MTHX", 4) != 0) {
        return false;
    }
    *tempoPercent = Rayman_ReadU16(entry.data + 8);
    song->muteMask = Rayman_ReadU16(entry.data + 11);

    const uint16_t volumeMask = Rayman_ReadU16(entry.data + 13);
    uint32_t position = 15;

    for (int32_t channel = 0; channel < CHANNEL_COUNT; channel++) {
        song->channelScale[channel] = 1.0f;
        if (((volumeMask >> channel) & 1) && position < entry.size) {
            song->channelScale[channel] = entry.data[position++] / 128.0f;
        }
    }
    return *tempoPercent > 0;
}

static uint32_t ReadVariableLength(SequenceEntry entry, uint32_t end, uint32_t* position) {
    uint32_t value = 0;

    while (*position < end) {
        const uint8_t byte = entry.data[(*position)++];

        value = (value << 7) | (byte & 0x7F);
        if ((byte & 0x80) == 0) {
            break;
        }
    }
    return value;
}

static uint32_t GetMessageSize(uint8_t status) {
    const uint8_t kind = status & 0xF0;

    return (kind == MIDI_PROGRAM || kind == MIDI_CHANNEL_PRESSURE) ? 1 : 2;
}

// A format-0 MIDI file, each channel message stamped with its time in host samples.
static bool ReadSong(SequenceEntry entry, uint16_t tempoPercent, Song* song) {
    if (entry.size < MIDI_HEADER_SIZE || memcmp(entry.data, "MThd", 4) != 0) {
        return false;
    }

    const uint16_t division = MAX(Rayman_ReadU16(entry.data + 12), 1);
    const uint32_t end = MIN(entry.size, MIDI_HEADER_SIZE + Rayman_ReadU32(entry.data + 18));
    const double speed = tempoPercent / 100.0;
    uint32_t position = MIDI_HEADER_SIZE;
    uint32_t tempo = DEFAULT_TEMPO_MICROSECONDS;
    uint8_t status = 0;
    double seconds = 0.0;

    song->events = malloc((entry.size / 2 + 1) * sizeof(MidiEvent));
    if (song->events == NULL) {
        return false;
    }
    while (position < end) {
        seconds += ReadVariableLength(entry, end, &position) * (tempo / 1e6) / division / speed;
        if (position >= end) {
            break;
        }

        const uint8_t lead = entry.data[position];

        if (lead == MIDI_META) {
            const uint8_t kind = entry.data[position + 1];

            position += 2;

            const uint32_t length = ReadVariableLength(entry, end, &position);

            if (kind == META_TEMPO && length >= 3 && position + 3 <= end) {
                tempo = (entry.data[position] << 16) | (entry.data[position + 1] << 8) | entry.data[position + 2];
            }
            position += length;
            if (kind == META_END_OF_TRACK) {
                break;
            }
            continue;
        }
        if (lead == MIDI_SYSEX || lead == MIDI_SYSEX_CONTINUE) {
            position++;
            position += ReadVariableLength(entry, end, &position);
            continue;
        }
        if (lead & 0x80) {
            status = lead;
            position++;
        }

        const uint32_t size = GetMessageSize(status);

        if (status == 0 || position + size > end) {
            break;
        }
        song->events[song->eventCount++] = (MidiEvent){ ToHostSamples(seconds), status, entry.data[position],
                                                        (size == 2) ? entry.data[position + 1] : 0 };
        position += size;
    }
    song->lengthSamples = ToHostSamples(seconds);
    return song->lengthSamples > 0;
}

static void ReadSound(const uint8_t* ctl, uint32_t offset, Sound* sound) {
    const uint8_t* envelope = ctl + Rayman_ReadU32(ctl + offset);
    const uint8_t* keymap = ctl + Rayman_ReadU32(ctl + offset + 4);
    const int32_t decayMicroseconds = (int32_t)Rayman_ReadU32(envelope + 4);

    sound->waveOffset = Rayman_ReadU32(ctl + offset + 8);
    sound->pan = ctl[offset + 12];
    sound->volume = ctl[offset + 13] / (float)MIDI_MAX;
    sound->attackSamples = MicrosecondsToHostSamples((int32_t)Rayman_ReadU32(envelope));
    sound->decaySamples = MicrosecondsToHostSamples(decayMicroseconds);
    sound->releaseSamples = MAX(MicrosecondsToHostSamples((int32_t)Rayman_ReadU32(envelope + 8)), 1u);
    sound->holdsPeak = decayMicroseconds < 0;
    sound->peak = envelope[12] / (float)MIDI_MAX;
    sound->sustain = envelope[13] / (float)MIDI_MAX;
    sound->velocityMin = keymap[0];
    sound->velocityMax = keymap[1];
    sound->keyMin = keymap[2];
    sound->keyMax = keymap[3];
    sound->keyBase = keymap[4];
    sound->detune = (int8_t)keymap[5];
}

static uint32_t ReadInstrument(const uint8_t* ctl, uint32_t offset, MusicInstrument* instrument) {
    const uint16_t count = Rayman_ReadU16(ctl + offset + 14);
    uint32_t tblEnd = 0;

    instrument->sounds = calloc(count, sizeof(Sound));
    if (instrument->sounds == NULL) {
        return 0;
    }
    instrument->soundCount = count;
    instrument->volume = ctl[offset] / (float)MIDI_MAX;
    instrument->bendRangeCents = Rayman_ReadS16(ctl + offset + 12);
    for (uint16_t index = 0; index < count; index++) {
        Sound* sound = &instrument->sounds[index];

        ReadSound(ctl, Rayman_ReadU32(ctl + offset + 16 + 4u * index), sound);
        tblEnd = MAX(tblEnd, Rayman_ReadU32(ctl + sound->waveOffset) + Rayman_ReadU32(ctl + sound->waveOffset + 4));
    }
    return tblEnd;
}

static uint32_t ReadBank(const uint8_t* ctl) {
    const uint32_t bank = Rayman_ReadU32(ctl + 4);
    const uint16_t programCount = MIN(Rayman_ReadU16(ctl + bank), PROGRAM_COUNT);
    uint32_t tblEnd = 0;

    for (uint16_t program = 0; program < programCount; program++) {
        const uint32_t offset = Rayman_ReadU32(ctl + bank + 12 + 4u * program);

        if (offset != 0) {
            tblEnd = MAX(tblEnd, ReadInstrument(ctl, offset, &sInstruments[program]));
        }
    }
    return tblEnd;
}

static void DecodeSoundOnce(const RaymanBankData* bank, Sound* sound) {
    if (sound->wave.samples != NULL) {
        return;
    }

    const uint8_t* wave = bank->ctl + sound->waveOffset;
    const uint32_t loop = Rayman_ReadU32(wave + 12);

    sound->wave.samples = RaymanAudio_DecodeWave(bank, sound->waveOffset, &sound->wave.count);
    if (sound->wave.samples == NULL || loop == 0) {
        return;
    }

    const uint32_t loopStart = Rayman_ReadU32(bank->ctl + loop);
    const uint32_t loopEnd = MIN(Rayman_ReadU32(bank->ctl + loop + 4), sound->wave.count);

    if (loopEnd > loopStart) {
        sound->wave.loopStart = loopStart;
        sound->wave.loopEnd = loopEnd;
    }
}

static bool CanSoundPlay(const Sound* sound, uint8_t key, uint8_t velocity) {
    return key >= sound->keyMin && key <= sound->keyMax && velocity >= sound->velocityMin &&
           velocity <= sound->velocityMax;
}

// Every sound a song's notes can reach, whatever their velocity, is decoded; the rest of the bank never is.
static void DecodeSongSounds(const RaymanBankData* bank, const Song* song) {
    uint8_t programs[CHANNEL_COUNT] = { 0 };

    for (uint32_t index = 0; index < song->eventCount; index++) {
        const MidiEvent* event = &song->events[index];
        const uint8_t channel = event->status & 0xF;

        if ((event->status & 0xF0) == MIDI_PROGRAM) {
            programs[channel] = event->data1 & MIDI_MAX;
        }
        if ((event->status & 0xF0) != MIDI_NOTE_ON || event->data2 == 0 || ((song->muteMask >> channel) & 1)) {
            continue;
        }

        MusicInstrument* instrument = &sInstruments[programs[channel]];

        for (uint16_t sound = 0; sound < instrument->soundCount; sound++) {
            if (event->data1 >= instrument->sounds[sound].keyMin && event->data1 <= instrument->sounds[sound].keyMax) {
                DecodeSoundOnce(bank, &instrument->sounds[sound]);
            }
        }
    }
}

static bool LoadSong(const uint8_t* rom, uint32_t channelStateEvent, uint32_t songEventId, Song* song) {
    const MusicEvent channelState = FindMusicEvent(rom, channelStateEvent);
    const MusicEvent songEvent = FindMusicEvent(rom, songEventId);
    uint16_t tempoPercent = 100;

    if (!channelState.isFound || !songEvent.isFound ||
        !ReadChannelState(GetSequence(rom, channelState.sequence), song, &tempoPercent) ||
        !ReadSong(GetSequence(rom, songEvent.sequence), tempoPercent, song)) {
        free(song->events);
        *song = (Song){ 0 };
        return false;
    }
    song->eventVolume = songEvent.volume;
    return true;
}

static void LoadTheme(const uint8_t* rom, const RaymanBankData* bank, RaymanTheme theme) {
    const ThemeEvents* events = &kThemes[theme];
    Song* song = &sSongs[theme];
    Song* followUp = &sFollowUps[theme];

    if (!LoadSong(rom, events->channelStateEvent, events->songEvent, song)) {
        return;
    }
    song->delaySamples = ToHostSamples(events->delayMilliseconds / 1000.0);
    DecodeSongSounds(bank, song);
    if (events->followUpEvent == 0 || !LoadSong(rom, events->channelStateEvent, events->followUpEvent, followUp)) {
        return;
    }
    DecodeSongSounds(bank, followUp);
    song->next = followUp;
    song->lengthSamples = MIN(song->lengthSamples, ToHostSamples(events->followUpAfterMilliseconds / 1000.0));
}

void RaymanMusic_DecodeFromRom(const uint8_t* rom) {
    const uint32_t tblSize = ReadBank(rom + MUSIC_CTL);
    const RaymanBankData bank = { rom + MUSIC_CTL, rom + MUSIC_TBL, tblSize };

    for (int32_t theme = 0; theme < RAYMAN_THEME_COUNT; theme++) {
        LoadTheme(rom, &bank, (RaymanTheme)theme);
    }
}

static void UpdateChannelGain(MusicPlayer* player, uint8_t index) {
    Channel* channel = &player->channels[index];

    channel->gain = channel->volume * channel->expression / (float)(MIDI_MAX * MIDI_MAX) *
                    player->song->channelScale[index];
}

static void ResetChannels(MusicPlayer* player) {
    for (uint8_t index = 0; index < CHANNEL_COUNT; index++) {
        player->channels[index] = (Channel){ 0, MIDI_MAX, MIDI_MAX, PAN_CENTRE, 0, false, 0.0f };
        UpdateChannelGain(player, index);
    }
}

static void EnterPhase(Voice* voice, EnvelopePhase phase, float target, uint32_t samples) {
    voice->phase = phase;
    voice->phaseSamplesLeft = samples;
    voice->levelStep = (samples > 0) ? (target - voice->level) / samples : 0.0f;
    if (samples == 0) {
        voice->level = target;
    }
}

static void EnterDecay(Voice* voice) {
    const Sound* sound = voice->sound;

    if (sound->holdsPeak) {
        EnterPhase(voice, PHASE_SUSTAIN, sound->peak, 0);
        return;
    }
    EnterPhase(voice, (sound->decaySamples > 0) ? PHASE_DECAY : PHASE_SUSTAIN, sound->sustain, sound->decaySamples);
}

static void EnterRelease(Voice* voice) {
    if (voice->phase != PHASE_RELEASE) {
        EnterPhase(voice, PHASE_RELEASE, 0.0f, voice->sound->releaseSamples);
    }
}

static bool AdvanceEnvelope(Voice* voice) {
    if (voice->phaseSamplesLeft == 0) {
        return true;
    }
    voice->level += voice->levelStep;
    if (--voice->phaseSamplesLeft > 0) {
        return true;
    }
    switch (voice->phase) {
        case PHASE_ATTACK:
            voice->level = voice->sound->peak;
            EnterDecay(voice);
            return true;
        case PHASE_DECAY:
            voice->level = voice->sound->sustain;
            voice->phase = PHASE_SUSTAIN;
            return true;
        case PHASE_RELEASE:
            return false;
        default:
            return true;
    }
}

static float GetStep(const Voice* voice, const Channel* channel) {
    const float bendCents = channel->bend / (float)PITCH_BEND_CENTRE * voice->bendRangeCents;

    return exp2f((voice->keyCents + bendCents) / 1200.0f) * (VOICE_RATE / HOST_OUTPUT_RATE);
}

static const Sound* FindSound(const MusicInstrument* instrument, uint8_t key, uint8_t velocity) {
    for (uint16_t index = 0; index < instrument->soundCount; index++) {
        const Sound* sound = &instrument->sounds[index];

        if (CanSoundPlay(sound, key, velocity)) {
            return (sound->wave.samples != NULL) ? sound : NULL;
        }
    }
    return NULL;
}

// A free voice, else the quietest releasing one, else the oldest.
static Voice* TakeVoice(MusicPlayer* player) {
    Voice* oldest = &player->voices[0];
    Voice* quietestReleasing = NULL;

    for (int32_t index = 0; index < VOICE_MAX; index++) {
        Voice* voice = &player->voices[index];

        if (voice->sound == NULL) {
            return voice;
        }
        if (voice->phase == PHASE_RELEASE && (quietestReleasing == NULL || voice->level < quietestReleasing->level)) {
            quietestReleasing = voice;
        }
        if (voice->age < oldest->age) {
            oldest = voice;
        }
    }
    return (quietestReleasing != NULL) ? quietestReleasing : oldest;
}

static void ReleaseKey(MusicPlayer* player, uint8_t channel, uint8_t key) {
    for (int32_t index = 0; index < VOICE_MAX; index++) {
        Voice* voice = &player->voices[index];

        if (voice->sound == NULL || !voice->isKeyDown || voice->channel != channel || voice->key != key) {
            continue;
        }
        voice->isKeyDown = false;
        if (player->channels[channel].isSustained) {
            voice->isPedalHeld = true;
        } else {
            EnterRelease(voice);
        }
    }
}

static void ReleasePedal(MusicPlayer* player, uint8_t channel) {
    for (int32_t index = 0; index < VOICE_MAX; index++) {
        Voice* voice = &player->voices[index];

        if (voice->sound != NULL && voice->isPedalHeld && voice->channel == channel) {
            voice->isPedalHeld = false;
            EnterRelease(voice);
        }
    }
}

// The game scales every note velocity by the event's volume byte and silences muted channels [CODE].
static void StartNote(MusicPlayer* player, uint8_t channelIndex, uint8_t key, uint8_t velocity) {
    ReleaseKey(player, channelIndex, key);
    if ((player->song->muteMask >> channelIndex) & 1) {
        return;
    }

    const uint8_t scaled = (uint8_t)MIN(MIDI_MAX, velocity * player->song->eventVolume >> 7);
    const Channel* channel = &player->channels[channelIndex];
    const MusicInstrument* instrument = &sInstruments[channel->program];
    const Sound* sound = FindSound(instrument, key, scaled);

    if (sound == NULL || scaled == 0) {
        return;
    }

    Voice* voice = TakeVoice(player);
    const int32_t pan = CLAMP(channel->pan - PAN_CENTRE + sound->pan, 0, MIDI_MAX);
    const float angle = pan / (float)MIDI_MAX * (RAYMAN_PI / 2.0f);

    *voice = (Voice){ 0 };
    voice->sound = sound;
    voice->channel = channelIndex;
    voice->key = key;
    voice->isKeyDown = true;
    voice->age = player->voiceAge++;
    voice->keyCents = (key - sound->keyBase) * 100.0f + sound->detune;
    voice->bendRangeCents = instrument->bendRangeCents;
    voice->step = GetStep(voice, channel);
    voice->noteGain = scaled / (float)MIDI_MAX * instrument->volume * sound->volume;
    voice->left = cosf(angle);
    voice->right = sinf(angle);
    if (sound->attackSamples > 0) {
        EnterPhase(voice, PHASE_ATTACK, sound->peak, sound->attackSamples);
    } else {
        voice->level = sound->peak;
        EnterDecay(voice);
    }
}

static void RetuneChannel(MusicPlayer* player, uint8_t channel) {
    for (int32_t index = 0; index < VOICE_MAX; index++) {
        Voice* voice = &player->voices[index];

        if (voice->sound != NULL && voice->channel == channel) {
            voice->step = GetStep(voice, &player->channels[channel]);
        }
    }
}

static void ApplyController(MusicPlayer* player, uint8_t channelIndex, uint8_t controller, uint8_t value) {
    Channel* channel = &player->channels[channelIndex];

    switch (controller) {
        case CONTROLLER_VOLUME:
            channel->volume = value;
            UpdateChannelGain(player, channelIndex);
            break;
        case CONTROLLER_EXPRESSION:
            channel->expression = value;
            UpdateChannelGain(player, channelIndex);
            break;
        case CONTROLLER_PAN:
            channel->pan = value;
            break;
        case CONTROLLER_SUSTAIN:
            channel->isSustained = value >= SUSTAIN_PEDAL_DOWN;
            if (!channel->isSustained) {
                ReleasePedal(player, channelIndex);
            }
            break;
        default:
            break;
    }
}

static void DispatchEvent(MusicPlayer* player, const MidiEvent* event) {
    const uint8_t channel = event->status & 0xF;

    switch (event->status & 0xF0) {
        case MIDI_NOTE_ON:
            if (event->data2 > 0) {
                StartNote(player, channel, event->data1, event->data2);
            } else {
                ReleaseKey(player, channel, event->data1);
            }
            break;
        case MIDI_NOTE_OFF:
            ReleaseKey(player, channel, event->data1);
            break;
        case MIDI_CONTROLLER:
            ApplyController(player, channel, event->data1, event->data2);
            break;
        case MIDI_PROGRAM:
            player->channels[channel].program = event->data1 & MIDI_MAX;
            break;
        case MIDI_PITCH_BEND:
            player->channels[channel].bend = (int16_t)((event->data1 | (event->data2 << 7)) - PITCH_BEND_CENTRE);
            RetuneChannel(player, channel);
            break;
        default:
            break;
    }
}

static void DispatchDueEvents(MusicPlayer* player) {
    const Song* song = player->song;

    while (player->nextEvent < song->eventCount && song->events[player->nextEvent].sample <= player->position) {
        DispatchEvent(player, &song->events[player->nextEvent]);
        player->nextEvent++;
    }
}

// Rayman 2 plays the song (or its follow-up) from the first tick; what still sounds at the end rings out.
static void LoopSong(MusicPlayer* player) {
    player->position = 0;
    player->nextEvent = 0;
    for (int32_t index = 0; index < VOICE_MAX; index++) {
        Voice* voice = &player->voices[index];

        if (voice->sound != NULL) {
            voice->isKeyDown = false;
            voice->isPedalHeld = false;
            EnterRelease(voice);
        }
    }
    ResetChannels(player);
}

static bool IsLooping(const Wave* wave) {
    return wave->loopEnd > wave->loopStart;
}

static uint32_t WrapIndex(const Wave* wave, uint32_t index) {
    if (IsLooping(wave) && index >= wave->loopEnd) {
        return wave->loopStart + (index - wave->loopStart) % (wave->loopEnd - wave->loopStart);
    }
    return index;
}

static float GetWaveSample(const Wave* wave, uint32_t index) {
    const uint32_t wrapped = WrapIndex(wave, index);

    return (wrapped < wave->count) ? wave->samples[wrapped] : 0.0f;
}

// Catmull-Rom through four neighbours: smoother than the prototype's linear step at the same cost class.
static float InterpolateWave(const Wave* wave, uint32_t index, float fraction) {
    const float before = GetWaveSample(wave, (index > 0) ? index - 1 : 0);
    const float at = GetWaveSample(wave, index);
    const float next = GetWaveSample(wave, index + 1);
    const float after = GetWaveSample(wave, index + 2);
    const float slope = 0.5f * (next - before);
    const float curve = before - 2.5f * at + 2.0f * next - 0.5f * after;
    const float cubic = 0.5f * (after - before) + 1.5f * (at - next);

    return ((cubic * fraction + curve) * fraction + slope) * fraction + at;
}

static void RenderVoice(const MusicPlayer* player, Voice* voice, float* out, uint32_t frameCount) {
    const Wave* wave = &voice->sound->wave;
    const float gain = voice->noteGain * player->channels[voice->channel].gain * (MIX_LEVEL / 32768.0f);
    const float left = gain * voice->left;
    const float right = gain * voice->right;

    for (uint32_t frame = 0; frame < frameCount; frame++) {
        if (!IsLooping(wave) && voice->index >= wave->count) {
            voice->sound = NULL;
            return;
        }

        const float sample = InterpolateWave(wave, voice->index, voice->fraction) * voice->level;

        out[frame * 2] += sample * left;
        out[frame * 2 + 1] += sample * right;
        if (!AdvanceEnvelope(voice)) {
            voice->sound = NULL;
            return;
        }
        voice->fraction += voice->step;

        const uint32_t whole = (uint32_t)voice->fraction;

        voice->fraction -= whole;
        voice->index = WrapIndex(wave, voice->index + whole);
    }
}

static uint32_t GetBlockLength(const MusicPlayer* player, uint32_t framesLeft) {
    const Song* song = player->song;
    uint32_t untilChange = song->lengthSamples - player->position;

    if (player->nextEvent < song->eventCount) {
        untilChange = MIN(untilChange, song->events[player->nextEvent].sample - player->position);
    }
    return CLAMP(untilChange, 1u, framesLeft);
}

static void RenderChunk(MusicPlayer* player, float* out, uint32_t frameCount) {
    uint32_t frame = 0;

    while (frame < frameCount) {
        if (player->delayLeft > 0) {
            const uint32_t waited = MIN(player->delayLeft, frameCount - frame);

            player->delayLeft -= waited;
            frame += waited;
            continue;
        }
        DispatchDueEvents(player);

        const uint32_t block = GetBlockLength(player, frameCount - frame);

        for (int32_t index = 0; index < VOICE_MAX; index++) {
            if (player->voices[index].sound != NULL) {
                RenderVoice(player, &player->voices[index], out + frame * 2, block);
            }
        }
        player->position += block;
        frame += block;
        if (player->position >= player->song->lengthSamples) {
            player->song = (player->song->next != NULL) ? player->song->next : player->song;
            LoopSong(player);
        }
    }
}

static int16_t ToSample(float value) {
    return (int16_t)CLAMP((int32_t)(value * 32768.0f), -32768, 32767);
}

static void WriteChunk(MusicPlayer* player, const float* mixed, int16_t* samples, uint32_t frameCount) {
    for (uint32_t frame = 0; frame < frameCount; frame++) {
        float gain = RaymanGainRamp_Step(&sOutputGain);

        if (player->isFading) {
            gain *= player->fadeLeft / (float)STOP_FADE_SAMPLES;
            player->fadeLeft -= (player->fadeLeft > 0) ? 1 : 0;
        }
        samples[frame * 2] = ToSample(mixed[frame * 2] * gain);
        samples[frame * 2 + 1] = ToSample(mixed[frame * 2 + 1] * gain);
    }
    if (player->isFading && player->fadeLeft == 0) {
        *player = (MusicPlayer){ 0 };
    }
}

static void StartSong(MusicPlayer* player, const Song* song) {
    *player = (MusicPlayer){ 0 };
    player->song = song;
    player->delayLeft = song->delaySamples;
    ResetChannels(player);
}

static void StartFade(MusicPlayer* player) {
    if (player->song == NULL || player->isFading) {
        return;
    }
    if (player->delayLeft > 0) {
        *player = (MusicPlayer){ 0 };
        return;
    }
    player->isFading = true;
    player->fadeLeft = STOP_FADE_SAMPLES;
}

static void TakeRequest(void) {
    const uint32_t request = sRequest;

    if (request == sTakenRequest) {
        return;
    }
    sTakenRequest = request;

    const int32_t theme = (int32_t)(request & 0xFF) - 1;

    if (theme >= 0 && theme < RAYMAN_THEME_COUNT) {
        StartSong(&sPlayer, &sSongs[theme]);
    } else {
        StartFade(&sPlayer);
    }
}

static void PutLittleEndian(uint8_t* bytes, uint32_t value, uint32_t size) {
    for (uint32_t index = 0; index < size; index++) {
        bytes[index] = (uint8_t)(value >> (8 * index));
    }
}

static void WriteDumpHeader(void) {
    uint8_t header[WAVE_HEADER_SIZE];

    memcpy(header, "RIFF\0\0\0\0WAVEfmt ", 16);
    PutLittleEndian(header + 4, WAVE_HEADER_SIZE - 8 + sDumpedBytes, 4);
    PutLittleEndian(header + 16, 16, 4);
    PutLittleEndian(header + 20, 1, 2);
    PutLittleEndian(header + 22, 2, 2);
    PutLittleEndian(header + 24, (uint32_t)HOST_OUTPUT_RATE, 4);
    PutLittleEndian(header + 28, (uint32_t)HOST_OUTPUT_RATE * 4, 4);
    PutLittleEndian(header + 32, 4, 2);
    PutLittleEndian(header + 34, 16, 2);
    memcpy(header + 36, "data", 4);
    PutLittleEndian(header + 40, sDumpedBytes, 4);
    fseek(sDump, 0, SEEK_SET);
    fwrite(header, 1, sizeof(header), sDump);
    fseek(sDump, 0, SEEK_END);
}

// Debug only: with RAYMAN_MUSIC_DUMP set, the mixer's own output (before the host's volume) goes to that WAV.
static void DumpMix(const int16_t* samples, uint32_t frameCount) {
    if (sDump == NULL) {
        return;
    }
    fwrite(samples, sizeof(int16_t) * 2, frameCount, sDump);
    sDumpedBytes += frameCount * 4;
    WriteDumpHeader();
    fflush(sDump);
}

static double GetSeconds(void) {
    struct timespec now;

    timespec_get(&now, TIME_UTC);
    return now.tv_sec + now.tv_nsec / 1e9;
}

static void Mix(int16_t* samples, uint32_t frameCount) {
    TakeRequest();
    if (sPlayer.song == NULL) {
        return;
    }

    const double started = (sDump != NULL) ? GetSeconds() : 0.0;

    for (uint32_t done = 0; done < frameCount && sPlayer.song != NULL; done += CHUNK_FRAMES) {
        const uint32_t chunk = MIN(CHUNK_FRAMES, frameCount - done);

        memset(sMixBuffer, 0, chunk * 2 * sizeof(float));
        RenderChunk(&sPlayer, sMixBuffer, chunk);
        WriteChunk(&sPlayer, sMixBuffer, samples + done * 2, chunk);
    }
    if (sDump != NULL) {
        sRenderSeconds += GetSeconds() - started;
        sRenderedFrames += frameCount;
    }
    DumpMix(samples, frameCount);
}

static bool IsMusicEnabled(void) {
    return CVarGetInteger(RAYMAN_MUSIC_ENABLED_CVAR, 1) != 0;
}

static bool IsCombatTheme(RaymanTheme theme) {
    return theme != RAYMAN_THEME_NONE && theme != RAYMAN_THEME_SHELL_RIDE;
}

static void PostRequest(RaymanTheme theme) {
    sRequestSerial++;
    sRequest = (sRequestSerial << 8) | (uint8_t)(theme + 1);
}

static void SetGameMusicVolume(uint8_t seqPlayer, uint8_t volume) {
    Audio_QueueSeqCmd((SEQ_CMD_SET_PLAYER_VOLUME << 28) | ((uint32_t)seqPlayer << 24) |
                      (GAME_MUSIC_FADE_STEPS << 16) | volume);
}

// The volume OoT's own scales (text, ocarina, enemy BGM) give the player, which a plain restore to full would undo.
static uint8_t GetGameMusicVolume(uint8_t seqPlayer) {
    float volume = 1.0f;

    for (int32_t scale = 0; scale < ARRAY_COUNT(gActiveSeqs[seqPlayer].volScales); scale++) {
        volume *= gActiveSeqs[seqPlayer].volScales[scale] / (float)MIDI_MAX;
    }
    return (uint8_t)(volume * MIDI_MAX);
}

static void LogMusic(const char* what) {
    if (gPlayState == NULL) {
        return;
    }
    RaymanEnemyTrace_Log(gPlayState, "music %s theme %d | BGM main vol %.2f -> %.2f, sub vol %.2f -> %.2f", what,
                         sTheme, gActiveSeqs[SEQ_PLAYER_BGM_MAIN].volCur, gActiveSeqs[SEQ_PLAYER_BGM_MAIN].volTarget,
                         gActiveSeqs[SEQ_PLAYER_BGM_SUB].volCur, gActiveSeqs[SEQ_PLAYER_BGM_SUB].volTarget);
}

static void LogRenderCost(void) {
    if (sDump == NULL || sRenderedFrames == 0 || gPlayState == NULL) {
        return;
    }
    RaymanEnemyTrace_Log(gPlayState, "music cpu %.1f us per audio second (%.3f%% of one core) over %.1f s",
                         sRenderSeconds * 1e6 * HOST_OUTPUT_RATE / sRenderedFrames,
                         sRenderSeconds * 100.0 * HOST_OUTPUT_RATE / sRenderedFrames,
                         sRenderedFrames / HOST_OUTPUT_RATE);
}

static bool HasGameMusicReached(BgmWatch watch) {
    for (int32_t index = 0; index < ARRAY_COUNT(kGameMusicPlayers); index++) {
        const ActiveSequence* sequence = &gActiveSeqs[kGameMusicPlayers[index]];

        if (sequence->volTimer != 0 || (watch == BGM_WATCH_DUCK) != (sequence->volCur == 0.0f)) {
            return false;
        }
    }
    return true;
}

static void LogGameMusicWhenSettled(void) {
    if (sBgmWatch == BGM_WATCH_NONE) {
        return;
    }
    sBgmWatchFrames++;
    if (HasGameMusicReached(sBgmWatch)) {
        LogMusic((sBgmWatch == BGM_WATCH_DUCK) ? "BGM ducked" : "BGM restored");
    } else if (sBgmWatchFrames >= BGM_WATCH_FRAMES) {
        LogMusic("BGM did not settle");
    } else {
        return;
    }
    sBgmWatch = BGM_WATCH_NONE;
}

static void WatchGameMusic(BgmWatch watch) {
    sBgmWatch = watch;
    sBgmWatchFrames = 0;
}

// OoT re-sends a player's volume whenever one of its scales changes, which would lift the duck mid-theme.
static void KeepGameMusicDucked(void) {
    for (int32_t index = 0; index < ARRAY_COUNT(kGameMusicPlayers); index++) {
        const ActiveSequence* sequence = &gActiveSeqs[kGameMusicPlayers[index]];

        if (sequence->volTarget > 0.0f || sequence->volCur > 0.0f) {
            SetGameMusicVolume(kGameMusicPlayers[index], 0);
            LogMusic("BGM re-ducked");
            WatchGameMusic(BGM_WATCH_DUCK);
        }
    }
}

static void DuckGameMusic(void) {
    for (int32_t index = 0; index < ARRAY_COUNT(kGameMusicPlayers); index++) {
        SetGameMusicVolume(kGameMusicPlayers[index], 0);
    }
    WatchGameMusic(BGM_WATCH_DUCK);
}

static void RestoreGameMusic(void) {
    for (int32_t index = 0; index < ARRAY_COUNT(kGameMusicPlayers); index++) {
        SetGameMusicVolume(kGameMusicPlayers[index], GetGameMusicVolume(kGameMusicPlayers[index]));
    }
    WatchGameMusic(BGM_WATCH_RESTORE);
}

static void StartTheme(RaymanTheme theme) {
    sPendingTheme = RAYMAN_THEME_NONE;
    if (sTheme == RAYMAN_THEME_NONE) {
        DuckGameMusic();
    }
    sTheme = theme;
    PostRequest(theme);
    LogMusic("PLAY");
}

// From silence a theme waits out its request delay, and OoT's music plays on until then, as the level's does in R2.
void RaymanMusic_Play(RaymanTheme theme) {
    if (theme <= RAYMAN_THEME_NONE || theme >= RAYMAN_THEME_COUNT || theme == sTheme || theme == sPendingTheme ||
        !IsMusicEnabled() || sSongs[theme].events == NULL) {
        return;
    }
    if (sTheme == RAYMAN_THEME_NONE && kThemes[theme].requestDelayMilliseconds > 0) {
        sPendingTheme = theme;
        sPendingSeconds = kThemes[theme].requestDelayMilliseconds / 1000.0f;
        return;
    }
    StartTheme(theme);
}

void RaymanMusic_Stop(void) {
    sPendingTheme = RAYMAN_THEME_NONE;
    if (sTheme == RAYMAN_THEME_NONE) {
        return;
    }
    sTheme = RAYMAN_THEME_NONE;
    PostRequest(RAYMAN_THEME_NONE);
    RestoreGameMusic();
    LogMusic("STOP");
    LogRenderCost();
}

bool RaymanMusic_IsPlaying(void) {
    return sTheme != RAYMAN_THEME_NONE || sPendingTheme != RAYMAN_THEME_NONE;
}

RaymanTheme RaymanMusic_GetTheme(void) {
    return sTheme;
}

static void StartDueTheme(void) {
    if (sPendingTheme == RAYMAN_THEME_NONE) {
        return;
    }
    sPendingSeconds -= Rayman_GetDeltaSeconds();
    if (sPendingSeconds <= 0.0f) {
        StartTheme(sPendingTheme);
    }
}

// OoT softens a muted BGM channel by its player's mute scale before it squares the channel volume (audio_effects.c).
static float GetPauseDuck(void) {
    const float scale = gAudioContext.seqPlayers[SEQ_PLAYER_BGM_MAIN].muteVolumeScale;

    return scale * scale;
}

static void PublishOutputGain(void) {
    static float sPublishedGain = 1.0f;
    const float duck = RaymanAudio_IsPauseMenuOpen() ? GetPauseDuck() : 1.0f;
    const float gain = duck * RaymanAudio_GetSliderGain(MUSIC_SLIDER_CVAR);

    if (gain != sPublishedGain && gPlayState != NULL) {
        RaymanEnemyTrace_Log(gPlayState, "music gain %.3f (pause duck %.3f, BGM mute behaviour %02X)", gain, duck,
                             gAudioContext.seqPlayers[SEQ_PLAYER_BGM_MAIN].muteBehavior);
    }
    sPublishedGain = gain;
    RaymanGainRamp_Set(&sOutputGain, gain);
}

static void FollowGameState(void) {
    if (RaymanMusic_IsPlaying() && (!IsMusicEnabled() || gPlayState == NULL || gSaveContext.health <= 0)) {
        RaymanMusic_Stop();
    }
    PublishOutputGain();
    StartDueTheme();
    if (sTheme != RAYMAN_THEME_NONE && sBgmWatch == BGM_WATCH_NONE) {
        KeepGameMusicDucked();
    }
    LogGameMusicWhenSettled();
}

static void StopOnSceneChange(int16_t sceneNum) {
    RaymanMusic_Stop();
}

static void KeepEnemyBgmOffInCombat(bool* should, va_list args) {
    if (IsCombatTheme(sTheme)) {
        *should = false;
    }
}

static void OpenDump(void) {
#ifdef RAYMAN_TRACE_FILES
    const char* path = getenv(DUMP_ENV);

    if (path == NULL || path[0] == '\0') {
        return;
    }
    sDump = fopen(path, "wb");
    if (sDump != NULL) {
        WriteDumpHeader();
    }
#endif
}

void RaymanMusic_Register(const SOHModApi* api) {
    sApi = api;
    if (!SOH_MOD_API_HAS(api, RegisterAudioMixInGroup)) {
        return;
    }
    OpenDump();
    if (!api->RegisterAudioMixInGroup(Mix, SOH_AUDIO_GROUP_MUSIC, NULL)) {
        api->Log("Rayman Form: the host refused Rayman 2's music mixer, his music is off");
    }
    api->RegisterVB(VB_DETECT_BGM_ENEMY, KeepEnemyBgmOffInCombat);
    SOH_REGISTER_HOOK(api, OnGameFrameUpdate, FollowGameState);
    SOH_REGISTER_HOOK(api, OnSceneInit, StopOnSceneChange);
}

void RaymanMusic_RegisterMenu(const SOHModApi* api) {
    SOHModMenuWidget toggle = RaymanMenu_MakeWidget(RAYMAN_MENU_CONFIG, SOH_MOD_MENU_CHECKBOX, "Rayman 2 Music");

    toggle.cvar = RAYMAN_MUSIC_ENABLED_CVAR;
    toggle.tooltip = "Plays Rayman 2's own themes from your ROM: the shell ride, and the fight music when a robot "
                     "pirate spots you or the spider gives chase, even while you play as Link. OoT's music fades "
                     "out under them. They follow Settings > Audio (Master and Main music) like OoT's.";
    toggle.defaultInt = 1;
    api->RegisterMenuWidget(&toggle);
}
