#include "cg_local.h"
#define CG_DrawStringExt CG_CompactRadarText
#define CG_FillRect CG_CompactRadarFill
#include "cg_radar_help.inc"
#include "cg_radar_ko.inc"
#undef CG_DrawStringExt
#undef CG_FillRect

#define RADAR_RANGE       15000 
#define RADAR_SIZE        90 // Área interna
#define RADAR_BLIPSIZE    12 
#define RADAR_MIDSIZE     90 // Imagen completa
#define RADAR_X           545 // Posición horizontal
#define RADAR_Y           5 // Posición vertical

/*
 * Ascendant: barrido animado del sensor.
 */
#define RADAR_CONTENT_SCALE 0.40f
#define RADAR_SWEEP_RADIUS_SCALE 0.34f
#define RADAR_SWEEP_TIME 3000
#define RADAR_SWEEP_TRAILS 9
#define RADAR_SWEEP_HIT_WINDOW 450

radar_t				cg_playerOrigins[MAX_CLIENTS];
static qboolean		cg_radarWarningAlready;
static int			cg_radarLastSweepHit[MAX_CLIENTS];
static qhandle_t cg_duelRedLifeShader;
static qhandle_t cg_duelBlueLifeShader;
static qhandle_t cg_rankingHeaderShader;

static int radarTeam[MAX_CLIENTS];

static int CG_ParseRadarTeam(const char *team) {
    if ( !Q_stricmp( team, "red" ) ) return 1;
	if ( !Q_stricmp( team, "blue" ) ) return 2;
	if ( !Q_stricmp( team, "green" ) ) return 3;
	if (!Q_stricmpn(team,"team_a",6) && team[6]>='a' && team[6]<='f' && !team[7]) return 30+team[6]-'a';
	if ( !Q_stricmpn( team, "team_", 5 )
		&& team[5] >= 'a' && team[5] <= 'z' && !team[6] )
		return 4 + team[5] - 'a';
	return 0;
}

void CG_UpdateRadarTeam(int clientNum,const char *info) {
    radarTeam[clientNum]=CG_ParseRadarTeam(Info_ValueForKey(info,"ait"));
}

static int CG_RadarAscendantTeam(int clientNum) {
    return clientNum>=0 && clientNum<cgs.maxclients ? radarTeam[clientNum] : 0;
}

static void CG_DrawAscendantDuelRespawn( void ) {
	const char *deadlines;
	const char *entry;
	char label[48];
	vec4_t panel = { 0.015f, 0.035f, 0.075f, 0.72f };
	int clientNum;
	int until;
	int digit;
	int value;
	int i;
	int seconds;

	clientNum = cg.clientNum;
	if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) return;
	deadlines = CG_ConfigString( CS_ASCENDANT_DUEL_RESPAWN );
	if ( !deadlines || (int)strlen( deadlines ) < ( clientNum + 1 ) * 8 ) return;
	entry = deadlines + clientNum * 8;
	until = 0;
	for ( i = 0; i < 8; i++ ) {
		digit = entry[i];
		if ( digit >= '0' && digit <= '9' ) value = digit - '0';
		else if ( digit >= 'a' && digit <= 'f' ) value = digit - 'a' + 10;
		else return;
		until = ( until << 4 ) | value;
	}
	if ( until <= cg.time ) return;
	seconds = ( until - cg.time + 999 ) / 1000;
	Com_sprintf( label, sizeof( label ), CG_LocalizedText("RESPAWN IN %d"), seconds );
	CG_FillRect( 231, 390, 178, 24, panel );
	CG_DrawStringExt( -1, 320 - CG_DrawStrlen( label ) * 4,
		397, label, colorWhite, qtrue, qtrue, 8, 10, 0 );
}


/*
==================
CG_AscendantRadarScore

Lee K/D del bloque compacto publicado por el servidor.
==================
*/
static int CG_AscendantRadarScore( int clientNum, int *deaths ) {
	const char *stats;
	int offset;
	int field;
	int digit;
	int value;
	int result;
	char character;

	if ( deaths ) {
		*deaths = 0;
	}
	if ( clientNum < 0 || clientNum >= MAX_CLIENTS ) {
		return 0;
	}

	stats = CG_ConfigString( CS_ASCENDANT_STATS );
	/* Server publishes K/D/A (4 hex digits each) and ping (3): 15 per client. */
	offset = clientNum * 15;
	if ( (int)strlen( stats ) % 15 != 0
		|| (int)strlen( stats ) < offset + 15 ) {
		return 0;
	}

	result = 0;
	for ( field = 0; field < 2; field++ ) {
		value = 0;
		for ( digit = 0; digit < 4; digit++ ) {
			character = stats[offset + field * 4 + digit];
			value <<= 4;
			if ( character >= '0' && character <= '9' ) {
				value += character - '0';
			} else if ( character >= 'a' && character <= 'f' ) {
				value += character - 'a' + 10;
			} else if ( character >= 'A' && character <= 'F' ) {
				value += character - 'A' + 10;
			} else {
				if ( deaths ) *deaths = 0;
				return 0;
			}
		}

		if ( field == 0 ) {
			result = value;
		} else if ( deaths ) {
			*deaths = value;
		}
	}

	return result;
}


