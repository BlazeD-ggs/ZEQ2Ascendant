/*
===========================================================================
Copyright (C) 1999-2005 Id Software, Inc.

This file is part of Quake III Arena source code.

Quake III Arena source code is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.

Quake III Arena source code is distributed in the hope that it will be
useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Quake III Arena source code; if not, write to the Free Software
Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
===========================================================================
*/
//
/*
=======================================================================

MULTIPLAYER MENU (SERVER BROWSER)

=======================================================================
*/


#include "ui_local.h"
#include "ui_remake.h"


#define MAX_GLOBALSERVERS		128
#define MAX_PINGREQUESTS		32
#define MAX_ADDRESSLENGTH		64
#define MAX_HOSTNAMELENGTH		64
#define MAX_MAPNAMELENGTH		16
#define MAX_LISTBOXITEMS		128
#define MAX_LOCALSERVERS		128
#define MAX_STATUSLENGTH		64
#define MAX_LEAGUELENGTH		28
#define MAX_LISTBOXWIDTH		68

#define ART_BACK0				"interface/art/back_0"
#define ART_BACK1				"interface/art/back_1"
#define ART_CREATE0				"interface/art/create_0"
#define ART_CREATE1				"interface/art/create_1"
#define ART_SPECIFY0			"interface/art/specify_0"
#define ART_SPECIFY1			"interface/art/specify_1"
#define ART_REFRESH0			"interface/art/refresh_0"
#define ART_REFRESH1			"interface/art/refresh_1"
#define ART_CONNECT0			"interface/art/fight_0"
#define ART_CONNECT1			"interface/art/fight_1"
#define ART_ARROWS0				"interface/art/arrows_vert_0"
#define ART_ARROWS_UP			"interface/art/arrows_vert_top"
#define ART_ARROWS_DOWN			"interface/art/arrows_vert_bot"
#define ART_UNKNOWNMAP			"interface/art/unknownmap"
#define ART_REMOVE0				"interface/art/delete_0"
#define ART_REMOVE1				"interface/art/delete_1"

#define ID_MASTER			10
#define ID_GAMETYPE			11
#define ID_SORTKEY			12
#define ID_SHOW_FULL		13
#define ID_SHOW_EMPTY		14
#define ID_LIST				15
#define ID_SCROLL_UP		16
#define ID_SCROLL_DOWN		17
#define ID_BACK				18
#define ID_CONNECT			19
#define ID_CREATE			20
#define ID_REFRESH			21
#define ID_SPECIFY			22
#define ID_REMOVE			23

#define GR_LOGO				30
#define GR_LETTERS			31

#define UIAS_LOCAL			0
#define UIAS_GLOBAL1			1
#define UIAS_GLOBAL2			2
#define UIAS_GLOBAL3			3
#define UIAS_GLOBAL4			4
#define UIAS_GLOBAL5			5
#define UIAS_FAVORITES			6

#define SORT_HOST			0
#define SORT_MAP			1
#define SORT_CLIENTS		2
#define SORT_GAME			3
#define SORT_PING			4

#define GAMES_ALL			0
#define GAMES_STRUGGLE		1

static const char *master_items[] = {
	"Local",
	"Internet",
	"Internet2",
	"Internet3",
	"Internet4",
	"Internet5",
	"Favorites",
	NULL
};

static const char *servertype_items[] = {
	//"All",
	"Struggle",
	NULL
};

static const char *sortkey_items[] = {
	"Server Name",
	"Map Name",
	"Open Player Spots",
	"Game Type",
	"Ping Time",
	NULL
};

static void ArenaServers_LocalizeLists(void) {
	int i;
	static const char *keys[] = {"Server Name","Map Name","Open Player Spots","Game Type","Ping Time"};
	for (i=0;i<5;i++) sortkey_items[i]=UI_SettingsText(keys[i]);
	master_items[6]=UI_SettingsText("Favorites");
}

static char* gamenames[] = {
/*	
	"DM ",	// deathmatch
	"1v1",	// tournament
	"SP ",	// single player
	"Team DM",	// team deathmatch
	"CTF",	// capture the flag
	"One Flag CTF",		// one flag ctf
	"OverLoad",				// Overload
	"Harvester",			// Harvester
	"Rocket Arena 3",	// Rocket Arena 3
	"Q3F",						// Q3F
	"Urban Terror",		// Urban Terror
	"OSP",						// Orange Smoothie Productions
*/
	"ZEQ2-Lite",	// ZEQ2Lite
	"???",			// unknown
	NULL
};

static char* netnames[] = {
	"??? ",
	"UDP ",
	"UDP6",
	NULL
};

static char quake3worldMessage[] = "";

typedef struct {
	char	adrstr[MAX_ADDRESSLENGTH];
	int		start;
} pinglist_t;

typedef struct servernode_s {
	char	adrstr[MAX_ADDRESSLENGTH];
	char	hostname[MAX_HOSTNAMELENGTH+3];
	char	mapname[MAX_MAPNAMELENGTH];
	int		numclients;
	int		maxclients;
	int		replaceableBots;
	int		pingtime;
	int		gametype;
	int		ascMode;
	qboolean isAscendant;
	char	gamename[16];
	int		nettype;
	int		minPing;
	int		maxPing;
	qboolean needPassword;
	int protocol;

} servernode_t; 

typedef struct {
	char			buff[MAX_LISTBOXWIDTH];
	servernode_t*	servernode;
} table_t;

typedef struct {
	menuframework_s		menu;

	menutext_s			banner;

	menulist_s			master;
	menulist_s			gametype;
	menulist_s			sortkey;
	menuradiobutton_s	showfull;
	menuradiobutton_s	showempty;

	menulist_s			list;
	menubitmap_s		mappic;
	menubitmap_s		arrows;
	menubitmap_s		up;
	menubitmap_s		down;
	menutext_s			status;
	menutext_s			statusbar;

	menutext_s			go;	
	menutext_s			create;
	menutext_s			refresh;
	menutext_s			specify;
	menutext_s			back;
	menubitmap_s		remove;	

	pinglist_t			pinglist[MAX_PINGREQUESTS];
	table_t				table[MAX_LISTBOXITEMS];
	char*				items[MAX_LISTBOXITEMS];
	int					numqueriedservers;
	int					*numservers;
	servernode_t		*serverlist;	
	int					currentping;
	qboolean			refreshservers;
	int					nextpingtime;
	int					maxservers;
	int					refreshtime;
	char				favoriteaddresses[MAX_FAVORITESERVERS][MAX_ADDRESSLENGTH];
	int					numfavoriteaddresses;

} arenaservers_t;
static menufield_s mrServerSearch;
static menuaction_s mrServerTabs[3],mrServerFilter,mrServerFavorite,mrFiltersToggle;
static qboolean mrFiltersExpanded;
static menuaction_s mrServerPasswordFilter,mrServerSort,mrServerModeButton;
static int mrServerMode;
static const char *mrBrowserModes[9]={"ALL MODES","STRUGGLE","TEAM ROUNDS","BATTLE ROYALE","BR DUOS","TEAM DUEL","TOURNAMENT","TOURNAMENT OF POWER","FFA"};
static int mrServerTab;
static char mrServerQuery[64];
static qboolean mrServerNoPassword;

static arenaservers_t	g_arenaservers;


static servernode_t		g_globalserverlist[MAX_GLOBALSERVERS];
static int				g_numglobalservers;
static servernode_t		g_localserverlist[MAX_LOCALSERVERS];
static int				g_numlocalservers;
static servernode_t		g_favoriteserverlist[MAX_FAVORITESERVERS];
static int				g_numfavoriteservers;
static int				g_servertype;
static int				g_gametype;

static qboolean ArenaServers_Full(const servernode_t *server) {
 return server->maxclients>0 && server->numclients>=server->maxclients && server->replaceableBots<=0;
}
static qboolean ArenaServers_Compatible(const servernode_t *server){int local=(int)trap_Cvar_VariableValue("protocol");if(!local)local=76;return server->isAscendant && (!server->protocol||server->protocol==local);}
static const char *ArenaServers_ModeName( const servernode_t *server ) {
	if ( server->gametype == GT_TOURNAMENT ) {
		return "TOURNAMENT";
	}
	if ( server->gametype == GT_STRUGGLE ) {
		switch ( server->ascMode ) {
		case 1: return "TEAM ROUNDS";
		case 2: return "BATTLE ROYALE";
		case 3: return "BR DUOS";
		case 4: return "TEAM DUEL";
		case 5: return "TOURNAMENT";
		default: return "STRUGGLE";
		}
	}
	switch ( server->gametype ) {
	case GT_FFA: return "FFA";
	case GT_TEAM: return "TEAM";
	case GT_CTF: return "CTF";
	default: return "OTHER";
	}
}
static int				g_sortkey;
/* Display-only labels: preserve canonical mode names used by sorting. */
static const char *ArenaServers_DisplayModeName( const servernode_t *server ) {
	const char *name;
	const char *label;
	name = ArenaServers_ModeName(server);
	label = UI_SettingsText(name);
	if (strlen(label) > 14) {
		if (!strcmp(name, "TEAM ROUNDS")) return UI_SettingsText("TEAM RND.");
		if (!strcmp(name, "TEAM DUEL")) return UI_SettingsText("TEAM DUELS");
	}
	return label;
}
static int				g_emptyservers;
static int				g_fullservers;


/*
=================
ArenaServers_MaxPing
=================
*/
static int ArenaServers_MaxPing( void ) {
	int		maxPing;

	maxPing = (int)trap_Cvar_VariableValue( "cl_maxPing" );
	if( maxPing < 100 ) {
		maxPing = 100;
	}
	return maxPing;
}


/*
=================
ArenaServers_Compare
=================
*/
static int QDECL ArenaServers_Compare( const void *arg1, const void *arg2 ) {
	float			f1;
	float			f2;
	servernode_t*	t1;
	servernode_t*	t2;

	t1 = (servernode_t *)arg1;
	t2 = (servernode_t *)arg2;

	switch( g_sortkey ) {
	case SORT_HOST:
		return Q_stricmp( t1->hostname, t2->hostname );

	case SORT_MAP:
		return Q_stricmp( t1->mapname, t2->mapname );

	case SORT_CLIENTS:
		f1 = t1->maxclients - t1->numclients;
		if( f1 < 0 ) {
			f1 = 0;
		}

		f2 = t2->maxclients - t2->numclients;
		if( f2 < 0 ) {
			f2 = 0;
		}

		if( f1 < f2 ) {
			return 1;
		}
		if( f1 == f2 ) {
			return 0;
		}
		return -1;

	case SORT_GAME:
		return Q_stricmp( ArenaServers_ModeName( t1 ), ArenaServers_ModeName( t2 ) );

	case SORT_PING:
		if( t1->pingtime < t2->pingtime ) {
			return -1;
		}
		if( t1->pingtime > t2->pingtime ) {
			return 1;
		}
		return Q_stricmp( t1->hostname, t2->hostname );
	}

	return 0;
}


