#include "generated/entrypoints.h"

#include <string.h>

#include "port.h"

/*
 * The actor spawn queue (overlays/ch/bad/diesetup). The game runs queued spawns after the player update;
 * the eggs it spawns live in eggs.c.
 */
#define SPAWN_QUEUE_CAPACITY 16

typedef void (*SpawnCallback)(s32 argument);
typedef void (*PairSpawnCallback)(s32 argument, s32 secondArgument);

typedef struct QueuedSpawn {
    SpawnCallback spawn;
    PairSpawnCallback pairSpawn;
    s32 argument;
    s32 secondArgument;
} QueuedSpawn;

static QueuedSpawn spawnQueue[SPAWN_QUEUE_CAPACITY];
static s32 queuedSpawnCount;

static QueuedSpawn* TakeSpawnSlot(void)
{
    if (queuedSpawnCount >= SPAWN_QUEUE_CAPACITY) {
        LogMessage(BT_LOG_WARNING, "spawn queue full; dropping a spawn");
        return NULL;
    }
    QueuedSpawn* slot = &spawnQueue[queuedSpawnCount++];
    memset(slot, 0, sizeof(*slot));
    return slot;
}

void _chbaddiesetup_entrypoint_1(SpawnCallback spawn, s32 argument)
{
    QueuedSpawn* slot = TakeSpawnSlot();
    if (slot != NULL) {
        slot->spawn = spawn;
        slot->argument = argument;
    }
}

/* The submarine's torpedoes go through this one: the player index, then a spare argument. */
void _chbaddiesetup_entrypoint_2(PairSpawnCallback spawn, s32 argument, s32 secondArgument)
{
    QueuedSpawn* slot = TakeSpawnSlot();
    if (slot != NULL) {
        slot->pairSpawn = spawn;
        slot->argument = argument;
        slot->secondArgument = secondArgument;
    }
}

/* A spawn may queue further spawns; they run in the same pass. */
void RunQueuedSpawns(void)
{
    for (s32 index = 0; index < queuedSpawnCount; index++) {
        QueuedSpawn spawn = spawnQueue[index];
        if (spawn.pairSpawn != NULL) {
            spawn.pairSpawn(spawn.argument, spawn.secondArgument);
        } else {
            spawn.spawn(spawn.argument);
        }
    }
    queuedSpawnCount = 0;
}
