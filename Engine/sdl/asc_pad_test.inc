#include "../../Shared/ascendant_pad_test.h"
/* Only publish during an explicit, bounded UI test. No archived preferences,
 * game actions or keyboard/mouse keys are used to fabricate this snapshot. */
static void IN_PadTestPublish(unsigned int buttons,int lx,int ly,int rx,int ry,int lt,int rt) {
    static int previousDeadline;
    static unsigned int seen;
    int now=Sys_Milliseconds(),deadline=Cvar_VariableIntegerValue("ui_padTestUntil");
    static int previousX,previousY;
    int cursor=(Key_GetCatcher()&KEYCATCH_UI) && Cvar_VariableIntegerValue("ui_padCursor");
    int x=cursor ? lx : 0,y=cursor ? ly : 0;
    if(x!=previousX || y!=previousY) {
        previousX=x;previousY=y;
        Cvar_SetValue("in_menuStickX",x);Cvar_SetValue("in_menuStickY",y);
        if(x || y)CL_AscInputEvent(qtrue);
    }
    if(!(Key_GetCatcher()&KEYCATCH_UI) || !Asc_PadTestRemaining(deadline,now)) return;
    if(previousDeadline!=deadline) {previousDeadline=deadline;seen=0;}
    seen|=buttons;
    Cvar_SetValue("in_padTestButtons",buttons);
    Cvar_SetValue("in_padTestSeen",seen);
    Cvar_SetValue("in_padTestLX",lx);Cvar_SetValue("in_padTestLY",ly);
    Cvar_SetValue("in_padTestRX",rx);Cvar_SetValue("in_padTestRY",ry);
    Cvar_SetValue("in_padTestLT",lt);Cvar_SetValue("in_padTestRT",rt);
    Cvar_SetValue("in_padTestTime",now);
}