/*
==================
CG_DrawAscendantDuoLeaders

Top 3 de equipos por bajas para Battle Royale Duos. El servidor publica los
totales, de modo que el marcador no depende de qué jugadores estén visibles.
==================
*/
static void CG_DrawAscendantDuoLeaders(
	const char *battleInfo,
	qboolean powerTournament
) {
	int leaders[3];
	int leaderKills[3];
	int leaderDeaths[3];
	int leaderAlive[3];
	int alive;
	int winner;
	qboolean finished;
	int team;
	int kills;
	int deaths;
	int total;
	int position;
	int move;
	const char *scoreText;
	const char *teamText;
	const char *separator;
	char line[64];
	vec4_t rankColor;
	float lineWidth;
	finished = powerTournament && atoi( Info_ValueForKey( battleInfo, "break" ) ) > cg.time;
	winner = finished ? atoi( Info_ValueForKey( battleInfo, "winnerteam" ) ) : -1;

	for ( position = 0; position < 3; position++ ) {
		leaders[position] = -1;
		leaderKills[position] = -1;
		leaderDeaths[position] = 0;
		leaderAlive[position] = -1;
	}

	if (powerTournament || !*Info_ValueForKey(battleInfo,"rank0"))
	for ( team = 0; team < 8; team++ ) {
		scoreText = Info_ValueForKey( battleInfo, va( "k%d", team ) );
		kills = atoi( scoreText );
		separator = strchr( scoreText, ',' );
		deaths = separator ? atoi( separator + 1 ) : 0;
		teamText = Info_ValueForKey( battleInfo, va( "d%d", team ) );
		alive = atoi( teamText );
		separator = strchr( teamText, ',' );
		total = separator ? atoi( separator + 1 ) : 0;
		if ( total <= 0 && kills <= 0 ) {
			continue;
		}

		for ( position = 0; position < 3; position++ ) {
			if (
				leaders[position] < 0
				|| ( powerTournament && team == winner )
				|| ( (!powerTournament || leaders[position] != winner) && (
					( powerTournament && alive > leaderAlive[position] )
					|| ( (!powerTournament || alive == leaderAlive[position]) && (
					kills > leaderKills[position]
				|| ( !powerTournament &&
					kills == leaderKills[position]
					&& deaths < leaderDeaths[position]
				)
				) ) ) )
			) {
				for ( move = 2; move > position; move-- ) {
					leaders[move] = leaders[move - 1];
					leaderKills[move] = leaderKills[move - 1];
					leaderDeaths[move] = leaderDeaths[move - 1];
					leaderAlive[move] = leaderAlive[move - 1];
				}
				leaders[position] = team;
				leaderKills[position] = kills;
				leaderDeaths[position] = deaths;
				leaderAlive[position] = alive;
				break;
			}
		}
	}

 if(!powerTournament && *Info_ValueForKey(battleInfo,"rank0")){
    for(position=0;position<3;position++){
        const char *rank=Info_ValueForKey(battleInfo,va("rank%d",position));
        const char *first=strchr(rank,',');
        const char *second=first?strchr(first+1,','):NULL;
        leaders[position]=second?atoi(rank):-1;
        if(second){leaderKills[position]=atoi(first+1);leaderDeaths[position]=atoi(second+1);}
    }
 }
 {const char *names[3];char labels[3][48];int a[3],b[3],rows=0;
 for(position=0;position<3&&leaders[position]>=0;position++){
 if(!powerTournament)Com_sprintf(labels[position],sizeof(labels[position]),"%s %d",CG_LocalizedText("TEAM"),leaders[position]+1);
 else Com_sprintf(labels[position],sizeof(labels[position]),CG_LocalizedText("TEAM %c"),'A'+leaders[position]);
 names[position]=labels[position];a[position]=powerTournament?leaderAlive[position]:leaderKills[position];b[position]=powerTournament?leaderKills[position]:leaderDeaths[position];rows++;
 }
 CG_CompactScore(CG_LocalizedText(powerTournament?"TEAM STANDINGS":"DUOS TOP 3"),CG_LocalizedText(powerTournament?"ALIVE":"KO"),CG_LocalizedText(powerTournament?"OUT":"FALLS"),rows,names,a,b);
 }

}

#include "cg_top_winner.inc"


/*
==================
CG_DrawAscendantStruggleLeaders

Podio compacto de Struggle debajo del radar.
==================
*/
static void CG_DrawAscendantStruggleLeaders( void ) {
	clientInfo_t *clientInfo;
	const char *battleInfo;
	qboolean battleRoyale;
	int leaders[4];
	int leaderKills[4];
	int leaderDeaths[4];
	int clientNum;
	int kills;
	int deaths;
	int position;
	int move;
	char lines[4][64];
	int textWidth, textX, lineWidth;
	vec4_t rankColor;

	battleInfo = CG_ConfigString( CS_ASCENDANT_BATTLE_ROYALE );
	battleRoyale =
		battleInfo[0]
		&& atoi( Info_ValueForKey( battleInfo, "enabled" ) ) != 0;

	for ( position = 0; position < 4; position++ ) {
		leaders[position] = -1;
		leaderKills[position] = -1;
		leaderDeaths[position] = 0;
	}

	for ( clientNum = 0; clientNum < cgs.maxclients; clientNum++ ) {
		clientInfo = &cgs.clientinfo[clientNum];
		if ( !clientInfo->infoValid ) {
			continue;
		}
		if ( battleRoyale ) {
			int participantMask;
			participantMask = atoi( Info_ValueForKey(
				battleInfo,
				va( "p%d", clientNum / 16 )
			) );
			if ( !( participantMask & ( 1 << ( clientNum % 16 ) ) ) ) {
				continue;
			}
		}

		kills = CG_AscendantRadarScore( clientNum, &deaths );
		for ( position = 0; position < 4; position++ ) {
			if (
				leaders[position] < 0
				|| kills > leaderKills[position]
				|| (
					kills == leaderKills[position]
					&& deaths < leaderDeaths[position]
				)
			) {
				for ( move = 3; move > position; move-- ) {
					leaders[move] = leaders[move - 1];
					leaderKills[move] = leaderKills[move - 1];
					leaderDeaths[move] = leaderDeaths[move - 1];
				}
				leaders[position] = clientNum;
				leaderKills[position] = kills;
				leaderDeaths[position] = deaths;
				break;
			}
		}
	}


 {const char *names[4];int rows=0;
 for(position=0;position<4&&leaders[position]>=0;position++){names[position]=cgs.clientinfo[leaders[position]].name;rows++;}
 CG_CompactScore("TOP 4","KO",CG_LocalizedText("FALLS"),rows,names,leaderKills,leaderDeaths);
 }

}


