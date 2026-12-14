/* Native Xbox-layout editor. No preset/config is executed on entry. */
#include "ui_remake.h"
#include "../../Shared/ascendant_pad_test.h"
#define PAD_BUTTONS 16
#define PAD_SETTINGS 9
#define PAD_ROW 200
#define PAD_PAGE 220
#define PAD_APPLY 221
#define PAD_BACK 222
#define PAD_STYLE 223
#define PAD_BACKEND 224
#define PAD_TEST 225
#define PAD_DEFAULTS 226
#define PAD_CURSOR 227
#define PAD_CURSOR_SETTING 8
static vec4_t padCyan={0.0f,0.8f,1.0f,1.0f};
static vec4_t padPressed={1.0f,.65f,.08f,1.0f},padSeen={.15f,1.0f,.5f,1.0f};
static const int padKeys[PAD_BUTTONS] = {
    K_JOY1,K_JOY2,K_JOY3,K_JOY4,K_JOY5,K_JOY6,K_JOY7,K_JOY8,
    K_JOY9,K_JOY10,K_JOY16,K_JOY17,K_JOY29,K_JOY30,K_JOY31,K_JOY32
};
static const char *padButtons[PAD_BUTTONS] = {
    "A","B","X","Y","LB","RB","VIEW","MENU / START",
    "LS","RS","LT","RT","D-pad up","D-pad right","D-pad down","D-pad left"
};
static const char *padSonyButtons[PAD_BUTTONS] = {
    "Cross","Circle","Square","Triangle","L1","R1","SHARE","OPTIONS",
    "L3","R3","L2","R2","D-pad up","D-pad right","D-pad down","D-pad left"
};
static const char *padStyles[3]={"Xbox","DualShock 4 (PS4)","DualSense (PS5)"};
static const char *padBackends[3]={"XInput","PlayStation HID","SDL joystick"};
static const char *padArt[3]={"interface/ascendant/pad_xbox_v1","interface/ascendant/pad_ps4_v1","interface/ascendant/pad_ps5_v1"};
static const int padDisplayOrder[16]={10,4,12,15,14,13,8,6,11,5,3,2,1,0,9,7};
/* Normalized positions on the generated illustrations, not input calibration. */
static const float padPoints[3][16][2]={
    {{.77f,.41f},{.84f,.32f},{.70f,.32f},{.77f,.23f},{.23f,.13f},{.77f,.13f},{.42f,.32f},{.58f,.32f},
     {.23f,.32f},{.64f,.53f},{.23f,.08f},{.77f,.08f},{.37f,.46f},{.42f,.53f},{.37f,.59f},{.32f,.53f}},
    {{.82f,.42f},{.89f,.33f},{.75f,.33f},{.82f,.24f},{.23f,.13f},{.77f,.13f},{.29f,.20f},{.71f,.20f},
     {.34f,.51f},{.66f,.51f},{.23f,.09f},{.77f,.09f},{.18f,.24f},{.25f,.33f},{.18f,.42f},{.12f,.33f}},
    {{.82f,.41f},{.89f,.33f},{.75f,.33f},{.82f,.23f},{.22f,.13f},{.78f,.13f},{.26f,.19f},{.74f,.19f},
     {.34f,.51f},{.66f,.51f},{.22f,.08f},{.78f,.08f},{.18f,.24f},{.25f,.33f},{.18f,.42f},{.12f,.33f}}
};
static const char *padCommands[] = {
    "", "+asc_flight", "+button10", "+attack", "+button12", "+button13",
    "+moveup", "asc_camera", "togglemenu", "+asc_aura", "asc_hud",
    "+button9", "+movedown", "+scores", "weapnext", "+button3", "weapprev",
    "+speed", "+button5", "+button6", "+button14", "+button7",
    "weapon 1", "weapon 2", "weapon 3", "weapon 4", "weapon 5", "weapon 6"
};
static const char *padActions[] = {
    "Unassigned", "Flight / jump", "attack secondary", "attack primary", "charge power", "block",
    "fly up", "Camera", "Pause menu", "Aura toggle", "HUD toggle",
    "zanzoken", "Descend / charged C", "show scores", "next weapon", "lock on", "prev weapon",
    "dash / walk", "roll left", "roll right", "jump", "ki boost",
    "ki attack 1", "ki attack 2", "ki attack 3", "ki attack 4", "ki attack 5", "ki attack 6"
};
static const char *padCvars[PAD_SETTINGS] = {
    "in_joystick", "in_xinput", "in_joystickUseAnalog", "joy_invertPitch",
    "in_joystickThreshold", "joy_yawSensitivity", "joy_pitchSensitivity", "in_xinputNo", "ui_padCursor"
};
static const char *padLabels[PAD_SETTINGS] = {
    "Controller enabled", "Input backend", "Analog sticks", "Invert vertical look",
    "Dead zone", "Horizontal sensitivity", "Vertical sensitivity", "Controller slot", "Menu cursor (left stick)"
};
static struct {
    menuframework_s menu;
    menuaction_s rows[PAD_BUTTONS], pageButton, cursorButton, applyButton, backButton,styleButton,backendButton,testButton,restoreButton;
    char original[PAD_BUTTONS][256];
    int action[PAD_BUTTONS], initialAction[PAD_BUTTONS];
    float value[PAD_SETTINGS], initialValue[PAD_SETTINGS];
    int page,style,initialStyle;
    qhandle_t art[3];
    int testStart,testEnd,testButtons,testSeen,testAxes[6];
    qboolean testComplete,testNeedsApply;
} padMenu;

