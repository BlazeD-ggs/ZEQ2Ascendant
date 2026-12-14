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
#include "ui_local.h"
#include "ui_remake.h"
#include "../ascendant_uniforms.h"

#define MODEL_BACK0			"interface/art/back_0"
#define MODEL_BACK1			"interface/art/back_1"
#define MODEL_SELECT		"interface/art/opponents_select"
#define MODEL_SELECTED		"interface/art/opponents_selected"
#define MODEL_FRAMEL		"interface/art/frame1_l"
#define MODEL_FRAMER		"interface/art/frame1_r"
#define MODEL_PORTS			"interface/art/player_models_ports"
#define MODEL_ARROWS		"interface/art/gs_arrows_0"
#define MODEL_ARROWSL		"interface/art/gs_arrows_l"
#define MODEL_ARROWSR		"interface/art/gs_arrows_r"

#define LOW_MEMORY			(5 * 1024 * 1024)

static char* playermodel_artlist[] =
{
	MODEL_BACK0,	
	MODEL_BACK1,	
	MODEL_SELECT,
	MODEL_SELECTED,
	MODEL_FRAMEL,
	MODEL_FRAMER,
	MODEL_PORTS,	
	MODEL_ARROWS,
	MODEL_ARROWSL,
	MODEL_ARROWSR,
	NULL
};

#define PLAYERGRID_COLS		8
#define PLAYERGRID_ROWS		1
#define MAX_MODELSPERPAGE	(PLAYERGRID_ROWS*PLAYERGRID_COLS)

#define MAX_PLAYERMODELS	256

#define ID_PLAYERPIC0		0
#define ID_PLAYERPIC1		1
#define ID_PLAYERPIC2		2
#define ID_PLAYERPIC3		3
#define ID_PLAYERPIC4		4
#define ID_PLAYERPIC5		5
#define ID_PLAYERPIC6		6
#define ID_PLAYERPIC7		7
#define ID_PLAYERPIC8		8
#define ID_PLAYERPIC9		9
#define ID_PLAYERPIC10		10
#define ID_PLAYERPIC11		11
#define ID_PLAYERPIC12		12
#define ID_PLAYERPIC13		13
#define ID_PLAYERPIC14		14
#define ID_PLAYERPIC15		15
#define ID_PREVPAGE			100
#define ID_NEXTPAGE			101
#define ID_BACK				102
#define ID_CHARACTER_LOCK 103

typedef struct
{
	menuframework_s	menu;
	menubitmap_s	pics[MAX_MODELSPERPAGE];
	menubitmap_s	picbuttons[MAX_MODELSPERPAGE];
	menubitmap_s	framel;
	menubitmap_s	framer;
	menubitmap_s	ports;
	menutext_s		banner;
	menubitmap_s	back;
	menuaction_s characterLock;
	menubitmap_s	player;
	menubitmap_s	arrows;
	menubitmap_s	left;
	menubitmap_s	right;
	menutext_s		modelname;
	menutext_s		skinname;
	menutext_s		playername;
	playerInfo_t	playerinfo;
	int previewDue;
	int previewStarted;
	int loadedPreviewTier;
	qboolean previewPending;
	char loadedPreview[64];
	int				nummodels;
	char			modelnames[MAX_PLAYERMODELS][128];
	qhandle_t rosterIcons[MAX_PLAYERMODELS];
	char rosterIconPaths[MAX_PLAYERMODELS][160];
	qboolean rosterIconTried[MAX_PLAYERMODELS];
	int				modelpage;
	int				numpages;
	char			modelskin[64];
	int				selectedmodel;
	int carouselPrevious,carouselStart,carouselShift;
	int repeatArrow, repeatAt;
	int portraitBaseX[MAX_MODELSPERPAGE];
} playermodel_t;

static playermodel_t s_playermodel;
static qboolean s_playermodelSelectingBot;
static qboolean s_playermodelBanning;
static void MR_PlayerForms(void);
static sfxHandle_t MR_PlayerTierKey(int key);
static void MR_PlayerTierFocus(void);
static qboolean MR_PlayerTierFocused(void);
static int MR_PreviewTier(void);
static int selectorIconFrame=-1;
static qboolean PlayerModel_IconSlot(void) {
	if(selectorIconFrame==uis.realtime ||
	   (s_playermodel.previewPending && uis.realtime >= s_playermodel.previewDue) ||
	   (s_playermodel.carouselShift && uis.realtime-s_playermodel.carouselStart<150)) return qfalse;
	selectorIconFrame=uis.realtime;
	return qtrue;
}
static qboolean PlayerModel_IconReady(const char *path) {
	char file[160];
	if(!trap_Cvar_VariableValue("cl_previewWarmIO")) return qtrue;
	if(COM_GetExtension(path)[0]) return trap_PreviewWarmReady(path,"",0);
	Com_sprintf(file,sizeof(file),"%s.png",path);
	return trap_PreviewWarmReady(file,"",0);
}

/* Do not register a missing shader under its final name before the
 * portrait worker writes it. The renderer remembers failed registrations. */
static qhandle_t PlayerModel_FallbackIcon(const char *path) {
    char png[192];
    if(!COM_GetExtension(path)[0]){
        Com_sprintf(png,sizeof(png),"%s.png",path);
        if(trap_FS_FOpenFile(png,NULL,FS_READ)>0)return trap_R_RegisterShaderNoMip(path);
    }else if(trap_FS_FOpenFile(path,NULL,FS_READ)>0)return trap_R_RegisterShaderNoMip(path);
    return trap_R_RegisterShaderNoMip("interface/ascendant/server-flow-v2/icon-users.png");
}
static void Portrait_Tick(void);
static qboolean Portrait_RosterModel(int index, char *model);
static qhandle_t Portrait_Image(const char *model, int tier);
static int portraitDue;
static void PlayerModel_BuildList(void);
static void MR_PlayerLayout(void);
static void CharacterLock_Draw(void *ptr) {
	menucommon_s *item=(menucommon_s *)ptr;
	qboolean banned=UI_CharacterBanState(s_playermodel.modelskin);
	vec4_t blue={0.05f,0.7f,1,1},red={1,0.35f,0.2f,1};
	float *color=banned ? red : blue;
	MR_Panel(28,291,152,38,item->parent->cursor==item->menuPosition);
	MR_Text(37,302,134,UI_SettingsText(banned ? "BANNED" : "ALLOWED"),.36f,color);
}