static void CG_DrawAscendantBattleRoyaleStatus( const char *info ) {
	int alive;
	int total;
	int countdownUntil;
	int countdownSeconds;
	int endTime;
	int timeSeconds;
	int breakUntil;
	int breakSeconds;
	int winnerClient;
	int winnerKills;
	int winnerTeam;
	int teamsAlive;
	int clientNum;
	int teamKills;
	qboolean duos;
	qboolean powerTournament;
	qboolean teamMode;
	const char *playerInfo;
	const char *teamName;
	char line[64];
	char winnerLine[96];
	char memberLine[128];
	vec4_t aliveColor;
	vec4_t panelColor;
	vec4_t winnerColor;

	alive = atoi( Info_ValueForKey( info, "alive" ) );
	total = atoi( Info_ValueForKey( info, "total" ) );
	countdownUntil = atoi( Info_ValueForKey( info, "start" ) );
	endTime = atoi( Info_ValueForKey( info, "end" ) );
	breakUntil = atoi( Info_ValueForKey( info, "break" ) );
	winnerClient = atoi( Info_ValueForKey( info, "winner" ) );
	winnerTeam = atoi( Info_ValueForKey( info, "winnerteam" ) );
	teamsAlive = atoi( Info_ValueForKey( info, "teamsalive" ) );
	duos = atoi( Info_ValueForKey( info, "duos" ) ) != 0;
	powerTournament = atoi( Info_ValueForKey( info, "power" ) ) != 0;
	teamMode = duos || powerTournament;

	aliveColor[0] = alive <= 2 ? 1.0f : 0.25f;
	aliveColor[1] = alive <= 2 ? 0.28f : 0.90f;
	aliveColor[2] = alive <= 2 ? 0.18f : 1.00f;
	aliveColor[3] = 1.00f;
	if ( teamMode ) {
		Com_sprintf( line, sizeof( line ), CG_LocalizedText("TEAMS / EQUIPOS %d  PLAYERS %d/%d"),
			teamsAlive, alive, total );
	} else {
		Com_sprintf( line, sizeof( line ), CG_LocalizedText("ALIVE / VIVOS  %d/%d"), alive, total );
	}
	CG_DrawStringExt(
		-1, (640 - CG_DrawStrlen(line) * 6) / 2, 10,
		line, aliveColor, qtrue, qtrue, 6, 8, 0
	);

	if ( countdownUntil > cg.time ) {
		countdownSeconds = ( countdownUntil - cg.time + 999 ) / 1000;
		Com_sprintf( line, sizeof( line ), CG_LocalizedText("START / INICIO  %d"), countdownSeconds );
		CG_DrawStringExt(
			-1, (640 - CG_DrawStrlen(line) * 10) / 2, 28,
			line, colorWhite, qtrue, qtrue, 10, 15, 0
		);
	} else if ( endTime > cg.time && breakUntil <= cg.time ) {
		timeSeconds = ( endTime - cg.time + 999 ) / 1000;
		Com_sprintf(
			line, sizeof( line ), CG_LocalizedText("TIME / TIEMPO  %02d:%02d"),
			timeSeconds / 60, timeSeconds % 60
		);
		CG_DrawStringExt(
			-1, (640 - CG_DrawStrlen(line) * 5) / 2, 23,
			line, colorWhite, qtrue, qtrue, 5, 7, 0
		);
	}

	if ( breakUntil > cg.time && teamMode
		&& winnerTeam >= 0 && winnerTeam < 8 ) {
		if ( powerTournament ) {
			CG_DrawTopWinner( info, winnerTeam );
		} else {
		teamKills = 0;
		memberLine[0] = '\0';
		for ( clientNum = 0; clientNum < cgs.maxclients; clientNum++ ) {
			if ( !cgs.clientinfo[clientNum].infoValid ) continue;
			playerInfo = CG_ConfigString( CS_PLAYERS + clientNum );
			teamName = Info_ValueForKey( playerInfo, "ait" );
			if ( Q_stricmp( teamName, va( "team_%c", 'a' + winnerTeam ) ) ) continue;
			teamKills += CG_AscendantRadarScore( clientNum, NULL );
			if ( memberLine[0] ) Q_strcat( memberLine, sizeof( memberLine ), " + " );
			Q_strcat( memberLine, sizeof( memberLine ), cgs.clientinfo[clientNum].name );
		}
		panelColor[0] = 0.01f; panelColor[1] = 0.03f;
		panelColor[2] = 0.08f; panelColor[3] = 0.76f;
		winnerColor[0] = 1.00f; winnerColor[1] = 0.78f;
		winnerColor[2] = 0.16f; winnerColor[3] = 1.00f;
		CG_FillRect( 100, 140, 440, 125, panelColor );
		CG_DrawRect( 100, 140, 440, 125, 2, winnerColor );
CG_DrawStringExt( -1, 320 - CG_DrawStrlen(powerTournament ? CG_LocalizedText("TOURNAMENT OF POWER WINNER") : CG_LocalizedText("BATTLE ROYALE DUOS WINNER / GANADOR")) * 4, 154, powerTournament ? CG_LocalizedText("TOURNAMENT OF POWER WINNER") : CG_LocalizedText("BATTLE ROYALE DUOS WINNER / GANADOR"),
			winnerColor, qtrue, qtrue, 8, 12, 0 );
		Com_sprintf( winnerLine, sizeof( winnerLine ), CG_LocalizedText("TEAM %c"), 'A' + winnerTeam );
		CG_DrawStringExt( -1, ( 640 - CG_DrawStrlen( winnerLine ) * 18 ) / 2,
			180, winnerLine, colorWhite, qtrue, qtrue, 18, 27, 0 );
		CG_DrawStringExt( -1, ( 640 - CG_DrawStrlen( memberLine ) * 7 ) / 2,
			217, memberLine, colorWhite, qfalse, qtrue, 7, 10, 0 );
		Com_sprintf( winnerLine, sizeof( winnerLine ), CG_LocalizedText("%d TEAM KILLS / BAJAS"), teamKills );
		CG_DrawStringExt( -1, ( 640 - CG_DrawStrlen( winnerLine ) * 8 ) / 2,
			239, winnerLine, winnerColor, qtrue, qtrue, 8, 11, 0 );
		}
	}

	if (
		breakUntil > cg.time
		&& !teamMode
		&& winnerClient >= 0
		&& winnerClient < cgs.maxclients
		&& cgs.clientinfo[winnerClient].infoValid
	) {
		winnerKills = CG_AscendantRadarScore( winnerClient, NULL );
		panelColor[0] = 0.01f;
		panelColor[1] = 0.03f;
		panelColor[2] = 0.08f;
		panelColor[3] = 0.76f;
		winnerColor[0] = 1.00f;
		winnerColor[1] = 0.78f;
		winnerColor[2] = 0.16f;
		winnerColor[3] = 1.00f;

		CG_FillRect( 120, 145, 400, 110, panelColor );
		CG_DrawRect( 120, 145, 400, 110, 2, winnerColor );
		CG_DrawStringExt(
			-1,
			( 640 - CG_DrawStrlen(
				CG_LocalizedText("BATTLE ROYALE WINNER / GANADOR")
			) * 10 ) / 2,
			160,
			CG_LocalizedText("BATTLE ROYALE WINNER / GANADOR"),
			winnerColor, qtrue, qtrue, 10, 15, 0
		);
		CG_DrawStringExt(
			-1,
			( 640 - CG_DrawStrlen(
				cgs.clientinfo[winnerClient].name
			) * 16 ) / 2,
			187,
			cgs.clientinfo[winnerClient].name,
			colorWhite, qtrue, qtrue, 16, 24, 0
		);
		Com_sprintf(
			winnerLine,
			sizeof( winnerLine ),
			CG_LocalizedText("%d KILLS / BAJAS"),
			winnerKills
		);
		CG_DrawStringExt(
			-1,
			( 640 - CG_DrawStrlen( winnerLine ) * 9 ) / 2,
			222,
			winnerLine,
			winnerColor, qtrue, qtrue, 9, 13, 0
		);
	}

	if ( breakUntil > cg.time ) {
		breakSeconds = ( breakUntil - cg.time + 999 ) / 1000;
		Com_sprintf(
			line,
			sizeof( line ),
			CG_LocalizedText("NEXT / SIGUIENTE  %d"),
			breakSeconds
		);
		CG_DrawStringExt(
			-1, RADAR_X - 91, RADAR_Y + 24,
			line, colorWhite, qtrue, qtrue, 5, 7, 0
		);
	}
}