/*
=================
ArenaServers_Go
=================
*/
static struct {
	menuframework_s menu;
	menufield_s field;
	menutext_s connect,back;
	char address[MAX_ADDRESSLENGTH];
} ascPassword;

static void Password_FieldDraw(void *unused) {
	char masked[65];
	int i,len=strlen(ascPassword.field.field.buffer);
	int start=ascPassword.field.field.scroll;
	if(start>len) start=len;
	len-=start;
	if(len>24) len=24;
	for(i=0;i<len;i++) masked[i]='*';
	masked[len]=0;
	UI_DrawString(240,215,masked,UI_LEFT|UI_SMALLFONT,color_white);
	if(Menu_ItemAtCursor(&ascPassword.menu)==&ascPassword.field && ((uis.realtime/400)&1))
		UI_DrawString(240+(ascPassword.field.field.cursor-start)*SMALLCHAR_WIDTH*0.7f,215,"|",UI_LEFT|UI_SMALLFONT,color_white);
}
static void Password_Event(void *ptr,int event) {
	int id=((menucommon_s*)ptr)->id;
	if(event!=QM_ACTIVATED) return;
	if(id==1) {
		trap_Cvar_Set("password",ascPassword.field.field.buffer);
		memset(ascPassword.field.field.buffer,0,sizeof(ascPassword.field.field.buffer));
		UI_PopMenu();
		trap_Cmd_ExecuteText(EXEC_APPEND,va("connect \"%s\"\n",ascPassword.address));
	} else {
		memset(ascPassword.field.field.buffer,0,sizeof(ascPassword.field.field.buffer));
		UI_PopMenu();
	}
}
static sfxHandle_t Password_Key(int key) {
	if(key==K_ESCAPE || key==K_MOUSE2) {
		Password_Event(&ascPassword.back,QM_ACTIVATED);return menu_out_sound;
	}
	if((key==K_ENTER || key==K_KP_ENTER) && Menu_ItemAtCursor(&ascPassword.menu)!=&ascPassword.back) {
		Password_Event(&ascPassword.connect,QM_ACTIVATED);return menu_move_sound;
	}
	return Menu_DefaultKey(&ascPassword.menu,key);
}
static void Password_Draw(void) {
	vec4_t background={0.01f,0.04f,0.10f,0.97f};
	vec4_t edge={0.1f,0.7f,1.0f,1.0f};
	UI_FillRect(160,140,320,205,background);
	UI_DrawRect(160,140,320,205,edge);
	UI_DrawProportionalString(320,164,UI_SettingsText("SERVER PASSWORD"),UI_CENTER|UI_TINYFONT|UI_DROPSHADOW,color_white);
	UI_DrawString(230,215,UI_SettingsText("Password:"),UI_RIGHT|UI_SMALLFONT,color_white);
	Menu_Draw(&ascPassword.menu);
}
static void Password_Open(const char *address) {
	int i;
	/* Browser addresses must not introduce console command syntax. */
	for(i=0;address[i];i++) if(address[i]=='"' || address[i]==';' || address[i]=='\n' || address[i]=='\r') return;
	memset(&ascPassword,0,sizeof(ascPassword));
	Q_strncpyz(ascPassword.address,address,sizeof(ascPassword.address));
	ascPassword.menu.draw=Password_Draw;
	ascPassword.menu.key=Password_Key;
	ascPassword.menu.wrapAround=qtrue;
	/* Disconnected clients replace non-fullscreen menus with the main menu. */
	ascPassword.menu.fullscreen=qtrue;
	ascPassword.field.generic.type=MTYPE_FIELD;
	ascPassword.field.generic.flags=QMF_SMALLFONT;
	ascPassword.field.generic.x=240;ascPassword.field.generic.y=215;
	ascPassword.field.generic.ownerdraw=Password_FieldDraw;
	ascPassword.field.field.widthInChars=24;
	ascPassword.field.field.maxchars=63;
	ascPassword.connect.generic.type=MTYPE_PTEXT;
	ascPassword.connect.generic.id=1;
	ascPassword.connect.generic.callback=Password_Event;
	ascPassword.connect.generic.x=320;ascPassword.connect.generic.y=266;
	ascPassword.connect.generic.flags=QMF_CENTER_JUSTIFY|QMF_PULSEIFFOCUS;
	ascPassword.connect.string=(char *)UI_SettingsText("CONNECT");ascPassword.connect.color=color_white;
	ascPassword.connect.style=UI_CENTER|UI_TINYFONT;
	ascPassword.back=ascPassword.connect;
	ascPassword.back.generic.id=2;ascPassword.back.generic.y=299;
	ascPassword.back.string=(char *)UI_SettingsText("CANCEL");
	Menu_AddItem(&ascPassword.menu,&ascPassword.field);
	Menu_AddItem(&ascPassword.menu,&ascPassword.connect);
	Menu_AddItem(&ascPassword.menu,&ascPassword.back);
	UI_PushMenu(&ascPassword.menu);
}

static void ArenaServers_Go( void ) {
	servernode_t*	servernode;

	if(g_arenaservers.list.curvalue<0 || g_arenaservers.list.curvalue>=g_arenaservers.list.numitems) return;
	servernode = g_arenaservers.table[g_arenaservers.list.curvalue].servernode;
	if( servernode ) {
		if(!ArenaServers_Compatible(servernode))return;
		if(ArenaServers_Full(servernode))return;
		if(servernode->needPassword) {Password_Open(servernode->adrstr);return;}
		trap_Cmd_ExecuteText( EXEC_APPEND, va( "connect %s\n", servernode->adrstr ) );
	}
}


/*
=================
ArenaServers_UpdatePicture
=================
*/
static void ArenaServers_UpdatePicture( void ) {
	static char		picname[64];
	servernode_t*	servernodeptr;

	if( !g_arenaservers.list.numitems ) {
		g_arenaservers.mappic.generic.name = NULL;
	}
	else {
		servernodeptr = g_arenaservers.table[g_arenaservers.list.curvalue].servernode;
		g_arenaservers.mappic.generic.name = NULL;
		if (servernodeptr->mapname[0]) {
			UI_MapPreviewPath(servernodeptr->mapname, ".png", picname, sizeof(picname));
			g_arenaservers.mappic.generic.name = picname;
		}
	
	}

	// force shader update during draw
	g_arenaservers.mappic.shader = 0;
}


/*
=================
ArenaServers_UpdateMenu
=================
*/
static void ArenaServers_UpdateMenu( void ) {
	int				i;
	int				j;
	int				count;
	char*			buff;
	servernode_t*	servernodeptr;
	table_t*		tableptr;
	char			*pingColor;

	if( g_arenaservers.numqueriedservers > 0 ) {
		// servers found
		if( g_arenaservers.refreshservers && ( g_arenaservers.currentping <= g_arenaservers.numqueriedservers ) ) {
			// show progress
			Com_sprintf( g_arenaservers.status.string, MAX_STATUSLENGTH, UI_SettingsText("%d of %d ZEQ2-Lite Servers."), g_arenaservers.currentping, g_arenaservers.numqueriedservers);
			g_arenaservers.statusbar.string  = (char *)UI_SettingsText("Press SPACE to stop");
			qsort( g_arenaservers.serverlist, *g_arenaservers.numservers, sizeof( servernode_t ), ArenaServers_Compare);
		}
		else {
			// all servers pinged - enable controls
			g_arenaservers.master.generic.flags		&= ~QMF_GRAYED;
			g_arenaservers.gametype.generic.flags	&= ~QMF_GRAYED;
			g_arenaservers.sortkey.generic.flags	&= ~QMF_GRAYED;
			g_arenaservers.showempty.generic.flags	&= ~QMF_GRAYED;
			g_arenaservers.showfull.generic.flags	&= ~QMF_GRAYED;
			g_arenaservers.list.generic.flags		&= ~QMF_GRAYED;
			g_arenaservers.refresh.generic.flags	&= ~QMF_GRAYED;
			g_arenaservers.go.generic.flags			&= ~QMF_GRAYED;

			// update status bar
			if( g_servertype >= UIAS_GLOBAL1 && g_servertype <= UIAS_GLOBAL5 ) {
				g_arenaservers.statusbar.string = quake3worldMessage;
			}
			else {
				g_arenaservers.statusbar.string = "";
			}

		}
	}
	else {
		// no servers found
		if( g_arenaservers.refreshservers ) {
			Q_strncpyz( g_arenaservers.status.string,UI_SettingsText("Scanning For Servers."),MAX_STATUSLENGTH );
			g_arenaservers.statusbar.string = (char *)UI_SettingsText("Press SPACE to stop");

			// disable controls during refresh
			g_arenaservers.master.generic.flags		|= QMF_GRAYED;
			g_arenaservers.gametype.generic.flags	|= QMF_GRAYED;
			g_arenaservers.sortkey.generic.flags	|= QMF_GRAYED;
			g_arenaservers.showempty.generic.flags	|= QMF_GRAYED;
			g_arenaservers.showfull.generic.flags	|= QMF_GRAYED;
			g_arenaservers.list.generic.flags		|= QMF_GRAYED;
			g_arenaservers.refresh.generic.flags	|= QMF_GRAYED;
			g_arenaservers.go.generic.flags			|= QMF_GRAYED;
		}
		else {
			if( g_arenaservers.numqueriedservers < 0 ) {
				Q_strncpyz(g_arenaservers.status.string,UI_SettingsText("No Response From Master Server."),MAX_STATUSLENGTH );
			}
			else {
				Q_strncpyz(g_arenaservers.status.string,UI_SettingsText("No Servers Found."),MAX_STATUSLENGTH );
			}

			// update status bar
			if( g_servertype >= UIAS_GLOBAL1 && g_servertype <= UIAS_GLOBAL5 ) {
				g_arenaservers.statusbar.string = quake3worldMessage;
			}
			else {
				g_arenaservers.statusbar.string = "";
			}

			// end of refresh - set control state
			g_arenaservers.master.generic.flags		&= ~QMF_GRAYED;
			g_arenaservers.gametype.generic.flags	&= ~QMF_GRAYED;
			g_arenaservers.sortkey.generic.flags	&= ~QMF_GRAYED;
			g_arenaservers.showempty.generic.flags	&= ~QMF_GRAYED;
			g_arenaservers.showfull.generic.flags	&= ~QMF_GRAYED;
			g_arenaservers.list.generic.flags		|= QMF_GRAYED;
			g_arenaservers.refresh.generic.flags	&= ~QMF_GRAYED;
			g_arenaservers.go.generic.flags			|= QMF_GRAYED;
		}

		// zero out list box
		g_arenaservers.list.numitems = 0;
		g_arenaservers.list.curvalue = 0;
		g_arenaservers.list.top      = 0;

		// update picture
		ArenaServers_UpdatePicture();
		return;
	}

	// build list box strings - apply culling filters
	servernodeptr = g_arenaservers.serverlist;
	count         = *g_arenaservers.numservers;
	for( i = 0, j = 0; i < count; i++, servernodeptr++ ) {
		tableptr = &g_arenaservers.table[j];
		tableptr->servernode = servernodeptr;
		buff = tableptr->buff;
		if(!MR_Contains(servernodeptr->hostname,mrServerSearch.field.buffer)
			&& !MR_Contains(servernodeptr->mapname,mrServerSearch.field.buffer))continue;
		if(mrServerNoPassword && servernodeptr->needPassword)continue;
		if(mrServerMode && Q_stricmp(ArenaServers_ModeName(servernodeptr),mrBrowserModes[mrServerMode]))continue;

		// can only cull valid results
		if( !g_emptyservers && !servernodeptr->numclients &&
			(g_servertype != UIAS_FAVORITES || servernodeptr->maxclients > 0) ) {
			continue;
		}

		if( !g_fullservers && ArenaServers_Full(servernodeptr) ) {
			continue;
		}
/*
		if( Q_strncmp( "zeq2", servernodeptr->gamename, 4) ) {
			continue;
		}
*/
		switch( g_gametype ) {
		case GAMES_ALL:
			break;

		case GAMES_STRUGGLE:
			if( servernodeptr->gametype != GT_STRUGGLE ) {
				continue;
			}
			break;
		}

		if( servernodeptr->pingtime < servernodeptr->minPing ) {
			pingColor = S_COLOR_BLUE;
		}
		else if( servernodeptr->maxPing && servernodeptr->pingtime > servernodeptr->maxPing ) {
			pingColor = S_COLOR_BLUE;
		}
		else if( servernodeptr->pingtime < 200 ) {
			pingColor = S_COLOR_GREEN;
		}
		else if( servernodeptr->pingtime < 400 ) {
			pingColor = S_COLOR_YELLOW;
		}
		else {
			pingColor = S_COLOR_RED;
		}

		Com_sprintf( buff, MAX_LISTBOXWIDTH, "%-16.16s %-12.12s %2d/%2d %-4.4s %-14.14s %3s %s%3d", 
			servernodeptr->hostname, servernodeptr->mapname, servernodeptr->numclients,
			servernodeptr->maxclients, servernodeptr->gamename,
			ArenaServers_DisplayModeName( servernodeptr ),
			netnames[servernodeptr->nettype], pingColor, servernodeptr->pingtime );

		j++;
	}

	g_arenaservers.list.numitems = j;
	g_arenaservers.list.curvalue = 0;
	g_arenaservers.list.top      = 0;

	// update picture
	ArenaServers_UpdatePicture();
}


