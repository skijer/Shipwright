#include "mario_music.h"

#include "libsm64/libsm64.h"
#include "mario_shell.h"
#include "mario_timed.h"

#define DUCK_OWNER "nei.mario_mask.music"
#define DUCK_VOLUME 0.0f
#define DUCK_SECONDS 0.4f

static const SOHModApi* sApi;
static bool sIsShellPlaying;
static bool sIsDucking;

static void SetShellSong(bool isPlaying) {
    if (isPlaying == sIsShellPlaying) {
        return;
    }
    sIsShellPlaying = isPlaying;
    sm64_set_shell_music(isPlaying);
}

static void SetDuck(bool isDucking) {
    if (isDucking == sIsDucking || !SOH_MOD_API_HAS(sApi, ReleaseMusicDuck)) {
        return;
    }
    sIsDucking = isDucking;
    if (isDucking) {
        sApi->RequestMusicDuck(DUCK_OWNER, DUCK_VOLUME, DUCK_SECONDS);
    } else {
        sApi->ReleaseMusicDuck(DUCK_OWNER, DUCK_SECONDS);
    }
}

void MarioMusic_Register(const SOHModApi* api) {
    sApi = api;
}

void MarioMusic_Update(void) {
    const bool isShellOut = MarioShell_IsOut();

    SetShellSong(isShellOut);
    SetDuck(isShellOut || MarioTimed_HasMusic());
}

void MarioMusic_Stop(void) {
    SetShellSong(false);
    SetDuck(false);
}