/*
==================
CG_DrawAscendantRoundScore

Muestra el marcador que publica el servidor para Team Rounds.
==================
*/
static void CG_DrawAscendantRoundScore( void ) {
	const char *info;
	const char *battleInfo;
	const char *winnerName;
	int roundNumber;
	int redWins;
	int blueWins;
	int greenWins;
	int redLives;
	int blueLives;
	int roundLimit;
	int countdownUntil;
	int countdownSeconds;
	int roundEndTime;
	int roundSecondsLeft;
	int breakUntil;
	int breakSeconds;
	int winnerTeam;
	int matchWinner;
	int mvpClient;
	int mvpKills;
	int matchMVPClient;
	int matchMVPKills;
	int matchMVPDeaths;
	int matchMVPAssists;
	char line[64];
	char detailLine[128];
	vec4_t winnerColor;

	battleInfo = CG_ConfigString( CS_ASCENDANT_BATTLE_ROYALE );
	if (
		battleInfo[0]
		&& atoi( Info_ValueForKey( battleInfo, "enabled" ) ) != 0
	) {
		if ( atoi( Info_ValueForKey( battleInfo, "duos" ) ) != 0
			|| atoi( Info_ValueForKey( battleInfo, "power" ) ) != 0 ) {
			CG_DrawAscendantDuoLeaders(
				battleInfo,
				atoi( Info_ValueForKey( battleInfo, "power" ) ) != 0
			);
		} else {
			CG_DrawAscendantStruggleLeaders();
		}
		CG_DrawAscendantBattleRoyaleStatus( battleInfo );
		return;
	}

	info = CG_ConfigString( CS_ASCENDANT_ROUNDS );
	if ( !info[0] || atoi( Info_ValueForKey( info, "active" ) ) == 0 ) {
		if ( cgs.gametype == GT_STRUGGLE || cgs.gametype == GT_FFA ) {
			CG_DrawAscendantStruggleLeaders();
		}
		return;
	}
	if ( atoi( Info_ValueForKey( info, "duel" ) ) ) {
		CG_DrawAscendantDuelRespawn();
	}

	roundNumber = atoi( Info_ValueForKey( info, "round" ) );
	redWins = atoi( Info_ValueForKey( info, "red" ) );
	blueWins = atoi( Info_ValueForKey( info, "blue" ) );
	greenWins = atoi( Info_ValueForKey( info, "green" ) );
	redLives = atoi( Info_ValueForKey( info, "lr" ) );
	blueLives = atoi( Info_ValueForKey( info, "lb" ) );
	roundLimit = atoi( Info_ValueForKey( info, "limit" ) );
	if ( roundLimit < 1 ) {
		roundLimit = 1;
	}
	countdownUntil = atoi( Info_ValueForKey( info, "start" ) );
	roundEndTime = atoi( Info_ValueForKey( info, "end" ) );
	breakUntil = atoi( Info_ValueForKey( info, "break" ) );
	winnerTeam = atoi( Info_ValueForKey( info, "winner" ) );
	matchWinner = atoi( Info_ValueForKey( info, "match" ) );
	mvpClient = atoi( Info_ValueForKey( info, "mvp" ) );
	mvpKills = atoi( Info_ValueForKey( info, "mvpk" ) );
	matchMVPClient = atoi( Info_ValueForKey( info, "mmvp" ) );
	matchMVPKills = atoi( Info_ValueForKey( info, "mmk" ) );
	matchMVPDeaths = atoi( Info_ValueForKey( info, "mmd" ) );
	matchMVPAssists = atoi( Info_ValueForKey( info, "mma" ) );

	/* Marcador compacto sin panel: queda integrado debajo del radar. */
	roundSecondsLeft = ( roundEndTime - cg.time + 999 ) / 1000;
	if ( roundSecondsLeft < 0 ) {
		roundSecondsLeft = 0;
	}
	breakSeconds = ( breakUntil - cg.time + 999 ) / 1000;
	if ( breakSeconds < 0 ) {
		breakSeconds = 0;
	}
	if ( breakSeconds > 0 ) {
		Com_sprintf(
			line, sizeof( line ), CG_LocalizedText("R%02d FT%d  BREAK %02d"),
			roundNumber, roundLimit, breakSeconds
		);
	} else {
		Com_sprintf(
			line,
			sizeof( line ),
			CG_LocalizedText("R%02d FT%d  %02d:%02d"),
			roundNumber,
			roundLimit,
			roundSecondsLeft / 60,
			roundSecondsLeft % 60
		);
	}
 {const char *names[3];int a[3],b[3],duel=atoi(Info_ValueForKey(info,"duel"));
 names[0]=CG_LocalizedText("RED");names[1]=CG_LocalizedText("BLUE");names[2]=CG_LocalizedText("GREEN");
 a[0]=redWins;a[1]=blueWins;a[2]=greenWins;
 b[0]=duel?redLives:-1;b[1]=duel?blueLives:-1;b[2]=-1;
 CG_CompactScore(line,CG_LocalizedText("WINS"),duel?CG_LocalizedText("LIVES"):"",duel?2:3,names,a,b);
 }

	/* Cuenta regresiva sincronizada, independiente de centerprint. */
	if ( countdownUntil > cg.time ) {
		countdownSeconds =
			( countdownUntil - cg.time + 999 ) / 1000;
		if ( countdownSeconds < 1 ) {
			countdownSeconds = 1;
		} else if ( countdownSeconds > 3 ) {
			countdownSeconds = 3;
		}

		CG_DrawStringExt(
			-1, 320 - CG_DrawStrlen(CG_LocalizedText("ROUND STARTS IN")) * 3, 78, CG_LocalizedText("ROUND STARTS IN"), colorWhite,
			qtrue, qtrue, 6, 8, 0
		);

		Com_sprintf( line, sizeof( line ), "%d", countdownSeconds );
		CG_DrawStringExt(
			-1, 306, 91, line, colorWhite,
			qtrue, qtrue, 28, 34, 0
		);
		return;
	}

	/* Resultado persistente durante la pausa entre rondas. */
	if ( winnerTeam >= 1 && winnerTeam <= 3 ) {
		if ( winnerTeam == 1 ) {
			winnerName = CG_LocalizedText("RED");
			winnerColor[0] = 1.00f;
			winnerColor[1] = 0.20f;
			winnerColor[2] = 0.16f;
		} else if ( winnerTeam == 2 ) {
			winnerName = CG_LocalizedText("BLUE");
			winnerColor[0] = 0.20f;
			winnerColor[1] = 0.55f;
			winnerColor[2] = 1.00f;
		} else {
			winnerName = CG_LocalizedText("GREEN");
			winnerColor[0] = 0.20f;
			winnerColor[1] = 1.00f;
			winnerColor[2] = 0.32f;
		}
		winnerColor[3] = 1.00f;
		if ( matchWinner == winnerTeam ) {
			Com_sprintf(
				line, sizeof( line ), CG_LocalizedText("%s WINS THE MATCH"), winnerName
			);
		} else {
			Com_sprintf(
				line, sizeof( line ), CG_LocalizedText("%s WINS THE ROUND"), winnerName
			);
		}
		CG_DrawStringExt(
			-1,
			320 - (int)strlen( line ) * 6,
			matchWinner == winnerTeam ? 78 : 94,
			line,
			winnerColor,
			qtrue,
			qtrue,
			12,
			17,
			0
		);

		if ( breakSeconds > 0 ) {
			Com_sprintf(
				line,
				sizeof( line ),
				matchWinner == winnerTeam
					? CG_LocalizedText("PUBLIC CHAT  %02d")
					: CG_LocalizedText("ROUND BREAK  %02d"),
				breakSeconds
			);
			CG_DrawStringExt(
				-1,
				320 - CG_DrawStrlen( line ) * 3,
				matchWinner == winnerTeam ? 94 : 112,
				line,
				colorWhite,
				qtrue,
				qtrue,
				6,
				8,
				0
			);
		}

		/*
		 * El resumen esencial aparece automaticamente. TAB conserva el
		 * marcador completo con todos los jugadores y sus estadisticas.
		 */
		if ( matchWinner == winnerTeam ) {
			Com_sprintf(
				line,
				sizeof( line ),
				CG_LocalizedText("^1RED %d  ^7-  ^4BLUE %d  ^7-  ^2GREEN %d"),
				redWins,
				blueWins,
				greenWins
			);
			CG_DrawStringExt(
				-1,
				320 - CG_DrawStrlen( line ) * 3,
				breakSeconds > 0 ? 107 : 101,
				line,
				colorWhite,
				qfalse,
				qtrue,
				6,
				8,
				0
			);

			if (
				matchMVPClient >= 0
				&& matchMVPClient < cgs.maxclients
				&& cgs.clientinfo[matchMVPClient].infoValid
			) {
				Com_sprintf(
					detailLine,
					sizeof( detailLine ),
					CG_LocalizedText("MATCH MVP  %s   %d/%d/%d K/D/A"),
					cgs.clientinfo[matchMVPClient].name,
					matchMVPKills,
					matchMVPDeaths,
					matchMVPAssists
				);
				CG_DrawStringExt(
					-1,
					320 - CG_DrawStrlen( detailLine ) * 3,
					breakSeconds > 0 ? 120 : 114,
					detailLine,
					colorWhite,
					qtrue,
					qtrue,
					6,
					8,
					0
				);
			}
		} else if (
			mvpClient >= 0
			&& mvpClient < cgs.maxclients
			&& cgs.clientinfo[mvpClient].infoValid
		) {
			Com_sprintf(
				detailLine,
				sizeof( detailLine ),
				CG_LocalizedText("ROUND MVP  %s   %d KILLS"),
				cgs.clientinfo[mvpClient].name,
				mvpKills
			);
			CG_DrawStringExt(
				-1,
				320 - CG_DrawStrlen( detailLine ) * 3,
				breakSeconds > 0 ? 124 : 116,
				detailLine,
				colorWhite,
				qtrue,
				qtrue,
				6,
				8,
				0
			);
		}
	}
}