/*
=================
ArenaServers_Remove
=================
*/
static void ArenaServers_StopRefresh(void);
void ArenaServers_SaveChanges(void);

static servernode_t *ArenaServers_Selected(void)
{
	int index = g_arenaservers.list.curvalue;
	if (index < 0 || index >= g_arenaservers.list.numitems) return NULL;
	return g_arenaservers.table[index].servernode;
}

static int ArenaServers_FavoriteIndex(const char *address)
{
	int i;
	for (i = 0; i < g_arenaservers.numfavoriteaddresses; i++)
		if (!Q_stricmp(g_arenaservers.favoriteaddresses[i], address)) return i;
	return -1;
}

static void ArenaServers_Remove(void)
{
	servernode_t *selected = ArenaServers_Selected();
	char address[MAX_ADDRESSLENGTH];
	int i, index, row, top;

	if (!selected) return;
	Q_strncpyz(address, selected->adrstr, sizeof(address));
	index = ArenaServers_FavoriteIndex(address);
	if (index < 0) return;

	row = g_arenaservers.list.curvalue;
	top = g_arenaservers.list.top;
	if (g_servertype == UIAS_FAVORITES) ArenaServers_StopRefresh();

	--g_arenaservers.numfavoriteaddresses;
	memmove(&g_arenaservers.favoriteaddresses[index],
	        &g_arenaservers.favoriteaddresses[index+1],
	        (g_arenaservers.numfavoriteaddresses-index)*sizeof(g_arenaservers.favoriteaddresses[0]));
	g_arenaservers.favoriteaddresses[g_arenaservers.numfavoriteaddresses][0] = 0;
	for (i = 0; i < g_numfavoriteservers; i++) {
		if (Q_stricmp(g_favoriteserverlist[i].adrstr, address)) continue;
		--g_numfavoriteservers;
		memmove(&g_favoriteserverlist[i], &g_favoriteserverlist[i+1],
		        (g_numfavoriteservers-i)*sizeof(g_favoriteserverlist[0]));
		memset(&g_favoriteserverlist[g_numfavoriteservers], 0, sizeof(g_favoriteserverlist[0]));
		break;
	}
	ArenaServers_SaveChanges();
	if (g_servertype != UIAS_FAVORITES) return;

	g_arenaservers.numqueriedservers = g_arenaservers.currentping = g_numfavoriteservers;
	ArenaServers_UpdateMenu();
	if (g_arenaservers.list.numitems) {
		g_arenaservers.list.curvalue = (int)Com_Clamp(0, g_arenaservers.list.numitems-1, row);
		g_arenaservers.list.top = (int)Com_Clamp(0, g_arenaservers.list.curvalue, top);
		ArenaServers_UpdatePicture();
	}
}

/*
=================
ArenaServers_Insert
=================
*/
static void ArenaServers_Insert( char* adrstr, char* info, int pingtime )
{
	servernode_t*	servernodeptr;
	char*			s;
	int				i;


	if ((pingtime >= ArenaServers_MaxPing()) && (g_servertype != UIAS_FAVORITES))
	{
		// slow global or local servers do not get entered
		return;
	}
	//remove
	//trap_Cmd_ExecuteText( EXEC_NOW, va( "echo infostring: %s\n", info )  );

	if (g_servertype == UIAS_FAVORITES) {
		for (i = 0; i < g_numfavoriteservers; i++) {
			if (!Q_stricmp(g_favoriteserverlist[i].adrstr, adrstr)) {
				servernodeptr = &g_favoriteserverlist[i];
				goto fill;
			}
		}
	}
	if (*g_arenaservers.numservers >= g_arenaservers.maxservers) {
		// list full;
		servernodeptr = g_arenaservers.serverlist+(*g_arenaservers.numservers)-1;
	} else {
		// next slot
		servernodeptr = g_arenaservers.serverlist+(*g_arenaservers.numservers);
		(*g_arenaservers.numservers)++;
	}

fill:
	Q_strncpyz( servernodeptr->adrstr, adrstr, MAX_ADDRESSLENGTH );

	Q_strncpyz( servernodeptr->hostname, Info_ValueForKey( info, "hostname"), MAX_HOSTNAMELENGTH );
	Q_CleanStr( servernodeptr->hostname );
	if (g_servertype == UIAS_FAVORITES && !Info_ValueForKey(info,"protocol")[0])
		Q_strncpyz(servernodeptr->hostname, adrstr, sizeof(servernodeptr->hostname));
	/* Preserve the published server name for the new mixed-case typography. */

	Q_strncpyz( servernodeptr->mapname, Info_ValueForKey( info, "mapname"), MAX_MAPNAMELENGTH );
	Q_CleanStr( servernodeptr->mapname );
	/* Keep the real map identifier. */

	servernodeptr->numclients = atoi( Info_ValueForKey( info, "clients") );
	servernodeptr->maxclients = atoi( Info_ValueForKey( info, "sv_maxclients") );
	servernodeptr->replaceableBots = atoi(Info_ValueForKey(info,"asc_bot_slots"));
	servernodeptr->needPassword = atoi(Info_ValueForKey(info,"g_needpass")) != 0;
	servernodeptr->protocol = atoi(Info_ValueForKey(info,"protocol"));
	servernodeptr->pingtime   = pingtime;
	servernodeptr->ascMode   = atoi( Info_ValueForKey( info, "asc_mode" ) );
	/* Presentation metadata, not authentication: old ZEQ2 does not publish this key. */
	s = Info_ValueForKey(info, "asc_mode");
	servernodeptr->isAscendant = s[0] >= '0' && s[0] <= '6' && !s[1];
	servernodeptr->minPing    = atoi( Info_ValueForKey( info, "minPing") );
	servernodeptr->maxPing    = atoi( Info_ValueForKey( info, "maxPing") );


	/*
	s = Info_ValueForKey( info, "nettype" );
	for (i=0; ;i++)
	{
		if (!netnames[i])
		{
			servernodeptr->nettype = 0;
			break;
		}
		else if (!Q_stricmp( netnames[i], s ))
		{
			servernodeptr->nettype = i;
			break;
		}
	}
	*/
	servernodeptr->nettype = atoi(Info_ValueForKey(info, "nettype"));
	if (servernodeptr->nettype < 0 || servernodeptr->nettype >= ARRAY_LEN(netnames) - 1) {
		servernodeptr->nettype = 0;
	}

	s = Info_ValueForKey( info, "game");
	i = atoi( Info_ValueForKey( info, "gametype") );
	if( i < 0 ) {
		i = 0;
	}
	else if( i > 11 ) {
		i = 12;
	}
	if( *s ) {
		servernodeptr->gametype = i;//-1;
		Q_strncpyz( servernodeptr->gamename, s, sizeof(servernodeptr->gamename) );
	}
	else {
		servernodeptr->gametype = i;
		Q_strncpyz( servernodeptr->gamename, gamenames[1], sizeof(servernodeptr->gamename) );
	}
}


