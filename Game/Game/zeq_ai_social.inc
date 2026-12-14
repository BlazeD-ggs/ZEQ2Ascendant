static int ascSocialNext[MAX_CLIENTS],ascSocialSession[MAX_CLIENTS],ascSocialSpawn[MAX_CLIENTS];
static int ascSocialChatNext;
static const char *ASC_FollowResponse(zeqAIDialogueLanguage_t language,int variant) {
    static const char *en[]={"Not now; I am busy.","I would rather go on my own.","I have something else to do.","You go ahead. I will take another route."};
    static const char *es[]={"Ahora no; estoy ocupado.","Prefiero ir por mi cuenta.","Tengo otra cosa que hacer.","Adelantate. Tomare otra ruta."};
    static const char *pt[]={"Agora nao; estou ocupado.","Prefiro ir por conta propria.","Tenho outra coisa para fazer.","Va na frente. Vou por outro caminho."};
    return language==ZEQ_AI_DIALOGUE_LANGUAGE_ENGLISH?en[variant%4]:language==ZEQ_AI_DIALOGUE_LANGUAGE_PORTUGUESE?pt[variant%4]:es[variant%4];
}
qboolean ZEQ_AI_DialogueSocialIdle(gentity_t *bot) {
    int n=(int)(bot-g_entities),i,target=-1;
    float best=6000,d;
    gentity_t *ally;
    zeqAIDialogueLanguage_t language;
    char name[MAX_NAME_LENGTH],line[MAX_SAY_TEXT];
    if(n<0 || n>=level.maxclients || !ZEQ_AI_DialogueEntityAlive(bot)
        || ZEQ_AI_DialogueGetOrder(bot,NULL)!=ZEQ_AI_DIALOGUE_ORDER_NONE) return qfalse;
    if(ascSocialSession[n]!=bot->client->pers.enterTime || ascSocialSpawn[n]!=bot->client->ps.persistant[PERS_SPAWN_COUNT]) {
        ascSocialNext[n]=level.time;
        ascSocialSession[n]=bot->client->pers.enterTime;ascSocialSpawn[n]=bot->client->ps.persistant[PERS_SPAWN_COUNT];
    }
    if(level.time<ascSocialNext[n]) return qfalse;
    for(i=0;i<level.maxclients;i++) {
        ally=&g_entities[i];
        if(i!=n && ZEQ_AI_DialogueEntityAlive(ally) && !ZEQ_AI_AreAllies(bot,ally)
            && Distance(bot->client->ps.origin,ally->client->ps.origin)<2000) return qfalse;
    }
    ascSocialNext[n]=level.time+45000;
    for(i=0;i<level.maxclients;i++) {
        ally=&g_entities[i];
        if(i==n || !ZEQ_AI_DialogueEntityAlive(ally) || !ZEQ_AI_AreAllies(bot,ally)) continue;
        if(zeqAIDialogueOrder[i]==ZEQ_AI_DIALOGUE_ORDER_FOLLOW && zeqAIDialogueOrderIssuer[i]==n) continue;
        d=Distance(bot->client->ps.origin,ally->client->ps.origin);
        if(d<best) {best=d;target=i;}
    }
    if(target<0) return qfalse;
    ally=&g_entities[target];language=zeqAIDialoguePreferredLanguage[n];
    if(level.time>=ascSocialChatNext && ASC_SocialRoll(rand()%100,20)) {
        Q_strncpyz(name,ally->client->pers.netname,sizeof(name));Q_CleanStr(name);
        Com_sprintf(line,sizeof(line),language==ZEQ_AI_DIALOGUE_LANGUAGE_ENGLISH?"%s, follow me!":language==ZEQ_AI_DIALOGUE_LANGUAGE_PORTUGUESE?"%s, siga-me!":"%s, sigueme!",name);
        G_Say(bot,NULL,SAY_TEAM,line);ascSocialChatNext=level.time+20000;
        if((ally->r.svFlags&SVF_BOT) && ZEQ_AI_DialogueGetOrder(ally,NULL)==ZEQ_AI_DIALOGUE_ORDER_NONE) {
            if(ASC_SocialRoll(rand()%100,60)) {
                zeqAIDialogueOrder[target]=ZEQ_AI_DIALOGUE_ORDER_FOLLOW;
                zeqAIDialogueOrderIssuer[target]=n;zeqAIDialogueOrderUntil[target]=level.time+30000;
            } else G_Say(ally,NULL,SAY_TEAM,ASC_FollowResponse(zeqAIDialoguePreferredLanguage[target],rand()%4));
        }
        return qfalse;
    }
    if(!ASC_SocialRoll(rand()%100,50)) return qfalse;
    zeqAIDialogueOrder[n]=ZEQ_AI_DIALOGUE_ORDER_FOLLOW;
    zeqAIDialogueOrderIssuer[n]=target;zeqAIDialogueOrderUntil[n]=level.time+30000;
    return qtrue;
}
