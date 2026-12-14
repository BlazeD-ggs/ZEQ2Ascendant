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

void SystemSettings_MenuInit( void );

/*
=======================================================================

SYSTEM SETTINGS MENU

=======================================================================
*/

#define SYSTEMSETTINGS_FRAMEL	"interface/art/frame2_l"
#define SYSTEMSETTINGS_FRAMER	"interface/art/frame1_r"
#define SYSTEMSETTINGS_BACK0	"interface/art/back_0"
#define SYSTEMSETTINGS_BACK1	"interface/art/back_1"
#define SYSTEMSETTINGS_ACCEPT0	"interface/art/accept_ascendant_0"
#define SYSTEMSETTINGS_ACCEPT1	"interface/art/accept_ascendant_1"

#define SYSTEM_X_POS		320
#define ID_CONTROLS			100
#define ID_SYSTEM			101
#define ID_GENERAL			102
#define ID_FULLSCREEN		103
#define ID_LIST				104
#define ID_MODE				105
#define ID_RATIO			106
#define ID_EFFECTSVOLUME	107
#define ID_MUSICVOLUME		108
#define ID_QUALITY			109
#define ID_BACK2			110
#define ID_FRAMERATE		111
#define ID_GAME_LANGUAGE 112
#define ID_BOT_LANGUAGE 113
#define ID_VEHICLEVOLUME 114
#define SS_ROWS 25

typedef struct {
	menuframework_s	menu;

	menubitmap_s	framel;
	menubitmap_s	framer;

	menutext_s		controls;
	menutext_s		system;
	menutext_s		general;

	menulist_s		list;
	menulist_s		ratio;
	menulist_s		mode;
	menulist_s		framerate;
	menulist_s gameLanguage;
	menulist_s botLanguage;
	menulist_s		driver;
	menuslider_s	tq;
	menulist_s  	fs;
	menulist_s  	lighting;
	menulist_s  	allow_extensions;
	menulist_s  	texturebits;
	menulist_s  	colordepth;
	menulist_s  	geometry;
	menulist_s  	filter;
	menulist_s		multisample;
	menulist_s		anisotropy;
	menutext_s		driverinfo;

	menuslider_s	sfxvolume;
	menuslider_s	musicvolume;
	menuslider_s	vehiclevolume;
	menulist_s		quality;	
	
	menubitmap_s	apply;
	menutext_s	back;
	menubitmap_s backButton;
} systemsettings_t;

typedef struct
{
	int mode;
	int displayMode;
	int tq;
	int lighting;
	int colordepth;
	int texturebits;
	int geometry;
	int filter;
	int multisample;
	int anisotropy;
	int driver;
	qboolean extensions;
	int framerate;
} InitialVideoOptions_s;

static InitialVideoOptions_s	s_ivo;
static systemsettings_t		s_systemsettings;
static menuaction_s ssCategory[4], ssMods, ssRestore;
static void SS_ModsEvent(void *ptr,int event) {
 if (event==QM_ACTIVATED) trap_Cmd_ExecuteText(EXEC_APPEND,"ascendant_mods\n");
}
static int ssPage;
static qboolean ssMobile;
static menulist_s ssVoice;
static const char *ssVoiceOptions[]={"OFF","Proximity","Team","Private group",NULL};
static void SS_VoiceEvent(void *ptr,int event) {
 if(event==QM_ACTIVATED)trap_Cvar_SetValue("ascVoice",ssVoice.curvalue);
}
static menulist_s ssMobileRows[5];
static const char *ssMobileKeys[]={"r_mobileHeight","cg_mobileAura","cg_particlesQuality","r_dynamiclight","ui_touchCursor"};
static const char *ssMobileLabels[]={"Render height","Aura detail","Particles","Dynamic lights","Touch cursor"};
static const char *SS_TouchCursorLabel(void) {
 char language[16];
 trap_Cvar_VariableStringBuffer("cl_gameLanguage",language,sizeof(language));
 if(!Q_stricmp(language,"es")) return "Cursor t\341ctil";
 if(!Q_stricmp(language,"pt")) return "Cursor de toque";
 return ssMobileLabels[4];
}
static const char *ssHeights[]={"480p","720p","900p","1080p",NULL};
static const int ssRenderHeights[]={480,720,900,1080};
static int SS_HeightIndex(int height) {
 int i;
 for (i=0;i<4;i++) if(ssRenderHeights[i]==height) return i;
 return 2; /* balanced default */
}
static const char *ssDetail[]={"Low","Balanced","High",NULL};
static void SS_MobileEvent(void *ptr,int event) {
 menulist_s *field=(menulist_s*)ptr;
 int i=field->generic.id-520;
 if(event==QM_ACTIVATED && ssMobile && i>=0 && i<5)
  trap_Cvar_SetValue(ssMobileKeys[i],i==0?ssRenderHeights[field->curvalue]:field->curvalue);
}
static menulist_s ssDistanceFog, ssLargeMap, ssRain;
static vmCvar_t ssRainCvar;
static const char *ssRainValues[]={"OFF","ON",NULL};
static void SS_RainEvent(void *ptr,int event) {
 if(event==QM_ACTIVATED)trap_Cvar_SetValue("cg_rainEffects",ssRain.curvalue);
}
static const char *ssMapQualities[]={"Original","Balanced","Performance",NULL};
static void SS_LargeMapEvent(void *ptr,int event) {
 if(event==QM_ACTIVATED)trap_Cvar_SetValue("r_largeMapDetail",ssLargeMap.curvalue);
}
static vmCvar_t ssDistanceFogCvar;
static const char *ssFogValues[] = {"OFF","Standard horizon","Distant horizon","Near horizon",NULL};
static void SS_FogEvent(void *ptr,int event) {
 if (event==QM_ACTIVATED) trap_Cvar_SetValue("cg_distanceFog",ssDistanceFog.curvalue);
}
static const char *ssCategories[]={"DISPLAY","GRAPHICS","AUDIO","LANGUAGE"};
static menucommon_s *SS_Row(int i) {
 menucommon_s *rows[]={&s_systemsettings.mode.generic,&s_systemsettings.ratio.generic,&s_systemsettings.fs.generic,&s_systemsettings.framerate.generic,&s_systemsettings.colordepth.generic,
 &s_systemsettings.tq.generic,&s_systemsettings.texturebits.generic,&s_systemsettings.filter.generic,&s_systemsettings.multisample.generic,&s_systemsettings.anisotropy.generic,
 &s_systemsettings.sfxvolume.generic,&s_systemsettings.musicvolume.generic,&s_systemsettings.vehiclevolume.generic,&s_systemsettings.quality.generic,&s_systemsettings.gameLanguage.generic,&s_systemsettings.botLanguage.generic,&ssDistanceFog.generic,&ssLargeMap.generic,&ssRain.generic,
 &ssMobileRows[0].generic,&ssMobileRows[1].generic,&ssMobileRows[2].generic,&ssMobileRows[3].generic,&ssVoice.generic,&ssMobileRows[4].generic};
 return i>=0&&i<SS_ROWS?rows[i]:NULL;
}
static int SS_RowPage(int i){
 if(i==23)return 2;
 if(i>=19)return ssMobile?(i==22?1:0):-1;
 if(ssMobile && (i==0||i==1||i==2||i==4||i==6||i==8||i==9||i==17))return -1;
 return i>=16?1:i<5?0:i<10?1:i<14?2:3;
}
static void SS_Page(int page) {
 int i,row=0;menucommon_s *item;ssPage=page;
 for(i=0;i<SS_ROWS;i++){item=SS_Row(i);if(SS_RowPage(i)!=page)item->flags|=QMF_HIDDEN|QMF_INACTIVE;
 else {item->flags&=~(QMF_HIDDEN|QMF_INACTIVE);item->left=258;item->right=510;item->top=177+row++*(page==1?28:40);item->bottom=item->top+(page==1?27:36);item->x=item->type==MTYPE_SLIDER?374:258;item->y=item->top;}}
}
static void SS_CategoryEvent(void *ptr,int event){if(event==QM_ACTIVATED)SS_Page(((menucommon_s *)ptr)->id-500);}
static void SS_DrawControl(void *ptr) {
 menucommon_s *item=(menucommon_s *)ptr;float x=item->left,y=item->top,w=item->right-x;const char *label=item->name?item->name:"",*value="";
 qboolean focus=item->parent->cursor==item->menuPosition;vec4_t dim={.37f,.45f,.54f,1};float *ink=(item->flags&(QMF_GRAYED|QMF_INACTIVE))?dim:mrInk;
 MR_Slate(x,y,w,item->bottom-y,focus||(item->id>=500&&item->id<504&&item->id-500==ssPage));
 if(item->id>=500&&item->id<504)label=ssCategories[item->id-500];
 if(item->type==MTYPE_PTEXT)label=((menutext_s *)item)->string;
 if(item==&s_systemsettings.apply.generic)label="APPLY";
 if(item==&s_systemsettings.back.generic)label="BACK";
 if(item==&ssMobileRows[4].generic) label=SS_TouchCursorLabel();
 if(item->type==MTYPE_SPINCONTROL||item->type==MTYPE_SLIDER){
  MR_Text(x+10,y+5,w-20,UI_SettingsText(label),.28f,ink);
  if(item->type==MTYPE_SPINCONTROL){menulist_s *spin=(menulist_s *)item;if(spin->curvalue>=0&&spin->curvalue<spin->numitems)value=spin->itemnames[spin->curvalue];MR_Text(x+24,y+(ssPage==1?16:20),w-48,UI_SettingsText(value),.32f,ink);
   MR_Text(x+10,y+(ssPage==1?16:20),10,"<",.31f,mrCyan);MR_Text(x+w-17,y+(ssPage==1?16:20),10,">",.31f,mrCyan);
  }else {menuslider_s *slider=(menuslider_s *)item;float fraction=(slider->curvalue-slider->minvalue)/(slider->maxvalue-slider->minvalue);float bar=item->x+2*SMALLCHAR_WIDTH+4;float length=(SLIDER_RANGE-1)*SMALLCHAR_WIDTH;
   UI_FillRect(bar,y+(ssPage==1?19:24),length,3,dim);UI_FillRect(bar,y+(ssPage==1?19:24),length*Com_Clamp(0,1,fraction),3,mrCyan);
   UI_FillRect(item->x+2*SMALLCHAR_WIDTH+4+(SLIDER_RANGE-1)*SMALLCHAR_WIDTH*Com_Clamp(0,1,fraction)-2,y+(ssPage==1?16:21),4,9,ink);
   MR_Text(x+12,y+(ssPage==1?16:21),88,va("%d%%",(int)(fraction*100+.5f)),.28f,ink);
  }
 }else MR_Text(x+12,y+9,w-24,UI_SettingsText(label),.32f,ink);
}
static void SS_Leave(void);
static void SS_SaveDraft(void);
static sfxHandle_t SS_Key(int key) {
 menucommon_s *item=Menu_ItemAtCursor(&s_systemsettings.menu);int tab=1,step,i;
 if(key==K_KP_LEFTARROW)key=K_LEFTARROW;if(key==K_KP_RIGHTARROW)key=K_RIGHTARROW;if(key==K_KP_UPARROW)key=K_UPARROW;if(key==K_KP_DOWNARROW)key=K_DOWNARROW;
 if(key==K_ESCAPE||key==K_MOUSE2||key==K_JOY2){SS_Leave();return menu_out_sound;}
 if(key==K_DOWNARROW&&item&&item->type==MTYPE_PTEXT){Menu_SetCursorToItem(&s_systemsettings.menu,&ssCategory[ssPage]);return menu_move_sound;}
 if(key==K_JOY5||key==K_JOY6){tab=key==K_JOY5?0:2;item=tab==0?&s_systemsettings.controls.generic:&s_systemsettings.general.generic;if(item->callback)item->callback(item,QM_ACTIVATED);return menu_move_sound;}
 if(key==K_LEFTARROW||key==K_RIGHTARROW){
  step=key==K_LEFTARROW?-1:1;
  /* The common spin control only fires its callback with an active sound
   * handle. Android must also persist graphics choices with audio disabled. */
  if(ssMobile && item && item->type==MTYPE_SPINCONTROL && (item==&ssDistanceFog.generic || (item->id>=520 && item->id<=524))){
   menulist_s *spin=(menulist_s *)item;
   if(item->flags&QMF_GRAYED || spin->curvalue+step<0 || spin->curvalue+step>=spin->numitems)return menu_buzz_sound;
   spin->curvalue+=step;item->callback(item,QM_ACTIVATED);return menu_move_sound;
  }
  if(item&&(item==&s_systemsettings.controls.generic||item==&s_systemsettings.system.generic||item==&s_systemsettings.general.generic)){
   tab=item==&s_systemsettings.controls.generic?0:item==&s_systemsettings.system.generic?1:2;tab=(tab+step+3)%3;Menu_SetCursorToItem(&s_systemsettings.menu,tab==0?&s_systemsettings.controls:tab==1?&s_systemsettings.system:&s_systemsettings.general);return menu_move_sound;
  }
  if(item&&item->id>=500&&item->id<504){
   if(key==K_RIGHTARROW){for(i=0;i<SS_ROWS;i++)if(SS_RowPage(i)==ssPage&&!(SS_Row(i)->flags&QMF_GRAYED)){Menu_SetCursorToItem(&s_systemsettings.menu,SS_Row(i));break;}}return menu_move_sound;
  }
 }
 if((key==K_ENTER||key==K_MOUSE1)&&item&&item->type==MTYPE_SPINCONTROL){
  menulist_s *spin=(menulist_s *)item;if(item->flags&QMF_GRAYED)return menu_buzz_sound;
  step=key==K_MOUSE1&&UI_PanelCursorX()<item->left+22?-1:1;spin->curvalue=(spin->curvalue+step+spin->numitems)%spin->numitems;if(item->callback)item->callback(item,QM_ACTIVATED);return menu_move_sound;
 }
 if(key==K_MOUSE1&&item&&item->type==MTYPE_SLIDER&&UI_PanelCursorX()<item->x+SMALLCHAR_WIDTH)return 0;
 if(key==K_JOY10){Menu_SetCursorToItem(&s_systemsettings.menu,&s_systemsettings.back.generic);return menu_move_sound;}
 if(MR_Horizontal(&s_systemsettings.menu,key))return menu_move_sound;
 if(key==K_UPARROW||key==K_DOWNARROW){if(MR_Navigate(&s_systemsettings.menu,key))return menu_move_sound;}
 return Menu_DefaultKey(&s_systemsettings.menu,key);
}