/*
=================
ArenaServers_InsertFavorites

Insert nonresponsive address book entries into display lists.
=================
*/
void ArenaServers_InsertFavorites( void )
{
	int		i;
	int		j;
	char	info[MAX_INFO_STRING];

	// resync existing results with new or deleted cvars
	info[0] = '\0';
	/* Local placeholder only: real server hostnames are never translated. */
	Info_SetValueForKey( info, "hostname", UI_SettingsText("No Response") );
	for (i=0; i<g_arenaservers.numfavoriteaddresses; i++)
	{
		// find favorite address in refresh list
		for (j=0; j<g_numfavoriteservers; j++)
			if (!Q_stricmp(g_arenaservers.favoriteaddresses[i],g_favoriteserverlist[j].adrstr))
				break;

		if ( j >= g_numfavoriteservers)
		{
			// not in list, add it
			ArenaServers_Insert( g_arenaservers.favoriteaddresses[i], info, ArenaServers_MaxPing() );
		}
	}
}


/*
=================
ArenaServers_LoadFavorites

Load cvar address book entries into local lists.
=================
*/
void ArenaServers_LoadFavorites( void )
{
	int				i;
	int				j;
	int				numtempitems;
	char			adrstr[MAX_ADDRESSLENGTH];
	servernode_t	templist[MAX_FAVORITESERVERS];


	// copy the old
	memcpy( templist, g_favoriteserverlist, sizeof(servernode_t)*MAX_FAVORITESERVERS );
	numtempitems = g_numfavoriteservers;

	// clear the current for sync
	memset( g_favoriteserverlist, 0, sizeof(servernode_t)*MAX_FAVORITESERVERS );
	g_numfavoriteservers = 0;

	// resync existing results with new or deleted cvars
	for (i=0; i<MAX_FAVORITESERVERS; i++)
	{
		trap_Cvar_VariableStringBuffer( va("server%d",i+1), adrstr, MAX_ADDRESSLENGTH );
		if (!adrstr[0])
			continue;

		// quick sanity check to avoid slow domain name resolving
		// first character must be numeric
		if (adrstr[0] < '0' || adrstr[0] > '9')
			continue;

		// favorite server addresses must be maintained outside refresh list
		// this mimics local and global netadr's stored in client
		// these can be fetched to fill ping list
		strcpy( g_arenaservers.favoriteaddresses[g_numfavoriteservers], adrstr );

		// find this server in the old list
		for (j=0; j<numtempitems; j++)
			if (!Q_stricmp( templist[j].adrstr, adrstr ))
				break;

		if (j < numtempitems)
		{
			// found server - add exisiting results
			memcpy( &g_favoriteserverlist[g_numfavoriteservers], &templist[j], sizeof(servernode_t) );
		}
		else
		{
			// Display saved addresses right away, including offline servers.
			Q_strncpyz( g_favoriteserverlist[g_numfavoriteservers].adrstr, adrstr, MAX_ADDRESSLENGTH );
			Q_strncpyz(g_favoriteserverlist[g_numfavoriteservers].hostname, adrstr, MAX_HOSTNAMELENGTH);
			g_favoriteserverlist[g_numfavoriteservers].pingtime = ArenaServers_MaxPing();
		}

		g_numfavoriteservers++;
	}

	g_arenaservers.numfavoriteaddresses = g_numfavoriteservers;
}


/*
=================
ArenaServers_StopRefresh
=================
*/
static void ArenaServers_StopRefresh( void )
{
	if (!g_arenaservers.refreshservers)
		// not currently refreshing
		return;

	g_arenaservers.refreshservers = qfalse;

	if (g_servertype == UIAS_FAVORITES)
	{
		// nonresponsive favorites must be shown
		ArenaServers_InsertFavorites();
	}

	// final tally
	if (g_arenaservers.numqueriedservers >= 0)
	{
		g_arenaservers.currentping       = *g_arenaservers.numservers;
		g_arenaservers.numqueriedservers = *g_arenaservers.numservers; 
	}
	
	// sort
	qsort( g_arenaservers.serverlist, *g_arenaservers.numservers, sizeof( servernode_t ), ArenaServers_Compare);

	ArenaServers_UpdateMenu();
}


/*
=================
ArenaServers_DoRefresh
=================
*/
static void ArenaServers_DoRefresh( void )
{
	int		i;
	int		j;
	int		time;
	int		maxPing;
	char	adrstr[MAX_ADDRESSLENGTH];
	char	info[MAX_INFO_STRING];

	if (uis.realtime < g_arenaservers.refreshtime)
	{
	  if (g_servertype != UIAS_FAVORITES) {
			if (g_servertype == UIAS_LOCAL) {
				if (!trap_LAN_GetServerCount(g_servertype)) {
					return;
				}
			}
			if (trap_LAN_GetServerCount(g_servertype) < 0) {
			  // still waiting for response
			  return;
			}
	  }
	}

	if (uis.realtime < g_arenaservers.nextpingtime)
	{
		// wait for time trigger
		return;
	}

	// trigger at 10Hz intervals
	g_arenaservers.nextpingtime = uis.realtime + 10;

	// process ping results
	maxPing = ArenaServers_MaxPing();
	for (i=0; i<MAX_PINGREQUESTS; i++)
	{
		trap_LAN_GetPing( i, adrstr, MAX_ADDRESSLENGTH, &time );
		if (!adrstr[0])
		{
			// ignore empty or pending pings
			continue;
		}

		// find ping result in our local list
		for (j=0; j<MAX_PINGREQUESTS; j++)
			if (!Q_stricmp( adrstr, g_arenaservers.pinglist[j].adrstr ))
				break;

		if (j < MAX_PINGREQUESTS)
		{
			// found it
			if (!time)
			{
				time = uis.realtime - g_arenaservers.pinglist[j].start;
				if (time < maxPing)
				{
					// still waiting
					continue;
				}
			}

			if (time > maxPing)
			{
				// stale it out
				info[0] = '\0';
				time    = maxPing;
			}
			else
			{
				trap_LAN_GetPingInfo( i, info, MAX_INFO_STRING );
			}

			// insert ping results
			ArenaServers_Insert( adrstr, info, time );

			// clear this query from internal list
			g_arenaservers.pinglist[j].adrstr[0] = '\0';
   		}

		// clear this query from external list
		trap_LAN_ClearPing( i );
	}

	// get results of servers query
	// counts can increase as servers respond
	if (g_servertype == UIAS_FAVORITES) {
	  g_arenaservers.numqueriedservers = g_arenaservers.numfavoriteaddresses;
	} else {
	  g_arenaservers.numqueriedservers = trap_LAN_GetServerCount(g_servertype);
	}

//	if (g_arenaservers.numqueriedservers > g_arenaservers.maxservers)
//		g_arenaservers.numqueriedservers = g_arenaservers.maxservers;

	// send ping requests in reasonable bursts
	// iterate ping through all found servers
	for (i=0; i<MAX_PINGREQUESTS && g_arenaservers.currentping < g_arenaservers.numqueriedservers; i++)
	{
		if (trap_LAN_GetPingQueueCount() >= MAX_PINGREQUESTS)
		{
			// ping queue is full
			break;
		}

		// find empty slot
		for (j=0; j<MAX_PINGREQUESTS; j++)
			if (!g_arenaservers.pinglist[j].adrstr[0])
				break;

		if (j >= MAX_PINGREQUESTS)
			// no empty slots available yet - wait for timeout
			break;

		// get an address to ping

		if (g_servertype == UIAS_FAVORITES) {
		  strcpy( adrstr, g_arenaservers.favoriteaddresses[g_arenaservers.currentping] ); 		
		} else {
		  trap_LAN_GetServerAddressString(g_servertype, g_arenaservers.currentping, adrstr, MAX_ADDRESSLENGTH );
		}

		strcpy( g_arenaservers.pinglist[j].adrstr, adrstr );
		g_arenaservers.pinglist[j].start = uis.realtime;

		trap_Cmd_ExecuteText( EXEC_NOW, va( "ping %s\n", adrstr )  );
/*
		if	(Q_strncmp( "zeq2", g_arenaservers.serverlist->gamename, 4) ) {
			break;
		}
*/
		// advance to next server
		g_arenaservers.currentping++;
	}

	if (!trap_LAN_GetPingQueueCount())
	{
		// all pings completed
		ArenaServers_StopRefresh();
		return;
	}

	// update the user interface with ping status
	ArenaServers_UpdateMenu();
}


/*
=================
ArenaServers_StartRefresh
=================
*/
static void ArenaServers_StartRefresh( void )
{
	int		i;
	char	myargs[32], protocol[32];

	if (g_servertype != UIAS_FAVORITES) {
		memset(g_arenaservers.serverlist, 0, g_arenaservers.maxservers*sizeof(servernode_t));
		*g_arenaservers.numservers = 0;
	}

	for (i=0; i<MAX_PINGREQUESTS; i++)
	{
		g_arenaservers.pinglist[i].adrstr[0] = '\0';
		trap_LAN_ClearPing( i );
	}

	g_arenaservers.refreshservers    = qtrue;
	g_arenaservers.currentping       = 0;
	g_arenaservers.nextpingtime      = 0;
	g_arenaservers.numqueriedservers = g_servertype == UIAS_FAVORITES ?
		g_arenaservers.numfavoriteaddresses : 0;

	// allow max 5 seconds for responses
	g_arenaservers.refreshtime = uis.realtime + 5000;

	// place menu in zeroed state
	ArenaServers_UpdateMenu();

	if( g_servertype == UIAS_LOCAL ) {
		trap_Cmd_ExecuteText( EXEC_APPEND, "localservers\n" );
		return;
	}

	if( g_servertype >= UIAS_GLOBAL1 && g_servertype <= UIAS_GLOBAL5 ) {
		switch( g_arenaservers.gametype.curvalue ) {
		default:
		case GAMES_ALL:
			myargs[0] = 0;
			break;

		case GAMES_STRUGGLE:
			strcpy( myargs, " struggle" );
			break;
		}

		if (g_emptyservers) {
			strcat(myargs, " empty");
		}

		if (g_fullservers) {
			strcat(myargs, " full");
		}

		protocol[0] = '\0';
		trap_Cvar_VariableStringBuffer( "debug_protocol", protocol, sizeof(protocol) );
		if (strlen(protocol)) {
			trap_Cmd_ExecuteText( EXEC_APPEND, va( "globalservers %d %s%s\n", g_servertype - 1, protocol, myargs ));
		}
		else {
			trap_Cmd_ExecuteText( EXEC_APPEND, va( "globalservers %d %d%s\n", g_servertype - 1, (int)trap_Cvar_VariableValue( "protocol" ), myargs ) );
			/* Show both editions in discovery; joining still uses the native protocol. */
			if ((int)trap_Cvar_VariableValue("protocol") != 75)
				trap_Cmd_ExecuteText(EXEC_APPEND,va("globalservers %d 75%s\n",g_servertype-1,myargs));
		}
	}
}


