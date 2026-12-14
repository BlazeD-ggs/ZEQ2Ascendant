#include "g_local.h"
#include "zeq_ai_personality.h"

#define G_Printf ZEQ_AI_DebugPrintf

/*
 * Perfiles disponibles.
 */
static const zeqAIPersonality_t
zeqAIPersonalityDefault = {
    "default",
    "Equilibrado",

    /*
     * Los personajes no configurados deben ser combatientes
     * completos, no bots pasivos. Estos valores mezclan el
     * ritmo ofensivo de Goku con la presión de Vegeta, sin
     * copiar exactamente ninguno de los dos perfiles.
     */
    0.90f, /* aggression */
    0.90f, /* pressure */
    0.75f, /* defense */
    0.78f, /* comboLength */
    0.20f, /* retreat */
    0.40f, /* teleportChance */
    0.50f, /* kiUsage */
    0.82f  /* reaction */
};

/* Struggle only. Change initiative and pressure, leave defensive skills,
 * reaction times and resource costs under the existing difficulty rules. */
static const zeqAIPersonality_t zeqAIPersonalityBlack = {
    "blackgoku", "Goku Black",
    1.00f, 0.99f, 0.75f, 0.78f, 0.20f, 0.40f, 0.50f, 0.82f, 0.0f
};

static const zeqAIPersonality_t
zeqAIPersonalityGoku = {
    "goku",
    "Goku",

    0.95f,
    0.90f,
    0.75f,/* defense */
    0.85f,
    0.15f,
    0.55f,
    0.35f,
    0.75f
};

static const zeqAIPersonality_t
zeqAIPersonalityVegeta = {
    "vegeta",
    "Vegeta",

    0.85f,
    0.95f,
    0.75f,/* defense */
    0.70f,
    0.20f,
    0.40f,
    0.50f,
    0.92f
};

static const zeqAIPersonality_t
zeqAIPersonalityPiccolo = {
    "piccolo",
    "Piccolo",

    0.50f,
    0.30f,
    0.75f,/* defense */
    0.45f,
    0.60f,
    0.25f,
    0.95f,
    0.88f
};

static const zeqAIPersonality_t
zeqAIPersonalityFreezer = {
    "freezer",
    "Freezer",

    0.65f,
    0.40f,
    0.75f,/* defense */
    0.60f,
    0.55f,
    0.95f,
    0.90f,
    0.98f
};


/*
 * Perfil almacenado para cada cliente.
 */
static const zeqAIPersonality_t *
zeqAIBotPersonality[MAX_CLIENTS];

static qboolean
zeqAIBotPersonalityInitialized[MAX_CLIENTS];

static char
zeqAIBotPersonalityModel[MAX_CLIENTS][MAX_QPATH];


/*
==================
ZEQ_AI_PersonalityClientIndex
==================
*/
static int ZEQ_AI_PersonalityClientIndex(
    const gentity_t *bot
) {
    int clientNum;

    if ( !bot ) {
        return -1;
    }

    clientNum = (int)( bot - g_entities );

    if (
        clientNum < 0
        || clientNum >= MAX_CLIENTS
    ) {
        return -1;
    }

    return clientNum;
}


/*
==================
ZEQ_AI_BaseModelName
==================
*/
static void ZEQ_AI_BaseModelName(
    const char *modelName,
    char *output,
    int outputSize
) {
    int sourceIndex;
    int outputIndex;

    if ( !output || outputSize <= 0 ) {
        return;
    }

    output[0] = '\0';

    if ( !modelName || !modelName[0] ) {
        Q_strncpyz(
            output,
            "default",
            outputSize
        );
        return;
    }

    sourceIndex = 0;
    outputIndex = 0;

    while (
        modelName[sourceIndex] != '\0'
        && modelName[sourceIndex] != '/'
        && modelName[sourceIndex] != '\\'
        && modelName[sourceIndex] != ':'
        && outputIndex < outputSize - 1
    ) {
        output[outputIndex] =
            modelName[sourceIndex];

        sourceIndex++;
        outputIndex++;
    }

    output[outputIndex] = '\0';
}


/* Some other modes reuse GT_STRUGGLE. Check the live rules outside
 * the model cache, including when the server rotates modes. */