/*
=================
PlayerModel_UpdateGrid
=================
*/
static void PlayerModel_UpdateGrid( void )
{
	int	i;
    int	j;
	int visible,startX,x;

	if(s_playermodel.carouselPrevious>=0 && abs(s_playermodel.modelpage-s_playermodel.carouselPrevious)==1) {
		s_playermodel.carouselShift=(s_playermodel.modelpage-s_playermodel.carouselPrevious)*62;
		s_playermodel.carouselStart=uis.realtime;
	} else s_playermodel.carouselShift=0;
	s_playermodel.carouselPrevious=s_playermodel.modelpage;
	j = s_playermodel.modelpage;
	visible=s_playermodel.nummodels-j;
	if(visible>MAX_MODELSPERPAGE) visible=MAX_MODELSPERPAGE;
	if(visible<0) visible=0;
	startX=320-(visible*56+(visible>0 ? visible-1 : 0)*6)/2;
	for (i=0; i<PLAYERGRID_ROWS*PLAYERGRID_COLS; i++,j++)
	{
		x=startX+i*62;
		s_playermodel.portraitBaseX[i]=x;
		s_playermodel.pics[i].generic.x=x;
		s_playermodel.pics[i].generic.left=x;
		s_playermodel.pics[i].generic.right=x+56;
		s_playermodel.picbuttons[i].generic.x=x-16;
		s_playermodel.picbuttons[i].generic.left=x;
		s_playermodel.picbuttons[i].generic.right=x+56;
		if (j < s_playermodel.nummodels)
		{ 
			/* Registration happens one image at a time after the carousel settles. */
			s_playermodel.pics[i].generic.name=NULL;
			s_playermodel.picbuttons[i].generic.flags &= ~QMF_INACTIVE;
		}
		else
		{
			// dead slot
 			s_playermodel.pics[i].generic.name         = NULL;
			s_playermodel.picbuttons[i].generic.flags |= QMF_INACTIVE;
		}

 		s_playermodel.pics[i].generic.flags       &= ~QMF_HIGHLIGHT;
 		s_playermodel.pics[i].shader               = 0;
 		s_playermodel.picbuttons[i].generic.flags |= QMF_PULSEIFFOCUS;
	}

	if (s_playermodel.selectedmodel>=s_playermodel.modelpage
		&& s_playermodel.selectedmodel<s_playermodel.modelpage+visible)
	{
		// set selected model
		i = s_playermodel.selectedmodel-s_playermodel.modelpage;

		s_playermodel.pics[i].generic.flags       |= QMF_HIGHLIGHT;
		s_playermodel.picbuttons[i].generic.flags &= ~QMF_PULSEIFFOCUS;
	}

	if (s_playermodel.numpages > 1)
	{
		if (s_playermodel.modelpage > 0)
			s_playermodel.left.generic.flags &= ~QMF_INACTIVE;
		else
			s_playermodel.left.generic.flags |= QMF_INACTIVE;

		if (s_playermodel.modelpage < s_playermodel.numpages-1)
			s_playermodel.right.generic.flags &= ~QMF_INACTIVE;
		else
			s_playermodel.right.generic.flags |= QMF_INACTIVE;
	}
	else
	{
		// hide left/right markers
		s_playermodel.left.generic.flags |= QMF_INACTIVE;
		s_playermodel.right.generic.flags |= QMF_INACTIVE;
	}
}

/*
=================
PlayerModel_UpdateModel
=================
*/
/* The renderer owns the heavy resources. Keep complete setups for recent
 * previews so a warmed selection also avoids config and skin lookups. */
#define PREVIEW_CACHE_SIZE 24
static struct {
	char model[64];
	int tier;
	playerInfo_t info;
} previewCache[PREVIEW_CACHE_SIZE];
static int previewCacheNext;


static qboolean PlayerModel_LoadPreview(qboolean allowWork)
{
	int i, tier = MR_PreviewTier();
	vec3_t viewangles;
	for (i=0;i<PREVIEW_CACHE_SIZE;i++) {
		if (previewCache[i].tier==tier && !Q_stricmp(previewCache[i].model,s_playermodel.modelskin))
			break;
	}
	if (i==PREVIEW_CACHE_SIZE) {
		if (!allowWork) return qfalse;
		i=previewCacheNext % PREVIEW_CACHE_SIZE;
		if (!UI_PlayerInfo_StepModelTier(&s_playermodel.playerinfo,s_playermodel.modelskin,tier))
			return qfalse;
		VectorSet(viewangles,0,150,0);
		UI_PlayerInfo_SetInfo(&s_playermodel.playerinfo,ANIM_FLY_IDLE,ANIM_FLY_IDLE,viewangles,vec3_origin,WP_NONE,qfalse);
		previewCache[i].info=s_playermodel.playerinfo;
		Q_strncpyz(previewCache[i].model,s_playermodel.modelskin,sizeof(previewCache[i].model));
		previewCache[i].tier=tier;
		previewCacheNext++;
	} else {
		s_playermodel.playerinfo=previewCache[i].info;
	}
	Q_strncpyz(s_playermodel.loadedPreview,s_playermodel.modelskin,sizeof(s_playermodel.loadedPreview));
	s_playermodel.loadedPreviewTier=tier;
	return qtrue;
}

static void PlayerModel_UpdateModel( void ) {
	portraitDue = uis.realtime + 1800;
	if ( !s_playermodel.previewPending && !Q_stricmp(s_playermodel.loadedPreview,s_playermodel.modelskin) &&
	     s_playermodel.loadedPreviewTier == MR_PreviewTier() ) {
		s_playermodel.previewPending = qfalse;
		return;
	}
	s_playermodel.previewStarted=trap_Milliseconds();
	s_playermodel.previewPending = !PlayerModel_LoadPreview(qfalse);
	s_playermodel.previewDue = uis.realtime + (s_playermodelBanning ? 300 : 45);
}