/*
=================
ArenaServers_SaveChanges
=================
*/
void ArenaServers_SaveChanges( void )
{
	int	i;

	for (i=0; i<g_arenaservers.numfavoriteaddresses; i++)
		trap_Cvar_Set( va("server%d",i+1), g_arenaservers.favoriteaddresses[i] );

	for (; i<MAX_FAVORITESERVERS; i++)
		trap_Cvar_Set( va("server%d",i+1), "" );
}


/*
=================
ArenaServers_Sort
=================
*/
void ArenaServers_Sort( int type ) {
	if( g_sortkey == type ) {
		return;
	}

	g_sortkey = type;
	qsort( g_arenaservers.serverlist, *g_arenaservers.numservers, sizeof( servernode_t ), ArenaServers_Compare);
}


/*
=================
ArenaServers_SetType
=================
*/
int ArenaServers_SetType( int type )
{
	if(type >= UIAS_GLOBAL1 && type <= UIAS_GLOBAL5)
	{
		char masterstr[2], cvarname[sizeof("sv_master1")];
		
		while(type <= UIAS_GLOBAL5)
		{
			Com_sprintf(cvarname, sizeof(cvarname), "sv_master%d", type);
			trap_Cvar_VariableStringBuffer(cvarname, masterstr, sizeof(masterstr));
			if(*masterstr)
				break;
			
			type++;
		}
	}

	g_servertype = type;

	switch( type ) {
	default:
	case UIAS_LOCAL:
		g_arenaservers.remove.generic.flags |= (QMF_INACTIVE|QMF_HIDDEN);
		g_arenaservers.serverlist = g_localserverlist;
		g_arenaservers.numservers = &g_numlocalservers;
		g_arenaservers.maxservers = MAX_LOCALSERVERS;
		break;

	case UIAS_GLOBAL1:
	case UIAS_GLOBAL2:
	case UIAS_GLOBAL3:
	case UIAS_GLOBAL4:
	case UIAS_GLOBAL5:
		g_arenaservers.remove.generic.flags |= (QMF_INACTIVE|QMF_HIDDEN);
		g_arenaservers.serverlist = g_globalserverlist;
		g_arenaservers.numservers = &g_numglobalservers;
		g_arenaservers.maxservers = MAX_GLOBALSERVERS;
		break;

	case UIAS_FAVORITES:
		g_arenaservers.remove.generic.flags &= ~(QMF_INACTIVE|QMF_HIDDEN);
		g_arenaservers.serverlist = g_favoriteserverlist;
		g_arenaservers.numservers = &g_numfavoriteservers;
		g_arenaservers.maxservers = MAX_FAVORITESERVERS;
		break;

	}

	if( !*g_arenaservers.numservers || g_servertype == UIAS_FAVORITES ) {
		ArenaServers_StartRefresh();
	}
	else {
		// avoid slow operation, use existing results
		g_arenaservers.currentping       = *g_arenaservers.numservers;
		g_arenaservers.numqueriedservers = *g_arenaservers.numservers; 
		ArenaServers_UpdateMenu();
	}
	Q_strncpyz(g_arenaservers.status.string,UI_SettingsText("hit refresh to update"),MAX_STATUSLENGTH);
	
	return type;
}


/*
=================
ArenaServers_Event
=================
*/
static void ArenaServers_Event( void* ptr, int event ) {
	int		id;

	id = ((menucommon_s*)ptr)->id;

	if( event != QM_ACTIVATED && id != ID_LIST ) {
		return;
	}

	switch( id ) {
	case ID_MASTER:
		g_arenaservers.master.curvalue = ArenaServers_SetType(g_arenaservers.master.curvalue);
		trap_Cvar_SetValue( "ui_browserMaster", g_arenaservers.master.curvalue);
		break;

	case ID_GAMETYPE:
		trap_Cvar_SetValue( "ui_browserGameType", g_arenaservers.gametype.curvalue );
		g_gametype = g_arenaservers.gametype.curvalue;
		ArenaServers_UpdateMenu();
		break;

	case ID_SORTKEY:
		trap_Cvar_SetValue( "ui_browserSortKey", g_arenaservers.sortkey.curvalue );
		ArenaServers_Sort( g_arenaservers.sortkey.curvalue );
		ArenaServers_UpdateMenu();
		break;

	case ID_SHOW_FULL:
		trap_Cvar_SetValue( "ui_browserShowFull", g_arenaservers.showfull.curvalue );
		g_fullservers = g_arenaservers.showfull.curvalue;
		ArenaServers_UpdateMenu();
		break;

	case ID_SHOW_EMPTY:
		trap_Cvar_SetValue( "ui_browserShowEmpty", g_arenaservers.showempty.curvalue );
		g_emptyservers = g_arenaservers.showempty.curvalue;
		ArenaServers_UpdateMenu();
		break;

	case ID_LIST:
		if( event == QM_GOTFOCUS ) {
			ArenaServers_UpdatePicture();
		}
		break;

	case ID_SCROLL_UP:
		ScrollList_Key( &g_arenaservers.list, K_UPARROW );
		break;

	case ID_SCROLL_DOWN:
		ScrollList_Key( &g_arenaservers.list, K_DOWNARROW );
		break;

	
	case ID_CONNECT:
		ArenaServers_Go();
		break;	

	case ID_CREATE:
		UI_StartServerMenu( qtrue );
		break;	

	case ID_SPECIFY:
		UI_SpecifyServerMenu();
		break;		
		
	case ID_REFRESH:
		ArenaServers_StartRefresh();
		break;


	case ID_BACK:
		ArenaServers_StopRefresh();
		ArenaServers_SaveChanges();
		UI_PopMenu();
		break;		

	case ID_REMOVE:
		ArenaServers_Remove();
		break;
	}
}


/*
=================
ArenaServers_MenuDraw
=================
*/
static void ArenaServers_TableCell(int x, int y, int width, const char *value, vec4_t color) {
	char text[128];
	int length;
	Q_strncpyz(text,value,sizeof(text));
	length = strlen(text);
	while(length && UI_ProportionalStringWidth(text)*0.32f > width) text[--length]=0;
	UI_DrawProportionalStringScale(x,y,text,UI_LEFT|UI_DROPSHADOW,color,0.32f);
}

/* Headings must fit as whole words in every language, unlike server data
 * which may be truncated. Preserve the normal row text size. */
static void ArenaServers_TableHeading(int x, int y, int width, const char *value, vec4_t color) {
	float scale;
	int measured;
	scale = 0.32f;
	measured = UI_ProportionalStringWidth(value);
	if (measured > 0 && measured * scale > width)
		scale = (float)width / measured;
	UI_DrawProportionalStringScale(x,y,value,UI_LEFT|UI_DROPSHADOW,color,scale);
}

static qboolean ArenaServers_Offline(const servernode_t *server) {
 return g_servertype==UIAS_FAVORITES && server->maxclients<=0;
}

static void ArenaServers_TableDraw(void *unused) {
 int row,index,col,y;servernode_t *server;char players[24],ping[24];
 static const int columns[5]={60,182,258,309,392},widths[5]={113,70,45,76,25};
 static const char *headers[5]={"Server","MAP","PLAYERS","MODE","PING"};
 SF_Art(49,177,370,26,"input",NULL);
 for(col=0;col<5;col++)SF_Text(columns[col],185,widths[col],UI_SettingsText(headers[col]),.28f,mrCyan);
 for(row=0;row<g_arenaservers.list.height;row++){
  index=g_arenaservers.list.top+row;if(index>=g_arenaservers.list.numitems)break;
  server=g_arenaservers.table[index].servernode;if(!server)continue;
  y=207+row*30;SF_Art(49,y,370,28,index==g_arenaservers.list.curvalue?"selected":"row",NULL);
  if(ArenaServers_Offline(server)) {
   SF_Icon(58,y+8,12,"server",mrGold);
   SF_Text(76,y+9,100,server->hostname,.29f,mrInk);
   SF_Text(columns[4],y+9,widths[4],"-",.29f,mrGold);
   continue;
  }
  SF_Icon(58,y+8,12,ArenaServers_Compatible(server)?(server->needPassword?"lock":"server"):"lock",ArenaServers_Compatible(server)?mrInk:color_red);
  SF_Text(76,y+9,100,server->hostname,.29f,mrInk);
  SF_Text(columns[1],y+9,widths[1],server->mapname,.28f,mrInk);
  Com_sprintf(players,sizeof(players),"%d/%d",server->numclients,server->maxclients);
  SF_Text(columns[2],y+9,widths[2],players,.29f,mrInk);
  SF_Text(columns[3],y+9,widths[3],ArenaServers_DisplayModeName(server),.27f,mrInk);
  Com_sprintf(ping,sizeof(ping),"%d",server->pingtime);SF_Text(columns[4],y+9,widths[4],ping,.29f,server->pingtime<150?sfGreen:mrGold);
 }
}
static void SF_BrowserTab(void *ptr){menucommon_s *item=ptr;const char *icons[]={"globe","users","star"};int id=item->id-70;
 SF_ButtonFace(item,mrServerTab==id);
 SF_Icon(item->left+9,item->top+8,12,icons[id],mrServerTab==id?mrGold:mrInk);
 SF_Text(item->left+25,item->top+8,item->right-item->left-30,item->name,.30f,mrInk);
}
static void SF_FavoriteControl(void *ptr)
{
	menucommon_s *item = ptr;
	servernode_t *selected = ArenaServers_Selected();
	qboolean favorite;
	if (!selected || (item->flags & QMF_GRAYED)) return;
	favorite = ArenaServers_FavoriteIndex(selected->adrstr) >= 0;
	SF_ButtonFace(item, favorite);
	SF_Icon(item->left+3,item->top+3,13,"star",favorite ? mrGold : mrCyan);
	if (MR_PadFamily())
        SF_Text(437,342,148,va("%s  %s",MR_PadFamily()==2?"L3":"LS",UI_SettingsText(favorite ? "REMOVE FAVORITE" : "ADD FAVORITE")),.25f,mrInk);
    else if (SF_Focused(item))
		SF_Text(437,342,148,UI_SettingsText(favorite ? "REMOVE FAVORITE" : "ADD FAVORITE"),.25f,mrInk);
}
static void SF_BrowserFilterSwitch(void *ptr) {
 menucommon_s *item=ptr;
 SF_ButtonFace(item,qfalse);
 SF_Text(item->left+9,item->top+8,item->right-item->left-49,item->name,.25f,SF_Focused(item)?mrInk:mrCyan);
 SF_Toggle(item->right-40,item->top+2,item->id==73?g_fullservers:mrServerNoPassword);
}
qboolean UI_ServerSceneActive(void) {
 int i;
 for (i=0;i<uis.menusp;i++) {
  if (uis.stack[i] == &g_arenaservers.menu) return qtrue;
 }
 return qfalse;
}

