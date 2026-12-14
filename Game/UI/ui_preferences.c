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

GAME OPTIONS MENU
=======================================================================*/
#include "ui_local.h"
#include "ui_remake.h"
#define ART_FRAMEL				"interface/art/frame2_l"
#define ART_FRAMER				"interface/art/frame1_r"
#define ART_BACK0				"interface/art/back_0"
#define ART_BACK1				"interface/art/back_1"
#define ART_ACCEPT0				"interface/art/accept_ascendant_0"
#define ART_ACCEPT1				"interface/art/accept_ascendant_1"
#define PREFERENCES_X_POS		320
#define ID_CONTROLS				100
#define ID_SYSTEM				101
#define ID_GENERAL				102
#define ID_CROSSHAIR			127
#define	ID_BEAMDETAIL			130
#define ID_CROSSHAIRSIZE		131
#define ID_PARTICLESOPTIMISE	132
#define ID_PARTICLESQUALITY		133
#define ID_FLIGHT				134
#define ID_BLOOMQUALITY			135
#define ID_BLOOMINTENSITY		136
#define ID_BLOOMDARKEN			137
#define ID_BLOOMALPHA			138
#define ID_OUTLINES				139
#define ID_CROSSHAIRNAMES		140
#define ID_BACK2				141
#define ID_ALLYARROW 142
#define ID_ALLYNAMES 143
#define ID_MAPCOORDINATES 144
#define	NUM_CROSSHAIRS			10
typedef struct{
	menuframework_s		menu;
	menubitmap_s		framel;
	menubitmap_s		framer;
	menutext_s			controls;
	menutext_s			system;
	menutext_s			general;	
	menulist_s			crosshair;
	menulist_s			crosshairSize;
	menulist_s			beamdetail;
	menulist_s			particlesOptimise;
	menulist_s			particlesQuality;	
	menulist_s			bloomQuality;
	menuslider_s		bloomIntensity;
	menulist_s			bloomDarken;
	menuslider_s		bloomAlpha;
	menuradiobutton_s	outlines;
	menuradiobutton_s	flight;
	menuradiobutton_s	crosshairNames;
	menubitmap_s		apply;
	menutext_s			back;
	menubitmap_s backButton;
	menuradiobutton_s allyArrow,allyNames,mapCoordinates;
	qhandle_t			crosshairShader[NUM_CROSSHAIRS];
} preferences_t;
static int	initialBloomQuality;
static preferences_t s_preferences;
/* Read the archived selection when opening General; never translate cvars. */
static const char *Preferences_Label(const char *en, const char *es, const char *pt) {
	char language[16];
	trap_Cvar_VariableStringBuffer("cl_gameLanguage",language,sizeof(language));
	if (!Q_stricmp(language,"es")) return es;
	if (!Q_stricmp(language,"pt")) return pt;
	return en;
}
static const char *particlesQuality_names[] = {"Off","Sprites","Models",0};
static const char *particlesOptimise_names[] = {"Remove After Awhile","Remove On Stop",	0};
static const char *beamdetail_names[] = {"Very Low","Low","Medium","High","Very High", 0};
static const char *crosshairSize_names[] = {"Tiny!","Very Small","Small","Normal","Large","Extra Large!","Extra Extra Large?!",0};
static const char *bloomQuality_names[] = {"Off","Low","Medium","High","Very High", 0};
static const char *bloomIntensity_names[] = {"Low","Medium","High", 0};
static const char *bloomDarken_names[] = {"Low","Medium","High", 0};
static const char *bloomAlpha_names[] = {"Low","Medium","High", 0};
static void Preferences_LocalizeOptions(void) {
	int i;
	static const char *detail[3][5] = {
		{"Very Low","Low","Medium","High","Very High"},
		{"Muy bajo","Bajo","Medio","Alto","Muy alto"},
		{"Muito baixo","Baixo","M\xE9" "dio","Alto","Muito alto"}
	};
	static const char *size[3][7] = {
		{"Tiny!","Very Small","Small","Normal","Large","Extra Large!","Extra Extra Large?!"},
		{"M\xEDnimo","Muy peque\xF1o","Peque\xF1o","Normal","Grande","Muy grande","Enorme"},
		{"M\xEDnimo","Muito pequeno","Pequeno","Normal","Grande","Muito grande","Enorme"}
	};
	static const char *particles[3][3] = {
		{"Off","Sprites","Models"},
		{"Desactivadas","Sprites","Modelos"},
		{"Desativadas","Sprites","Modelos"}
	};
	static const char *physics[3][2] = {
		{"Remove After Awhile","Remove On Stop"},
		{"Eliminar tras un tiempo","Eliminar al detenerse"},
		{"Remover ap\xF3s um tempo","Remover ao parar"}
	};
	for (i=0;i<5;i++) {
		beamdetail_names[i]=Preferences_Label(detail[0][i],detail[1][i],detail[2][i]);
		bloomQuality_names[i]=i ? Preferences_Label(detail[0][i],detail[1][i],detail[2][i])
			: Preferences_Label("Off","Desactivado","Desativado");
	}
	for (i=0;i<7;i++) crosshairSize_names[i]=Preferences_Label(size[0][i],size[1][i],size[2][i]);
	for (i=0;i<3;i++) {
		particlesQuality_names[i]=Preferences_Label(particles[0][i],particles[1][i],particles[2][i]);
		bloomDarken_names[i]=Preferences_Label(detail[0][i+1],detail[1][i+1],detail[2][i+1]);
		bloomIntensity_names[i]=bloomDarken_names[i];
		bloomAlpha_names[i]=bloomDarken_names[i];
	}
	for (i=0;i<2;i++) particlesOptimise_names[i]=Preferences_Label(physics[0][i],physics[1][i],physics[2][i]);
}
static void Preferences_SetMenuItems( void ) {
	s_preferences.mapCoordinates.curvalue=trap_Cvar_VariableValue("cg_mapCoordinates")!=0;
	s_preferences.allyArrow.curvalue=trap_Cvar_VariableValue("cg_allyArrow")!=0;
	s_preferences.allyNames.curvalue=trap_Cvar_VariableValue("cg_allyNames")!=0;
	s_preferences.crosshair.curvalue		= (int)trap_Cvar_VariableValue( "cg_drawCrosshair" ) % NUM_CROSSHAIRS;
	s_preferences.crosshairSize.curvalue	= Com_Clamp( 0, 6, trap_Cvar_VariableValue( "cg_crosshairSize" ) );
	s_preferences.beamdetail.curvalue		= Com_Clamp( 0, 4, trap_Cvar_VariableValue( "r_beamDetail" ) );
	s_preferences.particlesQuality.curvalue	= Com_Clamp( 0, 2, trap_Cvar_VariableValue( "cg_particlesQuality" ) );
	s_preferences.particlesOptimise.curvalue= Com_Clamp( 0, 1, trap_Cvar_VariableValue( "cg_particlesStop" ) );
	s_preferences.outlines.curvalue			= trap_Cvar_VariableValue( "r_outlines" ) != 0;
	s_preferences.flight.curvalue			= trap_Cvar_VariableValue( "cg_advancedFlight" ) != 0;
	s_preferences.crosshairNames.curvalue	= trap_Cvar_VariableValue( "cg_drawCrosshairNames" ) != 0;
	// Bloom Quality
	switch ( ( int ) trap_Cvar_VariableValue( "r_bloom_sample_size" ) )
	{
	default:
	case 0:
		s_preferences.bloomQuality.curvalue = 0;
		break;
	case 64:
		s_preferences.bloomQuality.curvalue = 1;
		break;
	case 128:
		s_preferences.bloomQuality.curvalue = 2;
		break;
	case 256:
		s_preferences.bloomQuality.curvalue = 3;
		break;
	case 512:
		s_preferences.bloomQuality.curvalue = 4;
		break;
	}
	// Bloom Intensity
	s_preferences.bloomIntensity.curvalue = trap_Cvar_VariableValue( "r_bloom_intensity" );
	// Bloom Darken
	switch ( ( int ) trap_Cvar_VariableValue( "r_bloom_darken" ) )
	{
	default:
	case 16:
		s_preferences.bloomDarken.curvalue = 0;
		break;
	case 32:
		s_preferences.bloomDarken.curvalue = 1;
		break;
	case 64:
		s_preferences.bloomDarken.curvalue = 2;
		break;
	}
	// Bloom Alpha
	s_preferences.bloomAlpha.curvalue = trap_Cvar_VariableValue( "r_bloom_alpha" );
}
static void Preferences_Event( void* ptr, int notification ) {
	if(notification != QM_ACTIVATED){
		return;
	}
	switch(((menucommon_s*)ptr)->id){
	case ID_CROSSHAIR:
		s_preferences.crosshair.curvalue++;
		if( s_preferences.crosshair.curvalue == NUM_CROSSHAIRS ) {
			s_preferences.crosshair.curvalue = 0;
		}
		trap_Cvar_SetValue( "cg_drawCrosshair", s_preferences.crosshair.curvalue );
		break;
	case ID_CROSSHAIRSIZE:
		trap_Cvar_SetValue( "cg_crosshairSize", s_preferences.crosshairSize.curvalue);
		break;
	case ID_CROSSHAIRNAMES:
		trap_Cvar_SetValue( "cg_drawCrosshairNames", s_preferences.crosshairNames.curvalue);
		break;
	case ID_BEAMDETAIL:
		trap_Cvar_SetValue( "r_beamDetail", s_preferences.beamdetail.curvalue );
		break;
	case ID_ALLYARROW:
		trap_Cvar_SetValue("cg_allyArrow",s_preferences.allyArrow.curvalue);break;
	case ID_MAPCOORDINATES:
		trap_Cvar_SetValue("cg_mapCoordinates",s_preferences.mapCoordinates.curvalue);break;
	case ID_ALLYNAMES:
		trap_Cvar_SetValue("cg_allyNames",s_preferences.allyNames.curvalue);break;
	case ID_PARTICLESQUALITY:
		trap_Cvar_SetValue( "cg_particlesQuality", s_preferences.particlesQuality.curvalue );
		break;
	case ID_PARTICLESOPTIMISE:
		trap_Cvar_SetValue( "cg_particlesStop", s_preferences.particlesOptimise.curvalue );
		break;
	case ID_OUTLINES:
		trap_Cvar_SetValue( "r_outlines", s_preferences.outlines.curvalue );
		break;
	case ID_FLIGHT:
		trap_Cvar_SetValue( "cg_advancedFlight", s_preferences.flight.curvalue );
		break;		
	case ID_BLOOMQUALITY:
		switch ( s_preferences.bloomQuality.curvalue  )
		{
		case 0:
			trap_Cvar_SetValue( "r_bloom_sample_size", 0 );
			trap_Cvar_SetValue( "r_bloom", 0 );
			break;
		case 1:
			trap_Cvar_SetValue( "r_bloom_sample_size", 64 );
			trap_Cvar_SetValue( "r_bloom", 1 );
			break;
		case 2:
			trap_Cvar_SetValue( "r_bloom_sample_size", 128 );
			trap_Cvar_SetValue( "r_bloom", 1 );
			break;
		case 3:
			trap_Cvar_SetValue( "r_bloom_sample_size", 256 );
			trap_Cvar_SetValue( "r_bloom", 1 );
			break;
		case 4:
			trap_Cvar_SetValue( "r_bloom_sample_size", 512 );
			trap_Cvar_SetValue( "r_bloom", 1 );
			break;
		}
		break;
	case ID_BLOOMINTENSITY:
		trap_Cvar_SetValue( "r_bloom_intensity", s_preferences.bloomIntensity.curvalue);
		break;
	case ID_BLOOMDARKEN:
		switch ( s_preferences.bloomDarken.curvalue  )
		{
		case 0:
			trap_Cvar_SetValue( "r_bloom_darken", 16 );
			break;
		case 1:
			trap_Cvar_SetValue( "r_bloom_darken", 32 );
			break;
		case 2:
			trap_Cvar_SetValue( "r_bloom_darken", 64 );
			break;
		}
		break;
	case ID_BLOOMALPHA:
		trap_Cvar_SetValue( "r_bloom_alpha", s_preferences.bloomAlpha.curvalue);
		break;
	case ID_CONTROLS:
		UI_ReplaceSettingsTab(UI_ControlsMenu);
		break;		
	case ID_SYSTEM:
		UI_ReplaceSettingsTab(UI_SystemSettingsMenu);
		break;
	case ID_GENERAL:
		break;		
	case ID_BACK2:
		UI_PopMenu();
		break;
	}
}
/*=================
Crosshair_Draw
=================*/
static void Crosshair_Draw(void *ptr);
/*
=================
Bloom_ApplyChanges
=================
*/
static void Bloom_ApplyChanges( void *unused, int notification )
{
	if (notification != QM_ACTIVATED)
		return;

	trap_Cmd_ExecuteText( EXEC_APPEND, "vid_restart\n" );
}
/*
================
Preferences_MenuDraw
================
*/
static menuaction_s prefTabs[3],prefCategories[3],prefRestore;
static int prefPage;
static const char *prefLabels[]={"HUD","Effects","Bloom"};

