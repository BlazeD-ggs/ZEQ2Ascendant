#ifndef ZEQ_AI_PERSONALITY_H
#define ZEQ_AI_PERSONALITY_H

typedef struct {
    const char *id;
    const char *displayName;

    float aggression;
    float pressure;
    float defense;
    float comboLength;
    float retreat;
    float teleportChance;
    float kiUsage;
    float reaction;
    float transformation;
} zeqAIPersonality_t;

qboolean ZEQ_AI_BlackHunter( const gentity_t *bot );
qboolean ZEQ_AI_ActiveHunter( const gentity_t *bot );

const zeqAIPersonality_t *
ZEQ_AI_PersonalityGet(
    gentity_t *bot
);

void ZEQ_AI_PersonalityClear(
    gentity_t *bot
);

#endif