/*
=================
PlayerModel_SaveChanges
=================
*/
static int tournamentPickerPerson=-1;
static void (*tournamentBotPicked)(const char *model);

static void PlayerModel_SaveChanges( void )
{
	if(tournamentBotPicked){
		tournamentBotPicked(s_playermodel.modelskin);
		tournamentBotPicked=0;
		return;
	}
	if(tournamentPickerPerson>=0){
		trap_Cmd_ExecuteText(EXEC_INSERT,va("cmd asctourneyentry add %d \"%s\"\n",tournamentPickerPerson,s_playermodel.modelskin));
		tournamentPickerPerson=-1;
		return;
	}
	if(s_playermodelBanning) {UI_SaveCharacterBans();return;}
	if ( s_playermodelSelectingBot ) {
		trap_Cvar_Set( "ui_ascendantBotModel", s_playermodel.modelskin );
		return;
	}

	trap_Cvar_Set( "model", s_playermodel.modelskin );
	trap_Cvar_Set( "headmodel", s_playermodel.modelskin );
	trap_Cvar_Set( "legsmodel", s_playermodel.modelskin );
	trap_Cvar_Set( "team_model", s_playermodel.modelskin );
	trap_Cvar_Set( "team_headmodel", s_playermodel.modelskin );
}

/*
=================
PlayerModel_MenuEvent
=================
*/
static void PlayerModel_MenuEvent( void* ptr, int event )
{
	if (event != QM_ACTIVATED)
		return;

	switch (((menucommon_s*)ptr)->id)
	{
		case ID_CHARACTER_LOCK:
			UI_ToggleCharacterBan(s_playermodel.modelskin);break;
		case ID_PREVPAGE:
			if (s_playermodel.modelpage > 0)
			{
				s_playermodel.modelpage--;
				PlayerModel_UpdateGrid();
			}
			break;

		case ID_NEXTPAGE:
			if (s_playermodel.modelpage < s_playermodel.numpages-1)
			{
				s_playermodel.modelpage++;
				PlayerModel_UpdateGrid();
			}
			break;

		case ID_BACK:
			PlayerModel_SaveChanges();
			UI_PopMenu();
			break;
	}
}

/* Use the same one-card step at the ends of the visible strip. Selecting
 * a model still requires confirmation, even during a long press. */
static int PlayerModel_FocusedCard(void) {
    menucommon_s *item=Menu_ItemAtCursor(&s_playermodel.menu);
    int index=item ? item->id-ID_PLAYERPIC0 : -1;
    return index>=0 && index<MAX_MODELSPERPAGE ? index : -1;
}

static qboolean PlayerModel_StepCard(int key) {
    int slot=PlayerModel_FocusedCard(),dir=key==K_LEFTARROW ? -1 : 1;
    int next=s_playermodel.modelpage+slot+dir;
    if(slot<0 || next<0 || next>=s_playermodel.nummodels)return qfalse;
    if(slot+dir<0 || slot+dir>=MAX_MODELSPERPAGE) {
        s_playermodel.modelpage+=dir;
        PlayerModel_UpdateGrid();
    } else Menu_SetCursorToItem(&s_playermodel.menu,&s_playermodel.picbuttons[slot+dir]);
    portraitDue=uis.realtime+1800;
    return qtrue;
}

void UI_RosterReleaseArrow(int key) {
    if(s_playermodel.repeatArrow==key)s_playermodel.repeatArrow=0;
}

static void PlayerModel_RepeatCard(void) {
    int key=s_playermodel.repeatArrow;
    if(!key)return;
    if(uis.activemenu!=&s_playermodel.menu || PlayerModel_FocusedCard()<0 ||
       (!trap_Key_IsDown(key) && !trap_Key_IsDown(key==K_LEFTARROW?K_JOY32:K_JOY30) &&
        !trap_Key_IsDown(key==K_LEFTARROW?K_KP_LEFTARROW:K_KP_RIGHTARROW))) {
        s_playermodel.repeatArrow=0;
        return;
    }
    if(uis.realtime<s_playermodel.repeatAt)return;
    if(!PlayerModel_StepCard(key))s_playermodel.repeatArrow=0;
    else s_playermodel.repeatAt=uis.realtime+155;
}

/*
=================
PlayerModel_MenuKey
=================
*/
static sfxHandle_t PlayerModel_MenuKey( int key )
{
	menucommon_s*	m;
	int				picnum;
	int				target;
	portraitDue = uis.realtime + 1800;
    if(s_playermodel.repeatArrow && key!=s_playermodel.repeatArrow)s_playermodel.repeatArrow=0;
    if((key==K_LEFTARROW || key==K_RIGHTARROW) && PlayerModel_FocusedCard()>=0) {
        if(s_playermodel.repeatArrow==key && trap_Key_IsDown(key))return 0;
        if(!PlayerModel_StepCard(key))return menu_buzz_sound;
        s_playermodel.repeatArrow=key;
        s_playermodel.repeatAt=uis.realtime+330;
        return menu_move_sound;
    }
	{ sfxHandle_t tierSound=MR_PlayerTierKey(key);if(tierSound)return tierSound; }
	if((key==K_UPARROW||key==K_DOWNARROW)&&MR_Navigate(&s_playermodel.menu,key)) {
		MR_PlayerTierFocus();
		return menu_move_sound;
	}
	if(MR_Horizontal(&s_playermodel.menu,key)) {
		MR_PlayerTierFocus();
		return menu_move_sound;
	}
	if((key==K_LEFTARROW||key==K_RIGHTARROW)&&MR_PlayerTierFocused()&&MR_Navigate(&s_playermodel.menu,key)) {
		MR_PlayerTierFocus();
		return menu_move_sound;
	}
	if(s_playermodelBanning && key==K_JOY3) {
		UI_ToggleCharacterBan(s_playermodel.modelskin);return menu_move_sound;
	}

	switch (key)
	{
		case K_KP_UPARROW:
		case K_UPARROW:
		case K_KP_DOWNARROW:
		case K_DOWNARROW:
			m = Menu_ItemAtCursor( &s_playermodel.menu );
			picnum = m ? m->id - ID_PLAYERPIC0 : -1;
			if ( picnum >= 0 && picnum < MAX_MODELSPERPAGE ) {
				target = picnum + ((key == K_UPARROW || key == K_KP_UPARROW)
					? -PLAYERGRID_COLS : PLAYERGRID_COLS);
				if ( target >= 0 && target < MAX_MODELSPERPAGE
					&& s_playermodel.modelpage + target
						< s_playermodel.nummodels ) {
					Menu_SetCursorToItem( &s_playermodel.menu,
						&s_playermodel.picbuttons[target] );
					return menu_move_sound;
				}
				return menu_buzz_sound;
			}
			break;

		case K_MWHEELUP:
			if ( s_playermodel.modelpage <= 0 ) {
				return menu_buzz_sound;
			}
			s_playermodel.modelpage--;
			PlayerModel_UpdateGrid();
			Menu_SetCursorToItem( &s_playermodel.menu,
				&s_playermodel.picbuttons[0] );
			return menu_move_sound;

		case K_MWHEELDOWN:
			if ( s_playermodel.modelpage >= s_playermodel.numpages - 1 ) {
				return menu_buzz_sound;
			}
			s_playermodel.modelpage++;
			PlayerModel_UpdateGrid();
			Menu_SetCursorToItem( &s_playermodel.menu,
				&s_playermodel.picbuttons[0] );
			return menu_move_sound;

		case K_JOY10:
			PlayerModel_SaveChanges();
			UI_PopMenu();
			return menu_move_sound;
			
		case K_MOUSE2:
		case K_ESCAPE:
			if(tournamentPickerPerson>=0 || tournamentBotPicked){tournamentPickerPerson=-1;tournamentBotPicked=0;}
			else PlayerModel_SaveChanges();
			break;
	}

	return ( Menu_DefaultKey( &s_playermodel.menu, key ) );
}