static void Preferences_RestoreDefaults(qboolean confirmed) {
 if(!confirmed) return;
 switch(prefPage) {
 case 0:
  trap_Cvar_Set("cg_drawCrosshair","5");
  trap_Cvar_Set("cg_crosshairSize","3");
  trap_Cvar_Set("cg_drawCrosshairNames","1");
  trap_Cvar_Set("cg_allyArrow","1");
  trap_Cvar_Set("cg_allyNames","0");
  trap_Cvar_Set("cg_mapCoordinates","0");
  break;
 case 1:
  trap_Cvar_Set("r_beamDetail","3");
  trap_Cvar_Set("cg_particlesQuality","1");
  trap_Cvar_Set("cg_particlesStop","0");
  trap_Cvar_Set("r_outlines","1");
  break;
 case 2:
  trap_Cvar_Set("r_bloom","1");
  trap_Cvar_Set("r_bloom_sample_size","128");
  trap_Cvar_Set("r_bloom_darken","32");
  trap_Cvar_Set("r_bloom_intensity","0.4");
  trap_Cvar_Set("r_bloom_alpha","0.625");
  break;
 }
 Preferences_SetMenuItems();
}

static void Preferences_RestoreEvent(void *ptr,int event) {
 if(event==QM_ACTIVATED) UI_ConfirmSettingsDefaults("Restore this section?",Preferences_RestoreDefaults);
}

