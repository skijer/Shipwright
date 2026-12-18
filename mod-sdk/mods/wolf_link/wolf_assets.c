#include "wolf_internal.h"

static bool sAssetsFailed;

static bool FindAnimClips(void);

static const char* const sAnimNames[WANM_COUNT] = {
    "wl_waita",      "wl_walka",      "wl_walkb",     "wl_dasha",      "wl_dashb",      "wl_dashst",   "wl_jumpast",
    "wl_jumpa",      "wl_jumpaed",    "wl_landdama",  "wl_attackbl",   "wl_attackbr",   "wl_attackbs", "wl_attackbt",
    "wl_attackast",  "wl_attacka",    "wl_attackaed", "wl_attackaedf", "wl_attackaedb", "wl_cutstl",   "wl_cutstr",
    "wl_attackrest", "wl_attackreed", "wl_damf",      "wl_damb",       "wl_atsjlst",    "wl_atsjled",  "wl_atsjrst",
    "wl_atsjred",    "wl_atsjbst",    "wl_atsjbed",   "wl_slip",       "wl_turn",       "wl_at",       "wl_atrw",
    "wl_atrbw",      "wl_atrd",       "wl_cutstp",
};

static bool FindAnimClips(void) {
    for (s32 anim = 0; anim < WANM_COUNT; anim++) {
        gWolf.clipIndex[anim] = SkinnedModel_FindClip(&gWolfModel, sAnimNames[anim]);
        if (gWolf.clipIndex[anim] < 0) {
            return false;
        }
    }
    return true;
}

bool LoadAssets(void) {
    if (gAssetsLoaded || sAssetsFailed) {
        return gAssetsLoaded;
    }
    sAssetsFailed = true;
    if (!SkinnedModel_Load(&gWolfModel, WOLF_BLOB_PATH, gApi)) {
        gApi->Log("wolf_link: missing, invalid or unloadable " WOLF_BLOB_PATH);
        return false;
    }
    if (!FindAnimClips()) {
        gApi->Log("wolf_link: the wolf blob lacks a clip");
        return false;
    }
    if (!WolfAudio_Load(gWolfModel.blob, SkinnedModel_GetBlobField(&gWolfModel, WOLF_BLOB_AUDIO),
                        gWolfModel.blobSize)) {
        gApi->Log("wolf_link: the wolf blob's sounds are unreadable; the wolf stays silent");
    }
    sAssetsFailed = false;
    gAssetsLoaded = true;
    return true;
}
