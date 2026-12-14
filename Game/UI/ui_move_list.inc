enum {
	ML_FORWARD=1, ML_BACK, ML_LEFT, ML_RIGHT, ML_LOOK, ML_PRIMARY, ML_SECONDARY,
	ML_BLOCK, ML_ASCEND, ML_DESCEND, ML_JUMP, ML_LOCK, ML_Z, ML_AURA,
	ML_CHARGE, ML_WEAPON, ML_CHAT, ML_CAMERA
};
typedef struct {
	const char *title, *description;
	int actions[4];
	const char *separators;
} moveGuideRow_t;

#define MOVE_GUIDE_PAGES 6
#define MOVE_GUIDE_ROWS 6
static struct {
	menuframework_s menu;
	menuaction_s tabs[MOVE_GUIDE_PAGES+1];
	int page;
	char keys[3][ML_CAMERA+1][32];
} moveList;

static const char *moveSections[]={"Foundations", "Launches", "Special attacks", "Energy and flight", "Clashes and practice", "Vehicles"};
static const moveGuideRow_t moveRows[MOVE_GUIDE_PAGES][MOVE_GUIDE_ROWS]={
	{
		{"Lock and change targets","Look to either side to switch between visible opponents.",{ML_LOCK,ML_LOOK},">"},
		{"Speed melee","Hold forward for pressure. Double-tap forward to interrupt an exposed caster.",{ML_FORWARD}},
		{"Guard and evade","Guard while still. Hold back to evade speed melee and secondary strikes.",{ML_BLOCK,ML_BACK},"/"},
		{"Punch against pressure","Tap primary to stop speed melee. Secondary wins a simultaneous click clash.",{ML_PRIMARY}},
		{"Light strike against guard","Tap secondary to beat guard. Speed melee beats the light secondary.",{ML_SECONDARY}},
		{"Parry","Tap Zanzoken just before the incoming hit.",{ML_Z}},
	},
	{
		{"Launch up","Hold ascend and secondary in melee. Release secondary when charged.",{ML_ASCEND,ML_SECONDARY}},
		{"Launch left or right","Hold a side and secondary in melee. Release secondary when charged.",{ML_LEFT,ML_RIGHT,ML_SECONDARY},"/+"},
		{"Launch down","Hold descend and secondary in melee. Release secondary when charged.",{ML_DESCEND,ML_SECONDARY}},
		{"Launch forward","Hold and release secondary. With aura active, this becomes a kick.",{ML_SECONDARY}},
		{"Follow the launch","Descend + Zanzoken follows a downward launch before the rival recovers.",{ML_DESCEND,ML_Z}},
		{"Recover in the air","Hold secondary until you can recover from the launch.",{ML_SECONDARY}},
	},
	{
		{"Charged special","Hold primary in melee and release when charged. Descend + primary can start it farther away.",{ML_PRIMARY}},
		{"Air kick from a roll","In melee, jump, descend to roll, then press primary while rolling.",{ML_JUMP,ML_DESCEND,ML_PRIMARY},">>"},
		{"Air kick during SOAR","Lock a distant rival. Start SOAR, then press primary before getting close.",{ML_JUMP,ML_PRIMARY}},
		{"Orange reserve","Two charges are shared by specials and SOAR pursuit. Timed Zanzoken can parry a special.",{0}},
		{"Special attack clash","If two specials collide, both guards break. Hold secondary after the launch.",{ML_SECONDARY}},
	},
	{
		{"SOAR","Hold jump in flight. With lock-on, SOAR follows the target.",{ML_JUMP}},
		{"Select and charge a technique","Begin charging outside melee range. A prepared technique can fire up close.",{ML_PRIMARY,ML_SECONDARY},"/"},
		{"Return to melee","Select technique 1 twice or cycle weapons to the melee slot.",{ML_WEAPON}},
		{"Transform","Hold charge power and forward until ready, then release the input.",{ML_CHARGE,ML_FORWARD}},
		{"Raise or lower ki","Charge power + right raises ki and heals at full ki. Left lowers ki.",{ML_CHARGE,ML_LEFT,ML_RIGHT},"+/"},
	},
	{
		{"Push on the pulse","Press push when the wave expands from the power clash.",{ML_PRIMARY}},
		{"Resist and arm aura","Hold resist to withstand pressure. Arm aura to boost a timed push.",{ML_SECONDARY,ML_AURA},"/"},
		{"Train with a bot","In Struggle chat, say \"Let us train\", then lower your ki.",{ML_CHAT,ML_CHARGE,ML_LEFT},">+"},
		{"Pause or follow","Tell your partner \"Stop\", \"Follow me\" or \"Let us train\" to resume.",{ML_CHAT}},
		{"Rest and recover","Say \"Take a break\" to let the bot recover before the next round.",{ML_CHAT}},
	},
	{
		{"EarthFrontiers ships","Tap near the hull to board. Tap at the front window to take or release the helm.",{ML_CHARGE}},
		{"Flying convertible","Tap to board or leave. Front left drives. Look to steer. Three allies can ride.",{ML_CHARGE,ML_FORWARD,ML_ASCEND,ML_DESCEND},"///"},
		{"Single-seat pod","Tap to enter or exit. Hold SOAR and steer with your view. Use ascend or descend to adjust height.",{ML_CHARGE,ML_JUMP},"/"},
		{"Turbo or brake","Hold aura while moving for turbo. Hold guard to brake faster.",{ML_AURA,ML_BLOCK},"/"},
		{"Pilot camera and exit","Switch cockpit and chase views. To exit, release the helm, walk to the rear door and tap use.",{ML_CAMERA,ML_CHARGE},"/"},
		{"Capsule car in WestCity","Tap beside the car to enter or exit. Move to drive and steer. Hold ascend to brake.",{ML_CHARGE,ML_ASCEND},"/"},
	},
};

