// Bridges MM's bank scheduler to the isolated synthesizer the way MM's AUDIOCMD_CHANNEL_SET_IO does: it writes
// the ports Sequence_0 reads to start a note.
#include "mm_audio_sfx.h"
#include "mm_sfx_synth.h"

#include <cmath>

namespace {

// I/O ports of an MM SFX sequence channel (sfx.c:645-678).
constexpr int IoEnable = 0;
constexpr int IoDone = 1;
constexpr int IoVolume = 2;
constexpr int IoSfxLow = 4;
constexpr int IoSfxHigh = 5;
// Written to IoDone by the sequence once the SFX ends.
constexpr uint8_t IoValNone = 0xFF;
// MM's D_801D6608: the ocarina bank keeps port 5 for the note's pitch, so a trigger must not touch it.
constexpr bool BankWritesIoSfxHigh[7] = { true, true, true, true, true, false, true };

constexpr f32 MaxAudibleDist = 10000.0f;
constexpr s8 PanCentre = 0x40;
// MM's AudioSfx_ComputeVolume base distance, by the entry's distance range.
constexpr f32 BaseDistByRange[8] = { 500.0f, 666.6667f, 952.381f, 3846.154f, 1000.0f, 666.6667f, 500.0f, 400.0f };

struct ChannelProperties {
    f32 volume;
    f32 freqScale;
    s8 panSigned;
};

// The scheduler stores the squared distance over ten, as MM's AudioSfx_ChooseActiveSfx does.
f32 GetEntryDistance(const MmSfxBankEntry* entry) {
    return sqrtf(entry->dist * 10.0f);
}

// MM's AudioSfx_ComputeVolume.
f32 ComputeDistanceVolume(const MmSfxBankEntry* entry, f32 dist) {
    if (entry->sfxParams & MM_SFX_FLAG_VOLUME_NO_DIST) {
        return 1.0f;
    }
    if (dist > MaxAudibleDist) {
        return 0.0f;
    }
    const bool isFarRange = (entry->sfxParams & MM_SFX_PARAM_DIST_RANGE_MASK_UPPER) != 0;
    const f32 farVolume = isFarRange ? 0.35f : 0.81f;
    const f32 nearBoost = isFarRange ? 0.65f : 0.19f;
    const f32 baseDist = BaseDistByRange[entry->sfxParams & MM_SFX_PARAM_DIST_RANGE_MASK];
    const f32 minDist = baseDist / 5.0f;
    f32 volume;

    if (dist < minDist) {
        volume = 1.0f;
    } else if (dist < baseDist) {
        volume = ((baseDist - dist) / (baseDist - minDist)) * nearBoost + farVolume;
    } else {
        volume = (1.0f - ((dist - baseDist) / (MaxAudibleDist - baseDist))) * farVolume;
    }
    return volume * volume;
}

// MM's AudioSfx_ComputePanSigned, from the projected position.
s8 ComputePanSigned(f32 x, f32 z) {
    const f32 absX = fminf(fabsf(x), 8000.0f);
    const f32 absZ = fminf(fabsf(z), 8000.0f);
    f32 pan;

    if (x == 0.0f && z == 0.0f) {
        pan = 0.5f;
    } else if (absZ <= absX) {
        pan = (16000.0f - absX) / (4.5f * (16000.0f - absZ));
        if (x >= 0.0f) {
            pan = 1.0f - pan;
        }
    } else {
        pan = (x / (3.6f * absZ)) + 0.5f;
    }
    if (absZ < 50.0f && absX < 50.0f) {
        pan = ((pan - 0.5f) * (absX / 50.0f) * (absX / 50.0f)) + 0.5f;
    }
    return static_cast<s8>((pan * 127.0f) + 0.5f);
}

// MM's AudioSfx_ComputeFreqScale without the underwater filters: far sounds rise in pitch.
f32 ComputeFreqScale(const MmSfxBankEntry* entry, f32 dist) {
    f32 freqScale = 1.0f;
    const u16 noDistFlags = MM_SFX_FLAG_VOLUME_NO_DIST | MM_SFX_FLAG_FREQ_NO_DIST;

    if ((entry->sfxParams & noDistFlags) == 0) {
        freqScale += 0.2f * fminf(dist / MaxAudibleDist, 1.0f);
    }
    if (entry->randFreq != 0) {
        freqScale += entry->randFreq / 192.0f;
    }
    return freqScale * (entry->freqScale != nullptr ? *entry->freqScale : 1.0f);
}

// MM's AudioSfx_SetProperties: every bank but the system one is placed by its position.
ChannelProperties ComputeChannelProperties(u8 bankId, const MmSfxBankEntry* entry) {
    const f32 callerVolume = entry->volume != nullptr ? *entry->volume : 1.0f;

    if (bankId == MM_BANK_SYSTEM) {
        return { callerVolume, entry->freqScale != nullptr ? *entry->freqScale : 1.0f, PanCentre };
    }
    const f32 dist = GetEntryDistance(entry);
    return { ComputeDistanceVolume(entry, dist) * callerVolume, ComputeFreqScale(entry, dist),
             ComputePanSigned(*entry->posX, *entry->posZ) };
}

void DriveChannel(u8 bankId, const MmSfxBankEntry* entry, u8 channelIndex, bool firstTrigger) {
    const ChannelProperties properties = ComputeChannelProperties(bankId, entry);
    MmSfxSynth_SetChannelState(channelIndex, properties.volume, properties.freqScale, properties.panSigned, 0);
    if (!firstTrigger) {
        return;
    }
    const u16 sfxId = entry->sfxId;
    MmSfxSynth_WriteChannelIO(channelIndex, IoEnable, 1);
    MmSfxSynth_WriteChannelIO(channelIndex, IoVolume, 0x7F);
    MmSfxSynth_WriteChannelIO(channelIndex, IoSfxLow, static_cast<int8_t>(sfxId & 0xFF));
    if (bankId >= 7 || !BankWritesIoSfxHigh[bankId]) {
        return;
    }
    // Large banks split the index across two bytes (sfx.c:655-670).
    const u8 high = gMmIsLargeSfxBank[bankId] ? static_cast<u8>(((sfxId & 0x300) >> 7) + ((sfxId & 0xFF) >> 7)) : 0;
    MmSfxSynth_WriteChannelIO(channelIndex, IoSfxHigh, static_cast<int8_t>(high));
}

} // namespace