qboolean UI_GamepadTestActive(void) {
    return uis.activemenu==&padMenu.menu && Asc_PadTestRemaining(padMenu.testEnd,trap_Milliseconds())!=0;
}
static void Pad_TestStop(void) {
    padMenu.testEnd=0;padMenu.testButtons=0;padMenu.testComplete=qtrue;
    trap_Cvar_SetValue("ui_padTestUntil",0);
}
static int Pad_TestCount(void) {
    int i,count=0;
    for(i=0;i<16;i++) if(padMenu.testSeen&(1<<i)) count++;
    return count;
}
static void Pad_TestUpdate(void) {
    static const char *axes[6]={"in_padTestLX","in_padTestLY","in_padTestRX","in_padTestRY","in_padTestLT","in_padTestRT"};
    int stamp,i;
    if(!padMenu.testEnd) return;
    stamp=(int)trap_Cvar_VariableValue("in_padTestTime");
    if((unsigned int)stamp-(unsigned int)padMenu.testStart<=ASC_PAD_TEST_DURATION) {
        padMenu.testButtons=(int)trap_Cvar_VariableValue("in_padTestButtons")&65535;
        padMenu.testSeen|=(int)trap_Cvar_VariableValue("in_padTestSeen")&65535;
        for(i=0;i<6;i++) padMenu.testAxes[i]=(int)Com_Clamp(i<4 ? -127 : 0,i<4 ? 127 : 255,trap_Cvar_VariableValue(axes[i]));
    }
    if(!UI_GamepadTestActive()) Pad_TestStop();
}

static void Pad_Text(int x,int y,const char *text,int style,vec4_t color,float scale,int maxWidth){
 float size=scale*.75f,width=SF_TextWidth(text,size);
 if(width>maxWidth){size*=maxWidth/width;width=maxWidth;}
 if(style&UI_CENTER)x-=width/2;else if(style&UI_RIGHT)x-=width;
 SF_Text(x,y,maxWidth,text,size,color);
}

static void Pad_Exit(void) {
    if(padMenu.testEnd) Pad_TestStop();
    UI_PopMenu();
    /* Refresh the underlying keyboard menu so its old joystick values cannot
     * overwrite changes when the user subsequently leaves that menu. */
    Controls_RefreshAfterGamepad();
}