static InitialVideoOptions_s s_ivo_templates[] =
{
	{
		6, qtrue, 3, 0, 2, 2, 2, 1, 0, qtrue
	},
	{
		4, qtrue, 2, 0, 2, 2, 1, 1, 0, qtrue	// JDC: this was tq 3
	},
	{
		3, qtrue, 2, 0, 0, 0, 1, 0, 0, qtrue
	},
	{
		2, qtrue, 1, 0, 1, 0, 0, 0, 0, qtrue
	},
	{
		2, qtrue, 1, 1, 1, 0, 0, 0, 0, qtrue
	},
	{
		3, qtrue, 1, 0, 0, 0, 1, 0, 0, qtrue
	}
};

static const char *quality_items[] = {
	"Low", "High", NULL
};
static const char *gameLanguageItems[] = {"English", "Espa\xF1ol", "Portugu\xEAs", NULL};
static const char *botLanguageItems[] = {"Automatic", "English", "Espa\xF1ol", "Portugu\xEAs", NULL};
static const char *gameLanguageCodes[] = {"en","es","pt"};
static const char *botLanguageCodes[] = {"auto","en","es","pt"};

static void SystemSettings_LanguageLabels(void) {
	int lang = s_systemsettings.gameLanguage.curvalue;
	static const char *graphics[3][7] = {
		{"Color Depth:","Frame rate:","Texture Detail:","Texture Quality:","Texture Filter:","Multisample:","Texture Anisotropy:"},
		{"Profundidad de color:","Fotogramas:","Detalle de texturas:","Calidad de texturas:","Filtro de texturas:","Antialiasing:","Filtro anisotr\xF3pico:"},
		{"Profundidade de cor:","Taxa de quadros:","Detalhe de texturas:","Qualidade de texturas:","Filtro de texturas:","Antisserrilhado:","Filtro anisotr\xF3pico:"}
	};
	static const char *sound[3][3] = {
		{"Low","High",NULL}, {"Baja","Alta",NULL}, {"Baixa","Alta",NULL}
	};
	static const char *bits[3][4] = {
		{"Default","16 bit","32 bit",NULL},
		{"Predeterminado","16 bit","32 bit",NULL},
		{"Padr\xE3o","16 bit","32 bit",NULL}
	};
	static const char *filters[3][3] = {
		{"Bilinear","Trilinear",NULL},
		{"Bilineal","Trilineal",NULL},
		{"Bilinear","Trilinear",NULL}
	};
	static const char *display[3][4] = {
		{"Windowed","Fullscreen","Borderless",NULL},
		{"Ventana","Pantalla completa","Borderless",NULL},
		{"Janela","Tela cheia","Borderless",NULL}
	};
	static const char *fps[3][4] = {
		{"30 FPS","60 FPS","Display refresh (VSync)",NULL},
		{"30 FPS","60 FPS","Sincronizado (VSync)",NULL},
		{"30 FPS","60 FPS","Sincronizado (VSync)",NULL}
	};
	static const char *samples[3][6] = {
		{"Off","2x","4x","8x","16x",NULL},
		{"Desactivado","2x","4x","8x","16x",NULL},
		{"Desativado","2x","4x","8x","16x",NULL}
	};
	static const char *bots[3][5] = {
		{"Automatic","English","Espa\xF1ol","Portugu\xEAs",NULL},
		{"Autom\xE1tico","English","Espa\xF1ol","Portugu\xEAs",NULL},
		{"Autom\xE1tico","English","Espa\xF1ol","Portugu\xEAs",NULL}
	};
	static const char *labels[3][8] = {
		{"Game Language:","Initial Bot Language:","Resolution:","Aspect Ratio:","Display Mode:","Effects Volume:","Music Volume:","Sound Quality:"},
		{"Idioma del juego:","Idioma inicial bots:","Resoluci\xF3n:","Relaci\xF3n de aspecto:","Modo de pantalla:","Volumen de efectos:","Volumen de m\xFAsica:","Calidad de sonido:"},
		{"Idioma do jogo:","Idioma inicial bots:","Resolu\xE7\xE3o:","Propor\xE7\xE3o de tela:","Modo de tela:","Volume de efeitos:","Volume de m\xFAsica:","Qualidade do som:"}
	};
	if ( lang < 0 || lang > 2 ) lang = 0;
	s_systemsettings.gameLanguage.generic.name = labels[lang][0];
	s_systemsettings.botLanguage.generic.name = labels[lang][1];
	s_systemsettings.mode.generic.name = labels[lang][2];
	s_systemsettings.ratio.generic.name = labels[lang][3];
	s_systemsettings.fs.generic.name = labels[lang][4];
	s_systemsettings.sfxvolume.generic.name = labels[lang][5];
	s_systemsettings.musicvolume.generic.name = labels[lang][6];
	s_systemsettings.vehiclevolume.generic.name = lang==1 ? "Volumen de veh\xED""culos:" : lang==2 ? "Volume de ve\xED""culos:" : "Vehicle volume:";
	s_systemsettings.quality.generic.name = labels[lang][7];
	s_systemsettings.colordepth.generic.name = graphics[lang][0];
	s_systemsettings.framerate.generic.name = graphics[lang][1];
	s_systemsettings.tq.generic.name = graphics[lang][2];
	s_systemsettings.texturebits.generic.name = graphics[lang][3];
	s_systemsettings.filter.generic.name = graphics[lang][4];
	s_systemsettings.multisample.generic.name = graphics[lang][5];
	s_systemsettings.anisotropy.generic.name = graphics[lang][6];
	s_systemsettings.quality.itemnames = sound[lang];
	s_systemsettings.colordepth.itemnames = bits[lang];
	s_systemsettings.texturebits.itemnames = bits[lang];
	s_systemsettings.filter.itemnames = filters[lang];
	s_systemsettings.fs.itemnames = display[lang];
	s_systemsettings.framerate.itemnames = fps[lang];
	s_systemsettings.multisample.itemnames = samples[lang];
	s_systemsettings.anisotropy.itemnames = samples[lang];
	s_systemsettings.botLanguage.itemnames = bots[lang];
}