static void Preferences_Page(int page) {
	menucommon_s *rows[]={
		&s_preferences.crosshair.generic,&s_preferences.crosshairSize.generic,
		&s_preferences.crosshairNames.generic,&s_preferences.allyArrow.generic,&s_preferences.allyNames.generic,&s_preferences.mapCoordinates.generic,
		&s_preferences.beamdetail.generic,&s_preferences.particlesQuality.generic,
		&s_preferences.particlesOptimise.generic,&s_preferences.outlines.generic,
		&s_preferences.bloomQuality.generic,&s_preferences.bloomDarken.generic,
		&s_preferences.bloomIntensity.generic,&s_preferences.bloomAlpha.generic
	};
	int i,row=0;
	prefPage=page;
	for(i=0;i<ARRAY_LEN(rows);i++){
		menucommon_s *item=rows[i];
		if ((i<6?0:i<10?1:2)!=page) {
			item->flags|=QMF_HIDDEN|QMF_INACTIVE;
			continue;
		}
		item->flags&=~(QMF_HIDDEN|QMF_INACTIVE);
		item->left=258; item->right=510;
		item->top=177+row++*(page==0?36:40); item->bottom=item->top+(page==0?32:36);
		item->x=item->type==MTYPE_SLIDER?374:258;
		item->y=item->top;
		item->ownerdraw=Crosshair_Draw;
	}
}

