/* Hull-aware flight routing shared by tactical retreat and formal escape.
 * No origin changes: normal movement/collision still performs every step. */
typedef struct {
	vec3_t direction, anchor;
	int until, session, spawn;
} ascFleeRoute_t;
static ascFleeRoute_t ascFleeRoutes[MAX_CLIENTS];

static qboolean ASC_FleeRoute( gentity_t *bot, vec3_t away, const gentity_t *threat ) {
	vec3_t wanted, candidate, end, best;
	trace_t tr;
	float lookahead, score, bestScore, turn, clearance;
	int n, i, height;
	qboolean ceiling, stuck;
	ascFleeRoute_t *cache;
	n = (int)(bot-g_entities);
	if (n < 0 || n >= MAX_CLIENTS) return qfalse;
	cache = &ascFleeRoutes[n];
	stuck = cache->until>0 && level.time>=cache->until
		&& cache->session==bot->client->pers.enterTime
		&& cache->spawn==bot->client->ps.persistant[PERS_SPAWN_COUNT]
		&& DistanceSquared(cache->anchor,bot->client->ps.origin)<48*48;
	VectorCopy(away,wanted);
	/* Empty space outside the arena is not a safe escape route. Anticipate
	 * Soar momentum before choosing/caching a direction, not after ring-out. */
	if(bot->client->ps.persistant[PERS_ASC_TOURNAMENT]==1) {
		vec3_t stand,outward,predicted;
		VectorNormalize(wanted);
		VectorMA(bot->client->ps.origin,1.2f,bot->client->ps.velocity,predicted);
		VectorMA(predicted,1500,wanted,predicted);
		if(!ZEQ_AI_PowerRingSafePoint(predicted,512)) {
			if(!ZEQ_AI_PowerRingThrowRoute(bot->client->ps.origin,stand,outward)) return qfalse;
			VectorScale(outward,-1,wanted);
		}
	}
	if (VectorNormalize(wanted) == 0) VectorSet(wanted,1,0,0);
	lookahead = VectorLength(bot->client->ps.velocity)*0.30f;
	if (lookahead < 256) lookahead=256;
	if (lookahead > 900) lookahead=900;
	if(bot->client->ps.persistant[PERS_ASC_TOURNAMENT]==1)
		lookahead=Com_Clamp(1500,20000,VectorLength(bot->client->ps.velocity)*1.2f+1500);
	VectorCopy(bot->client->ps.origin,end); end[2]+=96;
	trap_Trace(&tr,bot->client->ps.origin,bot->r.mins,bot->r.maxs,end,n,MASK_SOLID);
	ceiling = tr.startsolid || tr.fraction < 1;
	if (ceiling && wanted[2]>0) wanted[2]=0;
	VectorNormalize(wanted);
	if (cache->session==bot->client->pers.enterTime
		&& cache->spawn==bot->client->ps.persistant[PERS_SPAWN_COUNT]
		&& level.time<cache->until && DotProduct(cache->direction,wanted)>0.2f) {
		VectorMA(bot->client->ps.origin,lookahead,cache->direction,end);
		trap_Trace(&tr,bot->client->ps.origin,bot->r.mins,bot->r.maxs,end,n,MASK_SOLID);
		if (!tr.startsolid && tr.fraction>=0.9f
			&& ((bot->client->ps.persistant[PERS_ASC_TOURNAMENT]!=1) || ZEQ_AI_PowerRingSafePoint(end,512))) {
			VectorCopy(cache->direction,away); return qtrue;
		}
	}
	bestScore=-999;
	for (height=0;height<3;height++) for (i=0;i<5;i++) {
		turn=i==0?0:i==1?0.8f:i==2?-0.8f:i==3?1.8f:-1.8f;
		VectorSet(candidate,wanted[0]-wanted[1]*turn,
			wanted[1]+wanted[0]*turn,height==0?wanted[2]:height==1?-0.7f:0.7f);
		if (ceiling && candidate[2]>0) continue;
		VectorNormalize(candidate);
		VectorMA(bot->client->ps.origin,lookahead,candidate,end);
		if(bot->client->ps.persistant[PERS_ASC_TOURNAMENT]==1 && !ZEQ_AI_PowerRingSafePoint(end,512)) continue;
		trap_Trace(&tr,bot->client->ps.origin,bot->r.mins,bot->r.maxs,end,n,MASK_SOLID);
		if (tr.startsolid || tr.allsolid || tr.fraction<0.25f) continue;
		clearance=tr.fraction;
		score=clearance*3+DotProduct(candidate,wanted)*0.5f;
		if (threat && clearance>=0.9f && DotProduct(candidate,wanted)>0.15f) {
			trace_t sight;
			trap_Trace(&sight,threat->client->ps.origin,NULL,NULL,end,n,MASK_SOLID);
			if (sight.fraction<1.0f && !sight.startsolid) score+=0.85f;
		}
		if (stuck && DotProduct(candidate,cache->direction)>0.9f) score-=1;
		if (score>bestScore) { bestScore=score; VectorCopy(candidate,best); }
	}
	if (bestScore==-999) return qfalse;
	VectorCopy(best,away); VectorCopy(best,cache->direction);
	VectorCopy(bot->client->ps.origin,cache->anchor);
	cache->until=level.time+450;
	cache->session=bot->client->pers.enterTime;
	cache->spawn=bot->client->ps.persistant[PERS_SPAWN_COUNT];
	return qtrue;
}