static void ArenaServers_MenuDraw(void){
 servernode_t *selected;
 if(g_arenaservers.refreshservers)ArenaServers_DoRefresh();
 if(strcmp(mrServerQuery,mrServerSearch.field.buffer)){Q_strncpyz(mrServerQuery,mrServerSearch.field.buffer,sizeof(mrServerQuery));ArenaServers_UpdateMenu();}
 SF_Background("SERVERS");SF_Panel(38,88,564,320,qfalse);SF_Panel(428,126,166,270,qfalse);
 g_arenaservers.remove.generic.flags|=QMF_HIDDEN|QMF_INACTIVE;
 {menucommon_s *filters[]={&mrServerFilter.generic,&mrServerPasswordFilter.generic,&mrServerSort.generic,&mrServerModeButton.generic};int f;for(f=0;f<4;f++){filters[f]->flags&=~(QMF_HIDDEN|QMF_INACTIVE);if(!mrFiltersExpanded)filters[f]->flags|=QMF_HIDDEN|QMF_INACTIVE;}}
 mrServerModeButton.generic.name=UI_SettingsText(mrBrowserModes[mrServerMode]);mrServerSort.generic.name=sortkey_items[g_sortkey];
 selected=ArenaServers_Selected();
 g_arenaservers.go.generic.flags|=QMF_GRAYED;mrServerFavorite.generic.flags|=QMF_GRAYED;
 if(selected){
  if(g_arenaservers.numfavoriteaddresses < MAX_FAVORITESERVERS ||
     ArenaServers_FavoriteIndex(selected->adrstr) >= 0)
   mrServerFavorite.generic.flags&=~QMF_GRAYED;
  if(ArenaServers_Compatible(selected)&&!g_arenaservers.refreshservers&&!ArenaServers_Full(selected))g_arenaservers.go.generic.flags&=~QMF_GRAYED;
 }
 Menu_Draw(&g_arenaservers.menu);
 if (MR_PadFamily()) {
  int ps=MR_PadFamily()==2;
  UI_DrawRect(311,105,35,16,mrCyan);
  SF_Text(315,108,29,ps?"< L1":"< LB",.31f,mrInk);
  UI_DrawRect(350,105,35,16,mrCyan);
  SF_Text(354,108,29,ps?"R1 >":"RB >",.31f,mrInk);
  if (MR_PadFamily()==2) {
   char device[64];
   const char *label="SELECT";
   trap_Cvar_VariableStringBuffer("in_padDeviceName",device,sizeof(device));
   if(strstr(device,"DualSense") || trap_Cvar_VariableValue("ui_padStyle")==2)label="CREATE";
   else if(strstr(device,"DualShock") || trap_Cvar_VariableValue("ui_padStyle")==1)label="SHARE";
   UI_DrawRect(431,32,46,16,mrCyan);
   SF_Text(436,36,36,label,.26f,mrInk);
  } else {
   UI_DrawRect(457,34,11,8,mrCyan);
   UI_DrawRect(461,38,11,8,mrCyan);
  }
 }
 SF_Line(49,370,370);SF_Text(53,385,195,va((char*)UI_SettingsText(g_arenaservers.list.numitems==1?"%d server found":"%d servers found"),g_arenaservers.list.numitems),.26f,mrInk);
 if(selected){
  qboolean offline=ArenaServers_Offline(selected);
  qboolean compatible=ArenaServers_Compatible(selected);
  qboolean full=ArenaServers_Full(selected);
  float *statusColor=offline || full ? mrGold : compatible ? sfGreen : color_red;
  SF_Text(437,136,131,selected->hostname,.39f,mrInk);
  SF_Icon(437,157,10,"dot",statusColor);
  SF_Text(450,157,132,UI_SettingsText(offline ? "No Response" :
          full ? "Server is full." : compatible ? "Available" :
          "Incompatible version or protocol"),.25f,statusColor);
  if(!offline) {
   SF_Line(437,269,148);SF_Icon(438,279,13,"swords",mrInk);SF_Text(456,281,55,ArenaServers_DisplayModeName(selected),.28f,mrInk);
   SF_Icon(521,279,12,"users",mrInk);SF_Text(538,281,48,va("%d / %d",selected->numclients,selected->maxclients),.28f,mrInk);
   SF_Line(437,301,148);SF_Icon(438,313,12,"ping",sfGreen);SF_Text(456,315,62,va("%d ms",selected->pingtime),.29f,sfGreen);SF_Text(527,315,57,selected->isAscendant?"Ascendant":"ZEQ2",.25f,mrInk);
  }
  SF_Line(437,337,148);

 }else SF_Text(440,248,143,UI_SettingsText("Select a server"),.36f,mrInk);
}

static void MR_ServerEvent(void *ptr,int event) {
	int id=((menucommon_s *)ptr)->id;
	if(event!=QM_ACTIVATED)return;
	if(id>=70 && id<=72) {
		int tab=id-70;
		if (tab == mrServerTab) return;
		ArenaServers_StopRefresh();
		mrServerTab=tab;
		g_arenaservers.master.curvalue=ArenaServers_SetType(mrServerTab==0?UIAS_GLOBAL1:mrServerTab==1?UIAS_LOCAL:UIAS_FAVORITES);
		trap_Cvar_SetValue("ui_browserMaster",g_arenaservers.master.curvalue);
	} else if(id==73){g_fullservers=!g_fullservers;trap_Cvar_SetValue("ui_browserShowFull",g_fullservers);ArenaServers_UpdateMenu();}
	else if(id==78){mrFiltersExpanded=!mrFiltersExpanded;return;}
	else if(id==74){mrServerNoPassword=!mrServerNoPassword;ArenaServers_UpdateMenu();}
	else if(id==76){g_arenaservers.sortkey.curvalue=(g_sortkey+1)%5;ArenaServers_Sort(g_arenaservers.sortkey.curvalue);ArenaServers_UpdateMenu();}
	else if(id==77){mrServerMode=(mrServerMode+1)%9;ArenaServers_UpdateMenu();}
	else if(id==75) {
		servernode_t *selected = ArenaServers_Selected();
		int count = g_arenaservers.numfavoriteaddresses;
		if (!selected) return;
		if (ArenaServers_FavoriteIndex(selected->adrstr) >= 0) {
			ArenaServers_Remove();
		} else if (count < MAX_FAVORITESERVERS) {
			Q_strncpyz(g_arenaservers.favoriteaddresses[count],selected->adrstr,MAX_ADDRESSLENGTH);
			g_arenaservers.numfavoriteaddresses++;
			if (g_numfavoriteservers < MAX_FAVORITESERVERS)
				g_favoriteserverlist[g_numfavoriteservers++] = *selected;
			ArenaServers_SaveChanges();
		}
	}
}
static void MR_ServerSearchDraw(void *ptr) {
	SF_Art(49,140,298,26,"input",NULL);SF_Icon(56,147,12,"search",mrInk);
	SF_Text(73,148,264,mrServerSearch.field.buffer[0]?mrServerSearch.field.buffer:UI_SettingsText("Search server..."),.29f,mrInk);
}
static void MR_BrowserInit(void) {
	int i;const char *labels[3]={"Internet","LAN","Favorites"};
	menucommon_s *hidden[]={&g_arenaservers.master.generic,&g_arenaservers.sortkey.generic,&g_arenaservers.arrows.generic,&g_arenaservers.up.generic,&g_arenaservers.down.generic,&g_arenaservers.statusbar.generic,&g_arenaservers.remove.generic};
	g_arenaservers.menu.adaptiveSideButtons=qfalse;
	for(i=0;i<sizeof(hidden)/sizeof(hidden[0]);i++)hidden[i]->flags|=QMF_HIDDEN|QMF_INACTIVE;
	mrFiltersExpanded=qfalse;
	SF_Button(&mrFiltersToggle.generic,356,140,63,26,"FILTERS");mrFiltersToggle.generic.id=78;mrFiltersToggle.generic.callback=MR_ServerEvent;Menu_AddItem(&g_arenaservers.menu,&mrFiltersToggle);
	for(i=0;i<3;i++){memset(&mrServerTabs[i],0,sizeof(mrServerTabs[i]));SF_Button(&mrServerTabs[i].generic,49+i*86,100,82,26,labels[i]);mrServerTabs[i].generic.id=70+i;mrServerTabs[i].generic.callback=MR_ServerEvent;mrServerTabs[i].generic.ownerdraw=SF_BrowserTab;Menu_AddItem(&g_arenaservers.menu,&mrServerTabs[i]);}
	memset(&mrServerSearch,0,sizeof(mrServerSearch));mrServerSearch.generic.type=MTYPE_FIELD;mrServerSearch.generic.x=73;mrServerSearch.generic.y=148;
	mrServerSearch.generic.flags=QMF_NODEFAULTINIT;mrServerSearch.generic.left=49;mrServerSearch.generic.right=347;mrServerSearch.generic.top=140;mrServerSearch.generic.bottom=166;
	mrServerSearch.generic.ownerdraw=MR_ServerSearchDraw;mrServerSearch.field.widthInChars=24;mrServerSearch.field.maxchars=32;
	Menu_AddItem(&g_arenaservers.menu,&mrServerSearch);mrServerQuery[0]=0;
	SF_Button(&mrServerFilter.generic,114,412,108,26,"Show full");mrServerFilter.generic.ownerdraw=SF_BrowserFilterSwitch;mrServerFilter.generic.id=73;mrServerFilter.generic.callback=MR_ServerEvent;Menu_AddItem(&g_arenaservers.menu,&mrServerFilter);
	/* Separate password filter; the custom label reflects its current state. */
	SF_Button(&mrServerPasswordFilter.generic,230,412,113,26,"No password");mrServerPasswordFilter.generic.ownerdraw=SF_BrowserFilterSwitch;mrServerPasswordFilter.generic.id=74;mrServerPasswordFilter.generic.callback=MR_ServerEvent;Menu_AddItem(&g_arenaservers.menu,&mrServerPasswordFilter);
	SF_Button(&mrServerFavorite.generic,570,134,20,20,"TOGGLE FAVORITE");mrServerFavorite.generic.id=75;mrServerFavorite.generic.callback=MR_ServerEvent;Menu_AddItem(&g_arenaservers.menu,&mrServerFavorite);
	SF_Button(&mrServerSort.generic,351,412,105,26,"Sort By:");mrServerSort.generic.id=76;mrServerSort.generic.callback=MR_ServerEvent;Menu_AddItem(&g_arenaservers.menu,&mrServerSort);
	SF_Button(&mrServerModeButton.generic,464,412,115,26,"ALL MODES");mrServerModeButton.generic.id=77;mrServerModeButton.generic.callback=MR_ServerEvent;Menu_AddItem(&g_arenaservers.menu,&mrServerModeButton);
	g_arenaservers.list.generic.x=49;g_arenaservers.list.generic.y=207;g_arenaservers.list.generic.left=49;g_arenaservers.list.generic.right=419;
	g_arenaservers.list.generic.top=207;g_arenaservers.list.generic.bottom=357;g_arenaservers.list.height=5;g_arenaservers.list.width=50;
	g_arenaservers.mappic.generic.x=436;g_arenaservers.mappic.generic.y=174;g_arenaservers.mappic.width=150;g_arenaservers.mappic.height=85;
	g_arenaservers.status.generic.x=225;g_arenaservers.status.generic.y=401;g_arenaservers.status.style=UI_CENTER|UI_TINYFONT;
	SF_Button(&g_arenaservers.back.generic,22,412,84,24,"BACK");SF_Button(&g_arenaservers.refresh.generic,282,379,54,22,"REFRESH");
	SF_Button(&g_arenaservers.specify.generic,340,379,79,22,"DIRECT CONNECT");SF_Button(&g_arenaservers.create.generic,482,27,120,29,"CREATE MATCH");SF_Button(&g_arenaservers.go.generic,437,357,149,34,"JOIN");
	mrServerFavorite.generic.ownerdraw=SF_FavoriteControl;
 g_arenaservers.status.generic.flags|=QMF_HIDDEN|QMF_INACTIVE;
 mrServerTab=g_servertype==UIAS_LOCAL?1:g_servertype==UIAS_FAVORITES?2:0;
}