static void Preferences_Section(void *ptr,int event) {
	int id=((menucommon_s *)ptr)->id;
	if(event!=QM_ACTIVATED)return;
	if(id>=610) Preferences_Page(id-610);
	else if(id!=602) {
		UI_ReplaceSettingsTab(id==600 ? UI_ControlsMenu : UI_SystemSettingsMenu);
	}
}

static void Preferences_Box(void *ptr) {
	menucommon_s *item=ptr;
	MR_SettingsBox(item,item->name,item->id==602||item->id==610+prefPage);
}

static void Crosshair_Draw(void *ptr) {
	menucommon_s *item=ptr;
	float x=item->left,y=item->top,w=item->right-x;
	qboolean focus=Menu_ItemAtCursor(item->parent)==item;
	const char *value="";
	MR_Slate(x,y,w,item->bottom-y,focus);
	MR_Text(x+10,y+5,w-20,item->name,.29f,mrInk);
	if(item->id==ID_CROSSHAIR){
		int index=s_preferences.crosshair.curvalue;
		if(index>0&&index<NUM_CROSSHAIRS)
			UI_DrawHandlePic(x+45,y+13,21,21,s_preferences.crosshairShader[index]);
		else value=UI_SettingsText("Off");
	}else if(item->type==MTYPE_SPINCONTROL){
		menulist_s *spin=ptr;
		value=UI_SettingsText(spin->itemnames[spin->curvalue]);
	}else if(item->type==MTYPE_RADIOBUTTON){
		menuradiobutton_s *radio=ptr;
		value=UI_SettingsText(radio->curvalue?"On":"Off");
	}else if(item->type==MTYPE_SLIDER){
		menuslider_s *slider=ptr;
		float bar=item->x+2*SMALLCHAR_WIDTH+4, length=(SLIDER_RANGE-1)*SMALLCHAR_WIDTH;
		UI_FillRect(bar,y+24,length,3,colorMdGrey);
		UI_FillRect(bar,y+24,length*slider->curvalue,3,mrCyan);
		UI_FillRect(bar+length*slider->curvalue-2,y+21,4,9,mrInk);
		value=va("%d%%",(int)(slider->curvalue*100+.5f));
	}
	MR_Text(x+24,y+20,w-48,value,.32f,mrInk);
}

static sfxHandle_t Preferences_Key(int key) {
	menucommon_s *item=Menu_ItemAtCursor(&s_preferences.menu);
	if(key==K_JOY5||key==K_JOY6){
		Preferences_Section(&prefTabs[key==K_JOY5?1:0],QM_ACTIVATED);
		return menu_move_sound;
	}
	if(item&&item->type==MTYPE_SPINCONTROL&&(key==K_ENTER||key==K_MOUSE1)){
		menulist_s *spin=(menulist_s *)item;
		spin->curvalue=(spin->curvalue+1)%spin->numitems;
		item->callback(item,QM_ACTIVATED);
		return menu_move_sound;
	}
	if(item&&item->type==MTYPE_SLIDER&&(key==K_LEFTARROW||key==K_RIGHTARROW)){
		menuslider_s *slider=(menuslider_s *)item;
		slider->curvalue=Com_Clamp(0,1,slider->curvalue+(key==K_RIGHTARROW?.05f:-.05f));
		item->callback(item,QM_ACTIVATED);
		return menu_move_sound;
	}
	if(item&&(key==K_LEFTARROW||key==K_RIGHTARROW)
		&&(item->type==MTYPE_SPINCONTROL||item->type==MTYPE_RADIOBUTTON))
		return Menu_DefaultKey(&s_preferences.menu,key);
	if(MR_Navigate(&s_preferences.menu,key))return menu_move_sound;
	return Menu_DefaultKey(&s_preferences.menu,key);
}

void Preferences_MenuDraw(void) {
	s_preferences.apply.generic.flags |= QMF_HIDDEN|QMF_INACTIVE;
	if(initialBloomQuality!=s_preferences.bloomQuality.curvalue)
		s_preferences.apply.generic.flags &= ~(QMF_HIDDEN|QMF_INACTIVE);
	MR_SettingsFrame(prefLabels[prefPage]);
	Menu_Draw(&s_preferences.menu);
}