qboolean UI_TouchRosterCarousel(float x,float y,int step) {
 int page=s_playermodel.modelpage;
 if(uis.activemenu!=&s_playermodel.menu || y<376 || y>432) return qfalse;
 if(s_playermodel.carouselShift && uis.realtime-s_playermodel.carouselStart<150) return step==0;
 if(!step || x<75 || x>565 || page+step<0 || page+step>=s_playermodel.numpages) return qfalse;
 PlayerModel_MenuKey(step>0 ? K_MWHEELDOWN : K_MWHEELUP);
 return s_playermodel.modelpage!=page;
}

/*
=================
PlayerModel_PicEvent
=================
*/
static void PlayerModel_PicEvent( void* ptr, int event )
{
	int				modelnum;
	int				maxlen;
	char*			buffptr;
	char*			pdest;
	int				i;

	if (event != QM_ACTIVATED)
		return;

	for (i=0; i<PLAYERGRID_ROWS*PLAYERGRID_COLS; i++)
	{
		// reset
 		s_playermodel.pics[i].generic.flags       &= ~QMF_HIGHLIGHT;
 		s_playermodel.picbuttons[i].generic.flags |= QMF_PULSEIFFOCUS;
	}

	// set selected
	i = ((menucommon_s*)ptr)->id - ID_PLAYERPIC0;
	s_playermodel.pics[i].generic.flags       |= QMF_HIGHLIGHT;
	s_playermodel.picbuttons[i].generic.flags &= ~QMF_PULSEIFFOCUS;

	// get model and strip icon_
	modelnum = s_playermodel.modelpage + i;
	buffptr  = s_playermodel.modelnames[modelnum] + strlen("players/");
	pdest    = strstr(buffptr,"icon_");
	if (pdest)
	{
		// track the whole model/skin name
		if (modelnum != s_playermodel.selectedmodel || !s_playermodel.modelskin[0]) {
			Q_strncpyz(s_playermodel.modelskin,buffptr,pdest-buffptr+1);
			strcat(s_playermodel.modelskin,pdest + 5);
		}

		// seperate the model name
		maxlen = pdest-buffptr;
		if (maxlen > 16)
			maxlen = 16;
		Q_strncpyz( s_playermodel.modelname.string, buffptr, maxlen );
		Q_strupr( s_playermodel.modelname.string );

		// seperate the skin name
		maxlen = strlen(pdest+5)+1;
		if (maxlen > 16)
			maxlen = 16;
		Q_strncpyz( s_playermodel.skinname.string, pdest+5, maxlen );
		Q_strupr( s_playermodel.skinname.string );

		s_playermodel.selectedmodel = modelnum;

		if( trap_MemoryRemaining() > LOW_MEMORY ) {
			PlayerModel_UpdateModel();
		}
	}
}

/*
=================
PlayerModel_DrawPlayer
=================
*/
static void PlayerModel_DrawPlayer( void *self )
{
	menubitmap_s*	b;

	b = (menubitmap_s*) self;
	if ( s_playermodel.previewPending ) {
		if ( uis.realtime >= s_playermodel.previewDue ) {
			if ( trap_MemoryRemaining() <= (s_playermodelBanning ? 32*1024*1024 : LOW_MEMORY) )
				s_playermodel.previewPending=qfalse;
			else
				{
					s_playermodel.previewPending=!PlayerModel_LoadPreview(qtrue);
					if(!s_playermodel.previewPending) {
						portraitDue=uis.realtime+1800;
						if(trap_Cvar_VariableValue("developer"))
							UI_ProfileMenuLoad("selector-ready",s_playermodel.loadedPreview,s_playermodel.previewStarted);
					}
				}
		}
		if (s_playermodel.previewPending) {
			UI_DrawPreviewPlaceholder(b->generic.x,b->generic.y,b->width,b->height);
			return;
		}
	}
	if ( s_playermodelBanning
		&& Q_stricmp(s_playermodel.loadedPreview,s_playermodel.modelskin) ) {
		UI_DrawString(320,220,UI_SettingsText("Preview paused: low memory"),UI_CENTER|UI_SMALLFONT,color_white);
		return;
	}

	if( trap_MemoryRemaining() <= LOW_MEMORY ) {
		UI_DrawProportionalString( b->generic.x, b->generic.y + b->height / 2, UI_SettingsText("LOW MEMORY"), UI_LEFT|UI_DROPSHADOW, color_white );
		return;
	}

	UI_DrawSelectorPlayer( b->generic.x, b->generic.y, b->width, b->height, &s_playermodel.playerinfo, uis.realtime / PLAYER_MODEL_SPEED );
}

