// Camera controls shared by the in-game menu and console cvars.
#include "ui_local.h"
#include "ui_remake.h"

#define ART_BACK0 "interface/art/back_0"
#define ART_BACK1 "interface/art/back_1"
#define ART_CAMERA_LEFT "interface/art/gs_arrows_l"
#define ART_CAMERA_RIGHT "interface/art/gs_arrows_r"
#define CAMERA_PAGES 8
#define CAMERA_VEHICLES 7
#define CAMERA_VALUES 6
#define ID_PREV 10
#define ID_NEXT 11
#define ID_BACK 12
#define ID_SLIDER_BASE 20
#define ID_FIELD_BASE 30
#define ID_STYLE 40
#define ID_BEAM 41
#define ID_PHOTO 42
#define ID_RESET 43
#define ID_APPLY 44
#define ID_POWER 45

typedef struct {
	char *name;
	const char *cvar;
	float minimum;
	float maximum;
} cameraSetting_t;

static const cameraSetting_t cameraSettings[CAMERA_PAGES][CAMERA_VALUES] = {
	{
		{"Distance:", "cg_thirdPersonRange", 15, 300},
		{"Height:", "cg_thirdPersonHeight", -80, 80},
		{"Slide:", "cg_thirdPersonSlide", -150, 150},
		{"Angle:", "cg_thirdPersonAngle", 0, 359},
		{"Vertical angle:", "cg_thirdPersonPitch", -75, 75},
		{"FOV:", "cg_thirdPersonFov", 60, 140}
	},
	{
		{"Distance:", "cg_lockedRange", 15, 300},
		{"Height:", "cg_lockedHeight", -80, 80},
		{"Slide:", "cg_lockedSlide", -150, 150},
		{"Angle:", "cg_lockedAngle", 0, 359},
		{"Vertical angle:", "cg_lockedPitch", -75, 75},
		{"FOV:", "cg_lockedFov", 60, 140}
	},
	{
		{"Distance:", "cg_soarCameraRange", 40, 600},
		{"Height:", "cg_soarCameraHeight", -80, 80},
		{"Slide:", "cg_soarCameraSlide", -150, 150},
		{"Angle:", "cg_soarCameraAngle", 0, 359},
		{"Vertical angle:", "cg_soarCameraPitch", -75, 75},
		{"FOV:", "cg_soarCameraFov", 60, 140}
	},
	{
		{"Distance:", "cg_photoRange", 40, 300},
		{"Height:", "cg_photoHeight", -100, 100},
		{"Slide:", "cg_photoSlide", -100, 100},
		{"Angle:", "cg_photoAngle", 0, 359},
		{"Vertical angle:", "cg_photoPitch", -80, 80},
		{"FOV:", "cg_photoFov", 40, 140}
	},
	{
		{"Distance:", "cg_cinematic1Range", 70, 1200},
		{"Height:", "cg_cinematic1Height", -40, 500},
		{"Arc:", "cg_cinematic1Arc", 0, 70},
		{"Smoothing ms:", "cg_cinematic1Smoothing", 0, 1000},
		{"Shot time ms:", "cg_cinematic1ShotTime", 800, 12000},
		{"FOV:", "cg_cinematic1Fov", 40, 120}
	},
	{
		{"Distance:", "cg_cinematic2Range", 70, 1200},
		{"Height:", "cg_cinematic2Height", -40, 500},
		{"Arc:", "cg_cinematic2Arc", 0, 70},
		{"Smoothing ms:", "cg_cinematic2Smoothing", 0, 1000},
		{"Shot time ms:", "cg_cinematic2ShotTime", 800, 12000},
		{"FOV:", "cg_cinematic2Fov", 40, 120}
	},
	{
		{"Speed:", "cg_spectatorSpeed", 20, 1500},
		{"Travel lag ms:", "cg_spectatorSmoothing", 0, 1000},
		{"Turn lag ms:", "cg_spectatorTurnSmoothing", 0, 1000},
		{"Roll:", "cg_spectatorRoll", -45, 45},
		{"Height:", "cg_spectatorHeight", -100, 100},
		{"FOV:", "cg_spectatorFov", 40, 140}
	},
	{
		{"Distance (%):", "cg_vehicleCameraRange", 60, 220},
		{"Height (%):", "cg_vehicleCameraHeight", -35, 35},
		{"Slide (%):", "cg_vehicleCameraSlide", -35, 35},
		{"Angle:", "cg_vehicleCameraAngle", 0, 359},
		{"Vertical angle:", "cg_vehicleCameraPitch", -60, 60},
		{"FOV:", "cg_vehicleCameraFov", 60, 135}
	}
};

