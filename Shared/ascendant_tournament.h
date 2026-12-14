#ifndef ASCENDANT_TOURNAMENT_H
#define ASCENDANT_TOURNAMENT_H

#define ASC_TOURNAMENT_COUNTDOWN 10000
#define ASC_TOURNAMENT_ENTRIES 16
#define ASC_TOURNAMENT_ENTRY_BASE MAX_CLIENTS
#define ASC_TOURNAMENT_MAX_TURN_ENTRIES 8
#define ASC_TOURNAMENT_OPENING_SHOT 1800
#define ASC_TOURNAMENT_BRACKET_HOLD 5000
#define ASC_TOURNAMENT_VICTORY_SHOTS 14000

enum {
	ASC_TOURNEY_CHECKIN, ASC_TOURNEY_FIGHT, ASC_TOURNEY_DEFEAT,
	ASC_TOURNEY_CHAMPION, ASC_TOURNEY_BREAK, ASC_TOURNEY_INTRO, ASC_TOURNEY_HANDOFF
};

#ifdef ASC_TOURNAMENT_MAP_RULES
qboolean ASC_TournamentArena(const char *map) {
	return !Q_stricmp(map,"TournyNoRingOut") || !Q_stricmp(map,"TournyNoLimit")
		|| !Q_stricmp(map,"Tournament") || !Q_stricmp(map,"MoonGate") || !Q_stricmp(map,"MoonGateDay");
}
#else
qboolean ASC_TournamentArena(const char *map);
#endif

#endif