static int SystemSettings_LanguageIndex(const char *cvar, const char **codes, int count) {
	char value[16];
	int i;
	trap_Cvar_VariableStringBuffer(cvar,value,sizeof(value));
	for ( i = 0; i < count; i++ ) if ( !Q_stricmp(value,codes[i]) ) return i;
	return 0;
}

static const char *framerate_items[] = {
	"30 FPS", "60 FPS", "Display refresh (VSync)", NULL
};

#define NUM_IVO_TEMPLATES ( sizeof( s_ivo_templates ) / sizeof( s_ivo_templates[0] ) )

static const char *builtinResolutions[ ] =
{
	"320x240",
	"400x300",
	"512x384",
	"640x480",
	"800x600",
	"960x720",
	"1024x768",
	"1152x864",
	"1280x1024",
	"1600x1200",
	"2048x1536",
	"856x480",
	NULL
};

static const char *knownRatios[ ][2] =
{
	{ "1.25:1", "5:4"   },
	{ "1.33:1", "4:3"   },
	{ "1.50:1", "3:2"   },
	{ "1.56:1", "14:9"  },
	{ "1.60:1", "16:10" },
	{ "1.67:1", "5:3"   },
	{ "1.78:1", "16:9"  },
	{ NULL    , NULL    }
};

#define MAX_RESOLUTIONS	32

static const char* ratios[ MAX_RESOLUTIONS ];
static char ratioBuf[ MAX_RESOLUTIONS ][ 8 ];
static int ratioToRes[ MAX_RESOLUTIONS ];
static int resToRatio[ MAX_RESOLUTIONS ];

static char resbuf[ MAX_STRING_CHARS ];
static char currentResolution[24];
static const char* detectedResolutions[ MAX_RESOLUTIONS ];

static const char** resolutions = builtinResolutions;
static qboolean resolutionsDetected = qfalse;

/*
=================
SystemSettings_FindBuiltinResolution
=================
*/
static int SystemSettings_FindBuiltinResolution( int mode )
{
	int i;

	if( !resolutionsDetected )
		return mode;

	if( mode < 0 )
		return -1;

	for( i = 0; builtinResolutions[ i ]; i++ )
	{
		if( !Q_stricmp( builtinResolutions[ i ], detectedResolutions[ mode ] ) )
			return i;
	}

	return -1;
}

/*
=================
SystemSettings_FindDetectedResolution
=================
*/
static int SystemSettings_FindDetectedResolution( int mode )
{
	int i;

	if( !resolutionsDetected )
		return mode;

	if( mode < 0 )
		return -1;

	for( i = 0; detectedResolutions[ i ]; i++ )
	{
		if( !Q_stricmp( builtinResolutions[ mode ], detectedResolutions[ i ] ) )
			return i;
	}

	return -1;
}

/*
=================
SystemSettings_GetAspectRatios
=================
*/
static void SystemSettings_GetAspectRatios( void )
{
	int i, r;
	
	memset(ratioBuf,0,sizeof(ratioBuf));
	// build ratio list from resolutions
	for( r = 0; resolutions[r]; r++ )
	{
		int w, h;
		char *x;
		char str[ sizeof(ratioBuf[0]) ];
		
		// calculate resolution's aspect ratio
		x = strchr( resolutions[r], 'x' ) + 1;
		w = atoi( resolutions[r] );
		h = atoi( x );
		if (w*10 >= h*23 && w*10 <= h*25) Q_strncpyz(str,"21:9",sizeof(str));
		else if (abs(w*9-h*32) <= h/10) Q_strncpyz(str,"32:9",sizeof(str));
		else Com_sprintf( str, sizeof(str), "%.2f:1", (float)w / (float)h );
		
		// add ratio to list if it is new
		// establish res/ratio relationship
		for( i = 0; ratioBuf[i][0]; i++ )
		{
			if( !Q_stricmp( str, ratioBuf[i] ) )
				break;
		}
		if( !ratioBuf[i][0] )
		{
			Q_strncpyz( ratioBuf[i], str, sizeof(ratioBuf[i]) );
			ratioToRes[i] = r;
		}
		resToRatio[r] = i;
	}
	
	// prepare itemlist pointer array
	// rename common ratios ("1.33:1" -> "4:3")
	for( r = 0; ratioBuf[r][0]; r++ )
	{
		for( i = 0; knownRatios[i][0]; i++ )
		{
			if( !Q_stricmp( ratioBuf[r], knownRatios[i][0] ) )
			{
				Q_strncpyz( ratioBuf[r], knownRatios[i][1], sizeof(ratioBuf[r]) );
				break;
			}
		}
		ratios[r] = ratioBuf[r];
	}
	ratios[r] = NULL;
}

/*
=================
SystemSettings_GetInitialVideo
=================
*/
static void SystemSettings_GetInitialVideo( void )
{
	s_ivo.colordepth  = s_systemsettings.colordepth.curvalue;
	s_ivo.driver      = s_systemsettings.driver.curvalue;
	s_ivo.mode        = s_systemsettings.mode.curvalue;
	s_ivo.framerate   = s_systemsettings.framerate.curvalue;
	s_ivo.displayMode = s_systemsettings.fs.curvalue;
	s_ivo.extensions  = s_systemsettings.allow_extensions.curvalue;
	s_ivo.tq          = s_systemsettings.tq.curvalue;
	s_ivo.lighting    = s_systemsettings.lighting.curvalue;
	s_ivo.geometry    = s_systemsettings.geometry.curvalue;
	s_ivo.filter      = s_systemsettings.filter.curvalue;
	s_ivo.texturebits = s_systemsettings.texturebits.curvalue;
	s_ivo.multisample  = s_systemsettings.multisample.curvalue;
	s_ivo.anisotropy  = s_systemsettings.anisotropy.curvalue;
}

/*
=================
SystemSettings_GetResolutions
=================
*/
static void SystemSettings_GetResolutions( void )
{
	char *token,*next,*separator;
	int count=0,i;
	Q_strncpyz(resbuf,UI_Cvar_VariableString("r_availableModes"),sizeof(resbuf));
	for (token=resbuf; token && *token && count<MAX_RESOLUTIONS-2; token=next) {
		next=strchr(token,' ');
		if (next) *next++='\0';
		separator=strchr(token,'x');
		if (separator && atoi(token)>0 && atoi(separator+1)>0)
			detectedResolutions[count++]=token;
	}
	if (!count) {
		for (i=0; builtinResolutions[i]; i++) detectedResolutions[count++]=builtinResolutions[i];
	}
	/* The current custom/windowed mode may be absent from the monitor mode list. */
	Com_sprintf(currentResolution,sizeof(currentResolution),"%dx%d",uis.glconfig.vidWidth,uis.glconfig.vidHeight);
	for (i=0; i<count && Q_stricmp(currentResolution,detectedResolutions[i]); i++) {}
	if (i==count) detectedResolutions[count++]=currentResolution;
	detectedResolutions[count]=NULL;
	resolutions=detectedResolutions;
	resolutionsDetected=qtrue;
}

/*
=================
SystemSettings_CheckConfig
=================
*/
static void SystemSettings_CheckConfig( void )
{
	int i;

	for ( i = 0; i < NUM_IVO_TEMPLATES-1; i++ )
	{
		if ( s_ivo_templates[i].colordepth != s_systemsettings.colordepth.curvalue )
			continue;
		if ( s_ivo_templates[i].driver != s_systemsettings.driver.curvalue )
			continue;
		if ( SystemSettings_FindDetectedResolution(s_ivo_templates[i].mode) != s_systemsettings.mode.curvalue )
			continue;
		if ( s_ivo_templates[i].displayMode != s_systemsettings.fs.curvalue )
			continue;
		if ( s_ivo_templates[i].tq != s_systemsettings.tq.curvalue )
			continue;
		if ( s_ivo_templates[i].lighting != s_systemsettings.lighting.curvalue )
			continue;
		if ( s_ivo_templates[i].geometry != s_systemsettings.geometry.curvalue )
			continue;
		if ( s_ivo_templates[i].filter != s_systemsettings.filter.curvalue )
			continue;
		if ( s_ivo_templates[i].multisample != s_systemsettings.multisample.curvalue )
			continue;
		if ( s_ivo_templates[i].anisotropy != s_systemsettings.anisotropy.curvalue )
			continue;
//		if ( s_ivo_templates[i].texturebits != s_systemsettings.texturebits.curvalue )
//			continue;
		s_systemsettings.list.curvalue = i;
		return;
	}

	// return 'Custom' ivo template
	s_systemsettings.list.curvalue = NUM_IVO_TEMPLATES - 1;
}