qboolean ZEQ_AI_BlackHunter( const gentity_t *bot ) {
    char model[MAX_QPATH];
    if ( !bot || !bot->client || !(bot->r.svFlags & SVF_BOT)
        || g_gametype.integer != GT_STRUGGLE || g_ascendantRounds.integer
        || g_ascendantBattleRoyale.integer || g_ascendantPowerTournament.integer )
        return qfalse;
    ZEQ_AI_BaseModelName( bot->modelName, model, sizeof(model) );
    return !Q_stricmp(model, "BlackGoku") || !Q_stricmp(model, "GokuBlack");
}

qboolean ZEQ_AI_ActiveHunter( const gentity_t *bot ) {
    return g_ascendantBattleRoyale.integer || g_ascendantPowerTournament.integer
        || ZEQ_AI_BlackHunter(bot);
}

/*
==================
ZEQ_AI_DetectPersonality
==================
*/
static const zeqAIPersonality_t *
ZEQ_AI_DetectPersonality(
    const gentity_t *bot
) {
    char model[MAX_QPATH];

    if ( !bot ) {
        return &zeqAIPersonalityDefault;
    }

    ZEQ_AI_BaseModelName(
        bot->modelName,
        model,
        sizeof( model )
    );

    if (
        !Q_stricmp( model, "goku" )
        || !Q_stricmp( model, "gokussj" )
        || !Q_stricmp( model, "gokussj2" )
        || !Q_stricmp( model, "gokussj3" )
    ) {
        return &zeqAIPersonalityGoku;
    }

    if (
        !Q_stricmp( model, "vegeta" )
        || !Q_stricmp( model, "vegetacell" )
        || !Q_stricmp( model, "majinvegeta" )
    ) {
        return &zeqAIPersonalityVegeta;
    }

    if (
        !Q_stricmp( model, "piccolo" )
        || !Q_stricmp( model, "piccoloend" )
    ) {
        return &zeqAIPersonalityPiccolo;
    }

    if (
        !Q_stricmp( model, "freezer" )
        || !Q_stricmp( model, "frieza" )
        || !Q_stricmp( model, "freezacell" )
    ) {
        return &zeqAIPersonalityFreezer;
    }

    return &zeqAIPersonalityDefault;
}


/*
==================
ZEQ_AI_PersonalityGet
==================
*/
const zeqAIPersonality_t *
ZEQ_AI_PersonalityGet(
    gentity_t *bot
) {
    int clientNum;

    clientNum =
        ZEQ_AI_PersonalityClientIndex( bot );

    if ( clientNum < 0 ) {
        return &zeqAIPersonalityDefault;
    }

    /*
     * Detectar otra vez únicamente si es un cliente nuevo
     * o si cambió de modelo.
     */
    if (
        !zeqAIBotPersonalityInitialized[clientNum]
        || !zeqAIBotPersonality[clientNum]
        || Q_stricmp(
            zeqAIBotPersonalityModel[clientNum],
            bot->modelName
        )
    ) {
        zeqAIBotPersonality[clientNum] =
            ZEQ_AI_DetectPersonality( bot );

        zeqAIBotPersonalityInitialized[clientNum] =
            qtrue;

        Q_strncpyz(
            zeqAIBotPersonalityModel[clientNum],
            bot->modelName,
            sizeof(
                zeqAIBotPersonalityModel[clientNum]
            )
        );

        G_Printf(
            "ZEQ AI PERSONALITY: bot %d, modelo '%s', perfil '%s'\n",
            clientNum,
            bot->modelName,
            zeqAIBotPersonality[
                clientNum
            ]->displayName
        );
    }

    if ( ZEQ_AI_BlackHunter(bot) ) return &zeqAIPersonalityBlack;
    return zeqAIBotPersonality[clientNum];
}


/*
==================
ZEQ_AI_PersonalityClear
==================
*/
void ZEQ_AI_PersonalityClear(
    gentity_t *bot
) {
    int clientNum;

    clientNum =
        ZEQ_AI_PersonalityClientIndex( bot );

    if ( clientNum < 0 ) {
        return;
    }

    zeqAIBotPersonality[clientNum] = NULL;

    zeqAIBotPersonalityInitialized[clientNum] =
        qfalse;

    zeqAIBotPersonalityModel[clientNum][0] =
        '\0';
}