static void MoveList_CacheBindings(void) {
	static const char *bindings[][3]={
		{ NULL }, {"+forward"}, {"+back"}, {"+moveleft"}, {"+moveright"}, {NULL},
		{"+attack"}, {"+button10"}, {"+button13"}, {"+moveup"}, {"+movedown"},
		{"+asc_flight","+button14","+moveup"}, {"+button3"}, {"+button9"},
		{"+asc_aura","+button7"}, {"+button12"}, {"weapon 1","weapprev","weapnext"}, {"messagemode"}, {"asc_camera"}
	};
	char bound[64], label[32];
	int pass,key,device,action,option;
	memset(moveList.keys,0,sizeof(moveList.keys));
	for(pass=0;pass<2;pass++) for(key=0;key<256;key++) {
		if ((key>=K_MOUSE1 && key<=K_MOUSE5)!=(pass==0)) continue;
		trap_Key_GetBindingBuf(key,bound,sizeof(bound));
		if (!bound[0]) continue;
		device=key>=K_JOY1 && key<=K_JOY32;
		for(action=1;action<=ML_CAMERA;action++) {
			if (moveList.keys[device][action][0]) continue;
			for(option=0;option<3 && bindings[action][option];option++) {
				if (Q_stricmp(bound,bindings[action][option])) continue;
				/* Real flight binding takes priority over a legacy virtual action
				 * and over the separate ascend button. */
				if (action==ML_JUMP && option==2) continue;
				if (action==ML_WEAPON && option>0 && !device) continue;
				UI_ControlKeyLabel(key,qfalse,label,sizeof(label));
				Q_strncpyz(moveList.keys[device][action],label,sizeof(moveList.keys[0][0]));
				if (device) {
					UI_ControlKeyLabel(key,qtrue,label,sizeof(label));
					Q_strncpyz(moveList.keys[2][action],label,sizeof(moveList.keys[0][0]));
				}
				break;
			}
		}
	}
}

static void MoveList_Action(void *ptr,int event) {
	int id=((menucommon_s *)ptr)->id;
	if(event!=QM_ACTIVATED)return;
	if(id==MOVE_GUIDE_PAGES) UI_PopMenu();
	else moveList.page=id;
}

static const char *MoveList_KeyLabel(int action,int device) {
	static const char *directions[]={"LS  UP","LS  DOWN","LS  LEFT","LS  RIGHT"};
	if (device && action>=ML_FORWARD && action<=ML_RIGHT)
		return UI_SettingsText(directions[action-ML_FORWARD]);
	if (action==ML_LOOK) return UI_SettingsText(device?"RIGHT STICK":"MOUSE");
	if (device && action==ML_CHAT && !moveList.keys[device][action][0]) return UI_SettingsText("CHAT");
	return moveList.keys[device][action][0] ? moveList.keys[device][action] : UI_SettingsText("Unassigned");
}

static qboolean MoveList_PadSymbol(float x,float y,const char *label,const float *color) {
	int i;
	if (!Q_stricmp(label,"Cross")) {
		for(i=0;i<9;i++) {
			UI_FillRect(x+i,y+i,1.3f,1.3f,color);
			UI_FillRect(x+8-i,y+i,1.3f,1.3f,color);
		}
	} else if (!Q_stricmp(label,"Square")) {
		UI_DrawRect(x,y,9,9,color);
	} else if (!Q_stricmp(label,"Circle")) {
		for(i=0;i<9;i++) {
			float edge=sqrt(20.25f-(i-4)*(i-4));
			UI_FillRect(x+4.5f-edge,y+i,1.3f,1.3f,color);
			UI_FillRect(x+4.5f+edge-1.3f,y+i,1.3f,1.3f,color);
		}
	} else if (!Q_stricmp(label,"Triangle")) {
		for(i=0;i<9;i++) {
			UI_FillRect(x+4-i*.5f,y+i,1.3f,1.3f,color);
			UI_FillRect(x+4+i*.5f,y+i,1.3f,1.3f,color);
		}
		UI_FillRect(x,y+8,9,1.2f,color);
	} else return qfalse;
	return qtrue;
}