static void Pad_Commit(qboolean close) {
    int i;
    qboolean restart = qfalse;
    for (i=0;i<PAD_BUTTONS;i++) {
        if (padMenu.action[i] != padMenu.initialAction[i] &&
            padMenu.action[i] < (int)ARRAY_LEN(padCommands))
            trap_Key_SetBinding(padKeys[i],padCommands[padMenu.action[i]]);
    }
    for (i=0;i<PAD_SETTINGS;i++) {
        if (padMenu.value[i] == padMenu.initialValue[i]) continue;
        if(i==1) continue; /* Virtual selector commits two exclusive backends below. */
        if(i==7) continue;
        trap_Cvar_SetValue(padCvars[i],padMenu.value[i]);
        if (i<3 || i==7) restart=qtrue;
    }
    if(padMenu.value[1]!=padMenu.initialValue[1]) {
        trap_Cvar_SetValue("in_sony",padMenu.value[1]==1);
        trap_Cvar_SetValue("in_xinput",padMenu.value[1]==0);
        restart=qtrue;
    }
    if(padMenu.value[7]!=padMenu.initialValue[7] || padMenu.value[1]!=padMenu.initialValue[1]) {
        trap_Cvar_SetValue(padMenu.value[1]==1 ? "in_sonyNo" : padMenu.value[1]==0 ? "in_xinputNo" : "in_joystickNo",padMenu.value[7]);
        restart=qtrue;
    }
    if(padMenu.style!=padMenu.initialStyle) trap_Cvar_SetValue("ui_padStyle",padMenu.style);
    if (restart) trap_Cmd_ExecuteText(EXEC_APPEND,"in_restart\n");
    for(i=0;i<PAD_BUTTONS;i++)padMenu.initialAction[i]=padMenu.action[i];
    for(i=0;i<PAD_SETTINGS;i++)padMenu.initialValue[i]=padMenu.value[i];
    padMenu.initialStyle=padMenu.style;
    if(close)Pad_Exit();
}

static void Pad_Layout(void) {
    int i,slot;
    /* Physical order around the drawing; ordinary top-to-bottom order on
     * the analog page, including controller D-pad keyboard navigation. */
    for(i=0;i<16;i++) {
        menucommon_s *row=&padMenu.rows[padMenu.page ? i : padDisplayOrder[i]].generic;
        row->menuPosition=padMenu.cursorButton.generic.menuPosition+1+i;
        padMenu.menu.items[row->menuPosition]=row;
    }
    for (i=0;i<PAD_BUTTONS;i++) {
        menucommon_s *g=&padMenu.rows[i].generic;
        g->flags=QMF_PULSEIFFOCUS;
        if (padMenu.page && i>=PAD_CURSOR_SETTING) g->flags|=QMF_HIDDEN|QMF_INACTIVE;
        for(slot=0;slot<16;slot++) if(padDisplayOrder[slot]==i) break;
        g->x=padMenu.page ? 46 : 30+(slot/8)*414;
        g->y=146+(padMenu.page ? i*25 : (slot%8)*28);
        g->left=g->x; g->right=g->x+(padMenu.page ? 548 : 166);
        g->top=g->y-3; g->bottom=g->y+(padMenu.page ? 20 : 24);
    }
}