/*
=================
SystemSettings_UpdateMenuItems
=================
*/
static void SystemSettings_UpdateMenuItems( void )
{
	if ( s_systemsettings.driver.curvalue == 1 )
	{
		s_systemsettings.fs.curvalue = 1;
		s_systemsettings.fs.generic.flags |= QMF_GRAYED;
		s_systemsettings.colordepth.curvalue = 1;
	}
	else
	{
		s_systemsettings.fs.generic.flags &= ~QMF_GRAYED;
	}

	if ( s_systemsettings.fs.curvalue != 1 || s_systemsettings.driver.curvalue == 1 )
	{
		s_systemsettings.colordepth.curvalue = 0;
		s_systemsettings.colordepth.generic.flags |= QMF_GRAYED;
	}
	else
	{
		s_systemsettings.colordepth.generic.flags &= ~QMF_GRAYED;
	}

	if ( s_systemsettings.allow_extensions.curvalue == 0 )
	{
		if ( s_systemsettings.texturebits.curvalue == 0 )
		{
			s_systemsettings.texturebits.curvalue = 1;
		}
	}

	s_systemsettings.apply.generic.flags |= QMF_HIDDEN|QMF_INACTIVE;

	if ( s_ivo.mode != s_systemsettings.mode.curvalue )
	{
		s_systemsettings.apply.generic.flags &= ~(QMF_HIDDEN|QMF_INACTIVE);
	}
	if ( s_ivo.framerate != s_systemsettings.framerate.curvalue )
	{
		s_systemsettings.apply.generic.flags &= ~(QMF_HIDDEN|QMF_INACTIVE);
	}
	if ( s_ivo.displayMode != s_systemsettings.fs.curvalue )
	{
		s_systemsettings.apply.generic.flags &= ~(QMF_HIDDEN|QMF_INACTIVE);
	}
	if ( s_ivo.extensions != s_systemsettings.allow_extensions.curvalue )
	{
		s_systemsettings.apply.generic.flags &= ~(QMF_HIDDEN|QMF_INACTIVE);
	}
	if ( s_ivo.tq != s_systemsettings.tq.curvalue )
	{
		s_systemsettings.apply.generic.flags &= ~(QMF_HIDDEN|QMF_INACTIVE);
	}
	if ( s_ivo.lighting != s_systemsettings.lighting.curvalue )
	{
		s_systemsettings.apply.generic.flags &= ~(QMF_HIDDEN|QMF_INACTIVE);
	}
	if ( s_ivo.colordepth != s_systemsettings.colordepth.curvalue )
	{
		s_systemsettings.apply.generic.flags &= ~(QMF_HIDDEN|QMF_INACTIVE);
	}
	if ( s_ivo.driver != s_systemsettings.driver.curvalue )
	{
		s_systemsettings.apply.generic.flags &= ~(QMF_HIDDEN|QMF_INACTIVE);
	}
	if ( s_ivo.texturebits != s_systemsettings.texturebits.curvalue )
	{
		s_systemsettings.apply.generic.flags &= ~(QMF_HIDDEN|QMF_INACTIVE);
	}
	if ( s_ivo.geometry != s_systemsettings.geometry.curvalue )
	{
		s_systemsettings.apply.generic.flags &= ~(QMF_HIDDEN|QMF_INACTIVE);
	}
	if ( s_ivo.filter != s_systemsettings.filter.curvalue )
	{
		s_systemsettings.apply.generic.flags &= ~(QMF_HIDDEN|QMF_INACTIVE);
	}
	if ( s_ivo.multisample != s_systemsettings.multisample.curvalue )
	{
		s_systemsettings.apply.generic.flags &= ~(QMF_HIDDEN|QMF_INACTIVE);
	}
	if ( s_ivo.anisotropy != s_systemsettings.anisotropy.curvalue )
	{
		s_systemsettings.apply.generic.flags &= ~(QMF_HIDDEN|QMF_INACTIVE);
	}

	SystemSettings_CheckConfig();
}

/*
=================
SystemSettings_ApplyChanges
=================
*/
static void SystemSettings_ApplyChanges( void *unused, int notification )
{
 qboolean deep;
	if (notification != QM_ACTIVATED)
		return;

 SystemSettings_UpdateMenuItems();
 if(s_systemsettings.apply.generic.flags&QMF_INACTIVE)return;
 deep=s_ivo.extensions!=s_systemsettings.allow_extensions.curvalue||s_ivo.lighting!=s_systemsettings.lighting.curvalue||s_ivo.geometry!=s_systemsettings.geometry.curvalue||s_ivo.multisample!=s_systemsettings.multisample.curvalue||s_ivo.texturebits!=s_systemsettings.texturebits.curvalue||s_ivo.driver!=s_systemsettings.driver.curvalue||s_ivo.colordepth!=s_systemsettings.colordepth.curvalue;

 if(trap_Cvar_VariableValue("cl_liveGraphics"))trap_Cvar_Set("cl_videoApplyPending","1");

 if(s_ivo.texturebits!=s_systemsettings.texturebits.curvalue){
	switch ( s_systemsettings.texturebits.curvalue  )
	{
	case 0:
		trap_Cvar_SetValue( "r_texturebits", 0 );
		break;
	case 1:
		trap_Cvar_SetValue( "r_texturebits", 16 );
		break;
	case 2:
		trap_Cvar_SetValue( "r_texturebits", 32 );
		break;
	}
 }
 if(s_ivo.tq!=s_systemsettings.tq.curvalue)
	trap_Cvar_SetValue( "r_picmip", 3 - s_systemsettings.tq.curvalue );
 if(s_ivo.extensions!=s_systemsettings.allow_extensions.curvalue)
	trap_Cvar_SetValue( "r_allowExtensions", s_systemsettings.allow_extensions.curvalue );

 if(s_ivo.mode!=s_systemsettings.mode.curvalue){
	if( resolutionsDetected )
	{
		// search for builtin mode that matches the detected mode
		int mode;
		if ( s_systemsettings.mode.curvalue == -1
			|| s_systemsettings.mode.curvalue >= sizeof(detectedResolutions)/sizeof(detectedResolutions[0]) )
			s_systemsettings.mode.curvalue = 0;

		mode = SystemSettings_FindBuiltinResolution( s_systemsettings.mode.curvalue );
		if( mode == -1 )
		{
			char w[ 16 ], h[ 16 ];
			Q_strncpyz( w, detectedResolutions[ s_systemsettings.mode.curvalue ], sizeof( w ) );
			*strchr( w, 'x' ) = 0;
			Q_strncpyz( h,
					strchr( detectedResolutions[ s_systemsettings.mode.curvalue ], 'x' ) + 1, sizeof( h ) );
			trap_Cvar_Set( "r_customwidth", w );
			trap_Cvar_Set( "r_customheight", h );
			trap_Cvar_Set( "r_customPixelAspect", "1" );
		}

		trap_Cvar_SetValue( "r_mode", mode );
	}
	else
		trap_Cvar_SetValue( "r_mode", s_systemsettings.mode.curvalue );

 }
 if(s_ivo.displayMode!=s_systemsettings.fs.curvalue){
	switch ( s_systemsettings.fs.curvalue )
	{
	case 1:
		/* Exclusive fullscreen. */
		trap_Cvar_SetValue( "r_fullscreen", 1 );
		trap_Cvar_SetValue( "r_noborder", 0 );
		break;

	case 2:
		/* Desktop-sized window without borders: recommended for OBS. */
		trap_Cvar_SetValue( "r_fullscreen", 0 );
		trap_Cvar_SetValue( "r_noborder", 1 );
		break;

	default:
		/* Normal decorated window. */
		trap_Cvar_SetValue( "r_fullscreen", 0 );
		trap_Cvar_SetValue( "r_noborder", 0 );
		break;
	}
 }
 if(s_ivo.colordepth!=s_systemsettings.colordepth.curvalue){
	trap_Cvar_SetValue( "r_colorbits", 0 );
	trap_Cvar_SetValue( "r_depthbits", 0 );
	trap_Cvar_SetValue( "r_stencilbits", 0 );
 }
 if(s_ivo.framerate!=s_systemsettings.framerate.curvalue){
	if ( s_systemsettings.framerate.curvalue == 0 ) {
		trap_Cvar_Set( "com_maxfps", "30" );
		trap_Cvar_Set( "r_swapInterval", "0" );
	} else if ( s_systemsettings.framerate.curvalue == 1 ) {
		trap_Cvar_Set( "com_maxfps", "60" );
		trap_Cvar_Set( "r_swapInterval", "0" );
	} else {
		trap_Cvar_Set( "com_maxfps", "0" );
		trap_Cvar_Set( "r_swapInterval", "1" );
	}
 }
 if(s_ivo.lighting!=s_systemsettings.lighting.curvalue)
	trap_Cvar_SetValue( "r_vertexLight", s_systemsettings.lighting.curvalue );

 if(s_ivo.geometry!=s_systemsettings.geometry.curvalue){
	if ( s_systemsettings.geometry.curvalue == 2 )
	{
		trap_Cvar_SetValue( "r_lodBias", 0 );
		trap_Cvar_SetValue( "r_subdivisions", 4 );
	}
	else if ( s_systemsettings.geometry.curvalue == 1 )
	{
		trap_Cvar_SetValue( "r_lodBias", 1 );
		trap_Cvar_SetValue( "r_subdivisions", 12 );
	}
	else
	{
		trap_Cvar_SetValue( "r_lodBias", 1 );
		trap_Cvar_SetValue( "r_subdivisions", 20 );
	}

 }
 if(s_ivo.multisample!=s_systemsettings.multisample.curvalue){
	if ( s_systemsettings.multisample.curvalue == 4 )
	{
		trap_Cvar_Set( "r_ext_multisample", "4" );
	}
	else if ( s_systemsettings.multisample.curvalue == 3 )
	{
		trap_Cvar_Set( "r_ext_multisample", "3" );
	}
	else if ( s_systemsettings.multisample.curvalue == 2 )
	{
		trap_Cvar_Set( "r_ext_multisample", "2" );
	}
	else if ( s_systemsettings.multisample.curvalue == 1 )
	{
		trap_Cvar_Set( "r_ext_multisample", "1" );
	}
	else
	{
		trap_Cvar_Set( "r_ext_multisample", "0" );
	}

 }
 if(s_ivo.anisotropy!=s_systemsettings.anisotropy.curvalue){
	if ( s_systemsettings.anisotropy.curvalue == 4 )
	{
		trap_Cvar_Set( "r_ext_texture_filter_anisotropic", "16" );
		trap_Cvar_Set( "r_ext_max_anisotropy", "16" );
	}
	else if ( s_systemsettings.anisotropy.curvalue == 3 )
	{
		trap_Cvar_Set( "r_ext_texture_filter_anisotropic", "8" );
		trap_Cvar_Set( "r_ext_max_anisotropy", "8" );
	}
	else if ( s_systemsettings.anisotropy.curvalue == 2 )
	{
		trap_Cvar_Set( "r_ext_texture_filter_anisotropic", "4" );
		trap_Cvar_Set( "r_ext_max_anisotropy", "4" );
	}
	else if ( s_systemsettings.anisotropy.curvalue == 1 )
	{
		trap_Cvar_Set( "r_ext_texture_filter_anisotropic", "2" );
		trap_Cvar_Set( "r_ext_max_anisotropy", "2" );
	}
	else
	{
		trap_Cvar_Set( "r_ext_texture_filter_anisotropic", "0" );
		trap_Cvar_Set( "r_ext_max_anisotropy", "0" );
	}

 }
 if(s_ivo.filter!=s_systemsettings.filter.curvalue){
	if ( s_systemsettings.filter.curvalue )
	{
		trap_Cvar_Set( "r_textureMode", "GL_LINEAR_MIPMAP_LINEAR" );
	}
	else
	{
		trap_Cvar_Set( "r_textureMode", "GL_LINEAR_MIPMAP_NEAREST" );
	}

 }
	SystemSettings_GetInitialVideo();
 if(ssMobile)return;
 trap_Cmd_ExecuteText(EXEC_APPEND,!deep&&trap_Cvar_VariableValue("cl_liveGraphics")?"vid_apply\n":"vid_restart\n");
}