static char *cameraPageNames[CAMERA_PAGES] = {
	"NORMAL CAMERA  1/8", "LOCK-ON CAMERA  2/8",
	"SOAR CAMERA  3/8", "PHOTO MODE  4/8",
	"CINEMATIC 1  5/8", "CINEMATIC 2  6/8", "SPECTATOR DRONE  7/8",
	"VEHICLES - 3RD PERSON  8/8"
};
static const char *cameraStyleCvars[3] = {
	"cg_freeCameraStyle", "cg_lockCameraStyle", "cg_soarCameraStyle"
};
static const char *cameraBeamCvars[3] = {
	"cg_freeBeamControl", "cg_lockBeamControl", "cg_soarBeamControl"
};
static const char *cameraStyleNames[] = {
	"Locked Behind Head", "Locked Behind Character",
	"Delay Behind Character", "Dynamic Battle", 0
};
static const char *cameraLegacyStyleNames[4];
static const char *cameraBeamNames[] = {
	"Beam Head Focus", "Crosshair Focus", 0
};

static void Camera_LocalizeLists(void) {
	int i;
	static const char *styles[4] = {"Locked Behind Head","Locked Behind Character","Delay Behind Character","Dynamic Battle"};
	static const char *beams[2] = {"Beam Head Focus","Crosshair Focus"};
	for (i=0;i<4;i++) cameraStyleNames[i]=UI_SettingsText(styles[i]);
	for (i=0;i<3;i++) cameraLegacyStyleNames[i]=cameraStyleNames[i];
	cameraLegacyStyleNames[3]=0;
	for (i=0;i<2;i++) cameraBeamNames[i]=UI_SettingsText(beams[i]);
}

typedef struct {
	menuframework_s menu;
	menutext_s banner;
	menutext_s pageLabel;
	menubitmap_s previous;
	menubitmap_s next;
	menutext_s photoNote;
	menuslider_s sliders[CAMERA_VALUES];
	menufield_s fields[CAMERA_VALUES];
	menulist_s style;
	menulist_s beam;
	menuradiobutton_s photoEnabled,powerEnabled;
	menuaction_s back,reset,apply;
	char original[CAMERA_PAGES][CAMERA_VALUES][32];
	char originalStyle[3][32],originalBeam[3][32],originalPhoto[32],originalPower[32];
	qboolean editing,accepted;
	int repeatDir,repeatIndex,repeatPage,repeatNext;
	int keyboardField;
	int page;
} camera_t;

static camera_t s_camera;
static vec4_t cameraValueBackground = { 0.015f, 0.045f, 0.09f, 0.95f };
static vec4_t cameraValueAccent = { 0.0f, 0.62f, 0.94f, 1.0f };
static void Camera_CommitField(int index);

