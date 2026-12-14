#include "g_local.h"
#include "zeq_ai_memory.h"

static int
    zeqAIMemoryTarget[MAX_CLIENTS];

static int
    zeqAIMemoryBlockingStart[MAX_CLIENTS];

static qboolean
    zeqAIMemoryBlocking[MAX_CLIENTS];

static qboolean
    zeqAIMemoryInitialized[MAX_CLIENTS];


static int ZEQ_AI_MemoryClientIndex(
    const gentity_t *entity
) {
    int clientNum;

    if ( !entity ) {
        return -1;
    }

    clientNum =
        (int)( entity - g_entities );

    if (
        clientNum < 0
        || clientNum >= MAX_CLIENTS
    ) {
        return -1;
    }

    return clientNum;
}

void ZEQ_AI_MemoryClear(
    gentity_t *bot
) {
    int clientNum;

    clientNum =
        ZEQ_AI_MemoryClientIndex( bot );

    if ( clientNum < 0 ) {
        return;
    }

    zeqAIMemoryTarget[clientNum] = -1;
    zeqAIMemoryBlockingStart[clientNum] = 0;
    zeqAIMemoryBlocking[clientNum] = qfalse;
    zeqAIMemoryInitialized[clientNum] = qfalse;
}


void ZEQ_AI_MemoryUpdateBlocking(
    gentity_t *bot,
    const gentity_t *target,
    qboolean targetBlocking
) {
    int botClientNum;
    int targetClientNum;

    botClientNum =
        ZEQ_AI_MemoryClientIndex( bot );

    targetClientNum =
        ZEQ_AI_MemoryClientIndex( target );

    if ( botClientNum < 0 ) {
        return;
    }

    if ( targetClientNum < 0 ) {
        ZEQ_AI_MemoryClear( bot );
        return;
    }

    /*
     * Primera observación o cambio de objetivo.
     */
    if (
        !zeqAIMemoryInitialized[botClientNum]
        || zeqAIMemoryTarget[botClientNum]
            != targetClientNum
    ) {
        zeqAIMemoryInitialized[botClientNum] =
            qtrue;

        zeqAIMemoryTarget[botClientNum] =
            targetClientNum;

        zeqAIMemoryBlocking[botClientNum] =
            targetBlocking;

        if ( targetBlocking ) {
            zeqAIMemoryBlockingStart[botClientNum] =
                level.time;
        } else {
            zeqAIMemoryBlockingStart[botClientNum] =
                0;
        }

        return;
    }

    /*
     * El rival acaba de comenzar a bloquear.
     */
    if (
        targetBlocking
        && !zeqAIMemoryBlocking[botClientNum]
    ) {
        zeqAIMemoryBlockingStart[botClientNum] =
            level.time;
    }

    /*
     * El rival dejó de bloquear.
     */
    if ( !targetBlocking ) {
        zeqAIMemoryBlockingStart[botClientNum] =
            0;
    }

    zeqAIMemoryBlocking[botClientNum] =
        targetBlocking;
}


int ZEQ_AI_MemoryBlockingDuration(
    const gentity_t *bot,
    const gentity_t *target
) {
    int botClientNum;
    int targetClientNum;

    botClientNum =
        ZEQ_AI_MemoryClientIndex( bot );

    targetClientNum =
        ZEQ_AI_MemoryClientIndex( target );

    if (
        botClientNum < 0
        || targetClientNum < 0
    ) {
        return 0;
    }

    if (
        !zeqAIMemoryInitialized[botClientNum]
        || zeqAIMemoryTarget[botClientNum]
            != targetClientNum
        || !zeqAIMemoryBlocking[botClientNum]
        || zeqAIMemoryBlockingStart[botClientNum]
            <= 0
    ) {
        return 0;
    }

    return level.time
        - zeqAIMemoryBlockingStart[botClientNum];
}