/*
=================
SystemSettings_Event
=================
*/
static void SS_RestoreDefaults(qboolean confirmed) {
 int mode;
 qboolean restartAudio;
 if(!confirmed) return;
 switch(ssPage) {
 case 0:
  if(ssMobile){
   for(mode=0;mode<3;mode++){ssMobileRows[mode].curvalue=mode==0?SS_HeightIndex(900):1;SS_MobileEvent(&ssMobileRows[mode],QM_ACTIVATED);}
   ssMobileRows[4].curvalue=0;SS_MobileEvent(&ssMobileRows[4],QM_ACTIVATED);
   s_systemsettings.framerate.curvalue=1;break;
  }
  mode=SystemSettings_FindDetectedResolution(6);
  if(mode<0) mode=s_ivo.mode;
  s_systemsettings.mode.curvalue=mode;
  s_systemsettings.ratio.curvalue=resToRatio[mode];
  s_systemsettings.fs.curvalue=2;
  s_systemsettings.framerate.curvalue=2;
  s_systemsettings.colordepth.curvalue=0;
  break;
 case 1:
  if(ssMobile){
   ssMobileRows[3].curvalue=1;SS_MobileEvent(&ssMobileRows[3],QM_ACTIVATED);
   ssDistanceFog.curvalue=2;SS_FogEvent(&ssDistanceFog,QM_ACTIVATED);
   s_systemsettings.tq.curvalue=3;s_systemsettings.filter.curvalue=1;
   ssRain.curvalue=1;SS_RainEvent(&ssRain,QM_ACTIVATED);break;
  }
  s_systemsettings.tq.curvalue=3;
  s_systemsettings.texturebits.curvalue=2;
  s_systemsettings.filter.curvalue=1;
  s_systemsettings.multisample.curvalue=0;
  s_systemsettings.anisotropy.curvalue=0;
  ssDistanceFog.curvalue=2;
  SS_FogEvent(&ssDistanceFog,QM_ACTIVATED);
  ssRain.curvalue=1;
  SS_RainEvent(&ssRain,QM_ACTIVATED);
  ssLargeMap.curvalue=1;
  SS_LargeMapEvent(&ssLargeMap,QM_ACTIVATED);
  break;
 case 2:
  ssVoice.curvalue=0;SS_VoiceEvent(&ssVoice,QM_ACTIVATED);
  restartAudio=trap_Cvar_VariableValue("s_compression")!=0 || trap_Cvar_VariableValue("s_khz")!=22;
  trap_Cvar_Set("s_volume","1");
  trap_Cvar_Set("s_musicvolume","0.6");
  trap_Cvar_Set("cg_music","0.6");
  trap_Cvar_Set("s_khz","22");
  trap_Cvar_Set("s_compression","0");
  s_systemsettings.sfxvolume.curvalue=10;
  s_systemsettings.musicvolume.curvalue=6;
  trap_Cvar_Set("s_vehicleVolume","0.8");
  s_systemsettings.vehiclevolume.curvalue=8;
  s_systemsettings.quality.curvalue=1;
  if(restartAudio) trap_Cmd_ExecuteText(EXEC_APPEND,"snd_restart\n");
  break;
 case 3:
  trap_Cvar_Set("cl_gameLanguage","en");
  trap_Cvar_Set("cl_botLanguage","auto");
  s_systemsettings.gameLanguage.curvalue=0;
  s_systemsettings.botLanguage.curvalue=0;
  SystemSettings_LanguageLabels();
  break;
 }
 SystemSettings_UpdateMenuItems();
}

static void SS_RestoreEvent(void *ptr,int event) {
 if(event==QM_ACTIVATED) UI_ConfirmSettingsDefaults("Restore this section?",SS_RestoreDefaults);
}

static void SS_SaveDraft(void){SystemSettings_ApplyChanges(NULL,QM_ACTIVATED);}
static void SS_Leave(void){SS_SaveDraft();UI_PopMenu();}

static void SystemSettings_Event( void* ptr, int event ) {
	InitialVideoOptions_s *ivo;

	if( event != QM_ACTIVATED ) {
	 	return;
	}

	switch( ((menucommon_s*)ptr)->id ) {
	case ID_GAME_LANGUAGE:
		trap_Cvar_Set("cl_gameLanguage",gameLanguageCodes[s_systemsettings.gameLanguage.curvalue]);
		SystemSettings_LanguageLabels();
		return;
	case ID_BOT_LANGUAGE:
		trap_Cvar_Set("cl_botLanguage",botLanguageCodes[s_systemsettings.botLanguage.curvalue]);
		return;
	case ID_RATIO:
		s_systemsettings.mode.curvalue =
			ratioToRes[ s_systemsettings.ratio.curvalue ];
		// fall through to apply mode constraints

	case ID_MODE:
		// clamp 3dfx video modes
		if ( s_systemsettings.driver.curvalue == 1 )
		{
			if ( s_systemsettings.mode.curvalue < 2 )
				s_systemsettings.mode.curvalue = 2;
			else if ( s_systemsettings.mode.curvalue > 6 )
				s_systemsettings.mode.curvalue = 6;
		}
		s_systemsettings.ratio.curvalue =
			resToRatio[ s_systemsettings.mode.curvalue ];
		break;

	case ID_LIST:
		ivo = &s_ivo_templates[s_systemsettings.list.curvalue];

		s_systemsettings.mode.curvalue        = SystemSettings_FindDetectedResolution(ivo->mode);
		s_systemsettings.ratio.curvalue =
			resToRatio[ s_systemsettings.mode.curvalue ];
		s_systemsettings.tq.curvalue          = ivo->tq;
		s_systemsettings.lighting.curvalue    = ivo->lighting;
		s_systemsettings.colordepth.curvalue  = ivo->colordepth;
		s_systemsettings.texturebits.curvalue = ivo->texturebits;
		s_systemsettings.geometry.curvalue    = ivo->geometry;
		s_systemsettings.filter.curvalue      = ivo->filter;
		s_systemsettings.multisample.curvalue  = ivo->multisample;
		s_systemsettings.anisotropy.curvalue  = ivo->anisotropy;
		s_systemsettings.fs.curvalue          = ivo->displayMode;
		break;

	case ID_EFFECTSVOLUME:
		trap_Cvar_SetValue( "s_volume", s_systemsettings.sfxvolume.curvalue / 10 );
		break;

	case ID_VEHICLEVOLUME:
		trap_Cvar_SetValue("s_vehicleVolume", s_systemsettings.vehiclevolume.curvalue / 10);
		break;

	case ID_MUSICVOLUME:
		trap_Cvar_SetValue( "cg_music", s_systemsettings.musicvolume.curvalue / 10 );
		trap_Cvar_SetValue( "s_musicvolume", s_systemsettings.musicvolume.curvalue / 10 );
		break;

	case ID_QUALITY:
		if( s_systemsettings.quality.curvalue ) {
			trap_Cvar_SetValue( "s_khz", 22 );
			trap_Cvar_SetValue( "s_compression", 0 );
		}
		else {
			trap_Cvar_SetValue( "s_khz", 11 );
			trap_Cvar_SetValue( "s_compression", 1 );
		}
		UI_ForceMenuOff();
		trap_Cmd_ExecuteText( EXEC_APPEND, "snd_restart\n" );
		break;

	case ID_CONTROLS:
        SS_SaveDraft();
		UI_ReplaceSettingsTab(UI_ControlsMenu);
		break;
		
	case ID_SYSTEM:
		break;
		
	case ID_GENERAL:
        SS_SaveDraft();
		UI_ReplaceSettingsTab(UI_PreferencesMenu);
		break;

	case ID_BACK2:
		SS_Leave();
		break;
	}
}


/*
================
SystemSettings_TQEvent
================
*/
static void SystemSettings_TQEvent( void *ptr, int event ) {
	if( event != QM_ACTIVATED ) {
	 	return;
	}
	s_systemsettings.tq.curvalue = (int)(s_systemsettings.tq.curvalue + 0.5);
}


/*
================
SystemSettings_MenuDraw
================
*/
void SystemSettings_MenuDraw (void)
{
 int i;const char *subtitle[]={"Screen and frame rate","Texture and image quality","Effects and music","Game and bot language"};
 SystemSettings_LanguageLabels();SystemSettings_UpdateMenuItems();
 MR_SettingsFrame(ssCategories[ssPage]);
 MR_Text(258,168,250,UI_SettingsText(ssMobile && ssPage<2?"Android - restart for render size and textures":subtitle[ssPage]),.22f,mrCyan);
 for(i=0;i<3;i++){menucommon_s *tab=i==0?&s_systemsettings.controls.generic:i==1?&s_systemsettings.system.generic:&s_systemsettings.general.generic;
  if(i==1)UI_FillRect(tab->left,tab->bottom-2,tab->right-tab->left,2,mrGold);}
 Menu_Draw(&s_systemsettings.menu);
}