/*
=================
PlayerModel_BuildList
=================
*/
static void PlayerModel_BuildList( void )
{
	int		numdirs;
	int		numfiles;
	char	dirlist[8192];
	char	filelist[2048];
	char	skinname[64];
	char*	dirptr;
	char*	fileptr;
	int		i;
	int		j;
	int		dirlen;
	int		filelen;
	qboolean precache;

	precache = trap_Cvar_VariableValue("com_buildscript");

	s_playermodel.modelpage = 0;
	s_playermodel.nummodels = 0;

	// Existing icons still declare legacy skins. A tier with a supported
	// body is enough to discover a new character without shipped artwork.
	numdirs = trap_FS_GetFileList("players/", "/", dirlist, sizeof(dirlist));
	dirptr  = dirlist;
	for (i=0; i<numdirs && s_playermodel.nummodels < MAX_PLAYERMODELS; i++,dirptr+=dirlen+1)
	{
        int first=s_playermodel.nummodels;
		qboolean hasDefault = qfalse;
		dirlen = strlen(dirptr);
		
		if (dirlen && dirptr[dirlen-1]=='/') dirptr[dirlen-1]='\0';

		if (!strcmp(dirptr,".") || !strcmp(dirptr,".."))
			continue;
			
        /* A PK3 entry ends in '/', the loose portrait directory does not.
         * Both refer to the same merged model and skin list. */
        for(j=0;j<s_playermodel.nummodels;j++) {
            const char *prior=s_playermodel.modelnames[j]+strlen("players/");
            int n=strlen(dirptr);
            if(!Q_stricmpn(prior,dirptr,n) && prior[n]=='/')break;
        }
        if(j<s_playermodel.nummodels)continue;

		// iterate all skin files in directory
		numfiles = trap_FS_GetFileList( va("players/%s",dirptr), "png", filelist, 2048 );
		fileptr  = filelist;
		for (j=0; j<numfiles && s_playermodel.nummodels < MAX_PLAYERMODELS;j++,fileptr+=filelen+1)
		{
			filelen = strlen(fileptr);

			COM_StripExtension(fileptr,skinname, sizeof(skinname));

			// look for icon_????
			if (!Q_stricmpn(skinname,"icon_",5) &&
			    ((Q_stricmp(dirptr,"goku") && Q_stricmp(dirptr,"gokusuper") && Q_stricmp(dirptr,"gokuGT")) ||
			     !Q_stricmp(skinname,"icon_default")))
			{
				Com_sprintf( s_playermodel.modelnames[s_playermodel.nummodels++],
					sizeof( s_playermodel.modelnames[s_playermodel.nummodels] ),
					"players/%s/%s", dirptr, skinname );
				if (!Q_stricmp(skinname,"icon_default")) hasDefault = qtrue;
			}

			if( precache ) {
				trap_S_RegisterSound( va( "sound/player/announce/%s_wins.ogg", skinname), qfalse );
			}
		}
		if (!hasDefault && (first==s_playermodel.nummodels || trap_FS_FOpenFile(va("players/%s/tier1/default.skin",dirptr),NULL,FS_READ)) &&
		    s_playermodel.nummodels < MAX_PLAYERMODELS &&
		    trap_FS_FOpenFile(va("players/%s/tier1/tier.cfg",dirptr),NULL,FS_READ) &&
		    (trap_FS_FOpenFile(va("players/%s/tier1/body.zMesh",dirptr),NULL,FS_READ) ||
		     trap_FS_FOpenFile(va("players/%s/tier1/body.iqm",dirptr),NULL,FS_READ) ||
		     trap_FS_FOpenFile(va("players/%s/tier1/lower.iqm",dirptr),NULL,FS_READ) ||
		     trap_FS_FOpenFile(va("players/%s/tier1/lower.md3",dirptr),NULL,FS_READ))) {
			Com_sprintf(s_playermodel.modelnames[s_playermodel.nummodels++],
				sizeof(s_playermodel.modelnames[0]),"players/%s/icon_default",dirptr);
		}
	}
	s_playermodel.numpages = s_playermodel.nummodels;
}

/*
=================
PlayerModel_SetMenuItems
=================
*/
static void PlayerModel_SetMenuItems( void )
{
	int				i;
	int				maxlen;
	char			modelskin[64];
	char*			buffptr;
	char*			pdest;

	// name
	trap_Cvar_VariableStringBuffer( "name", s_playermodel.playername.string, 16 );
	Q_CleanStr( s_playermodel.playername.string );

	// model
	if ( s_playermodelSelectingBot ) {
		trap_Cvar_VariableStringBuffer(
			"ui_ascendantBotModel",
			s_playermodel.modelskin,
			sizeof( s_playermodel.modelskin )
		);

		if ( !s_playermodel.modelskin[0] ) {
			trap_Cvar_VariableStringBuffer(
				"model",
				s_playermodel.modelskin,
				sizeof( s_playermodel.modelskin )
			);
		}
	} else {
		trap_Cvar_VariableStringBuffer(
			"model",
			s_playermodel.modelskin,
			sizeof( s_playermodel.modelskin )
		);
	}
	
	if (!Q_stricmp(s_playermodel.modelskin, "goku/emblem"))
		Q_strncpyz(s_playermodel.modelskin,"goku/uniform_emblem",sizeof(s_playermodel.modelskin));
	if (!Q_stricmp(s_playermodel.modelskin, "gokuGT/emblem"))
		Q_strncpyz(s_playermodel.modelskin,"gokuGT/uniform_emblem",sizeof(s_playermodel.modelskin));
	if (!Q_stricmpn(s_playermodel.modelskin,"gokusuper/",10))
		Q_strncpyz(s_playermodel.modelskin,"gokusuper/default",sizeof(s_playermodel.modelskin));

	// find model in our list
	for (i=0; i<s_playermodel.nummodels; i++)
	{
		// strip icon_
		buffptr  = s_playermodel.modelnames[i] + strlen("players/");
		pdest    = strstr(buffptr,"icon_");
		if (pdest)
		{
			Q_strncpyz(modelskin,buffptr,pdest-buffptr+1);
			strcat(modelskin,pdest + 5);
		}
		else
			continue;

		if (!Q_stricmp( s_playermodel.modelskin, modelskin ) ||
 (strstr(s_playermodel.modelskin,"/uniform_") && !Q_stricmpn(s_playermodel.modelskin,modelskin,strchr(s_playermodel.modelskin,'/')-s_playermodel.modelskin) && modelskin[strchr(s_playermodel.modelskin,'/')-s_playermodel.modelskin]=='/'))
		{
			// found pic, set selection here		
			s_playermodel.selectedmodel = i;
			s_playermodel.modelpage     = i>3 ? i-3 : 0;

			// seperate the model name
			maxlen = pdest-buffptr;
			if (maxlen > 16)
				maxlen = 16;
			Q_strncpyz( s_playermodel.modelname.string, buffptr, maxlen );
			Q_strupr( s_playermodel.modelname.string );

			// seperate the skin name
			maxlen = strlen(pdest+5)+1;
			if (maxlen > 16)
				maxlen = 16;
			Q_strncpyz( s_playermodel.skinname.string, pdest+5, maxlen );
			Q_strupr( s_playermodel.skinname.string );
			break;
		}
	}
}

