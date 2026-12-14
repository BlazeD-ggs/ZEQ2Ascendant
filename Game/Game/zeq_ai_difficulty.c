#include "g_local.h"
#include "zeq_ai_difficulty.h"

#define G_Printf ZEQ_AI_DebugPrintf

/*
 * These values are intentionally separate from character personality.
 * They will be consumed progressively by aiming, defense and decisions.
 */
static const zeqAIDifficulty_t zeqAIDifficultyEasy = {
    ZEQ_AI_DIFFICULTY_EASY,
    "easy",
    "Facil",
    0.38f, /* reactionScale */
    0.28f, /* defenseScale */
    0.52f, /* aimPrecision */
    0.43f, /* mistakeChance */
    1.85f  /* decisionTimeScale */
};

static const zeqAIDifficulty_t zeqAIDifficultyNormal = {
    ZEQ_AI_DIFFICULTY_NORMAL,
    "normal",
    "Normal",
    0.90f,
    0.87f,
    0.90f,
    0.13f,
    1.10f
};

static const zeqAIDifficulty_t zeqAIDifficultyHard = {
    ZEQ_AI_DIFFICULTY_HARD,
    "hard",
    "Dificil",
    1.12f,
    1.10f,
    0.97f,
    0.04f,
    0.85f
};

static const zeqAIDifficulty_t zeqAIDifficultyElite = {
    ZEQ_AI_DIFFICULTY_ELITE,
    "elite",
    "Elite",
    1.45f,
    1.50f,
    1.00f,
    0.001f,
    0.50f
};

static const zeqAIDifficulty_t *
zeqAIBotDifficulty[MAX_CLIENTS];

static int ZEQ_AI_DifficultyClientIndex(
    const gentity_t *bot
) {
    int clientNum;

    if ( !bot ) {
        return -1;
    }

    clientNum = (int)( bot - g_entities );

    if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) {
        return -1;
    }

    return clientNum;
}


static const zeqAIDifficulty_t *
ZEQ_AI_DifficultyFromName(
    const char *setting
) {
    if (
        !Q_stricmp( setting, "easy" )
        || !Q_stricmp( setting, "facil" )
    ) {
        return &zeqAIDifficultyEasy;
    }

    if (
        !Q_stricmp( setting, "hard" )
        || !Q_stricmp( setting, "dificil" )
    ) {
        return &zeqAIDifficultyHard;
    }

    if ( !Q_stricmp( setting, "elite" ) ) {
        return &zeqAIDifficultyElite;
    }

    return &zeqAIDifficultyNormal;
}


const zeqAIDifficulty_t *
ZEQ_AI_DifficultyGet(
    gentity_t *bot
) {
    int clientNum = ZEQ_AI_DifficultyClientIndex(bot);
    char userinfo[MAX_INFO_STRING];
    if (clientNum < 0) return &zeqAIDifficultyNormal;
    if (!zeqAIBotDifficulty[clientNum]) {
        trap_GetUserinfo(clientNum,userinfo,sizeof(userinfo));
        zeqAIBotDifficulty[clientNum] = ZEQ_AI_DifficultyFromName(
            Info_ValueForKey(userinfo,"ai_difficulty"));
    }
    return zeqAIBotDifficulty[clientNum];
}


void ZEQ_AI_DifficultyClear(
    gentity_t *bot
) {
    int clientNum;

    clientNum = ZEQ_AI_DifficultyClientIndex( bot );

    if ( clientNum < 0 ) {
        return;
    }

    zeqAIBotDifficulty[clientNum] = NULL;
}