static void Pad_Change(int row,int direction) {
    int n;
    if (!padMenu.page) {
        /* Engine reserves JOY8 as Escape in a match; never advertise a
         * reassignment that cannot take effect. Its stored bind is preserved. */
        if (row==7) return;
        /* Unknown existing commands remain a selectable, untouched value. */
        n=(int)ARRAY_LEN(padCommands)+(padMenu.initialAction[row]==(int)ARRAY_LEN(padCommands));
        padMenu.action[row]=(padMenu.action[row]+direction+n)%n;
    } else if (row==1) {
        padMenu.value[1]=((int)padMenu.value[1]+direction+3)%3;
    } else if (row<4 || row==8) {
        padMenu.value[row]=!padMenu.value[row];
    } else if (row==7) {
        padMenu.value[row]=((int)padMenu.value[row]+direction+4)%4;
    } else {
        float step=row==4 ? 0.01f : 0.05f;
        padMenu.value[row]=Com_Clamp(row==4 ? 0.0f : 0.05f,
            row==4 ? 0.90f : 4.0f,padMenu.value[row]+step*direction);
    }
}

static void Pad_RestoreDefaults(qboolean confirmed) {
    int i;
    if(!confirmed) return;
    /* The published button layout matches the first sixteen actions. */
    for(i=0;i<PAD_BUTTONS;i++) padMenu.action[i]=i+1;
    padMenu.value[0]=1;
    padMenu.value[2]=1;
    padMenu.value[3]=0;
    padMenu.value[8]=0;
    padMenu.value[4]=.15f;
    padMenu.value[5]=1.20f;
    padMenu.value[6]=1.00f;
    padMenu.testComplete=padMenu.testNeedsApply=qfalse;
    Pad_Commit(qfalse);
}

static void Pad_ToggleCursor(void) {
    padMenu.value[PAD_CURSOR_SETTING]=!padMenu.value[PAD_CURSOR_SETTING];
    trap_Cvar_SetValue(padCvars[PAD_CURSOR_SETTING],padMenu.value[PAD_CURSOR_SETTING]);
    padMenu.initialValue[PAD_CURSOR_SETTING]=padMenu.value[PAD_CURSOR_SETTING];
}

static void Pad_Event(void *self,int event) {
    menucommon_s *g=(menucommon_s*)self;
    if (event!=QM_ACTIVATED) return;
    Pad_TestUpdate();
    if(UI_GamepadTestActive()) {if(g->id==PAD_TEST) Pad_TestStop();return;}
    if(g->id==PAD_DEFAULTS) {
        UI_ConfirmSettingsDefaults("Restore controller settings?",Pad_RestoreDefaults);
        return;
    }
    if(g->id==PAD_TEST) {
        if(!padMenu.value[0]){padMenu.testNeedsApply=qtrue;return;}
        Pad_Commit(qfalse);
        padMenu.testStart=trap_Milliseconds();padMenu.testEnd=(int)((unsigned int)padMenu.testStart+ASC_PAD_TEST_DURATION);
        padMenu.testButtons=padMenu.testSeen=0;memset(padMenu.testAxes,0,sizeof(padMenu.testAxes));
        padMenu.testComplete=padMenu.testNeedsApply=qfalse;padMenu.page=0;Pad_Layout();
        trap_Cvar_SetValue("ui_padTestUntil",padMenu.testEnd);
        return;
    }
    if (g->id==PAD_CURSOR) Pad_ToggleCursor();
    else if (g->id==PAD_PAGE) {padMenu.page=!padMenu.page; Pad_Layout();}
    else if(g->id==PAD_STYLE) {
        padMenu.style=(padMenu.style+1)%3;
        /* Selecting a physical family proposes its real backend, not just art.
         * Backend can then be selected independently for virtual/legacy pads. */
        padMenu.value[1]=padMenu.style ? 1 : 0;
    }
    else if(g->id==PAD_BACKEND) padMenu.value[1]=((int)padMenu.value[1]+1)%3;
    else if (g->id==PAD_APPLY) Pad_Commit(qtrue);
    else if (g->id==PAD_BACK) Pad_Commit(qtrue);
    else if (g->id>=PAD_ROW && g->id<PAD_ROW+PAD_BUTTONS) Pad_Change(g->id-PAD_ROW,1);
}

qboolean UI_GamepadDiagramHit(float x,float y) {
    return uis.activemenu==&padMenu.menu && !padMenu.page &&
        x>=205 && x<=435 && y>=165 && y<=337;
}