/*
=================
PlayerModel_MenuInit
=================
*/
static void PlayerModel_DrawMenu(void) {
	int i,x;
	float fraction;
    int shift;
    PlayerModel_RepeatCard();
    fraction=Com_Clamp(0,1,(uis.realtime-s_playermodel.carouselStart)/150.0f);
    shift=(int)(s_playermodel.carouselShift*(1-fraction)*(1-fraction));
	if(tournamentPickerPerson>=0 || tournamentBotPicked){
		char state[MAX_INFO_STRING];
		trap_GetConfigString(CS_ASCENDANT_TOURNAMENT,state,sizeof(state));
		if(atoi(Info_ValueForKey(state,"phase")) || (!tournamentBotPicked && !atoi(Info_ValueForKey(state,"cap")))){
			tournamentPickerPerson=-1;tournamentBotPicked=0;
			UI_ForceMenuOff();
			return;
		}
	}
	for(i=0;i<MAX_MODELSPERPAGE;i++) {
		int index=s_playermodel.modelpage+i;
		char model[MAX_QPATH];
		qhandle_t portrait=0;
		if(Portrait_RosterModel(index,model)) {
			portrait=Portrait_Image(model,1);
			if(!portrait && !s_playermodel.rosterIconTried[index] && PlayerModel_IconSlot()) {
				char *path=s_playermodel.rosterIconPaths[index];
				if(!*path) UI_PortraitPreviewPath(s_playermodel.modelnames[index],path,sizeof(s_playermodel.rosterIconPaths[0]));
				if(PlayerModel_IconReady(path)) {
					int started=trap_Milliseconds();
					s_playermodel.rosterIcons[index]=PlayerModel_FallbackIcon(path);
					s_playermodel.rosterIconTried[index]=qtrue;
					UI_ProfileMenuLoad("roster-icon",path,started);
				}
			}
			if(!portrait) portrait=s_playermodel.rosterIcons[index];
		}
		s_playermodel.pics[i].shader=portrait;
		x=s_playermodel.portraitBaseX[i]+shift;
		s_playermodel.pics[i].generic.x=x;
		s_playermodel.pics[i].generic.left=x;s_playermodel.pics[i].generic.right=x+56;
		s_playermodel.picbuttons[i].generic.x=x-16;
		s_playermodel.picbuttons[i].generic.left=x;s_playermodel.picbuttons[i].generic.right=x+56;
	}
	if(selectorIconFrame!=uis.realtime) {
        Portrait_Tick();
        if(!s_playermodel.previewPending && (!s_playermodel.carouselShift ||
           uis.realtime-s_playermodel.carouselStart>220))UI_PortraitMaintenance();
    }
	UI_DrawBackdrop(UI_MenuBackdrop());
	UI_BeginPanelEntrance();
	SF_Art(161,15,462,50,"panel",NULL);
	SF_Text(177,29,430,UI_SettingsText("CHOOSE YOUR FIGHTER"),.61f,mrInk);
	MR_Hints();
	MR_PlayerForms();
	Menu_Draw(&s_playermodel.menu);
}