static void Preferences_MenuInit( void ) {
	int x = 28;
	int	y = 119;
	int	offset = 38;
	int	style = UI_LEFT | UI_DROPSHADOW | UI_TINYFONT;
	Preferences_LocalizeOptions();
	memset( &s_preferences, 0 ,sizeof(preferences_t) );
	Preferences_Cache();
	s_preferences.menu.wrapAround = qtrue;
	s_preferences.menu.fullscreen = !UI_HasLiveBackdrop();
	s_preferences.menu.draw = Preferences_MenuDraw;
	s_preferences.framel.generic.type  = MTYPE_BITMAP;
	s_preferences.framel.generic.name  = ART_FRAMEL;
	s_preferences.framel.generic.flags = QMF_INACTIVE;
	s_preferences.framel.generic.x	   = 0;
	s_preferences.framel.generic.y	   = 78;
	s_preferences.framel.width  	   = 256;
	s_preferences.framel.height  	   = 329;
	s_preferences.framer.generic.type  = MTYPE_BITMAP;
	s_preferences.framer.generic.name  = ART_FRAMER;
	s_preferences.framer.generic.flags = QMF_INACTIVE;
	s_preferences.framer.generic.x	   = 376;
	s_preferences.framer.generic.y	   = 76;
	s_preferences.framer.width  	   = 256;
	s_preferences.framer.height  	   = 334;

	s_preferences.controls.generic.type			= MTYPE_PTEXT;
	s_preferences.controls.generic.flags		= QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS;
	s_preferences.controls.generic.id			= ID_CONTROLS;
	s_preferences.controls.generic.callback		= Preferences_Event;
	s_preferences.controls.generic.x			= x;
	s_preferences.controls.generic.y			= y;
	s_preferences.controls.string				= "CONTROLS";
	s_preferences.controls.style				= style;
	s_preferences.controls.color				= color_white;
	y+=offset;
	s_preferences.system.generic.type		= MTYPE_PTEXT;
	s_preferences.system.generic.flags		= QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS;
	s_preferences.system.generic.id			= ID_SYSTEM;
	s_preferences.system.generic.callback	= Preferences_Event;
	s_preferences.system.generic.x			= x;
	s_preferences.system.generic.y			= y;
	s_preferences.system.string				= "SYSTEM";
	s_preferences.system.style				= style;
	s_preferences.system.color				= color_white;
	y+=offset;		
	s_preferences.general.generic.type		= MTYPE_PTEXT;
	s_preferences.general.generic.flags		= QMF_RIGHT_JUSTIFY;
	s_preferences.general.generic.id			= ID_GENERAL;
	s_preferences.general.generic.callback	= Preferences_Event;
	s_preferences.general.generic.x			= x;
	s_preferences.general.generic.y			= y;
	s_preferences.general.string				= "GENERAL";
	s_preferences.general.style				= style;
	s_preferences.general.color				= color_white;
	y+=offset;	
	s_preferences.back.generic.type			= MTYPE_PTEXT;
	s_preferences.back.generic.flags		= QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS;
	s_preferences.back.generic.id			= ID_BACK2;
	s_preferences.back.generic.callback		= Preferences_Event;
	s_preferences.back.generic.x			= x;
	s_preferences.back.generic.y			= y;
	s_preferences.back.string				= "BACK";
	s_preferences.back.style				= style;
	s_preferences.back.color				= color_white;
	y+=offset;	
	
	y = 88;
	s_preferences.crosshair.generic.type		= MTYPE_TEXT;
	s_preferences.crosshair.generic.flags		= QMF_PULSEIFFOCUS|QMF_SMALLFONT|QMF_NODEFAULTINIT|QMF_OWNERDRAW;
	s_preferences.crosshair.generic.x			= PREFERENCES_X_POS - 32;
	s_preferences.crosshair.generic.y			= y;
	s_preferences.crosshair.generic.name = Preferences_Label("Crosshair:","Mira:","Mira:");
	s_preferences.crosshair.generic.callback	= Preferences_Event;
	s_preferences.crosshair.generic.ownerdraw	= Crosshair_Draw;
	s_preferences.crosshair.generic.id			= ID_CROSSHAIR;
	s_preferences.crosshair.generic.top			= y - 4;
	s_preferences.crosshair.generic.bottom		= y + 20;
	s_preferences.crosshair.generic.left		= PREFERENCES_X_POS - ( ( strlen(s_preferences.crosshair.generic.name) + 1 ) * SMALLCHAR_WIDTH ) - 32;
	s_preferences.crosshair.generic.right		= PREFERENCES_X_POS + 48 - 32;

	y += BIGCHAR_HEIGHT+26;
	s_preferences.crosshairSize.generic.type		= MTYPE_SPINCONTROL;
	s_preferences.crosshairSize.generic.name		= "Crosshair Size:";
	s_preferences.crosshairSize.generic.flags		= QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_preferences.crosshairSize.generic.callback	= Preferences_Event;
	s_preferences.crosshairSize.generic.id			= ID_CROSSHAIRSIZE;
	s_preferences.crosshairSize.generic.x			= PREFERENCES_X_POS;
	s_preferences.crosshairSize.generic.y			= y;
	s_preferences.crosshairSize.itemnames			= crosshairSize_names;

	y += BIGCHAR_HEIGHT+2;
	s_preferences.crosshairNames.generic.type		= MTYPE_RADIOBUTTON;
	s_preferences.crosshairNames.generic.name = Preferences_Label("Player Names:","Nombres de jugadores:","Nomes dos jogadores:");
	s_preferences.crosshairNames.generic.flags		= QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_preferences.crosshairNames.generic.callback	= Preferences_Event;
	s_preferences.crosshairNames.generic.id			= ID_CROSSHAIRNAMES;
	s_preferences.crosshairNames.generic.x			= PREFERENCES_X_POS;
	s_preferences.crosshairNames.generic.y			= y;
	
	y += BIGCHAR_HEIGHT+2;
	s_preferences.beamdetail.generic.type			  = MTYPE_SPINCONTROL;
	s_preferences.beamdetail.generic.name = Preferences_Label("Beam Detail:","Detalle de rayos:","Detalhe dos raios:");
	s_preferences.beamdetail.generic.flags	          = QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_preferences.beamdetail.generic.callback         = Preferences_Event;
	s_preferences.beamdetail.generic.id               = ID_BEAMDETAIL;
	s_preferences.beamdetail.generic.x	              = PREFERENCES_X_POS;
	s_preferences.beamdetail.generic.y	              = y;
	s_preferences.beamdetail.itemnames				  = beamdetail_names;

	y += BIGCHAR_HEIGHT+2;
	s_preferences.particlesQuality.generic.type			= MTYPE_SPINCONTROL;
	s_preferences.particlesQuality.generic.name = Preferences_Label("Particle Quality:","Calidad de part\xED" "culas:","Qualidade de part\xED" "culas:");
	s_preferences.particlesQuality.generic.flags		= QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_preferences.particlesQuality.generic.callback		= Preferences_Event;
	s_preferences.particlesQuality.generic.id			= ID_PARTICLESQUALITY;
	s_preferences.particlesQuality.generic.x			= PREFERENCES_X_POS;
	s_preferences.particlesQuality.generic.y			= y;
	s_preferences.particlesQuality.itemnames			= particlesQuality_names;

	y += BIGCHAR_HEIGHT+2;
	s_preferences.particlesOptimise.generic.type		= MTYPE_SPINCONTROL;
	s_preferences.particlesOptimise.generic.name = Preferences_Label("Particle Physics:","F\xEDsica de part\xED" "culas:","F\xEDsica de part\xED" "culas:");
	s_preferences.particlesOptimise.generic.flags		= QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_preferences.particlesOptimise.generic.callback	= Preferences_Event;
	s_preferences.particlesOptimise.generic.id			= ID_PARTICLESOPTIMISE;
	s_preferences.particlesOptimise.generic.x			= PREFERENCES_X_POS;
	s_preferences.particlesOptimise.generic.y			= y;
	s_preferences.particlesOptimise.itemnames			= particlesOptimise_names;

	y += BIGCHAR_HEIGHT+2;
	s_preferences.outlines.generic.type			= MTYPE_RADIOBUTTON;
	s_preferences.outlines.generic.name = Preferences_Label("Character Outlines:","Contornos:","Contornos:");
	s_preferences.outlines.generic.flags		= QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_preferences.outlines.generic.callback		= Preferences_Event;
	s_preferences.outlines.generic.id			= ID_OUTLINES;
	s_preferences.outlines.generic.x			= PREFERENCES_X_POS;
	s_preferences.outlines.generic.y			= y;

	y += BIGCHAR_HEIGHT+2;
	s_preferences.flight.generic.type		= MTYPE_RADIOBUTTON;
	s_preferences.flight.generic.name		= "Advanced Flight:";
	s_preferences.flight.generic.flags		= QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_preferences.flight.generic.callback	= Preferences_Event;
	s_preferences.flight.generic.id			= ID_FLIGHT;
	s_preferences.flight.generic.x			= PREFERENCES_X_POS;
	s_preferences.flight.generic.y			= y;	

	y += BIGCHAR_HEIGHT+2;
	s_preferences.bloomQuality.generic.type			= MTYPE_SPINCONTROL;
	s_preferences.bloomQuality.generic.name = Preferences_Label("Bloom Quality:","Calidad del brillo:","Qualidade do brilho:");
	s_preferences.bloomQuality.generic.flags		= QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_preferences.bloomQuality.generic.callback		= Preferences_Event;
	s_preferences.bloomQuality.generic.id			= ID_BLOOMQUALITY;
	s_preferences.bloomQuality.generic.x			= PREFERENCES_X_POS;
	s_preferences.bloomQuality.generic.y			= y;
	s_preferences.bloomQuality.itemnames			= bloomQuality_names;

	y += BIGCHAR_HEIGHT+2;
	s_preferences.bloomDarken.generic.type		= MTYPE_SPINCONTROL;
	s_preferences.bloomDarken.generic.name = Preferences_Label("Bloom Darken:","Oscurecer brillo:","Escurecer brilho:");
	s_preferences.bloomDarken.generic.flags		= QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_preferences.bloomDarken.generic.callback	= Preferences_Event;
	s_preferences.bloomDarken.generic.id		= ID_BLOOMDARKEN;
	s_preferences.bloomDarken.generic.x			= PREFERENCES_X_POS;
	s_preferences.bloomDarken.generic.y			= y;
	s_preferences.bloomDarken.itemnames			= bloomDarken_names;

	y += BIGCHAR_HEIGHT+2;
	s_preferences.bloomIntensity.generic.type		= MTYPE_SLIDER;
	s_preferences.bloomIntensity.generic.name = Preferences_Label("Bloom Intensity:","Intensidad del brillo:","Intensidade do brilho:");
	s_preferences.bloomIntensity.generic.flags		= QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_preferences.bloomIntensity.generic.callback	= Preferences_Event;
	s_preferences.bloomIntensity.generic.id			= ID_BLOOMINTENSITY;
	s_preferences.bloomIntensity.generic.x			= PREFERENCES_X_POS;
	s_preferences.bloomIntensity.generic.y			= y;
	s_preferences.bloomIntensity.minvalue			= 0;
	s_preferences.bloomIntensity.maxvalue			= 1;

	y += BIGCHAR_HEIGHT+2;
	s_preferences.bloomAlpha.generic.type		= MTYPE_SLIDER;
	s_preferences.bloomAlpha.generic.name = Preferences_Label("Bloom Alpha:","Opacidad del brillo:","Opacidade do brilho:");
	s_preferences.bloomAlpha.generic.flags		= QMF_PULSEIFFOCUS|QMF_SMALLFONT;
	s_preferences.bloomAlpha.generic.callback	= Preferences_Event;
	s_preferences.bloomAlpha.generic.id			= ID_BLOOMALPHA;
	s_preferences.bloomAlpha.generic.x			= PREFERENCES_X_POS;
	s_preferences.bloomAlpha.generic.y			= y;
	s_preferences.bloomAlpha.minvalue			= 0;
	s_preferences.bloomAlpha.maxvalue			= 1;

	s_preferences.apply.generic.type     = MTYPE_BITMAP;
	s_preferences.apply.generic.name     = ART_ACCEPT0;
	s_preferences.apply.generic.flags    = QMF_LEFT_JUSTIFY|QMF_PULSEIFFOCUS|QMF_HIDDEN|QMF_INACTIVE;
	s_preferences.apply.generic.callback = Bloom_ApplyChanges;
	s_preferences.apply.generic.x        = 12;
	s_preferences.apply.generic.y        = s_preferences.back.generic.y + 24;
	s_preferences.apply.width  		     = 128;
	s_preferences.apply.height  		 = 64;
	s_preferences.apply.focuspic         = ART_ACCEPT1;

	Menu_AddItem( &s_preferences.menu, ( void * ) &s_preferences.controls );
	Menu_AddItem( &s_preferences.menu, ( void * ) &s_preferences.system );
	Menu_AddItem( &s_preferences.menu, ( void * ) &s_preferences.general );
	
	Menu_AddItem( &s_preferences.menu, &s_preferences.framel );
	Menu_AddItem( &s_preferences.menu, &s_preferences.framer );
	Menu_AddItem( &s_preferences.menu, &s_preferences.crosshair );
	/* Align the preview label and give Size its own right-hand slot. */
	s_preferences.crosshair.generic.x=PREFERENCES_X_POS;
	s_preferences.crosshair.generic.left=PREFERENCES_X_POS-80;
	s_preferences.crosshair.generic.right=PREFERENCES_X_POS+60;
	s_preferences.crosshairSize.generic.name=Preferences_Label("Size:","Tama\xF1o:","Tamanho:");
	s_preferences.crosshairSize.generic.x=420;
	s_preferences.crosshairSize.generic.y=98;
	s_preferences.crosshairNames.generic.y=130;
	s_preferences.beamdetail.generic.y=178;
	s_preferences.particlesQuality.generic.y=194;
	s_preferences.particlesOptimise.generic.y=210;
	s_preferences.outlines.generic.y=226;
	s_preferences.bloomQuality.generic.y=242;
	s_preferences.bloomDarken.generic.y=258;
	s_preferences.bloomIntensity.generic.y=274;
	s_preferences.bloomAlpha.generic.y=290;
	s_preferences.bloomIntensity.generic.x-=8;
	s_preferences.bloomAlpha.generic.x-=8;
	Menu_AddItem( &s_preferences.menu, &s_preferences.crosshairSize );
	Menu_AddItem( &s_preferences.menu, &s_preferences.crosshairNames );
	s_preferences.allyArrow=s_preferences.crosshairNames;
	s_preferences.allyArrow.generic.name=Preferences_Label("Ally Arrow:","Flecha de aliados:","Seta dos aliados:");
	s_preferences.allyArrow.generic.id=ID_ALLYARROW;
	s_preferences.allyArrow.generic.x=PREFERENCES_X_POS;
	s_preferences.allyArrow.generic.y=146;
	s_preferences.allyNames=s_preferences.allyArrow;
	s_preferences.allyNames.generic.name=Preferences_Label("Ally Names:","Nombres de aliados:","Nomes dos aliados:");
	s_preferences.allyNames.generic.id=ID_ALLYNAMES;
	s_preferences.allyNames.generic.y=162;
	Menu_AddItem(&s_preferences.menu,&s_preferences.allyArrow);
	Menu_AddItem(&s_preferences.menu,&s_preferences.allyNames);
	s_preferences.mapCoordinates=s_preferences.crosshairNames;
	s_preferences.mapCoordinates.generic.name=Preferences_Label("Map coordinates","Coordenadas del mapa","Coordenadas do mapa");
	s_preferences.mapCoordinates.generic.id=ID_MAPCOORDINATES;
	Menu_AddItem(&s_preferences.menu,&s_preferences.mapCoordinates);
	Menu_AddItem( &s_preferences.menu, &s_preferences.beamdetail );
	Menu_AddItem( &s_preferences.menu, &s_preferences.particlesQuality );
	Menu_AddItem( &s_preferences.menu, &s_preferences.particlesOptimise );
	Menu_AddItem( &s_preferences.menu, &s_preferences.outlines );
	/* Advanced Flight removed from UI; preserve existing stored setting. */
	Menu_AddItem( &s_preferences.menu, &s_preferences.bloomQuality );
	Menu_AddItem( &s_preferences.menu, &s_preferences.bloomIntensity );
	Menu_AddItem( &s_preferences.menu, &s_preferences.bloomDarken );
	Menu_AddItem( &s_preferences.menu, &s_preferences.bloomAlpha );
	Menu_AddItem( &s_preferences.menu, &s_preferences.back );
	Menu_AddItem( &s_preferences.menu, &s_preferences.apply );

	Preferences_SetMenuItems();
	initialBloomQuality = s_preferences.bloomQuality.curvalue;
}
/*===============
Preferences_Cache
===============*/
void Preferences_Cache(void){
	int	n;
	trap_R_RegisterShaderNoMip(ART_FRAMEL);
	trap_R_RegisterShaderNoMip(ART_FRAMER);
	trap_R_RegisterShaderNoMip(ART_BACK0);
	trap_R_RegisterShaderNoMip(ART_BACK1);
	trap_R_RegisterShaderNoMip(ART_ACCEPT0);
	trap_R_RegisterShaderNoMip(ART_ACCEPT1);
	for(n=0;n<NUM_CROSSHAIRS;n++){
		s_preferences.crosshairShader[n] = trap_R_RegisterShaderNoMip( va("crosshair%c", 'a' + n ) );
	}
}
/*===============
UI_PreferencesMenu
===============*/
void UI_PreferencesMenu(void) {
	int i;
	menucommon_s *item;
	Preferences_MenuInit();
	s_preferences.menu.key=Preferences_Key;
	s_preferences.controls.generic.flags|=QMF_HIDDEN|QMF_INACTIVE;
	s_preferences.system.generic.flags|=QMF_HIDDEN|QMF_INACTIVE;
	s_preferences.general.generic.flags|=QMF_HIDDEN|QMF_INACTIVE;
	s_preferences.framel.generic.flags|=QMF_HIDDEN;
	s_preferences.framer.generic.flags|=QMF_HIDDEN;
	MR_SettingsTabs(&s_preferences.menu,prefTabs,Preferences_Section,Preferences_Box);
	for(i=0;i<3;i++){
		item=&prefCategories[i].generic;
		MR_Button(item,146,164+i*43,94,34,prefLabels[i]);
		item->id=610+i;
		item->callback=Preferences_Section;
		item->ownerdraw=Preferences_Box;
		Menu_AddItem(&s_preferences.menu,item);
	}
	item=&s_preferences.back.generic;
	MR_Button(item,142,405,112,25,"BACK");
	item->id=ID_BACK2;
	item->callback=Preferences_Event;
	item->ownerdraw=Preferences_Box;
	memset(&prefRestore,0,sizeof(prefRestore));
	item=&prefRestore.generic;
	MR_Button(item,258,405,134,25,"DEFAULTS");
	item->callback=Preferences_RestoreEvent;
	item->ownerdraw=Preferences_Box;
	Menu_AddItem(&s_preferences.menu,&prefRestore);
	item=&s_preferences.apply.generic;
	MR_Button(item,396,405,114,25,"APPLY");
	item->callback=Bloom_ApplyChanges;
	item->ownerdraw=Preferences_Box;
	Preferences_Page(0);
	UI_PushMenu(&s_preferences.menu);
	Menu_SetCursorToItem(&s_preferences.menu,&prefCategories[0]);
}