/*
=================
SystemSettings_SetMenuItems
=================
*/
static void SystemSettings_SetMenuItems( void )
{
	s_systemsettings.mode.curvalue =
		SystemSettings_FindDetectedResolution( trap_Cvar_VariableValue( "r_mode" ) );

	if ( s_systemsettings.mode.curvalue < 0 )
	{
		if( resolutionsDetected )
		{
			int i;
			const char *buf=currentResolution;

			for(i = 0; detectedResolutions[i]; ++i)
			{
				if(!Q_stricmp(buf, detectedResolutions[i]))
				{
					s_systemsettings.mode.curvalue = i;
					break;
				}
			}
			if ( s_systemsettings.mode.curvalue < 0 )
				s_systemsettings.mode.curvalue = 0;
		}
		else
		{
			s_systemsettings.mode.curvalue = 3;
		}
	}
	s_systemsettings.ratio.curvalue =
		resToRatio[ s_systemsettings.mode.curvalue ];
	if ( trap_Cvar_VariableValue( "r_swapInterval" ) != 0 )
		s_systemsettings.framerate.curvalue = 2;
	else if ( trap_Cvar_VariableValue( "com_maxfps" ) <= 30 )
		s_systemsettings.framerate.curvalue = 0;
	else
		s_systemsettings.framerate.curvalue = 1;
	if ( trap_Cvar_VariableValue( "r_fullscreen" ) != 0 )
		s_systemsettings.fs.curvalue = 1;
	else if ( trap_Cvar_VariableValue( "r_noborder" ) != 0 )
		s_systemsettings.fs.curvalue = 2;
	else
		s_systemsettings.fs.curvalue = 0;
	s_systemsettings.allow_extensions.curvalue = trap_Cvar_VariableValue("r_allowExtensions");
	s_systemsettings.tq.curvalue = 3-trap_Cvar_VariableValue( "r_picmip");
	if ( s_systemsettings.tq.curvalue < 0 )
	{
		s_systemsettings.tq.curvalue = 0;
	}
	else if ( s_systemsettings.tq.curvalue > 3 )
	{
		s_systemsettings.tq.curvalue = 3;
	}

	s_systemsettings.lighting.curvalue = trap_Cvar_VariableValue( "r_vertexLight" ) != 0;
	switch ( ( int ) trap_Cvar_VariableValue( "r_texturebits" ) )
	{
	default:
	case 0:
		s_systemsettings.texturebits.curvalue = 0;
		break;
	case 16:
		s_systemsettings.texturebits.curvalue = 1;
		break;
	case 32:
		s_systemsettings.texturebits.curvalue = 2;
		break;
	}

	if ( !Q_stricmp( UI_Cvar_VariableString( "r_textureMode" ), "GL_LINEAR_MIPMAP_NEAREST" ) )
	{
		s_systemsettings.filter.curvalue = 0;
	}
	else
	{
		s_systemsettings.filter.curvalue = 1;
	}

	switch ( ( int ) trap_Cvar_VariableValue( "r_ext_multisample" ) )
	{
	default:
	case 0:
		s_systemsettings.multisample.curvalue = 0;
		break;
	case 1:
		s_systemsettings.multisample.curvalue = 1;
		break;
	case 2:
		s_systemsettings.multisample.curvalue = 2;
		break;
	case 3:
		s_systemsettings.multisample.curvalue = 3;
		break;
	case 4:
		s_systemsettings.multisample.curvalue = 4;
		break;
	}

	switch ( ( int ) trap_Cvar_VariableValue( "r_ext_max_anisotropy" ) )
	{
	default:
	case 0:
		s_systemsettings.anisotropy.curvalue = 0;
		break;
	case 2:
		s_systemsettings.anisotropy.curvalue = 1;
		break;
	case 4:
		s_systemsettings.anisotropy.curvalue = 2;
		break;
	case 8:
		s_systemsettings.anisotropy.curvalue = 3;
		break;
	case 16:
		s_systemsettings.anisotropy.curvalue = 4;
		break;
	}

	if ( trap_Cvar_VariableValue( "r_lodBias" ) > 0 )
	{
		if ( trap_Cvar_VariableValue( "r_subdivisions" ) >= 20 )
		{
			s_systemsettings.geometry.curvalue = 0;
		}
		else
		{
			s_systemsettings.geometry.curvalue = 1;
		}
	}
	else
	{
		s_systemsettings.geometry.curvalue = 2;
	}

	switch ( ( int ) trap_Cvar_VariableValue( "r_colorbits" ) )
	{
	default:
	case 0:
		s_systemsettings.colordepth.curvalue = 0;
		break;
	case 16:
		s_systemsettings.colordepth.curvalue = 1;
		break;
	case 32:
		s_systemsettings.colordepth.curvalue = 2;
		break;
	}

	if ( s_systemsettings.fs.curvalue == 0 )
	{
		s_systemsettings.colordepth.curvalue = 0;
	}
	if ( s_systemsettings.driver.curvalue == 1 )
	{
		s_systemsettings.colordepth.curvalue = 1;
	}
}