static void PlayerModel_MenuInit( void )
{
	int			i;
	int			j;
	int			k;
	int			x;
	int			y;
	static char	playername[32];
	static char	modelname[32];
	static char	skinname[32];

	// zero set all our globals
	memset( &s_playermodel, 0 ,sizeof(playermodel_t) );
	s_playermodel.carouselPrevious=-1;

	PlayerModel_Cache();

	s_playermodel.menu.key        = PlayerModel_MenuKey;
	s_playermodel.menu.draw       = PlayerModel_DrawMenu;
	s_playermodel.menu.wrapAround = qtrue;
	s_playermodel.menu.fullscreen = qtrue;

	s_playermodel.banner.generic.type  = MTYPE_BTEXT;
	s_playermodel.banner.generic.x     = 320;
	s_playermodel.banner.generic.y     = 16;
	s_playermodel.banner.string        = s_playermodelSelectingBot
		? "BOT MODEL"
		: "PLAYER MODEL";
	s_playermodel.banner.string = (char *)UI_SettingsText(s_playermodel.banner.string);
	s_playermodel.banner.color         = color_white;
	s_playermodel.banner.style         = UI_CENTER|UI_DROPSHADOW;

	s_playermodel.framel.generic.type  = MTYPE_BITMAP;
	s_playermodel.framel.generic.name  = MODEL_FRAMEL;
	s_playermodel.framel.generic.flags = QMF_LEFT_JUSTIFY|QMF_INACTIVE;
	s_playermodel.framel.generic.x     = 0;
	s_playermodel.framel.generic.y     = 78;
	s_playermodel.framel.width         = 256;
	s_playermodel.framel.height        = 329;

	s_playermodel.framer.generic.type  = MTYPE_BITMAP;
	s_playermodel.framer.generic.name  = MODEL_FRAMER;
	s_playermodel.framer.generic.flags = QMF_LEFT_JUSTIFY|QMF_INACTIVE;
	s_playermodel.framer.generic.x     = 376;
	s_playermodel.framer.generic.y     = 76;
	s_playermodel.framer.width         = 256;
	s_playermodel.framer.height        = 334;

	s_playermodel.ports.generic.type  = MTYPE_BITMAP;
	s_playermodel.ports.generic.name  = MODEL_PORTS;
	s_playermodel.ports.generic.flags = QMF_LEFT_JUSTIFY|QMF_INACTIVE;
	s_playermodel.ports.generic.x     = 50;
	s_playermodel.ports.generic.y     = 59;
	s_playermodel.ports.width         = 274;
	s_playermodel.ports.height        = 274;

	y =	360;
	for (i=0,k=0; i<PLAYERGRID_ROWS; i++)
	{
		x =	40;
		for (j=0; j<PLAYERGRID_COLS; j++,k++)
		{
			s_playermodel.pics[k].generic.type	   = MTYPE_BITMAP;
			s_playermodel.pics[k].generic.flags    = QMF_LEFT_JUSTIFY|QMF_INACTIVE;
			s_playermodel.pics[k].generic.x		   = x;
			s_playermodel.pics[k].generic.y		   = y;
			s_playermodel.pics[k].width  		   = 64;
			s_playermodel.pics[k].height  		   = 64;
			s_playermodel.pics[k].focuspic         = MODEL_SELECTED;
			s_playermodel.pics[k].focuscolor       = color_white;

			s_playermodel.picbuttons[k].generic.type	 = MTYPE_BITMAP;
			s_playermodel.picbuttons[k].generic.flags    = QMF_LEFT_JUSTIFY|QMF_NODEFAULTINIT|QMF_PULSEIFFOCUS;
			s_playermodel.picbuttons[k].generic.id	     = ID_PLAYERPIC0+k;
			s_playermodel.picbuttons[k].generic.callback = PlayerModel_PicEvent;
			s_playermodel.picbuttons[k].generic.x    	 = x - 16;
			s_playermodel.picbuttons[k].generic.y		 = y - 16;
			s_playermodel.picbuttons[k].generic.left	 = x;
			s_playermodel.picbuttons[k].generic.top		 = y;
			s_playermodel.picbuttons[k].generic.right	 = x + 64;
			s_playermodel.picbuttons[k].generic.bottom   = y + 64;
			s_playermodel.picbuttons[k].width  		     = 128;
			s_playermodel.picbuttons[k].height  		 = 128;
			s_playermodel.picbuttons[k].focuspic  		 = MODEL_SELECT;
			s_playermodel.picbuttons[k].focuscolor  	 = color_white;

			x += 64+6;
		}
		y += 64+6;
	}

	s_playermodel.playername.generic.type  = MTYPE_PTEXT;
	s_playermodel.playername.generic.flags = QMF_CENTER_JUSTIFY|QMF_INACTIVE;
	s_playermodel.playername.generic.x	   = 320;
	s_playermodel.playername.generic.y	   = 440;
	s_playermodel.playername.string	       = playername;
	s_playermodel.playername.style		   = UI_CENTER|UI_DROPSHADOW;
	s_playermodel.playername.color         = text_color_normal;

	s_playermodel.modelname.generic.type  = MTYPE_PTEXT;
	s_playermodel.modelname.generic.flags = QMF_CENTER_JUSTIFY|QMF_INACTIVE;
	s_playermodel.modelname.generic.x	  = 320;
	s_playermodel.modelname.generic.y	  = 338;
	s_playermodel.modelname.string	      = modelname;
	s_playermodel.modelname.style		  = UI_CENTER|UI_DROPSHADOW;
	s_playermodel.modelname.color         = text_color_normal;

	s_playermodel.skinname.generic.type   = MTYPE_PTEXT;
	s_playermodel.skinname.generic.flags  = QMF_CENTER_JUSTIFY|QMF_INACTIVE;
	s_playermodel.skinname.generic.x	  = 510;
	s_playermodel.skinname.generic.y	  = 440;
	s_playermodel.skinname.string	      = skinname;
	s_playermodel.skinname.style		  = UI_CENTER|UI_DROPSHADOW;
	s_playermodel.skinname.color          = text_color_normal;

	s_playermodel.player.generic.type      = MTYPE_BITMAP;
	s_playermodel.player.generic.flags     = QMF_INACTIVE;
	s_playermodel.player.generic.ownerdraw = PlayerModel_DrawPlayer;
	s_playermodel.player.generic.x	       = 180;
	s_playermodel.player.generic.y	       = 32;
	s_playermodel.player.width	           = 280;
	s_playermodel.player.height            = 365;

	s_playermodel.arrows.generic.type		= MTYPE_BITMAP;
	s_playermodel.arrows.generic.name		= MODEL_ARROWS;
	s_playermodel.arrows.generic.flags		= QMF_INACTIVE;
	s_playermodel.arrows.generic.x			= 264;
	s_playermodel.arrows.generic.y			= 480-48;
	s_playermodel.arrows.width				= 128;
	s_playermodel.arrows.height				= 32;

	s_playermodel.left.generic.type			= MTYPE_BITMAP;
	s_playermodel.left.generic.flags		= QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS;
	s_playermodel.left.generic.callback		= PlayerModel_MenuEvent;
	s_playermodel.left.generic.id			= ID_PREVPAGE;
	s_playermodel.left.generic.x			= 264;
	s_playermodel.left.generic.y			= 480-48;
	s_playermodel.left.width  				= 64;
	s_playermodel.left.height  				= 32;
	s_playermodel.left.focuspic				= MODEL_ARROWSL;

	s_playermodel.right.generic.type	    = MTYPE_BITMAP;
	s_playermodel.right.generic.flags		= QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS;
	s_playermodel.right.generic.callback	= PlayerModel_MenuEvent;
	s_playermodel.right.generic.id			= ID_NEXTPAGE;
	s_playermodel.right.generic.x			= 264+61;
	s_playermodel.right.generic.y			= 480-48;
	s_playermodel.right.width  				= 64;
	s_playermodel.right.height  		    = 32;
	s_playermodel.right.focuspic			= MODEL_ARROWSR;

	s_playermodel.back.generic.type	    = MTYPE_BITMAP;
	s_playermodel.back.generic.name     = MODEL_BACK0;
	s_playermodel.back.generic.flags    = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS;
	s_playermodel.back.generic.callback = PlayerModel_MenuEvent;
	s_playermodel.back.generic.id	    = ID_BACK;
	s_playermodel.back.generic.x		= 0;
	s_playermodel.back.generic.y		= 480-64;
	s_playermodel.back.width  		    = 128;
	s_playermodel.back.height  		    = 64;
	s_playermodel.back.focuspic         = MODEL_BACK1;

	/* Draw the 3D preview beneath portraits and labels. */
	Menu_AddItem( &s_playermodel.menu, &s_playermodel.player );
	for (i=0; i<MAX_MODELSPERPAGE; i++)
	{
		Menu_AddItem( &s_playermodel.menu,	&s_playermodel.pics[i] );
		Menu_AddItem( &s_playermodel.menu,	&s_playermodel.picbuttons[i] );
	}

	s_playermodel.modelname.style=UI_CENTER|UI_TINYFONT|UI_DROPSHADOW;
	s_playermodel.skinname.style=UI_CENTER|UI_TINYFONT|UI_DROPSHADOW;
	Menu_AddItem(&s_playermodel.menu,&s_playermodel.modelname);
	if(s_playermodelBanning) {
		s_playermodel.characterLock.generic.type=MTYPE_ACTION;
		s_playermodel.characterLock.generic.name=UI_SettingsText("LOCK CHARACTER");
		s_playermodel.characterLock.generic.x=470;
		s_playermodel.characterLock.generic.y=190;
		s_playermodel.characterLock.generic.id=ID_CHARACTER_LOCK;
		s_playermodel.characterLock.generic.flags=QMF_SMALLFONT|QMF_PULSEIFFOCUS|QMF_NODEFAULTINIT;
		s_playermodel.characterLock.generic.left=450;
		s_playermodel.characterLock.generic.right=540;
		s_playermodel.characterLock.generic.top=180;
		s_playermodel.characterLock.generic.bottom=270;
		s_playermodel.characterLock.generic.callback=PlayerModel_MenuEvent;
		s_playermodel.characterLock.generic.ownerdraw=CharacterLock_Draw;
		Menu_AddItem(&s_playermodel.menu,&s_playermodel.characterLock);
	}
	/* Skin selection data remains available internally; hide DEFAULT label. */
	Menu_AddItem( &s_playermodel.menu,	&s_playermodel.arrows );
	Menu_AddItem( &s_playermodel.menu,	&s_playermodel.left );
	Menu_AddItem( &s_playermodel.menu,	&s_playermodel.right );
	Menu_AddItem( &s_playermodel.menu,	&s_playermodel.back );

	// find all available models
//	PlayerModel_BuildList();

	// set initial states
	PlayerModel_SetMenuItems();

	// update user interface
	PlayerModel_UpdateGrid();
	PlayerModel_UpdateModel();
	MR_PlayerLayout();
}

