/* ToP result uses the authoritative winnerteam, never the kills leaderboard.
 * Artwork contains no text. Names are bounded per card; large rosters page. */
static void CG_DrawTopWinner( const char *info, int team ) {
	int members[MAX_CLIENTS];
	int count, client, page, pages, first, shown, i, column, row, rowCount;
	float x, y, width;
	vec3_t headAngles = {0, 0, 0};
	char title[128], name[MAX_NAME_LENGTH], footer[96];
	qhandle_t frame;
	vec4_t gold = {1.0f, 0.82f, 0.30f, 1.0f};
	vec4_t dark = {0.005f, 0.02f, 0.045f, 0.92f};
	count = 0;
	for ( client = 0; client < cgs.maxclients && client < MAX_CLIENTS; client++ ) {
		if ( cgs.clientinfo[client].infoValid && CG_RadarAscendantTeam(client) == team + 4
			&& (atoi(Info_ValueForKey(info,va("live%d",client/16))) & (1 << (client%16))) )
			members[count++] = client;
	}
	/* Register through renderer cache each time: safe across vid_restart. */
	frame = trap_R_RegisterShaderNoMip("interface/ascendant/top/winner-daishinkan.png");
	trap_R_SetColor(NULL);
	if ( frame ) CG_DrawPic(qfalse, 20, 190, 600, 200, frame);
	else { CG_FillRect(20, 190, 600, 200, dark); CG_DrawRect(20, 190, 600, 200, 1, gold); }
	Com_sprintf(title, sizeof(title), CG_LocalizedText("TEAM %c WINS TOURNAMENT OF POWER"), 'A' + team);
	CG_DrawStringExt(-1, 377 - 5 * CG_DrawStrlen("DAISHINKAN") / 2, 232,
		"DAISHINKAN", gold, qtrue, qtrue, 5, 7, 0);
	width = 8;
	if ( CG_DrawStrlen(title) * width > 410 ) width = 410.0f / CG_DrawStrlen(title);
	CG_DrawStringExt(-1, 377 - CG_DrawStrlen(title) * width / 2, 249,
		title, colorWhite, qtrue, qtrue, width, 11, 0);
	pages = (count + 9) / 10;
	if ( pages < 1 ) pages = 1;
	page = ((cg.time - atoi(Info_ValueForKey(info, "break"))) / 4000) % pages;
	if ( page < 0 ) page += pages;
	first = page * 10;
	shown = count - first;
	if ( shown > 10 ) shown = 10;
	for ( i = 0; i < shown; i++ ) {
		client = members[first + i];
		column = i % 5; row = i / 5;
		rowCount = shown - row * 5; if ( rowCount > 5 ) rowCount = 5;
		x = 170 + (5 - rowCount) * 43 + column * 86; y = 294 + row * 43;
		Q_strncpyz(name, cgs.clientinfo[client].name, sizeof(name));
		Q_CleanStr(name);
		if ( strlen(name) > 18 ) { name[15] = '.'; name[16] = '.'; name[17] = '.'; name[18] = 0; }
		CG_DrawStringExt(-1, x + 36 - CG_DrawStrlen(name) * 2, y,
			name, colorWhite, qtrue, qtrue, 4, 6, 0);
		CG_FillRect(x + 21, y + 8, 30, 30, dark);
		/* The engine uses tierConfig[].icon; legacy modelIcon is unpopulated. */
		CG_DrawHead(x + 22, y + 9, 28, 28, client, headAngles);
		CG_DrawRect(x + 21, y + 8, 30, 30, 0.5f, gold);
	}
	Com_sprintf(footer, sizeof(footer), CG_LocalizedText("%d RING OUTS"),
		atoi(Info_ValueForKey(info, va("k%d", team))));
	CG_DrawStringExt(-1, 377 - CG_DrawStrlen(footer) * 2, 380,
		footer, gold, qtrue, qtrue, 4, 6, 0);
}