static sfxHandle_t Pad_Key(int key) {
    menucommon_s *g=(menucommon_s*)Menu_ItemAtCursor(&padMenu.menu);
    float cursorX=UI_PanelCursorX(), cursorY=UI_PanelCursorY();
    Pad_TestUpdate();
    if(UI_GamepadTestActive()) {
        if(key==K_ESCAPE || (key==K_ENTER && g && g->id==PAD_TEST) ||
            (key==K_MOUSE1 && cursorX>=padMenu.testButton.generic.left && cursorX<=padMenu.testButton.generic.right &&
                cursorY>=padMenu.testButton.generic.top && cursorY<=padMenu.testButton.generic.bottom)) Pad_TestStop();
        /* Absorb A/B/Start, D-pad, Enter and clicks: no remapping or menu exit. */
        return menu_null_sound;
    }
    if (key==K_ESCAPE || key==K_MOUSE2) {Pad_Commit(qtrue); return menu_out_sound;}
    if(key==K_MOUSE1 && UI_GamepadDiagramHit(cursorX,cursorY)) {
        int i,best=-1;
        float distance=100.0f;
        for(i=0;i<16;i++) {
            float dx=cursorX-(205+230*padPoints[padMenu.style][i][0]);
            float dy=cursorY-(165+172*padPoints[padMenu.style][i][1]);
            float d=dx*dx+dy*dy;
            if(d<distance) {distance=d;best=i;}
        }
        if(best>=0) Menu_SetCursor(&padMenu.menu,padMenu.rows[best].generic.menuPosition);
        return menu_move_sound; /* Selection only: never change a bind on image click. */
    }
    if(g && g->id==PAD_CURSOR && (key==K_LEFTARROW || key==K_RIGHTARROW)) {
        Pad_ToggleCursor();
        return menu_move_sound;
    }
    if(g && (g->id==PAD_STYLE || g->id==PAD_BACKEND) && (key==K_LEFTARROW || key==K_RIGHTARROW)) {
        int d=key==K_LEFTARROW ? -1 : 1;
        if(g->id==PAD_STYLE) {padMenu.style=(padMenu.style+d+3)%3;padMenu.value[1]=padMenu.style ? 1 : 0;}
        else padMenu.value[1]=((int)padMenu.value[1]+d+3)%3;
        return menu_move_sound;
    }
    if (g && g->id>=PAD_ROW && g->id<PAD_ROW+PAD_BUTTONS &&
        (key==K_LEFTARROW || key==K_RIGHTARROW)) {
        Pad_Change(g->id-PAD_ROW,key==K_LEFTARROW ? -1 : 1);
        return menu_move_sound;
    }
    if(g && (g->id==PAD_BACK || g->id==PAD_TEST || g->id==PAD_DEFAULTS) &&
        (key==K_LEFTARROW || key==K_RIGHTARROW)){
        menuaction_s *actions[]={&padMenu.backButton,&padMenu.restoreButton,&padMenu.testButton};
        int index=g->id==PAD_BACK?0:g->id==PAD_DEFAULTS?1:2;
        Menu_SetCursorToItem(&padMenu.menu,actions[(index+(key==K_RIGHTARROW?1:2))%3]);
        return menu_move_sound;
    }
    return Menu_DefaultKey(&padMenu.menu,key);
}

