#ifndef ZEQ_AI_DIFFICULTY_H
#define ZEQ_AI_DIFFICULTY_H

typedef enum {
    ZEQ_AI_DIFFICULTY_EASY = 0,
    ZEQ_AI_DIFFICULTY_NORMAL,
    ZEQ_AI_DIFFICULTY_HARD,
    ZEQ_AI_DIFFICULTY_ELITE
} zeqAIDifficultyLevel_t;

/*
 * Personality describes what the character wants to do.
 * Difficulty describes how well the bot executes those decisions.
 */
typedef struct {
    zeqAIDifficultyLevel_t level;
    const char *id;
    const char *displayName;

    float reactionScale;
    float defenseScale;
    float aimPrecision;
    float mistakeChance;
    float decisionTimeScale;
} zeqAIDifficulty_t;

const zeqAIDifficulty_t *
ZEQ_AI_DifficultyGet(
    gentity_t *bot
);

void ZEQ_AI_DifficultyClear(
    gentity_t *bot
);

#endif