/*
=================
ArenaServers_MenuKey
=================
*/
static sfxHandle_t ArenaServers_MenuKey( int key ) {
 if(key==K_MOUSE1 && UI_PanelCursorX()>=49 && UI_PanelCursorX()<=419 && UI_PanelCursorY()>=207 && UI_PanelCursorY()<357 && Menu_ItemAtCursor(&g_arenaservers.menu)==&g_arenaservers.list){
  int row=(UI_PanelCursorY()-207)/30,index=g_arenaservers.list.top+row;
  if(row>=0&&row<5&&index<g_arenaservers.list.numitems){g_arenaservers.list.curvalue=index;ArenaServers_UpdatePicture();return menu_move_sound;}
 }

	if(MR_WantsPadEditor() && Menu_ItemAtCursor(&g_arenaservers.menu)==&mrServerSearch && (key==K_ENTER||key==K_JOY1)){MR_EditOpen(mrServerSearch.field.buffer,sizeof(mrServerSearch.field.buffer),qfalse);return menu_move_sound;}
	if(key==K_JOY7){ArenaServers_Event(&g_arenaservers.create,QM_ACTIVATED);return menu_move_sound;}
    if(key==K_JOY9){
        servernode_t *server=ArenaServers_Selected();
        if(!server || (g_arenaservers.numfavoriteaddresses>=MAX_FAVORITESERVERS && ArenaServers_FavoriteIndex(server->adrstr)<0))return menu_buzz_sound;
        MR_ServerEvent(&mrServerFavorite,QM_ACTIVATED);return menu_move_sound;
    }
	if(key==K_JOY5 || key==K_JOY6){int tab=(mrServerTab+(key==K_JOY5?2:1))%3;MR_ServerEvent(&mrServerTabs[tab],QM_ACTIVATED);return menu_move_sound;}
	/*
	 * R3 switches focus between the server list and the action column.
	 * This lets controller users leave the scroll list without a mouse.
	 */
	if ( key == K_JOY10 ) {
		if ( Menu_ItemAtCursor( &g_arenaservers.menu )
			== &g_arenaservers.list ) {
			Menu_SetCursorToItem(
				&g_arenaservers.menu,
				&g_arenaservers.go
			);
		} else {
			Menu_SetCursorToItem(
				&g_arenaservers.menu,
				&g_arenaservers.list
			);
		}

		return menu_move_sound;
	}

	if( key == K_SPACE  && g_arenaservers.refreshservers ) {
		ArenaServers_StopRefresh();	
		return menu_move_sound;
	}

	if( ( key == K_DEL || key == K_KP_DEL ) && ( g_servertype == UIAS_FAVORITES ) &&
		( Menu_ItemAtCursor( &g_arenaservers.menu) == &g_arenaservers.list ) ) {
		ArenaServers_Remove();
		return menu_move_sound;
	}

	if( key == K_MOUSE2 || key == K_ESCAPE ) {
		ArenaServers_StopRefresh();
		ArenaServers_SaveChanges();
	}


	if (Menu_ItemAtCursor(&g_arenaservers.menu)==&g_arenaservers.list) {
		if (key==K_LEFTARROW||key==K_RIGHTARROW) {
			if(MR_Navigate(&g_arenaservers.menu,key))return menu_move_sound;
		}
	} else if (Menu_ItemAtCursor(&g_arenaservers.menu)!=&mrServerSearch ||
		MR_WantsPadEditor() || key==K_UPARROW || key==K_DOWNARROW) {
		if(MR_Navigate(&g_arenaservers.menu,key))return menu_move_sound;
	}
	return Menu_DefaultKey( &g_arenaservers.menu, key );
}