/* These are the existing engine defaults, not a new control profile. */
static const float cameraDefaults[CAMERA_PAGES][CAMERA_VALUES]={
 {80,0,-20,0,0,90},{60,0,40,320,0,90},{120,0,0,0,0,90},
 {160,0,0,0,0,90},{140,24,25,100,2500,70},
 {320,100,12,300,6000,80},{180,120,80,0,0,80},
 {100,0,0,0,0,88}
};
static void Camera_Snapshot(void) {
 int p,i;
 for(p=0;p<CAMERA_PAGES;p++)for(i=0;i<CAMERA_VALUES;i++)trap_Cvar_VariableStringBuffer(cameraSettings[p][i].cvar,s_camera.original[p][i],32);
 for(p=0;p<3;p++){
  trap_Cvar_VariableStringBuffer(cameraStyleCvars[p],s_camera.originalStyle[p],32);
  trap_Cvar_VariableStringBuffer(cameraBeamCvars[p],s_camera.originalBeam[p],32);
 }
 trap_Cvar_VariableStringBuffer("cg_photoMode",s_camera.originalPhoto,32);
 trap_Cvar_VariableStringBuffer("cg_powerCamera",s_camera.originalPower,32);
}
/* Called by the shared pop/force-close paths, including disconnects. */
void UI_CameraMenuClosed(qboolean force) {
 int p,i;
 if(!s_camera.editing || (!force && uis.activemenu!=&s_camera.menu))return;
 if(!s_camera.accepted){
  for(p=0;p<CAMERA_PAGES;p++)for(i=0;i<CAMERA_VALUES;i++)trap_Cvar_Set(cameraSettings[p][i].cvar,s_camera.original[p][i]);
  for(p=0;p<3;p++){trap_Cvar_Set(cameraStyleCvars[p],s_camera.originalStyle[p]);trap_Cvar_Set(cameraBeamCvars[p],s_camera.originalBeam[p]);}
  trap_Cvar_Set("cg_photoMode",s_camera.originalPhoto);
  trap_Cvar_Set("cg_powerCamera",s_camera.originalPower);
 }
 s_camera.editing=qfalse;trap_Cvar_Set("ui_cameraPreviewActive","0");UI_EndSliderDrag();
}
static void Camera_ButtonDraw(void *ptr) {
 menucommon_s *item=ptr;const char *label=item->id==ID_BACK?"BACK":item->id==ID_RESET?"RESTORE PAGE":"APPLY";
 MR_Slate(item->left,item->top,item->right-item->left,item->bottom-item->top,item->parent->cursor==item->menuPosition);
 MR_Text(item->left+12,item->top+11,item->right-item->left-24,UI_SettingsText(label),.32f,mrInk);
}
static void Camera_SliderDraw(void *ptr) {
 menuslider_s *slider=ptr;menucommon_s *item=&slider->generic;
 float f=(slider->curvalue-slider->minvalue)/(slider->maxvalue-slider->minvalue);
 if(item->parent->cursor==item->menuPosition){vec4_t focus={.03f,.40f,.66f,.25f};UI_FillRect(30,item->y-5,222,27,focus);}
 MR_Text(38,item->y+2,121,item->name,.29f,mrInk);
 UI_FillRect(170,item->y+9,72,2,cameraValueBackground);UI_DrawRect(170,item->y+8,72,4,cameraValueAccent);
 UI_FillRect(170,item->y+9,72*Com_Clamp(0,1,f),2,mrCyan);
 UI_FillRect(167+72*Com_Clamp(0,1,f),item->y+4,6,12,mrCyan);
}
static void Camera_ChoiceDraw(void *ptr) {
 menucommon_s *item=ptr;menulist_s *list=ptr;const char *value;
 qboolean focus=item->parent->cursor==item->menuPosition;
 MR_Slate(item->left,item->top,item->right-item->left,item->bottom-item->top,focus);
 value=item->id==ID_PHOTO?UI_SettingsText(s_camera.photoEnabled.curvalue?"ON":"OFF"):list->itemnames[list->curvalue];
 MR_Text(38,item->top+9,88,item->name,.26f,mrCyan);
 MR_Text(130,item->top+9,153,value,.27f,mrInk);
 MR_Text(290,item->top+9,12,">",.3f,mrCyan);
}
static void Camera_PowerDraw(void *ptr) {
 menucommon_s *g=ptr;MR_Slate(g->left,g->top,g->right-g->left,g->bottom-g->top,g->parent->cursor==g->menuPosition);
 MR_Text(g->left+10,g->top+7,194,UI_SettingsText("Power cinematics:"),.27f,mrCyan);
 MR_Text(g->right-43,g->top+7,33,UI_SettingsText(s_camera.powerEnabled.curvalue?"ON":"OFF"),.27f,mrInk);
}
static void Camera_SaveSlider(int index);
void UI_CameraReleaseArrow(int key) {
 if ((s_camera.repeatDir<0 && key==K_LEFTARROW) ||
     (s_camera.repeatDir>0 && key==K_RIGHTARROW)) s_camera.repeatDir=0;
}
static void Camera_RepeatSlider(void) {
 int dir=s_camera.repeatDir;
 if(!dir)return;
 if(Menu_ItemAtCursor(&s_camera.menu)!=&s_camera.sliders[s_camera.repeatIndex] ||
    s_camera.page!=s_camera.repeatPage ||
    !(trap_Key_IsDown(dir<0?K_LEFTARROW:K_RIGHTARROW) ||
      trap_Key_IsDown(dir<0?K_KP_LEFTARROW:K_KP_RIGHTARROW) ||
      trap_Key_IsDown(dir<0?K_JOY32:K_JOY30))) {
  s_camera.repeatDir=0;
  return;
 }
 if(uis.realtime>=s_camera.repeatNext) {
  s_camera.sliders[s_camera.repeatIndex].curvalue+=dir;
  Camera_SaveSlider(s_camera.repeatIndex);
  s_camera.repeatNext=uis.realtime+55;
 }
}
static void Camera_MenuDraw(void) {
 vec4_t shade={.015f,.035f,.065f,1};char family[16];const char *hint;
 Camera_RepeatSlider();
 if(s_camera.keyboardField>=0){Camera_CommitField(s_camera.keyboardField);s_camera.keyboardField=-1;}
 /* Cover everything except the real scene viewport. */
 UI_FillRect(0,0,640,102,shade);UI_FillRect(0,102,330,216,shade);
 UI_FillRect(620,102,20,216,shade);UI_FillRect(0,318,640,162,shade);
 MR_Slate(20,24,600,45,qfalse);MR_Text(36,34,560,UI_SettingsText("CAMERA SETTINGS"),.66f,mrInk);
 MR_Slate(20,78,294,333,qfalse);
 MR_Text(64,91,205,s_camera.pageLabel.string,.31f,mrInk);
 MR_Text(342,82,266,UI_SettingsText("LIVE PREVIEW"),.34f,mrInk);
 UI_DrawRect(330,102,290,216,mrCyan);UI_FillRect(330,102,28,1.5f,mrGold);
 MR_Slate(330,332,290,50,qfalse);
 MR_Text(346,346,258,UI_SettingsText(s_camera.page==CAMERA_VEHICLES?"100% = default distance per vehicle.":"Adjust framing and see the result live."),.31f,mrInk);
 MR_Text(346,364,258,UI_SettingsText(s_camera.page==CAMERA_VEHICLES?"Cockpit and steering stay unchanged.":s_camera.page==3?"Photo mode keeps the match running.":s_camera.page>=4?"Framing preview. Test movement in play.":"Style and beam behavior are tested in play."),.26f,mrCyan);
 Menu_Draw(&s_camera.menu);
 trap_Cvar_VariableStringBuffer("in_lastInputFamily",family,sizeof(family));
 hint=!strcmp(family,"ps")?"L1 / R1: Camera   Cross: Select   Circle: Back":!strcmp(family,"xbox")?"LB / RB: Camera   A: Select   B: Back":"PgUp / PgDn: Camera   Arrows: Adjust   Tab: Value";
 MR_Text(26,466,588,UI_SettingsText(hint),.25f,mrInk);
 trap_Cvar_SetValue("ui_cameraPreviewPage",s_camera.page);
 trap_Cvar_SetValue("ui_cameraPreviewTime",trap_Milliseconds());
 trap_Cvar_Set("ui_cameraPreviewActive","1");
}

