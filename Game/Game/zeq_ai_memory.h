#ifndef ZEQ_AI_MEMORY_H
#define ZEQ_AI_MEMORY_H

void ZEQ_AI_MemoryUpdateBlocking(
    gentity_t *bot,
    const gentity_t *target,
    qboolean targetBlocking
);

int ZEQ_AI_MemoryBlockingDuration(
    const gentity_t *bot,
    const gentity_t *target
);

void ZEQ_AI_MemoryClear(
    gentity_t *bot
);

#endif