/*
================
SystemSettings_MenuInit
================
*/
void SystemSettings_MenuInit( void )
{
	static const char *s_driver_names[] =
	{
		"Default",
		"Voodoo",
		NULL
	};

	static const char *tq_names[] =
	{
		"Default",
		"16 bit",
		"32 bit",
		NULL
	};

	static const char *s_graphics_options_names[] =
	{
		"Very High Quality",
		"High Quality",
		"Normal",
		"Fast",
		"Fastest",
		"Custom",
		NULL
	};

	static const char *lighting_names[] =
	{
		"Lightmap",
		"Vertex",
		NULL
	};

	static const char *colordepth_names[] =
	{
		"Default",
		"16 bit",
		"32 bit",
		NULL
	};

	static const char *filter_names[] =
	{
		"Bilinear",
		"Trilinear",
		NULL
	};

	static const char *multisample_names[] =
	{
		"Off",
		"2x",
		"4x",
		"8x",
		"16x",
		NULL
	};

	static const char *anisotropic_names[] =
	{
		"Off",
		"2x",
		"4x",
		"8x",
		"16x",
		NULL
	};

	static const char *vertexshader_names[] =
	{
		"Disabled",
		"Enabled",
		NULL
	};
	static const char *quality_names[] =
	{
		"Low",
		"Medium",
		"High",
		NULL
	};
	static const char *enabled_names[] =
	{
		"Off",
		"On",
		NULL
	};
	static const char *display_mode_names[] =
	{
		"Windowed",
		"Fullscreen",
		"Borderless",
		NULL
	};

	int x = 28;
	int	y = 119;
	int	offset = 38;
	int	style = UI_LEFT | UI_DROPSHADOW | UI_TINYFONT;

	// zero set all our globals
	memset( &s_systemsettings, 0 ,sizeof(systemsettings_t) );

	SystemSettings_GetResolutions();
	SystemSettings_GetAspectRatios();
	
	SystemSettings_Cache();

	s_systemsettings.menu.wrapAround = qtrue;
	s_systemsettings.menu.fullscreen = !UI_HasLiveBackdrop();
	s_systemsettings.menu.draw       = SystemSettings_MenuDraw;

	s_systemsettings.controls.generic.type			= MTYPE_PTEXT;
	s_systemsettings.controls.generic.flags			= QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS;
	s_systemsettings.controls.generic.id			= ID_CONTROLS;
	s_systemsettings.controls.generic.callback		= SystemSettings_Event;
	s_systemsettings.controls.generic.x				= x;
	s_systemsettings.controls.generic.y				= y;
	s_systemsettings.controls.string				= "CONTROLS";
	s_systemsettings.controls.style					= style;
	s_systemsettings.controls.color					= color_white;
	y+=offset;	
	s_systemsettings.system.generic.type		= MTYPE_PTEXT;
	s_systemsettings.system.generic.flags		= QMF_LEFT_JUSTIFY;
	s_systemsettings.system.generic.id			= ID_SYSTEM;
	s_systemsettings.system.generic.callback	= SystemSettings_Event;
	s_systemsettings.system.generic.x			= x;
	s_systemsettings.system.generic.y			= y;
	s_systemsettings.system.string				= "SYSTEM";
	s_systemsettings.system.style				= style;
	s_systemsettings.system.color				= color_white;
	y+=offset;	
	s_systemsettings.general.generic.type		= MTYPE_PTEXT;
	s_systemsettings.general.generic.flags		= QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS;
	s_systemsettings.general.generic.id			= ID_GENERAL;
	s_systemsettings.general.generic.callback	= SystemSettings_Event;
	s_systemsettings.general.generic.x			= x;
	s_systemsettings.general.generic.y			= y;
	s_systemsettings.general.string				= "GENERAL";
	s_systemsettings.general.style				= style;
	s_systemsettings.general.color				= color_white;
	y+=offset;
	s_systemsettings.back.generic.type		= MTYPE_PTEXT;
	s_systemsettings.back.generic.flags		= QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS;
	s_systemsettings.back.generic.id		= ID_BACK2;
	s_systemsettings.back.generic.callback	= SystemSettings_Event;
	s_systemsettings.back.generic.x			= x;
	s_systemsettings.back.generic.y			= y;
	s_systemsettings.back.string			= "BACK";
	s_systemsettings.back.style				= style;
	s_systemsettings.back.color				= color_white;
	y+=offset;	

	s_systemsettings.framel.generic.type  	= MTYPE_BITMAP;
	s_systemsettings.framel.generic.name  	= SYSTEMSETTINGS_FRAMEL;
	s_systemsettings.framel.generic.flags 	= QMF_INACTIVE;
	s_systemsettings.framel.generic.x		= 0;
	s_systemsettings.framel.generic.y		= 78;
	s_systemsettings.framel.width			= 256;
	s_systemsettings.framel.height			= 329;

	s_systemsettings.framer.generic.type	= MTYPE_BITMAP;
	s_systemsettings.framer.generic.name	= SYSTEMSETTINGS_FRAMER;
	s_systemsettings.framer.generic.flags	= QMF_INACTIVE;
	s_systemsettings.framer.generic.x		= 376;
	s_systemsettings.framer.generic.y		= 76;
	s_systemsettings.framer.width			= 256;
	s_systemsettings.framer.height			= 334;

	// references/modifies "r_mode"
	y = 240 - 6 * (BIGCHAR_HEIGHT + 2);
	s_systemsettings.mode.generic.type     = MTYPE_SPINCONTROL;
	s_systemsettings.mode.generic.name     = "Resolution:";
	s_systemsettings.mode.generic.flags    = QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_systemsettings.mode.generic.x        = SYSTEM_X_POS;
	s_systemsettings.mode.generic.y        = y;
	s_systemsettings.mode.itemnames        = resolutions;
	s_systemsettings.mode.generic.callback = SystemSettings_Event;
	s_systemsettings.mode.generic.id       = ID_MODE;
	y += BIGCHAR_HEIGHT+2;	
	
	s_systemsettings.ratio.generic.type     = MTYPE_SPINCONTROL;
	s_systemsettings.ratio.generic.name     = "Aspect Ratio:";
	s_systemsettings.ratio.generic.flags    = QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_systemsettings.ratio.generic.x        = SYSTEM_X_POS;
	s_systemsettings.ratio.generic.y        = y;
	s_systemsettings.ratio.itemnames        = ratios;
	s_systemsettings.ratio.generic.callback = SystemSettings_Event;
	s_systemsettings.ratio.generic.id       = ID_RATIO;
	y += BIGCHAR_HEIGHT+2;

	// references "r_colorbits"
	s_systemsettings.colordepth.generic.type     = MTYPE_SPINCONTROL;
	s_systemsettings.colordepth.generic.name     = "Color Depth:";
	s_systemsettings.colordepth.generic.flags    = QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_systemsettings.colordepth.generic.x        = SYSTEM_X_POS;
	s_systemsettings.colordepth.generic.y        = y;
	s_systemsettings.colordepth.itemnames        = colordepth_names;
	y += BIGCHAR_HEIGHT+2;

	// references/modifies "r_fullscreen"
	s_systemsettings.fs.generic.type     = MTYPE_SPINCONTROL;
	s_systemsettings.fs.generic.name	  = "Display Mode:";
	s_systemsettings.fs.generic.flags	  = QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_systemsettings.fs.generic.x	      = SYSTEM_X_POS;
	s_systemsettings.fs.generic.y	      = y;
	s_systemsettings.fs.itemnames	      = display_mode_names;
	y += BIGCHAR_HEIGHT+2;

	s_systemsettings.framerate.generic.type = MTYPE_SPINCONTROL;
	s_systemsettings.framerate.generic.name = "Frame rate:";
	s_systemsettings.framerate.generic.flags = QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_systemsettings.framerate.generic.x = SYSTEM_X_POS;
	s_systemsettings.framerate.generic.y = y;
	s_systemsettings.framerate.generic.id = ID_FRAMERATE;
	s_systemsettings.framerate.generic.callback = SystemSettings_Event;
	s_systemsettings.framerate.itemnames = framerate_items;
	y += BIGCHAR_HEIGHT+2;

	// references/modifies "r_picmip"
	s_systemsettings.tq.generic.type	= MTYPE_SLIDER;
	s_systemsettings.tq.generic.name	= "Texture Detail:";
	s_systemsettings.tq.generic.flags	= QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_systemsettings.tq.generic.x		= SYSTEM_X_POS;
	s_systemsettings.tq.generic.y		= y;
	s_systemsettings.tq.minvalue       = 0;
	s_systemsettings.tq.maxvalue       = 3;
	s_systemsettings.tq.generic.callback = SystemSettings_TQEvent;
	y += BIGCHAR_HEIGHT+2;

	// references/modifies "r_textureBits"
	s_systemsettings.texturebits.generic.type  = MTYPE_SPINCONTROL;
	s_systemsettings.texturebits.generic.name	= "Texture Quality:";
	s_systemsettings.texturebits.generic.flags	= QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_systemsettings.texturebits.generic.x	    = SYSTEM_X_POS;
	s_systemsettings.texturebits.generic.y	    = y;
	s_systemsettings.texturebits.itemnames     = tq_names;
	y += BIGCHAR_HEIGHT+2;

	// references/modifies "r_textureMode"
	s_systemsettings.filter.generic.type   = MTYPE_SPINCONTROL;
	s_systemsettings.filter.generic.name	= "Texture Filter:";
	s_systemsettings.filter.generic.flags	= QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_systemsettings.filter.generic.x	    = SYSTEM_X_POS;
	s_systemsettings.filter.generic.y	    = y;
	s_systemsettings.filter.itemnames      = filter_names;
	y += BIGCHAR_HEIGHT+2;

	// references/modifies "r_ext_multisample"
	s_systemsettings.multisample.generic.type   = MTYPE_SPINCONTROL;
	s_systemsettings.multisample.generic.name	= "Multisample:";
	s_systemsettings.multisample.generic.flags	= QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_systemsettings.multisample.generic.x	    = SYSTEM_X_POS;
	s_systemsettings.multisample.generic.y	    = y;
	s_systemsettings.multisample.itemnames      = multisample_names;
	y += BIGCHAR_HEIGHT+2;

	// references/modifies "r_textureAnisotropy"
	s_systemsettings.anisotropy.generic.type   = MTYPE_SPINCONTROL;
	s_systemsettings.anisotropy.generic.name	= "Texture Anisotropy:";
	s_systemsettings.anisotropy.generic.flags	= QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_systemsettings.anisotropy.generic.x	    = SYSTEM_X_POS;
	s_systemsettings.anisotropy.generic.y	    = y;
	s_systemsettings.anisotropy.itemnames      = anisotropic_names;
	y += BIGCHAR_HEIGHT+15;


	s_systemsettings.sfxvolume.generic.type		= MTYPE_SLIDER;
	s_systemsettings.sfxvolume.generic.name		= "Effects Volume:";
	s_systemsettings.sfxvolume.generic.flags	= QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_systemsettings.sfxvolume.generic.callback	= SystemSettings_Event;
	s_systemsettings.sfxvolume.generic.id		= ID_EFFECTSVOLUME;
	s_systemsettings.sfxvolume.generic.x		= SYSTEM_X_POS;
	s_systemsettings.sfxvolume.generic.y		= y;
	s_systemsettings.sfxvolume.minvalue			= 0;
	s_systemsettings.sfxvolume.maxvalue			= 10;
	y += BIGCHAR_HEIGHT+5;

	s_systemsettings.musicvolume.generic.type		= MTYPE_SLIDER;
	s_systemsettings.musicvolume.generic.name		= "Music Volume:";
	s_systemsettings.musicvolume.generic.flags		= QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_systemsettings.musicvolume.generic.callback	= SystemSettings_Event;
	s_systemsettings.musicvolume.generic.id			= ID_MUSICVOLUME;
	s_systemsettings.musicvolume.generic.x			= SYSTEM_X_POS;
	s_systemsettings.musicvolume.generic.y			= y;
	s_systemsettings.musicvolume.minvalue			= 0;
	s_systemsettings.musicvolume.maxvalue			= 10;
	y += BIGCHAR_HEIGHT+2;

	s_systemsettings.vehiclevolume = s_systemsettings.sfxvolume;
	s_systemsettings.vehiclevolume.generic.name = "Vehicle volume";
	s_systemsettings.vehiclevolume.generic.id = ID_VEHICLEVOLUME;
	s_systemsettings.vehiclevolume.generic.y = y;
	y += BIGCHAR_HEIGHT+2;

	s_systemsettings.quality.generic.type		= MTYPE_SPINCONTROL;
	s_systemsettings.quality.generic.name		= "Sound Quality:";
	s_systemsettings.quality.generic.flags		= QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_systemsettings.quality.generic.callback	= SystemSettings_Event;
	s_systemsettings.quality.generic.id			= ID_QUALITY;
	s_systemsettings.quality.generic.x			= SYSTEM_X_POS;
	s_systemsettings.quality.generic.y			= y;
	s_systemsettings.quality.itemnames			= quality_items;	
	y += BIGCHAR_HEIGHT+2;
	s_systemsettings.gameLanguage.generic.type = MTYPE_SPINCONTROL;
	s_systemsettings.gameLanguage.generic.flags = QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_systemsettings.gameLanguage.generic.x = SYSTEM_X_POS;
	s_systemsettings.gameLanguage.generic.y = y;
	s_systemsettings.gameLanguage.generic.id = ID_GAME_LANGUAGE;
	s_systemsettings.gameLanguage.generic.callback = SystemSettings_Event;
	s_systemsettings.gameLanguage.itemnames = gameLanguageItems;
	s_systemsettings.gameLanguage.curvalue = SystemSettings_LanguageIndex("cl_gameLanguage",gameLanguageCodes,3);
	y += BIGCHAR_HEIGHT+2;
	s_systemsettings.botLanguage.generic.type = MTYPE_SPINCONTROL;
	s_systemsettings.botLanguage.generic.flags = QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_systemsettings.botLanguage.generic.x = SYSTEM_X_POS;
	s_systemsettings.botLanguage.generic.y = y;
	s_systemsettings.botLanguage.generic.id = ID_BOT_LANGUAGE;
	s_systemsettings.botLanguage.generic.callback = SystemSettings_Event;
	s_systemsettings.botLanguage.itemnames = botLanguageItems;
	s_systemsettings.botLanguage.curvalue = SystemSettings_LanguageIndex("cl_botLanguage",botLanguageCodes,4);
	SystemSettings_LanguageLabels();

	s_systemsettings.apply.generic.type     = MTYPE_BITMAP;
	s_systemsettings.apply.generic.name     = SYSTEMSETTINGS_ACCEPT0;
	s_systemsettings.apply.generic.flags    = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_HIDDEN|QMF_INACTIVE;
	s_systemsettings.apply.generic.callback = SystemSettings_ApplyChanges;
	s_systemsettings.apply.generic.x        = 12;
	s_systemsettings.apply.generic.y        = s_systemsettings.back.generic.y + 24;
	s_systemsettings.apply.width			= 128;
	s_systemsettings.apply.height  		 	= 64;
	s_systemsettings.apply.focuspic         = SYSTEMSETTINGS_ACCEPT1;

	Menu_AddItem( &s_systemsettings.menu, ( void * ) &s_systemsettings.framel );
	Menu_AddItem( &s_systemsettings.menu, ( void * ) &s_systemsettings.framer );
	
	Menu_AddItem( &s_systemsettings.menu, ( void * ) &s_systemsettings.controls );
	Menu_AddItem( &s_systemsettings.menu, ( void * ) &s_systemsettings.system );
	Menu_AddItem( &s_systemsettings.menu, ( void * ) &s_systemsettings.general );

	Menu_AddItem( &s_systemsettings.menu, ( void * ) &s_systemsettings.mode );
	Menu_AddItem( &s_systemsettings.menu, ( void * ) &s_systemsettings.ratio );
	Menu_AddItem( &s_systemsettings.menu, ( void * ) &s_systemsettings.colordepth );
	Menu_AddItem( &s_systemsettings.menu, ( void * ) &s_systemsettings.fs );
	Menu_AddItem( &s_systemsettings.menu, ( void * ) &s_systemsettings.framerate );
	Menu_AddItem( &s_systemsettings.menu, ( void * ) &s_systemsettings.tq );
	Menu_AddItem( &s_systemsettings.menu, ( void * ) &s_systemsettings.texturebits );
	Menu_AddItem( &s_systemsettings.menu, ( void * ) &s_systemsettings.filter );
	Menu_AddItem( &s_systemsettings.menu, ( void * ) &s_systemsettings.multisample );
	Menu_AddItem( &s_systemsettings.menu, ( void * ) &s_systemsettings.anisotropy );
	
	Menu_AddItem( &s_systemsettings.menu, ( void * ) &s_systemsettings.sfxvolume );
	Menu_AddItem( &s_systemsettings.menu, ( void * ) &s_systemsettings.musicvolume );
	Menu_AddItem( &s_systemsettings.menu, ( void * ) &s_systemsettings.vehiclevolume );
	Menu_AddItem( &s_systemsettings.menu, ( void * ) &s_systemsettings.quality );
	Menu_AddItem(&s_systemsettings.menu,&s_systemsettings.gameLanguage);
	Menu_AddItem(&s_systemsettings.menu,&s_systemsettings.botLanguage);
	
	s_systemsettings.sfxvolume.curvalue = trap_Cvar_VariableValue( "s_volume" ) * 10;
	s_systemsettings.vehiclevolume.curvalue = Com_Clamp(0,1,trap_Cvar_VariableValue("s_vehicleVolume")) * 10;
	s_systemsettings.musicvolume.curvalue = trap_Cvar_VariableValue( "s_musicvolume" ) * 10;
	s_systemsettings.quality.curvalue = !trap_Cvar_VariableValue( "s_compression" );

	Menu_AddItem( &s_systemsettings.menu, ( void * ) &s_systemsettings.back );
	/* Video draft commits when leaving the menu. */

	SystemSettings_SetMenuItems();
	SystemSettings_GetInitialVideo();

	if ( uis.glconfig.driverType == GLDRV_ICD &&
		 uis.glconfig.hardwareType == GLHW_3DFX_2D3D )
	{
		s_systemsettings.driver.generic.flags |= QMF_HIDDEN|QMF_INACTIVE;
	}
}