static void Camera_FieldDraw( void *self ) {
	menufield_s *field = (menufield_s *)self;
	UI_FillRect( field->generic.x, field->generic.y - 3, 40, 22,
		cameraValueBackground );
	UI_FillRect( field->generic.x, field->generic.y - 3, 40, 1,
		cameraValueAccent );
	MR_Text(field->generic.x+4,field->generic.y+2,32,field->field.buffer,.32f,mrInk);
	if(field->generic.parent->cursor==field->generic.menuPosition){UI_DrawRect(field->generic.x,field->generic.y-3,40,22,mrGold);if((uis.realtime/400)&1)UI_FillRect(field->generic.x+35,field->generic.y+3,1,11,mrGold);}
}

static void Camera_UpdateField( int index ) {
	Com_sprintf( s_camera.fields[index].field.buffer,
		sizeof( s_camera.fields[index].field.buffer ), "%d",
		(int)s_camera.sliders[index].curvalue );
	s_camera.fields[index].field.cursor =
		strlen( s_camera.fields[index].field.buffer );
	s_camera.fields[index].field.scroll = 0;
}

static void Camera_SaveSlider( int index ) {
	const cameraSetting_t *setting = &cameraSettings[s_camera.page][index];
	float value = s_camera.sliders[index].curvalue;
	value = Com_Clamp( setting->minimum, setting->maximum, value );
	value = (float)( value >= 0 ? (int)( value + 0.5f )
		: (int)( value - 0.5f ) );
	s_camera.sliders[index].curvalue = value;
	trap_Cvar_SetValue( setting->cvar, value );
	Camera_UpdateField( index );
}