extern "C" {

void MmSfxDispatch_PlayEntry(u8 bankId, MmSfxBankEntry* entry, u8 channelIndex) {
    if (entry == nullptr || entry->posX == nullptr || !MmSfxSynth_IsReady()) {
        return;
    }
    DriveChannel(bankId, entry, channelIndex, true);
}

// A note still playing is only updated; retriggering it would stack it on every audio callback.
void MmSfxDispatch_RefreshEntry(u8 bankId, MmSfxBankEntry* entry, u8 channelIndex) {
    if (entry == nullptr || entry->posX == nullptr || !MmSfxSynth_IsReady()) {
        return;
    }
    DriveChannel(bankId, entry, channelIndex, false);
}

s32 MmSfxDispatch_IsEntryActive(u8 bankId, MmSfxBankEntry* entry) {
    if (entry == nullptr || !MmSfxSynth_IsReady()) {
        return 0;
    }
    return static_cast<u8>(MmSfxSynth_ReadChannelIO(entry->channelIndex, IoDone)) == IoValNone ? 0 : 1;
}

// Disabling the channel only blocks new notes; the playing one ends on its envelope, as in MM.
void MmSfxDispatch_StopEntry(u8 bankId, MmSfxBankEntry* entry, u8 channelIndex) {
    if (MmSfxSynth_IsReady()) {
        MmSfxSynth_WriteChannelIO(channelIndex, IoEnable, 0);
    }
}

} // extern "C"