static float MoveList_DrawKey(float right,int y,const char *label,qboolean pad) {
	float *color=mrCyan;
	static vec4_t green={.42f,.93f,.52f,1}, pink={1,.50f,.67f,1}, blue={.53f,.75f,1,1};
	float w=Com_Clamp(24,90,UI_ProportionalStringWidth(label)*.23f+13);
	if (pad && (!Q_stricmp(label,"A") || !Q_stricmp(label,"Triangle"))) color=green;
	if (pad && (!Q_stricmp(label,"B") || !Q_stricmp(label,"Circle"))) color=pink;
	if (pad && (!Q_stricmp(label,"X") || !Q_stricmp(label,"Cross") || !Q_stricmp(label,"Square"))) color=blue;
	if (pad && !Q_stricmp(label,"Y")) color=mrGold;
	MR_Slate(right-w,y,w,16,qfalse);
	if (!pad || !MoveList_PadSymbol(right-w*.5f-4.5f,y+3,label,color))
		SF_Text(right-w+6,y+4,w-12,label,.23f,color);
	return right-w;
}

static void MoveList_Draw(void) {
	int i,j,y=128,device;
	char family[16];
	static const vec4_t shade={.003f,.013f,.028f,.76f};
	static const vec4_t rowLight={.024f,.112f,.165f,.80f};
	static const vec4_t rowDark={.014f,.055f,.093f,.84f};
	static vec4_t descriptionInk={.65f,.76f,.86f,1};
	UI_FillScreen(shade);
	MR_Slate(43,40,554,406,qfalse);
	SF_Text(65,57,511,UI_SettingsText("MOVE LIST"),.55f,mrInk);
	UI_FillRect(65,81,510,.7f,mrCyan);
	UI_FillRect(65,81,50,1.2f,mrGold);
	trap_Cvar_VariableStringBuffer("in_lastInputFamily",family,sizeof(family));
	device=!Q_stricmp(family,"ps") ? 2 : !Q_stricmp(family,"xbox") ? 1 : 0;
	for(i=0;i<=MOVE_GUIDE_PAGES;i++){
		menucommon_s *g=&moveList.tabs[i].generic;
		qboolean active=i==moveList.page;
		MR_Slate(g->left,g->top,g->right-g->left,g->bottom-g->top,
			active || i==moveList.menu.cursor);
		SF_Text(g->left+9,g->top+8,g->right-g->left-18,
			UI_SettingsText(i==MOVE_GUIDE_PAGES?"BACK":moveSections[i]),.27f,active?mrGold:mrInk);
	}
	for(i=0;i<MOVE_GUIDE_ROWS && moveRows[moveList.page][i].title;i++){
		const moveGuideRow_t *row=&moveRows[moveList.page][i];
		float right=563;
		UI_FillRect(65,y,510,40,i%2?rowDark:rowLight);
		UI_FillRect(65,y,.8f,40,mrCyan);
		for (j=ARRAY_LEN(row->actions)-1;j>=0;j--) {
			if (!row->actions[j]) continue;
			right=MoveList_DrawKey(right,y+4,MoveList_KeyLabel(row->actions[j],device),device!=0);
			if (j>0) {
				char join[2];
				join[0]=row->separators?row->separators[j-1]:'+';
				join[1]='\0';
				SF_Text(right-10,y+8,8,join,.22f,mrInk);
				right-=13;
			}
		}
		SF_Text(76,y+6,right-84,UI_SettingsText(row->title),.40f,mrGold);
		SF_Text(76,y+25,484,UI_SettingsText(row->description),.25f,descriptionInk);
		y+=43;
	}
	MR_Hints();
}

static sfxHandle_t MoveList_Key(int key) {
	if(key==K_JOY5 || key==K_JOY6 || key==K_PGUP || key==K_PGDN){
		int prev=key==K_JOY5 || key==K_PGUP;
		moveList.page=(moveList.page+(prev?MOVE_GUIDE_PAGES-1:1))%MOVE_GUIDE_PAGES;
		Menu_SetCursorToItem(&moveList.menu,&moveList.tabs[moveList.page]);
		return menu_move_sound;
	}
	if(MR_Navigate(&moveList.menu,key))return menu_move_sound;
	return Menu_DefaultKey(&moveList.menu,key);
}
static void MoveList_Open(void) {
	int i;
	memset(&moveList,0,sizeof(moveList));
	MoveList_CacheBindings();
	moveList.menu.draw=MoveList_Draw;
	moveList.menu.key=MoveList_Key;
	for(i=0;i<=MOVE_GUIDE_PAGES;i++){
		menucommon_s *g=&moveList.tabs[i].generic;
		SF_Button(g,i==MOVE_GUIDE_PAGES?447:65+86*i,i==MOVE_GUIDE_PAGES?401:94,
			i==MOVE_GUIDE_PAGES?128:81,26,"");
		g->id=i;
		g->callback=MoveList_Action;
		Menu_AddItem(&moveList.menu,&moveList.tabs[i]);
	}
	UI_PushMenu(&moveList.menu);
}