/*
=================
ArenaServers_MenuInit
=================
*/
static void ArenaServers_MenuInit( void ) {
	int			i;
	int			y;
	int			value;
	static char	statusbuffer[MAX_STATUSLENGTH];
//	static char leaguebuffer[MAX_LEAGUELENGTH]; // TTimo: unused

	// zero set all our globals
	memset( &g_arenaservers, 0 ,sizeof(arenaservers_t) );

	ArenaServers_Cache();
	uis.menuamount = 0;
	g_arenaservers.menu.fullscreen = qtrue;
	g_arenaservers.menu.wrapAround = qtrue;
	g_arenaservers.menu.draw       = ArenaServers_MenuDraw;
	g_arenaservers.menu.adaptiveSideButtons = qtrue;
	g_arenaservers.menu.key        = ArenaServers_MenuKey;

	g_arenaservers.banner.generic.type  = MTYPE_BTEXT;
	g_arenaservers.banner.generic.flags = QMF_CENTER_JUSTIFY;
	g_arenaservers.banner.generic.x	    = 320;
	g_arenaservers.banner.generic.y	    = 16;
	g_arenaservers.banner.string  		= (char *)UI_SettingsText("ZEQII LITE SERVERS");
	g_arenaservers.banner.style  	    = UI_CENTER|UI_DROPSHADOW;
	g_arenaservers.banner.color  	    = color_white;

	y = 30;
	g_arenaservers.master.generic.type			= MTYPE_SPINCONTROL;
	ArenaServers_LocalizeLists();
	g_arenaservers.master.generic.name			= UI_SettingsText("Servers:");
	g_arenaservers.master.generic.flags			= QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	g_arenaservers.master.generic.callback		= ArenaServers_Event;
	g_arenaservers.master.generic.id			= ID_MASTER;
	g_arenaservers.master.generic.x				= 320;
	g_arenaservers.master.generic.y				= y;
	g_arenaservers.master.itemnames				= master_items;

	y += SMALLCHAR_HEIGHT;
	g_arenaservers.sortkey.generic.type			= MTYPE_SPINCONTROL;
	g_arenaservers.sortkey.generic.name			= UI_SettingsText("Sort By:");
	g_arenaservers.sortkey.generic.flags		= QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	g_arenaservers.sortkey.generic.callback		= ArenaServers_Event;
	g_arenaservers.sortkey.generic.id			= ID_SORTKEY;
	g_arenaservers.sortkey.generic.x			= 320;
	g_arenaservers.sortkey.generic.y			= y;
	g_arenaservers.sortkey.itemnames			= sortkey_items;


	y += 3 * SMALLCHAR_HEIGHT;
	g_arenaservers.list.generic.type			= MTYPE_SCROLLLIST;
	g_arenaservers.list.generic.flags			= QMF_HIGHLIGHT_IF_FOCUS;
	g_arenaservers.list.generic.id				= ID_LIST;
	g_arenaservers.list.generic.callback		= ArenaServers_Event;
	g_arenaservers.list.generic.x				= 170;
	g_arenaservers.list.generic.y				= 170;
	g_arenaservers.list.width					= 48;
	g_arenaservers.list.generic.ownerdraw = ArenaServers_TableDraw;
	g_arenaservers.list.height					= 11;
	g_arenaservers.list.itemnames				= (const char **)g_arenaservers.items;
	for( i = 0; i < MAX_LISTBOXITEMS; i++ ) {
		g_arenaservers.items[i] = g_arenaservers.table[i].buff;
	}

	g_arenaservers.mappic.generic.type			= MTYPE_BITMAP;
	g_arenaservers.mappic.generic.flags			= QMF_LEFT_JUSTIFY|QMF_INACTIVE;
	g_arenaservers.mappic.generic.x				= 450;
	g_arenaservers.mappic.generic.y				= 10;
	g_arenaservers.mappic.width					= 160;
	g_arenaservers.mappic.height				= 120;
	g_arenaservers.mappic.errorpic				= ART_UNKNOWNMAP;

	g_arenaservers.arrows.generic.type			= MTYPE_BITMAP;
	g_arenaservers.arrows.generic.name			= ART_ARROWS0;
	g_arenaservers.arrows.generic.flags			= QMF_LEFT_JUSTIFY|QMF_INACTIVE;
	g_arenaservers.arrows.generic.callback		= ArenaServers_Event;
	g_arenaservers.arrows.generic.x				= 512+48;
	g_arenaservers.arrows.generic.y				= 210-64+16;
	g_arenaservers.arrows.width					= 64;
	g_arenaservers.arrows.height				= 128;

	g_arenaservers.up.generic.type				= MTYPE_BITMAP;
	g_arenaservers.up.generic.flags				= QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_MOUSEONLY;
	g_arenaservers.up.generic.callback			= ArenaServers_Event;
	g_arenaservers.up.generic.id				= ID_SCROLL_UP;
	g_arenaservers.up.generic.x					= 512+48;
	g_arenaservers.up.generic.y					= 210-64+16;
	g_arenaservers.up.width						= 64;
	g_arenaservers.up.height					= 64;
	g_arenaservers.up.focuspic					= ART_ARROWS_UP;

	g_arenaservers.down.generic.type			= MTYPE_BITMAP;
	g_arenaservers.down.generic.flags			= QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_MOUSEONLY;
	g_arenaservers.down.generic.callback		= ArenaServers_Event;
	g_arenaservers.down.generic.id				= ID_SCROLL_DOWN;
	g_arenaservers.down.generic.x				= 512+48;
	g_arenaservers.down.generic.y				= 210+16;
	g_arenaservers.down.width					= 64;
	g_arenaservers.down.height					= 64;
	g_arenaservers.down.focuspic				= ART_ARROWS_DOWN;

	y = 440;
	g_arenaservers.status.generic.type		= MTYPE_TEXT;
	g_arenaservers.status.generic.x			= 320;
	g_arenaservers.status.generic.y			= y;
	g_arenaservers.status.string			= statusbuffer;
	g_arenaservers.status.style				= UI_CENTER|UI_SMALLFONT|UI_DROPSHADOW;
	g_arenaservers.status.color				= menu_text_color;

	y += SMALLCHAR_HEIGHT;
	g_arenaservers.statusbar.generic.type   = MTYPE_TEXT;
	g_arenaservers.statusbar.generic.x	    = 320;
	g_arenaservers.statusbar.generic.y	    = y;
	g_arenaservers.statusbar.string	        = "";
	g_arenaservers.statusbar.style	        = UI_CENTER|UI_SMALLFONT|UI_DROPSHADOW;
	g_arenaservers.statusbar.color	        = text_color_normal;

	g_arenaservers.go.generic.type		= MTYPE_PTEXT;
	g_arenaservers.go.generic.flags		= QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS;
	g_arenaservers.go.generic.id		= ID_CONNECT;
	g_arenaservers.go.generic.callback	= ArenaServers_Event;
	g_arenaservers.go.generic.x			= 28;
	g_arenaservers.go.generic.y			= 119;
	g_arenaservers.go.string			= (char *)UI_SettingsText("FIGHT!");
	g_arenaservers.go.style				= UI_LEFT | UI_DROPSHADOW | UI_TINYFONT;
	g_arenaservers.go.color				= color_white;
	y+=38;
	g_arenaservers.create.generic.type		= MTYPE_PTEXT;
	g_arenaservers.create.generic.flags		= QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS;
	g_arenaservers.create.generic.id		= ID_CREATE;
	g_arenaservers.create.generic.callback	= ArenaServers_Event;
	g_arenaservers.create.generic.x			= 28;
	g_arenaservers.create.generic.y			= 157;
	g_arenaservers.create.string			= (char *)UI_SettingsText("CREATE");
	g_arenaservers.create.style				= UI_LEFT | UI_DROPSHADOW | UI_TINYFONT;
	g_arenaservers.create.color				= color_white;
	y+=38;
	g_arenaservers.refresh.generic.type		= MTYPE_PTEXT;
	g_arenaservers.refresh.generic.flags	= QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS;
	g_arenaservers.refresh.generic.id		= ID_REFRESH;
	g_arenaservers.refresh.generic.callback	= ArenaServers_Event;
	g_arenaservers.refresh.generic.x		= 28;
	g_arenaservers.refresh.generic.y		= 195;
	g_arenaservers.refresh.string			= (char *)UI_SettingsText("REFRESH");
	g_arenaservers.refresh.style			= UI_LEFT | UI_DROPSHADOW | UI_TINYFONT;
	g_arenaservers.refresh.color			= color_white;
	y+=38;
	g_arenaservers.specify.generic.type		= MTYPE_PTEXT;
	g_arenaservers.specify.generic.flags	= QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS;
	g_arenaservers.specify.generic.id		= ID_SPECIFY;
	g_arenaservers.specify.generic.callback	= ArenaServers_Event;
	g_arenaservers.specify.generic.x		= 28;
	g_arenaservers.specify.generic.y		= 233;
	g_arenaservers.specify.string			= (char *)UI_SettingsText("SPECIFY");
	g_arenaservers.specify.style			= UI_LEFT | UI_DROPSHADOW | UI_TINYFONT;
	g_arenaservers.specify.color			= color_white;
	y+=38;

	g_arenaservers.back.generic.type		= MTYPE_PTEXT;
	g_arenaservers.back.generic.flags		= QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS;
	g_arenaservers.back.generic.id			= ID_BACK;
	g_arenaservers.back.generic.callback	= ArenaServers_Event;
	g_arenaservers.back.generic.x			= 28;
	g_arenaservers.back.generic.y			= 271;
	g_arenaservers.back.string				= (char *)UI_SettingsText("BACK");
	g_arenaservers.back.style				= UI_LEFT | UI_DROPSHADOW | UI_TINYFONT;
	g_arenaservers.back.color				= color_white;
	y+=38;	
	
	g_arenaservers.remove.generic.type		= MTYPE_BITMAP;
	g_arenaservers.remove.generic.name		= ART_REMOVE0;
	g_arenaservers.remove.generic.flags		= QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS;
	g_arenaservers.remove.generic.callback	= ArenaServers_Event;
	g_arenaservers.remove.generic.id		= ID_REMOVE;
	g_arenaservers.remove.generic.x			= 512;
	g_arenaservers.remove.generic.y			= 86;
	g_arenaservers.remove.width				= 96;
	g_arenaservers.remove.height			= 48;
	g_arenaservers.remove.focuspic			= ART_REMOVE1;

	
	Menu_AddItem( &g_arenaservers.menu, (void*) &g_arenaservers.master );
	Menu_AddItem( &g_arenaservers.menu, (void*) &g_arenaservers.sortkey );

	Menu_AddItem( &g_arenaservers.menu, (void*) &g_arenaservers.mappic );
	Menu_AddItem( &g_arenaservers.menu, (void*) &g_arenaservers.list );
	Menu_AddItem( &g_arenaservers.menu, (void*) &g_arenaservers.status );
	Menu_AddItem( &g_arenaservers.menu, (void*) &g_arenaservers.statusbar );
	Menu_AddItem( &g_arenaservers.menu, (void*) &g_arenaservers.arrows );
	Menu_AddItem( &g_arenaservers.menu, (void*) &g_arenaservers.up );
	Menu_AddItem( &g_arenaservers.menu, (void*) &g_arenaservers.down );

	Menu_AddItem( &g_arenaservers.menu, (void*) &g_arenaservers.go );
	Menu_AddItem( &g_arenaservers.menu, (void*) &g_arenaservers.create );
	Menu_AddItem( &g_arenaservers.menu, (void*) &g_arenaservers.refresh );	
	Menu_AddItem( &g_arenaservers.menu, (void*) &g_arenaservers.specify );
	Menu_AddItem( &g_arenaservers.menu, (void*) &g_arenaservers.back );
	Menu_AddItem( &g_arenaservers.menu, (void*) &g_arenaservers.remove );	
	
	ArenaServers_LoadFavorites();

	g_servertype = Com_Clamp( UIAS_LOCAL, UIAS_FAVORITES, ui_browserMaster.integer );
	// hack to get rid of MPlayer stuff
	value = g_servertype;
	if (value >= 1)
		value--;
	g_arenaservers.master.curvalue = value;

	g_gametype = Com_Clamp( 0, 4, ui_browserGameType.integer );
	g_arenaservers.gametype.curvalue = g_gametype;

	g_sortkey = Com_Clamp( 0, 4, ui_browserSortKey.integer );
	g_arenaservers.sortkey.curvalue = g_sortkey;

	g_fullservers = Com_Clamp( 0, 1, ui_browserShowFull.integer );
	g_arenaservers.showfull.curvalue = g_fullservers;

	g_emptyservers = Com_Clamp( 0, 1, ui_browserShowEmpty.integer );
	g_arenaservers.showempty.curvalue = g_emptyservers;

	// force to initial state and refresh
	g_arenaservers.master.curvalue = g_servertype = ArenaServers_SetType(g_servertype);

	trap_Cvar_Register(NULL, "debug_protocol", "", 0 );
	MR_BrowserInit();
}


/*
=================
ArenaServers_Cache
=================
*/
void ArenaServers_Cache( void ) {
	trap_R_RegisterShaderNoMip( ART_BACK0 );
	trap_R_RegisterShaderNoMip( ART_BACK1 );
	trap_R_RegisterShaderNoMip( ART_CREATE0 );
	trap_R_RegisterShaderNoMip( ART_CREATE1 );
	trap_R_RegisterShaderNoMip( ART_SPECIFY0 );
	trap_R_RegisterShaderNoMip( ART_SPECIFY1 );
	trap_R_RegisterShaderNoMip( ART_REFRESH0 );
	trap_R_RegisterShaderNoMip( ART_REFRESH1 );
	trap_R_RegisterShaderNoMip( ART_CONNECT0 );
	trap_R_RegisterShaderNoMip( ART_CONNECT1 );
	trap_R_RegisterShaderNoMip( ART_ARROWS0  );
	trap_R_RegisterShaderNoMip( ART_ARROWS_UP );
	trap_R_RegisterShaderNoMip( ART_ARROWS_DOWN );
	trap_R_RegisterShaderNoMip( ART_UNKNOWNMAP );
}


/*
=================
UI_ArenaServersMenu
=================
*/
void UI_ArenaServersMenu( void ) {
	//trap_S_StopBackgroundTrack();
	//trap_S_StartBackgroundTrack("music/yamamoto/menu02.ogg", "music/yamamoto/menu02.ogg");
	ArenaServers_MenuInit();
	uis.menuamount = 5;
	uis.hideEarth = qtrue;
	uis.showFrame = qfalse;
	UI_PushMenu( &g_arenaservers.menu );
}						  