static void Camera_CommitField( int index ) {
	char *buffer = s_camera.fields[index].field.buffer;
	if ( buffer[0] && !( buffer[0] == '-' && !buffer[1] ) ) {
		s_camera.sliders[index].curvalue = (float)atoi( buffer );
	}
	Camera_SaveSlider( index );
}

static void Camera_CommitFields( void ) {
	int i;
	for ( i = 0; i < CAMERA_VALUES; i++ ) Camera_CommitField( i );
}

static void Camera_LoadPage( int page ) {
	int i;
	qboolean photo = page == 3;
	s_camera.page = page;
	trap_Cvar_SetValue( "ui_cameraLastPage", page );
	s_camera.pageLabel.string = (char *)UI_SettingsText(cameraPageNames[page]);
	for ( i = 0; i < CAMERA_VALUES; i++ ) {
		const cameraSetting_t *setting = &cameraSettings[page][i];
		s_camera.sliders[i].generic.name = UI_SettingsText(setting->name);
		s_camera.sliders[i].minvalue = setting->minimum;
		s_camera.sliders[i].maxvalue = setting->maximum;
		s_camera.sliders[i].curvalue = Com_Clamp( setting->minimum,
			setting->maximum, trap_Cvar_VariableValue( setting->cvar ) );
		Camera_UpdateField( i );
	}
	if ( page >= 3 ) {
		s_camera.style.generic.flags |= QMF_HIDDEN|QMF_INACTIVE;
		s_camera.beam.generic.flags |= QMF_HIDDEN|QMF_INACTIVE;
		if ( photo ) s_camera.photoEnabled.generic.flags &= ~(QMF_HIDDEN|QMF_INACTIVE);
		else s_camera.photoEnabled.generic.flags |= QMF_HIDDEN|QMF_INACTIVE;
		s_camera.photoNote.generic.flags &= ~QMF_HIDDEN;
		s_camera.photoEnabled.curvalue = trap_Cvar_VariableValue( "cg_photoMode" ) != 0;
		s_camera.photoNote.string = photo
			? "ORBIT LIMIT: 300. LIVE GAME."
			: ( page == 6 ? "WASD + UP/DOWN. J: CAMERA."
				: "NEXT SHOT: asc_nextshot" );
		s_camera.photoNote.string = (char *)UI_SettingsText(s_camera.photoNote.string);
	} else {
		s_camera.style.generic.flags &= ~(QMF_HIDDEN|QMF_INACTIVE);
		s_camera.beam.generic.flags &= ~(QMF_HIDDEN|QMF_INACTIVE);
		s_camera.photoEnabled.generic.flags |= QMF_HIDDEN|QMF_INACTIVE;
		s_camera.photoNote.generic.flags |= QMF_HIDDEN;
		s_camera.style.itemnames=page==1?cameraStyleNames:cameraLegacyStyleNames;
		s_camera.style.numitems=page==1?4:3;
		s_camera.style.curvalue = Com_Clamp( 0, page==1?3:2,
			trap_Cvar_VariableValue( cameraStyleCvars[page] ) );
		s_camera.beam.curvalue = Com_Clamp( 0, 1,
			trap_Cvar_VariableValue( cameraBeamCvars[page] ) );
	}
}