/*
==================
CG_RadarSweepAngle

Devuelve el angulo actual del barrido. Comienza arriba y gira
en sentido horario una vuelta cada RADAR_SWEEP_TIME milisegundos.
==================
*/
static float CG_RadarSweepAngle( void ) {
	float progress;

	progress =
		(float)( cg.time % RADAR_SWEEP_TIME )
		/ (float)RADAR_SWEEP_TIME;

	return
		progress * ( 2.0f * M_PI )
		- ( 0.5f * M_PI );
}


/*
==================
CG_DrawRadarSweep

Dibuja el rayo principal y varias lineas translucidas detras de el.
Se usan pequeños segmentos del whiteShader para no depender de una
extension de rotacion que no existe en el renderer de r1536.
==================
*/
#define CG_DrawPic CG_CompactRadarPic
#define CG_FillRect CG_CompactRadarFill
#define CG_DrawStringExt CG_CompactRadarText
static void CG_DrawRadarSweep(
	float center_x,
	float center_y,
	float radius,
	float sweepAngle
) {
	vec4_t color;
	float angle;
	float alpha;
	float pointSize;
	float radialFade,dx,dy;
	float px;
	float py;
	int trail;
	int step;

	for (
		trail = RADAR_SWEEP_TRAILS - 1;
		trail >= 0;
		trail--
	) {
		angle =
			sweepAngle
			- (float)trail * 0.040f;

		if ( trail == 0 ) {
			alpha = 0.92f;
			pointSize = 2.4f;
		} else {
			alpha =
				0.30f
				* (
					1.0f
					- (float)trail
						/ (float)RADAR_SWEEP_TRAILS
				);

			pointSize = 2.0f;
		}

		dx=cos(angle);dy=sin(angle);
		for ( step = 2; step <= (int)radius; step += 2 ) {
			radialFade =
				0.45f
				+ 0.55f
					* (float)step
					/ radius;

			color[0] = 0.25f;
			color[1] = 1.00f;
			color[2] = 0.32f;
			color[3] = alpha * radialFade;

			trap_R_SetColor( color );

			px =
				center_x
				+ dx * (float)step;

			py =
				center_y
				+ dy * (float)step;

			CG_DrawPic(
				qfalse,
				px - pointSize * 0.5f,
				py - pointSize * 0.5f,
				pointSize,
				pointSize,
				cgs.media.whiteShader
			);
		}
	}

	trap_R_SetColor( NULL );
}


