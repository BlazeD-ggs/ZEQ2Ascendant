/* Selectable rows are collected by each live scoreboard layout. */
static struct {
	int count, selected;
	float x,y;
	qboolean pointer, selectedValid;
	struct { int client; float x,y,w,h; } rows[128];
} scorePicker;

void CG_ScorePickerReset(void) {
	memset(&scorePicker,0,sizeof(scorePicker));
	scorePicker.selected=-1;
	scorePicker.x=320;
	scorePicker.y=118;
}

static void CG_ScorePanel(float x,float y,float w,float h) {
	CG_DrawPic(qfalse,x,y,w,h,trap_R_RegisterShaderNoMip("interface/ascendant/server-flow-v2/panel.png"));
}

static void CG_ScoreRow(int client,float x,float y,float w,float h) {
	vec4_t row={.025f,.11f,.18f,.52f};
	int n=scorePicker.count;
	if (!cg.showScores || client<0 || client>=cgs.maxclients ||
		!cgs.clientinfo[client].infoValid || n>=ARRAY_LEN(scorePicker.rows)) return;
	scorePicker.rows[n].client=client;
	scorePicker.rows[n].x=x; scorePicker.rows[n].y=y;
	scorePicker.rows[n].w=w; scorePicker.rows[n].h=h;
	scorePicker.count++;
	if (scorePicker.selected<0) scorePicker.selected=client;
	if (scorePicker.selected==client) {
		scorePicker.selectedValid=qtrue;
		CG_FillRect(x,y,w,h,row);
		CG_DrawRect(x,y,w,h,.75f,ascHudGold);
	} else {
		CG_FillRect(x,y+h-1,w,.5f,row);
	}
}

void CG_ScorePickerMouse(int dx,int dy) {
	if (!cg.showScores) return;
	scorePicker.pointer=qtrue;
	scorePicker.x=Com_Clamp(0,639,scorePicker.x+dx/cgs.screenXScale);
	scorePicker.y=Com_Clamp(0,479,scorePicker.y+dy/cgs.screenYScale);
}

void CG_ScorePickerKey(int key) {
	int i,step,client=-1,offset;
	if (!cg.showScores || !scorePicker.count) return;
	if (key==K_MOUSE1) {
		for (i=scorePicker.count-1;i>=0;i--) {
			if (scorePicker.x>=scorePicker.rows[i].x && scorePicker.x<scorePicker.rows[i].x+scorePicker.rows[i].w
				&& scorePicker.y>=scorePicker.rows[i].y && scorePicker.y<scorePicker.rows[i].y+scorePicker.rows[i].h) {
				client=scorePicker.rows[i].client;
				break;
			}
		}
	} else if (key==K_ENTER || key==K_JOY1 || key==K_KP_ENTER) {
		if (scorePicker.selectedValid) client=scorePicker.selected;
	} else {
		step=(key==K_UPARROW || key==K_JOY29 || key==K_MWHEELUP)?-1:1;
		for (i=0;i<scorePicker.count;i++) if (scorePicker.rows[i].client==scorePicker.selected) break;
		if (i==scorePicker.count) i=0;
		for (offset=1;offset<=scorePicker.count;offset++) {
			client=scorePicker.rows[(i+step*offset+scorePicker.count)%scorePicker.count].client;
			if (client!=scorePicker.selected) {
				scorePicker.selected=client;
				break;
			}
		}
		client=-1;
	}
	if (client>=0) trap_SendConsoleCommand(va("ui_profile score %d\n",client));
}

static void CG_ScorePortrait(int client,float x,float y,float size) {
	clientInfo_t *ci=&cgs.clientinfo[client];
	qhandle_t portrait=CG_TierPortrait(ci,ci->tierCurrent);
	if (!portrait) portrait=ci->modelIcon;
	if (portrait) CG_DrawPic(qfalse,x,y,size*cgs.screenYScale/cgs.screenXScale,size,portrait);
}

static void CG_ScorePickerFooter(void) {
	if (!cg.showScores || !scorePicker.count) return;
	if (!scorePicker.selectedValid) scorePicker.selected=scorePicker.rows[0].client;
	CG_ScorePanel(155,441,330,29);
	CG_DrawHudText(320,451,7,312,1,CG_LocalizedText("SELECT PLAYER TO VIEW PROFILE"),ascHudInk);
	if (scorePicker.pointer) {
		CG_FillRect(scorePicker.x-4,scorePicker.y,9,1,ascHudGold);
		CG_FillRect(scorePicker.x,scorePicker.y-4,1,9,ascHudGold);
	}
}
