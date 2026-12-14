/* Last *used* device, separate from the selected controller drawing. */
static qboolean ascLastPad;
static int ascHintGeneration, ascHintSeen=-1, ascHintStyle=-1;
static const char *CL_AscPadKey(int key,qboolean ps) {
	switch(key) {
	case K_JOY1:return ps?"Cross":"A"; case K_JOY2:return ps?"Circle":"B";
	case K_JOY3:return ps?"Square":"X"; case K_JOY4:return ps?"Triangle":"Y";
	case K_JOY5:return ps?"L1":"LB"; case K_JOY6:return ps?"R1":"RB";
	case K_JOY7:return ps?"Share":"View"; case K_JOY8:return ps?"Options":"Menu";
	case K_JOY9:return ps?"L3":"LS"; case K_JOY10:return ps?"R3":"RS";
	case K_JOY16:return ps?"L2":"LT"; case K_JOY17:return ps?"R2":"RT";
	case K_JOY29:return "D-pad Up";case K_JOY30:return "D-pad Right";
	case K_JOY31:return "D-pad Down";case K_JOY32:return "D-pad Left";
	default:return Key_KeynumToString(key);
	}
}
void CL_AscInputEvent(qboolean pad) {
	int i,a,style;const char *bind,*label; qboolean ps;
	static const char *actions[]={"+button12","+button9","+button14","messagemode","weapprev","weapnext"};
	static const char *cvars[]={"in_hintExplore","in_hintZanzoken","in_hintSoar","in_hintChat","in_hintPrevTechnique","in_hintNextTechnique"};
	style=Cvar_VariableIntegerValue("ui_padStyle");
	if(Cvar_VariableIntegerValue("in_sony") && Cvar_VariableIntegerValue("in_padConnected"))style=1;
	if(ascLastPad==pad && ascHintSeen==ascHintGeneration && ascHintStyle==style) return;
	ascLastPad=pad;ascHintSeen=ascHintGeneration;ascHintStyle=style;
	ps=style>0 || Cvar_VariableIntegerValue("in_xinput")==2;
	Cvar_Get("in_lastInputFamily","keyboard",CVAR_ROM);
	Cvar_Set("in_lastInputFamily",pad?(ps?"ps":"xbox"):"keyboard");
	for(a=0;a<6;a++) {
		label="--";
		for(i=0;i<MAX_KEYS;i++) {
			if(pad != (i>=K_JOY1 && i<=K_JOY32)) continue;
			bind=Key_GetBinding(i);
			if(bind && (!Q_stricmp(bind,actions[a]) || (a==2 && !Q_stricmp(bind,"+asc_flight")))) {
				label=pad?CL_AscPadKey(i,ps):Key_KeynumToString(i);break;
			}
		}
		Cvar_Get(cvars[a],"--",CVAR_ROM);Cvar_Set(cvars[a],label);
	}
}