void CG_InitRadarBlips( void ) {
	int i;

	cg_radarWarningAlready = qfalse;
	memset( cg_playerOrigins, 0, sizeof(cg_playerOrigins) );
	CG_RadarSnapshotReset();

	for ( i = 0; i < MAX_CLIENTS; i++ ) {
		cg_radarLastSweepHit[i] = -RADAR_SWEEP_HIT_WINDOW;
	}
}


static void CG_DrawRadarBlips( float x, float y, float w, float h ) {
	playerState_t	*ps;
	qboolean		warning;
	int				i;
	vec3_t			projection, temp;
	vec3_t			up = { 0.0f, 0.0f, 1.0f };
	vec4_t			draw_color;
	vec4_t			drawfull_color;
	vec4_t			drawteam_color;

	float			center_x;
	float			center_y;

	float			blip_x;
	float			blip_y;
	float			blip_w;
	float			blip_h;
	float			blip_angle;
	float			angle_difference;
	float			pulse;
	float			pulse_age;
	float			radar_radius;
	float			sweep_angle;
	float			original_alpha;
	vec4_t			pulse_color;

	float			powerLevel;
	float			powerLevel2;
	float			powerLevelAverage;
	float			powerLevelMaximum;
	float			powerLevelMaximum2;
	float			powerLevelMaximumAverage;

	float			difference, differenceCurrent, differenceMaximum;
	int localAscTeam;
	int targetAscTeam;
	qboolean friendly;

	ps = &cg.predictedPlayerState;
	warning = qfalse;

	center_x = x + 0.5f * w;
	center_y = y + 0.5f * h;
	radar_radius =
		( w < h ? w : h )
		* RADAR_SWEEP_RADIUS_SCALE;

	sweep_angle = CG_RadarSweepAngle();

	/*
	 * El nuevo midpoint es el fondo completo del dispositivo. Se dibuja
	 * primero para que el barrido y las señales queden realmente encima.
	 */
	CG_CompactRadarBase();

	CG_DrawRadarSweep(
		center_x,
		center_y,
		radar_radius,
		sweep_angle
	);

	for ( i = 0; i < MAX_CLIENTS; i++ ) {
		
		if ( !cg_playerOrigins[i].valid ) {
			continue;
		}
		if ( cg_playerOrigins[i].clientNum == cg.snap->ps.clientNum ) {
			continue;
		}

		// Calculate and check range
		VectorSubtract( cg_playerOrigins[i].pos, ps->origin, projection );
		if ( VectorLength( projection ) > RADAR_RANGE ) {
			localAscTeam=CG_RadarAscendantTeam(cg.snap->ps.clientNum);
			targetAscTeam=CG_RadarAscendantTeam(cg_playerOrigins[i].clientNum);
			friendly=localAscTeam>0 && localAscTeam==targetAscTeam;
			if(!localAscTeam && !targetAscTeam) friendly=cg_playerOrigins[i].team==cg.snap->ps.persistant[PERS_TEAM]
				&& cg_playerOrigins[i].team!=TEAM_FREE;
			if(!friendly || !(cg_playerOrigins[i].properties & RADAR_HELP)) continue;
			VectorNormalize(projection);VectorScale(projection,RADAR_RANGE*.90f,projection);
		}

		// Rotate so that north of radar is direction we're facing (in world coordinates!)
		RotatePointAroundVector(temp, up, projection, 90 - ps->viewangles[YAW] );
		VectorCopy( temp, projection );

		blip_x =
			( projection[0] / RADAR_RANGE )
			* RADAR_CONTENT_SCALE
			* w
			+ center_x;

		blip_y =
			( -projection[1] / RADAR_RANGE )
			* RADAR_CONTENT_SCALE
			* h
			+ center_y;

		blip_w = ( projection[2] / RADAR_RANGE) * 0.5f * RADAR_BLIPSIZE + RADAR_BLIPSIZE;
		blip_h = blip_w;

		/*
		 * La señal reacciona solamente cuando la alcanza el barrido.
		 */
		blip_angle = atan2(
			blip_y - center_y,
			blip_x - center_x
		);

		angle_difference =
			fabs( blip_angle - sweep_angle );

		while ( angle_difference > 2.0f * M_PI ) {
			angle_difference -= 2.0f * M_PI;
		}

		if ( angle_difference > M_PI ) {
			angle_difference =
				2.0f * M_PI
				- angle_difference;
		}

		/*
		 * Ventana suficientemente amplia para no saltarse una señal
		 * incluso con sv_fps bajo.
		 */
		if ( angle_difference < 0.14f ) {
			cg_radarLastSweepHit[i] = cg.time;
		}

		pulse_age =
			(float)(
				cg.time
				- cg_radarLastSweepHit[i]
			);

		pulse = 0.0f;

		if (
			pulse_age >= 0.0f
			&& pulse_age < RADAR_SWEEP_HIT_WINDOW
		) {
			pulse =
				1.0f
				- pulse_age
					/ (float)RADAR_SWEEP_HIT_WINDOW;
		}

		blip_w += pulse * 5.0f;
		blip_h += pulse * 5.0f;

		powerLevel = cg.snap->ps.powerLevel[plCurrent];
		powerLevel2 = cg_playerOrigins[i].pl;
		powerLevelMaximum = cg.snap->ps.powerLevel[plMaximum];
		powerLevelMaximum2 = cg_playerOrigins[i].plMax;

		differenceCurrent = powerLevel2 > 0
			? 1.0f - (powerLevel / powerLevel2) : 0.0f;
		differenceMaximum = powerLevelMaximum2 > 0
			? 1.0f - (powerLevelMaximum / powerLevelMaximum2) : 0.0f;

		if(differenceCurrent > 1.0f){differenceCurrent = 1.0f;}
		if(differenceCurrent < 0.0f){differenceCurrent = 0.0f;}
		if(differenceMaximum > 1.0f){differenceMaximum = 1.0f;}
		if(differenceMaximum < 0.0f){differenceMaximum = 0.0f;}

		difference = differenceCurrent/* + differenceMaximum*/;

		if(difference > 1.0f){difference = 1.0f;}
		if(difference < 0.0f){difference = 0.0f;}

		//CG_Printf("Difference: %f\n",difference);

		// Set the blip color with respect to team.
		// The brighter the color, the higher the power level is compared to your own.
		// The blip fades down as the player's current power level gets lower then their maximum.
		// Should plHealth also effect the fade?
		localAscTeam = CG_RadarAscendantTeam( cg.snap->ps.clientNum );
		targetAscTeam = CG_RadarAscendantTeam( cg_playerOrigins[i].clientNum );
		friendly = localAscTeam > 0 && localAscTeam == targetAscTeam;
		if ( !localAscTeam && !targetAscTeam ) {
			friendly = cg_playerOrigins[i].team ==
				cg.snap->ps.persistant[PERS_TEAM]
				&& cg_playerOrigins[i].team != TEAM_FREE;
		}
		if(friendly && (cg_playerOrigins[i].properties & RADAR_HELP))
			CG_DrawRadarHelp(center_x,center_y,blip_x,blip_y);
		if(cg_playerOrigins[i].properties & RADAR_KNOCKOUT) {
			/* Constant opacity/size: a KO has no detectable ki to scale by.
			 * Different glyphs remain readable without relying on color alone. */
			CG_DrawRadarKO(blip_x,blip_y,friendly);
			continue;
		}
		if(friendly && (cg_playerOrigins[i].properties & RADAR_HELP)) {
			vec4_t helpColor={0.10f,0.65f,1.0f,0.7f};
			helpColor[3]=0.45f+0.25f*sin(cg.time*0.008f);
			trap_R_SetColor(helpColor);
			CG_DrawPic(qfalse,blip_x-10,blip_y-10,20,20,cgs.media.RadarBurstShader);
			CG_DrawStringExt(-1,(int)blip_x-3,(int)blip_y-4,"!",colorCyan,qtrue,qtrue,6,8,0);
		}
		if ( friendly ) {
			MAKERGBA( draw_color, 0.16f, 0.80f, 1.0f,
				powerLevelMaximum2 > 0 ? powerLevel2 / powerLevelMaximum2 : 0.3f );
			MAKERGBA( drawteam_color, 0.2f, 0.9f, 1.0f, 1.0f );
			MAKERGBA( drawfull_color, 0.2f, 0.9f, 1.0f, 1.0f );
		} else {
			MAKERGBA( draw_color, 1.0f, 0.30f + difference * 0.2f, 0.16f,
				powerLevelMaximum2 > 0 ? powerLevel2 / powerLevelMaximum2 : 0.3f );
			MAKERGBA( drawfull_color, 1.0f, 0.26f, 0.12f, 1.0f );
		}

		original_alpha = draw_color[3];
		draw_color[3] =
			original_alpha
			+ pulse * ( 1.0f - original_alpha );

		/* Halo breve producido por el contacto con el barrido. */
		if ( pulse > 0.0f ) {
			pulse_color[0] = friendly ? 0.2f : 1.0f;
			pulse_color[1] = friendly ? 0.9f : 0.35f;
			pulse_color[2] = friendly ? 1.0f : 0.12f;
			pulse_color[3] = pulse * 0.65f;

			trap_R_SetColor( pulse_color );

			CG_DrawPic(
				qfalse,
				blip_x - blip_w,
				blip_y - blip_h,
				blip_w * 2.0f,
				blip_h * 2.0f,
				cgs.media.RadarBurstShader
			);
		}

		// Draw the blip and possible warnings and bursts
		trap_R_SetColor( draw_color );
		CG_DrawPic(qfalse, blip_x - 0.5f * blip_w, blip_y - 0.5f * blip_h, blip_w, blip_h, cgs.media.RadarBlipShader );

		trap_R_SetColor( drawfull_color );		
		if ( cg_playerOrigins[i].properties & RADAR_BURST ) {
			CG_DrawPic(qfalse, blip_x - 0.5f * blip_w, blip_y - 0.5f * blip_h, blip_w, blip_h, cgs.media.RadarBurstShader );
		}

		if ( !friendly && ( cg_playerOrigins[i].properties & RADAR_WARN ) ) {
			CG_DrawPic(qfalse, blip_x - 0.5f * blip_w, blip_y - 0.5f * blip_h, blip_w, blip_h, cgs.media.RadarWarningShader );
			// Atleast one warning was on the radar this screen.
			// NOTE: Used to check if a warning sound needs to be issued.
			warning = qtrue;
		}

		// Draw the team blip
		if ( friendly ) {
			trap_R_SetColor( drawteam_color );
			CG_DrawPic(qfalse, blip_x - 0.5f * blip_w, blip_y - 0.5f * blip_h, blip_w, blip_h, cgs.media.RadarBlipTeamShader );
		}

		trap_R_SetColor( NULL );
	}

	// Handle the warning sound.
	if ( warning && !cg_radarWarningAlready ) {
		cg_radarWarningAlready = qtrue;
		trap_S_StartLocalSound( cgs.media.radarwarningSound, CHAN_LOCAL_SOUND );
	}
	if ( !warning ) {
		cg_radarWarningAlready = qtrue;
	}

}

void CG_DrawRadar(void) {
	playerState_t *ps = &cg.predictedPlayerState;

	CG_DrawRadarBlips(RADAR_X,RADAR_Y,RADAR_SIZE,RADAR_SIZE);

	CG_DrawAscendantRoundScore();
}