static void Pad_DrawRow(void *self) {
    menucommon_s *g=(menucommon_s*)self;
    int row=g->id-PAD_ROW;
    qboolean focus=padMenu.menu.cursor==g->menuPosition;
    const char *value;
    const char *button;
    char number[32];
    MR_Slate(g->left,g->top,g->right-g->left,g->bottom-g->top,focus);
    if(!padMenu.page && (padMenu.testSeen&(1<<row))) UI_DrawRect(g->left,g->top,g->right-g->left,27,padSeen);
    if(!padMenu.page && (padMenu.testButtons&(1<<row))) UI_FillRect(g->left,g->top,g->right-g->left,27,padPressed);
    if (!padMenu.page) {
        value=padMenu.action[row]<(int)ARRAY_LEN(padCommands) ?
            UI_SettingsText(padActions[padMenu.action[row]]) : UI_SettingsText("Custom (unchanged)");
        if (row==7) value=UI_SettingsText("Pause menu (fixed)");
        button=padMenu.style ? padSonyButtons[row] : padButtons[row];
        if(row==6 && padMenu.style==2) button="CREATE";
        SF_Text(g->left+6,g->top+9,38,UI_SettingsText(button),.25f,padCyan);
        UI_FillRect(g->left+45,g->top+6,.5f,15,padCyan);
        SF_Text(g->left+51,g->top+9,g->right-g->left-57,value,.28f,mrInk);
    } else {
        if(row==1) value=padBackends[(int)padMenu.value[1]];
        else if (row<4 || row==8) value=UI_SettingsText(padMenu.value[row] ? "ON" : "OFF");
        else {
            if (row==4) Com_sprintf(number,sizeof(number),"%.0f %%",padMenu.value[row]*100);
            else if (row==7) Com_sprintf(number,sizeof(number),"%d",(int)padMenu.value[row]+1);
            else Com_sprintf(number,sizeof(number),"%.2f",padMenu.value[row]);
            value=number;
        }
        Pad_Text(g->x,g->y,UI_SettingsText(padLabels[row]),UI_LEFT,padCyan,.55f,430);
        Pad_Text(575,g->y,value,UI_RIGHT,color_white,.55f,row==1 ? 190 : 70);
    }
}

static void Pad_DrawAction(void *self) {
    menucommon_s *g=(menucommon_s*)self;
    char countdown[96];
    const char *label=g->id==PAD_PAGE ? (padMenu.page ? "BUTTON MAPPING" : "STICKS AND INPUT") :
        "BACK";
    if(g->id==PAD_STYLE) label=padStyles[padMenu.style];
    if(g->id==PAD_BACKEND) label=padBackends[(int)padMenu.value[1]];
    if(g->id==PAD_DEFAULTS) label="DEFAULTS";
    if(g->id==PAD_TEST) label=UI_GamepadTestActive() ? "STOP TEST" : "TEST CONTROLLER";
    if(g->id==PAD_PAGE && UI_GamepadTestActive()) {
        Com_sprintf(countdown,sizeof(countdown),UI_SettingsText("TEST: %d s | %d/16"),
            (Asc_PadTestRemaining(padMenu.testEnd,trap_Milliseconds())+999)/1000,Pad_TestCount());
        label=countdown;
    }
    MR_Slate(g->left,g->top,g->right-g->left,g->bottom-g->top,padMenu.menu.cursor==g->menuPosition);
    if(g->id==PAD_CURSOR){
     SF_Text(g->left+9,g->top+7,g->right-g->left-57,UI_SettingsText("Menu cursor (left stick)"),.30f,mrInk);
     SF_Text(g->right-42,g->top+7,33,UI_SettingsText(trap_Cvar_VariableValue("com_ascMobile")?"AUTO":padMenu.value[PAD_CURSOR_SETTING]?"ON":"OFF"),.30f,mrGold);
    }else if(g->id==PAD_STYLE||g->id==PAD_BACKEND){
     SF_Text(g->left+10,g->top+3,g->right-g->left-20,UI_SettingsText(g->id==PAD_STYLE?"Controller style":"Input backend"),.20f,padCyan);
     SF_Text(g->left+10,g->top+13,g->right-g->left-26,UI_SettingsText(label),.28f,mrInk);SF_Icon(g->right-19,g->top+12,10,"chevron",mrGold);
    }else SF_Text(g->left+10,g->top+7,g->right-g->left-20,UI_SettingsText(label),.34f,mrInk);
}