static void Camera_MenuEvent( void *ptr, int event ) {
	int id = ((menucommon_s *)ptr)->id;
	if ( id >= ID_FIELD_BASE && id < ID_FIELD_BASE + CAMERA_VALUES ) {
		if ( event == QM_LOSTFOCUS ) Camera_CommitField( id - ID_FIELD_BASE );
		return;
	}
	if ( event != QM_ACTIVATED ) return;
	if ( id >= ID_SLIDER_BASE && id < ID_SLIDER_BASE + CAMERA_VALUES ) {
		Camera_SaveSlider( id - ID_SLIDER_BASE );
		return;
	}
	switch ( id ) {
	case ID_PREV:
		Camera_CommitFields();
		Camera_LoadPage( ( s_camera.page + CAMERA_PAGES - 1 ) % CAMERA_PAGES );
		break;
	case ID_NEXT:
		Camera_CommitFields();
		Camera_LoadPage( ( s_camera.page + 1 ) % CAMERA_PAGES );
		break;
	case ID_STYLE:
		if ( s_camera.page < 3 ) trap_Cvar_SetValue(
			cameraStyleCvars[s_camera.page], s_camera.style.curvalue );
		break;
	case ID_BEAM:
		if ( s_camera.page < 3 ) trap_Cvar_SetValue(
			cameraBeamCvars[s_camera.page], s_camera.beam.curvalue );
		break;
	case ID_POWER:
		trap_Cvar_SetValue("cg_powerCamera",s_camera.powerEnabled.curvalue);break;
	case ID_PHOTO:
		trap_Cvar_SetValue( "cg_photoMode", s_camera.photoEnabled.curvalue );
		break;
	case ID_BACK:
        Camera_CommitFields();s_camera.accepted=qtrue;
		UI_PopMenu();
		break;
	case ID_APPLY:
		Camera_CommitFields();s_camera.accepted=qtrue;UI_PopMenu();break;
	case ID_RESET:
		{int i;for(i=0;i<6;i++)trap_Cvar_SetValue(cameraSettings[s_camera.page][i].cvar,cameraDefaults[s_camera.page][i]);
		if(s_camera.page<3){trap_Cvar_SetValue(cameraStyleCvars[s_camera.page],1);trap_Cvar_SetValue(cameraBeamCvars[s_camera.page],0);}
		if(s_camera.page==3)trap_Cvar_SetValue("cg_photoMode",0);
		Camera_LoadPage(s_camera.page);}
		break;
	}
}

static sfxHandle_t Camera_MenuKey( int key ) {
	menucommon_s *item;
	int index;
	item = (menucommon_s *)Menu_ItemAtCursor( &s_camera.menu );
	if(item && item->type==MTYPE_SLIDER && !(item->flags&(QMF_GRAYED|QMF_INACTIVE)) &&
       (key==K_LEFTARROW || key==K_RIGHTARROW)) {
        int dir=key==K_LEFTARROW?-1:1;
        index=item->id-ID_SLIDER_BASE;
        if(s_camera.repeatDir==dir && s_camera.repeatIndex==index && s_camera.repeatPage==s_camera.page)return menu_null_sound;
        s_camera.repeatDir=dir;s_camera.repeatIndex=index;s_camera.repeatPage=s_camera.page;
        s_camera.repeatNext=uis.realtime+270;
        s_camera.sliders[index].curvalue+=dir;Camera_SaveSlider(index);
        return menu_move_sound;
    }
    s_camera.repeatDir=0;
	if(item&&(key==K_ENTER||key==K_KP_ENTER)){
		if(item->id>=ID_SLIDER_BASE&&item->id<ID_SLIDER_BASE+6){Menu_SetCursorToItem(&s_camera.menu,&s_camera.fields[item->id-ID_SLIDER_BASE]);return menu_move_sound;}
		if(item->id>=ID_FIELD_BASE&&item->id<ID_FIELD_BASE+6){
			index=item->id-ID_FIELD_BASE;
			if(MR_WantsPadEditor()){s_camera.keyboardField=index;MR_EditOpen(s_camera.fields[index].field.buffer,6,qfalse);}
			else {Camera_CommitField(index);Menu_SetCursorToItem(&s_camera.menu,&s_camera.sliders[index]);}
			return menu_move_sound;
		}
	}
	if(key==K_KP_LEFTARROW)key=K_LEFTARROW;if(key==K_KP_RIGHTARROW)key=K_RIGHTARROW;
	if(key==K_KP_UPARROW)key=K_UPARROW;if(key==K_KP_DOWNARROW)key=K_DOWNARROW;
	if(key==K_JOY5||key==K_JOY6||key==K_PGUP||key==K_PGDN){
		UI_EndSliderDrag();Camera_CommitFields();Camera_LoadPage((s_camera.page+(key==K_JOY5||key==K_PGUP?CAMERA_PAGES-1:1))%CAMERA_PAGES);
		Menu_SetCursorToItem(&s_camera.menu,&s_camera.sliders[0]);return menu_move_sound;
	}
	if(item&&(key==K_LEFTARROW||key==K_RIGHTARROW)&&(item->id==ID_PREV||item->id==ID_NEXT)){
		Camera_CommitFields();Camera_LoadPage((s_camera.page+(key==K_LEFTARROW?CAMERA_PAGES-1:1))%CAMERA_PAGES);return menu_move_sound;
	}
	if ( ( key == K_MWHEELUP || key == K_MWHEELDOWN ) && item ) {
		index = -1;
		if ( item->id >= ID_FIELD_BASE && item->id < ID_FIELD_BASE + CAMERA_VALUES ) {
			index = item->id - ID_FIELD_BASE;
			Camera_CommitField( index );
		} else if ( item->id >= ID_SLIDER_BASE && item->id < ID_SLIDER_BASE + CAMERA_VALUES ) {
			index = item->id - ID_SLIDER_BASE;
		}
		if ( index >= 0 ) {
			s_camera.sliders[index].curvalue += key == K_MWHEELUP ? 1 : -1;
			Camera_SaveSlider( index );
			return menu_move_sound;
		}
	}
	if(key==K_ESCAPE||key==K_MOUSE2||key==K_JOY2){Camera_CommitFields();s_camera.accepted=qtrue;UI_PopMenu();return menu_out_sound;}
	if((key==K_UPARROW||key==K_DOWNARROW)&&MR_Navigate(&s_camera.menu,key))return menu_move_sound;
	if(item&&item->type==MTYPE_ACTION&&MR_Navigate(&s_camera.menu,key))return menu_move_sound;
	return Menu_DefaultKey( &s_camera.menu, key );
}