/*
=================
PlayerModel_Cache
=================
*/
void PlayerModel_Cache( void )
{
	int	i;

	for( i = 0; playermodel_artlist[i]; i++ ) {
		trap_R_RegisterShaderNoMip( playermodel_artlist[i] );
	}

	PlayerModel_BuildList();
	/* Portrait bitmaps load on the visible carousel page. Do not decode every
	 * character icon before the selector can appear. Buildscript preloads in
	 * PlayerModel_BuildList remain available for packaging. */
}

static void PlayerModel_Open(void)
{
	s_playermodelBanning=qfalse;
	s_playermodelSelectingBot = qfalse;
	PlayerModel_MenuInit();
	uis.menuamount = 0;
	uis.showFrame = qfalse;
	uis.hideEarth = qtrue;	
	UI_PushMenu( &s_playermodel.menu );

	Menu_SetCursorToItem( &s_playermodel.menu, &s_playermodel.picbuttons[s_playermodel.selectedmodel-s_playermodel.modelpage] );
}

void UI_PlayerModelMenu(void) {
 tournamentPickerPerson=-1;tournamentBotPicked=0;
 PlayerModel_Open();
}

void UI_TournamentFighterPicker(int person) {
 tournamentPickerPerson=person;tournamentBotPicked=0;
 PlayerModel_Open();
}

void UI_TournamentBotPicker(void (*selected)(const char *model)) {
 tournamentPickerPerson=-1;tournamentBotPicked=selected;
 PlayerModel_Open();
}

void UI_PlayerModelBanMenu(void) {
	tournamentPickerPerson=-1;tournamentBotPicked=0;s_playermodelBanning=qtrue;s_playermodelSelectingBot=qfalse;
	PlayerModel_MenuInit();
	uis.menuamount=0;uis.showFrame=qfalse;uis.hideEarth=qtrue;
	UI_PushMenu(&s_playermodel.menu);
	Menu_SetCursorToItem(&s_playermodel.menu,&s_playermodel.picbuttons[s_playermodel.selectedmodel-s_playermodel.modelpage]);
}

void UI_AscendantBotModelMenu( void )
{
	s_playermodelBanning=qfalse;
	tournamentPickerPerson=-1;tournamentBotPicked=0;s_playermodelSelectingBot = qtrue;
	PlayerModel_MenuInit();
	uis.menuamount = 0;
	uis.showFrame = qfalse;
	uis.hideEarth = qtrue;
	UI_PushMenu( &s_playermodel.menu );

	Menu_SetCursorToItem(
		&s_playermodel.menu,
		&s_playermodel.picbuttons[
			s_playermodel.selectedmodel-s_playermodel.modelpage
		]
	);
}

#include "ui_portrait_jobs.inc"
#include "ui_remake_player.inc"