static void Pad_Draw(void) {
    char summary[96];
    int i;
    Pad_TestUpdate();
    MR_SettingsBackdrop();
    UI_BeginPanelEntrance();
    MR_Slate(18,18,604,444,qfalse);
    MR_Text(43,35,554,UI_SettingsText("CONTROLLER SETTINGS"),.67f,mrInk);
    UI_FillRect(43,67,554,.6f,mrCyan);UI_FillRect(43,67,60,1,mrGold);
    if(!padMenu.page) {
        menucommon_s *selected=Menu_ItemAtCursor(&padMenu.menu);
        if(padMenu.art[padMenu.style]) UI_DrawHandlePic(205,165,230,172,padMenu.art[padMenu.style]);
        if(UI_GamepadTestActive()) {
            for(i=0;i<16;i++) if(padMenu.testSeen&(1<<i)) {
                float x=205+230*padPoints[padMenu.style][i][0],y=165+172*padPoints[padMenu.style][i][1];
                UI_DrawRect(x-6,y-6,12,12,(padMenu.testButtons&(1<<i)) ? padPressed : padSeen);
                if(padMenu.testButtons&(1<<i)) UI_FillRect(x-4,y-4,8,8,padPressed);
            }
            for(i=0;i<2;i++) {
                float x=205+230*padPoints[padMenu.style][8+i][0],y=165+172*padPoints[padMenu.style][8+i][1];
                UI_DrawRect(x-11,y-11,22,22,padCyan);
                UI_FillRect(x-2+padMenu.testAxes[2*i]*10.0f/127,y-2+padMenu.testAxes[2*i+1]*10.0f/127,4,4,padPressed);
            }
            Com_sprintf(summary,sizeof(summary),"%s %d%%   %s %d%%",padMenu.style ? "L2" : "LT",padMenu.testAxes[4]*100/255,
                padMenu.style ? "R2" : "RT",padMenu.testAxes[5]*100/255);
            Pad_Text(320,329,summary,UI_CENTER,padCyan,.4f,220);
        }
        if(selected && selected->id>=PAD_ROW && selected->id<PAD_ROW+PAD_BUTTONS) {
            int row=selected->id-PAD_ROW;
            float x=205+230*padPoints[padMenu.style][row][0],y=165+172*padPoints[padMenu.style][row][1];
            UI_DrawRect(x-6,y-6,12,12,padCyan);
            UI_FillRect(x-1,y-1,3,3,color_white);
            Pad_Text(320,346,UI_SettingsText(row==6 && padMenu.style==2 ? "CREATE" : padMenu.style ? padSonyButtons[row] : padButtons[row]),UI_CENTER,padCyan,.5f,220);
        } else Pad_Text(320,346,UI_SettingsText("Select a button"),UI_CENTER,padCyan,.45f,220);
    }
    Menu_Draw(&padMenu.menu);
    if(UI_GamepadTestActive()) {
        Pad_Text(320,375,UI_SettingsText("Orange: held | Green: detected"),UI_CENTER,color_white,.4f,570);
        Pad_Text(320,392,UI_SettingsText("Press buttons and move sticks. Escape ends test."),UI_CENTER,color_white,.4f,570);
    } else {
        if(padMenu.testComplete) {
            Com_sprintf(summary,sizeof(summary),UI_SettingsText("Test finished: %d/16 buttons detected"),Pad_TestCount());
            Pad_Text(320,375,summary,UI_CENTER,padCyan,.4f,570);
        } else Pad_Text(320,375,UI_SettingsText(padMenu.style ? "D-pad: navigate | Left/right: change | Cross: select" : "D-pad: navigate | Left/right: change | A: select"),UI_CENTER,color_white,.4f,570);
    }
    if(padMenu.testNeedsApply) Pad_Text(320,409,UI_SettingsText("Enable controller before testing."),UI_CENTER,padPressed,.4f,570);
    else if(padMenu.value[1]==1) {
        qboolean active=trap_Cvar_VariableValue("in_sony") && trap_Cvar_VariableValue("in_joystick");
        Pad_Text(320,409,UI_SettingsText(!active ? "Enable controller before testing." :
            trap_Cvar_VariableValue("in_padConnected") ? "Native PlayStation connected" : "Native PlayStation: connect USB / Bluetooth"),UI_CENTER,padCyan,.4f,570);
    }
}