static void Camera_MenuInit( void ) {
 int i;menucommon_s *item;
 memset(&s_camera,0,sizeof(s_camera));s_camera.keyboardField=-1;Camera_Cache();Camera_LocalizeLists();
 s_camera.menu.wrapAround=qtrue;s_camera.menu.fullscreen=qfalse;
 s_camera.menu.key=Camera_MenuKey;s_camera.menu.draw=Camera_MenuDraw;
 s_camera.pageLabel.color=color_white;
 for(i=0;i<2;i++){
  menubitmap_s *arrow=i?&s_camera.next:&s_camera.previous;
  arrow->generic.type=MTYPE_BITMAP;arrow->generic.name=i?ART_CAMERA_RIGHT:ART_CAMERA_LEFT;
  arrow->generic.flags=QMF_PULSEIFFOCUS;arrow->generic.x=i?281:30;arrow->generic.y=88;
  arrow->generic.id=i?ID_NEXT:ID_PREV;arrow->generic.callback=Camera_MenuEvent;
  arrow->width=24;arrow->height=20;arrow->focuspic=(char *)arrow->generic.name;Menu_AddItem(&s_camera.menu,arrow);
 }
 for(i=0;i<6;i++){
  menuslider_s *slider=&s_camera.sliders[i];menufield_s *field=&s_camera.fields[i];int y=132+i*29;
  item=&slider->generic;item->type=MTYPE_SLIDER;item->flags=QMF_NODEFAULTINIT|QMF_PULSEIFFOCUS|QMF_SMALLFONT;
  item->x=150;item->y=y;item->left=30;item->right=252;item->top=y-5;item->bottom=y+22;
  item->id=ID_SLIDER_BASE+i;item->callback=Camera_MenuEvent;item->ownerdraw=Camera_SliderDraw;Menu_AddItem(&s_camera.menu,slider);
  item=&field->generic;item->type=MTYPE_FIELD;item->flags=QMF_NODEFAULTINIT|QMF_PULSEIFFOCUS|QMF_SMALLFONT|QMF_NUMBERSONLY;
  item->x=item->left=260;item->y=y;item->top=y-3;item->right=300;item->bottom=y+19;
  item->id=ID_FIELD_BASE+i;item->callback=Camera_MenuEvent;item->ownerdraw=Camera_FieldDraw;
  field->field.widthInChars=5;field->field.maxchars=5;Menu_AddItem(&s_camera.menu,field);
 }
 item=&s_camera.style.generic;item->type=MTYPE_SPINCONTROL;item->name=UI_SettingsText("Camera style:");
 item->flags=QMF_NODEFAULTINIT|QMF_PULSEIFFOCUS;item->x=item->left=30;item->y=item->top=319;item->right=304;item->bottom=350;
 item->id=ID_STYLE;item->callback=Camera_MenuEvent;item->ownerdraw=Camera_ChoiceDraw;s_camera.style.itemnames=cameraStyleNames;
 Menu_AddItem(&s_camera.menu,&s_camera.style);
 item=&s_camera.beam.generic;item->type=MTYPE_SPINCONTROL;item->name=UI_SettingsText("Beam control:");
 item->flags=QMF_NODEFAULTINIT|QMF_PULSEIFFOCUS;item->x=item->left=30;item->y=item->top=357;item->right=304;item->bottom=388;
 item->id=ID_BEAM;item->callback=Camera_MenuEvent;item->ownerdraw=Camera_ChoiceDraw;s_camera.beam.itemnames=cameraBeamNames;s_camera.beam.numitems=2;
 Menu_AddItem(&s_camera.menu,&s_camera.beam);
 item=&s_camera.photoEnabled.generic;item->type=MTYPE_RADIOBUTTON;item->name=UI_SettingsText("Photo mode:");
 item->flags=QMF_NODEFAULTINIT|QMF_PULSEIFFOCUS;item->x=item->left=30;item->y=item->top=319;item->right=304;item->bottom=350;
 item->id=ID_PHOTO;item->callback=Camera_MenuEvent;item->ownerdraw=Camera_ChoiceDraw;Menu_AddItem(&s_camera.menu,&s_camera.photoEnabled);
 s_camera.photoNote.generic.type=MTYPE_PTEXT;s_camera.photoNote.generic.flags=QMF_INACTIVE;
 s_camera.photoNote.generic.x=38;s_camera.photoNote.generic.y=393;s_camera.photoNote.color=color_white;s_camera.photoNote.style=UI_TINYFONT;
 /* Notes are drawn with bounded proportional text in Camera_MenuDraw. */
 s_camera.photoNote.generic.flags|=QMF_HIDDEN;
 for(i=0;i<2;i++){
  item=i==0?&s_camera.back.generic:&s_camera.reset.generic;
  MR_Button(item,20+i*304,427,296,32,"");item->id=i==0?ID_BACK:ID_RESET;
  item->callback=Camera_MenuEvent;item->ownerdraw=Camera_ButtonDraw;Menu_AddItem(&s_camera.menu,item);
 }
 item=&s_camera.powerEnabled.generic;item->type=MTYPE_RADIOBUTTON;item->name=UI_SettingsText("Power cinematics:");
 item->flags=QMF_NODEFAULTINIT|QMF_PULSEIFFOCUS;item->x=item->left=330;item->y=item->top=388;item->right=620;item->bottom=411;
 item->id=ID_POWER;item->callback=Camera_MenuEvent;item->ownerdraw=Camera_PowerDraw;s_camera.powerEnabled.curvalue=trap_Cvar_VariableValue("cg_powerCamera")!=0;Menu_AddItem(&s_camera.menu,&s_camera.powerEnabled);
 Camera_LoadPage((int)Com_Clamp(0,CAMERA_PAGES-1,trap_Cvar_VariableValue("ui_cameraLastPage")));
 Camera_Snapshot();s_camera.editing=qtrue;
}

void Camera_Cache( void ) {
	trap_R_RegisterShaderNoMip( ART_CAMERA_LEFT );
	trap_R_RegisterShaderNoMip( ART_CAMERA_RIGHT );
	trap_R_RegisterShaderNoMip( ART_BACK0 );
	trap_R_RegisterShaderNoMip( ART_BACK1 );
}

void UI_CameraMenu( void ) {
	UI_CameraMenuClosed(qtrue);
	Camera_MenuInit();
	if ( trap_Argc() > 1 && !Q_stricmp( UI_Argv( 0 ), "ui_camera" ) )
		Camera_LoadPage( (int)Com_Clamp( 0, CAMERA_PAGES - 1, atoi( UI_Argv( 1 ) ) ) );
	UI_PushMenu( &s_camera.menu );
}