/*
=================
SystemSettings_Cache
=================
*/
void SystemSettings_Cache( void ) {
	trap_R_RegisterShaderNoMip( SYSTEMSETTINGS_FRAMEL );
	trap_R_RegisterShaderNoMip( SYSTEMSETTINGS_FRAMER );
	trap_R_RegisterShaderNoMip( SYSTEMSETTINGS_BACK0 );
	trap_R_RegisterShaderNoMip( SYSTEMSETTINGS_BACK1 );
	trap_R_RegisterShaderNoMip( SYSTEMSETTINGS_ACCEPT0 );
	trap_R_RegisterShaderNoMip( SYSTEMSETTINGS_ACCEPT1 );
}


/*
=================
UI_SystemSettingsMenu
=================
*/
void UI_SystemSettingsMenu( void ) {
 int i;menucommon_s *tab;menutext_s *text;
 uis.menuamount=0;uis.hideEarth=qtrue;uis.showFrame=qfalse;
 ssMobile=trap_Cvar_VariableValue("com_ascMobile")!=0;
 SystemSettings_MenuInit();s_systemsettings.menu.horizontalSettings=qfalse;s_systemsettings.menu.key=SS_Key;
 s_systemsettings.framel.generic.flags|=QMF_HIDDEN;s_systemsettings.framer.generic.flags|=QMF_HIDDEN;
 for(i=0;i<3;i++){
  text=i==0?&s_systemsettings.controls:i==1?&s_systemsettings.system:&s_systemsettings.general;tab=&text->generic;
  tab->left=142+i*122;tab->right=tab->left+118;tab->top=119;tab->bottom=145;tab->x=tab->left;tab->y=tab->top;tab->ownerdraw=SS_DrawControl;
 }
 memset(&ssDistanceFog,0,sizeof(ssDistanceFog));
 trap_Cvar_Register(&ssDistanceFogCvar,"cg_distanceFog","2",CVAR_ARCHIVE);
 ssDistanceFog.generic.type=MTYPE_SPINCONTROL;
 ssDistanceFog.generic.name="DISTANCE FOG";
 ssDistanceFog.generic.callback=SS_FogEvent;
 ssDistanceFog.itemnames=ssFogValues;
 ssDistanceFog.curvalue=Com_Clamp(0,3,ssDistanceFogCvar.integer);
 Menu_AddItem(&s_systemsettings.menu,&ssDistanceFog);
 memset(&ssLargeMap,0,sizeof(ssLargeMap));
 ssLargeMap.generic.type=MTYPE_SPINCONTROL;
 ssLargeMap.generic.name="Scene detail";
 ssLargeMap.generic.callback=SS_LargeMapEvent;
 ssLargeMap.itemnames=ssMapQualities;
 ssLargeMap.curvalue=Com_Clamp(0,2,trap_Cvar_VariableValue("r_largeMapDetail"));
 Menu_AddItem(&s_systemsettings.menu,&ssLargeMap);
 memset(&ssRain,0,sizeof(ssRain));
 trap_Cvar_Register(&ssRainCvar,"cg_rainEffects","1",CVAR_ARCHIVE);
 ssRain.generic.type=MTYPE_SPINCONTROL;
 ssRain.generic.name="Rain effects";
 ssRain.generic.callback=SS_RainEvent;
 ssRain.itemnames=ssRainValues;
 ssRain.curvalue=ssRainCvar.integer!=0;
 Menu_AddItem(&s_systemsettings.menu,&ssRain);
 memset(&ssVoice,0,sizeof(ssVoice));
 ssVoice.generic.type=MTYPE_SPINCONTROL;
 ssVoice.generic.name=ssMobile?"Voice chat - MIC / V":"Voice chat - Hold V";
 ssVoice.generic.callback=SS_VoiceEvent;
 ssVoice.itemnames=ssVoiceOptions;
 ssVoice.curvalue=Com_Clamp(0,3,trap_Cvar_VariableValue("ascVoice"));
 Menu_AddItem(&s_systemsettings.menu,&ssVoice);
 memset(ssMobileRows,0,sizeof(ssMobileRows));
 if(ssMobile)for(i=0;i<5;i++){
  menulist_s *field=&ssMobileRows[i];int value=trap_Cvar_VariableValue(ssMobileKeys[i]);
  field->generic.type=MTYPE_SPINCONTROL;
  field->generic.name=ssMobileLabels[i];
  field->generic.id=520+i;
  field->generic.callback=SS_MobileEvent;
  field->itemnames=i==0?ssHeights:i>=3?ssRainValues:ssDetail;
  field->curvalue=i==0?SS_HeightIndex(value):Com_Clamp(0,i>=3?1:2,value);
  Menu_AddItem(&s_systemsettings.menu,field);
 }
 for(i=0;i<SS_ROWS;i++)SS_Row(i)->ownerdraw=SS_DrawControl;
 for(i=0;i<4;i++){memset(&ssCategory[i],0,sizeof(ssCategory[i]));MR_Button(&ssCategory[i].generic,146,164+i*43,94,34,ssCategories[i]);ssCategory[i].generic.id=500+i;ssCategory[i].generic.callback=SS_CategoryEvent;ssCategory[i].generic.ownerdraw=SS_DrawControl;Menu_AddItem(&s_systemsettings.menu,&ssCategory[i]);}
 memset(&ssMods,0,sizeof(ssMods));
 MR_Button(&ssMods.generic,146,336,94,34,"MODS");
 ssMods.generic.callback=SS_ModsEvent;
 ssMods.generic.ownerdraw=SS_DrawControl;
 if (trap_Cvar_VariableValue("ui_ascendantMods")) Menu_AddItem(&s_systemsettings.menu,&ssMods);
 tab=&s_systemsettings.back.generic;MR_Button(tab,142,405,112,25,"BACK");tab->id=ID_BACK2;tab->callback=SystemSettings_Event;tab->ownerdraw=SS_DrawControl;
 memset(&ssRestore,0,sizeof(ssRestore));
 MR_Button(&ssRestore.generic,386,405,124,25,"DEFAULTS");
 ssRestore.generic.name="DEFAULTS";
 ssRestore.generic.callback=SS_RestoreEvent;
 ssRestore.generic.ownerdraw=SS_DrawControl;
 Menu_AddItem(&s_systemsettings.menu,&ssRestore);
 SS_Page(0);SystemSettings_UpdateMenuItems();UI_PushMenu(&s_systemsettings.menu);Menu_SetCursorToItem(&s_systemsettings.menu,&ssCategory[0]);
}