static void Pad_AddAction(menuaction_s *a,int id,int x,int y,int width) {
    a->generic.type=MTYPE_ACTION; a->generic.id=id;
    a->generic.flags=QMF_PULSEIFFOCUS;
    a->generic.x=x; a->generic.y=y;
    a->generic.callback=Pad_Event;
    a->generic.ownerdraw=id>=PAD_ROW && id<PAD_ROW+PAD_BUTTONS ? Pad_DrawRow : Pad_DrawAction;
    Menu_AddItem(&padMenu.menu,a);
    a->generic.left=x-width/2; a->generic.right=x+width/2;
    a->generic.top=y-3; a->generic.bottom=y+21;
}

void UI_GamepadMenu(void) {
    int i,j,row;
    memset(&padMenu,0,sizeof(padMenu));
    padMenu.menu.fullscreen=qtrue; padMenu.menu.wrapAround=qtrue;
    padMenu.menu.draw=Pad_Draw; padMenu.menu.key=Pad_Key;
    Pad_AddAction(&padMenu.styleButton,PAD_STYLE,189,85,250);
    Pad_AddAction(&padMenu.backendButton,PAD_BACKEND,451,85,250);
    Pad_AddAction(&padMenu.pageButton,PAD_PAGE,189,118,250);
    Pad_AddAction(&padMenu.cursorButton,PAD_CURSOR,451,118,250);
    if(trap_Cvar_VariableValue("com_ascMobile")) padMenu.cursorButton.generic.flags|=QMF_INACTIVE;
    padMenu.initialStyle=padMenu.style=(int)Com_Clamp(0,2,trap_Cvar_VariableValue("ui_padStyle"));
    for(i=0;i<3;i++) padMenu.art[i]=trap_R_RegisterShaderNoMip(padArt[i]);
    for (i=0;i<PAD_BUTTONS;i++) {
        row=padDisplayOrder[i];
        trap_Key_GetBindingBuf(padKeys[row],padMenu.original[row],sizeof(padMenu.original[row]));
        for (j=0;j<(int)ARRAY_LEN(padCommands);j++)
            if (!Q_stricmp(padMenu.original[row],padCommands[j])) break;
        padMenu.initialAction[row]=padMenu.action[row]=j;
        Pad_AddAction(&padMenu.rows[row],PAD_ROW+row,0,0,166);
    }
    for (i=0;i<PAD_SETTINGS;i++)
        padMenu.initialValue[i]=padMenu.value[i]=trap_Cvar_VariableValue(padCvars[i]);
    padMenu.initialValue[1]=padMenu.value[1]=trap_Cvar_VariableValue("in_sony") ? 1 : (padMenu.value[1] ? 0 : 2);
    padMenu.initialValue[7]=padMenu.value[7]=Com_Clamp(0,3,trap_Cvar_VariableValue(padMenu.value[1]==1 ? "in_sonyNo" : padMenu.value[1]==0 ? "in_xinputNo" : "in_joystickNo"));
    Pad_AddAction(&padMenu.backButton,PAD_BACK,130,432,154);
    Pad_AddAction(&padMenu.restoreButton,PAD_DEFAULTS,320,432,154);
    Pad_AddAction(&padMenu.testButton,PAD_TEST,510,432,154);
    Pad_Layout();
    UI_PushMenu(&padMenu.menu);
}
