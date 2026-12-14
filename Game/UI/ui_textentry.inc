/* Engine-independent editor. The input backend publishes connection state,
 * while the UI owns the layout, draft, and commit/cancel behavior. */
enum {
	MR_EDIT_KEY_COUNT = 40,
	MR_EDIT_SYMBOLS = MR_EDIT_KEY_COUNT,
	MR_EDIT_LEFT,
	MR_EDIT_RIGHT,
	MR_EDIT_SHIFT,
	MR_EDIT_DELETE,
	MR_EDIT_SPACE,
	MR_EDIT_APPLY,
	MR_EDIT_CANCEL,
	MR_EDIT_COUNT
};

static const char mrEditLower[] =
	"1234567890" "qwertyuiop" "asdfghjkl\361" "zxcvbnm,.'";
static const char mrEditUpper[] =
	"1234567890" "QWERTYUIOP" "ASDFGHJKL\321" "ZXCVBNM,.'";
static const char mrEditSymbols[] =
	"!@#$%^&*()" "-_+=[]{}<>" ":;\"\\/?|~\x60'" "\341\351\355\363\372\374\347\343\365\340";
typedef char mrEditorKeyCountFits[(sizeof(mrEditLower) == MR_EDIT_KEY_COUNT + 1
	&& sizeof(mrEditUpper) == sizeof(mrEditLower)
	&& sizeof(mrEditSymbols) == sizeof(mrEditLower)) ? 1 : -1];

static struct {
	menuframework_s menu;
	menuaction_s buttons[MR_EDIT_COUNT];
	char draft[256];
	int chatCapacity;
	int repeatKey, repeatTime;
	char *target;
	void (*onApply)(void);
	int capacity;
	int cursor;
	qboolean secret;
	qboolean pad;
	qboolean playstation;
	qboolean upper;
	qboolean symbols;
	qboolean selectAll;
} mrEditor;

static qboolean MR_PadConnected(void) {
	return trap_Cvar_VariableValue("in_padConnected") != 0;
}

qboolean MR_WantsPadEditor(void) {
	char family[16];
	if (!MR_PadConnected()) return qfalse;
	trap_Cvar_VariableStringBuffer("in_lastInputFamily",family,sizeof(family));
	return !strcmp(family,"xbox") || !strcmp(family,"ps");
}

static void MR_EditorClearSelection(void) {
	if (!mrEditor.selectAll) return;
	mrEditor.draft[0] = '\0';
	mrEditor.cursor = 0;
	mrEditor.selectAll = qfalse;
}

static void MR_EditorInsert(int ch) {
	int length;
	if (!((ch >= 32 && ch < 127) || (ch >= 160 && ch < 256))) return;
	MR_EditorClearSelection();
	length = strlen(mrEditor.draft);
	if (length >= mrEditor.capacity - 1) return;
	memmove(mrEditor.draft + mrEditor.cursor + 1,mrEditor.draft + mrEditor.cursor,
		length - mrEditor.cursor + 1);
	mrEditor.draft[mrEditor.cursor++] = (char)ch;
}

static void MR_EditorDelete(qboolean backward) {
	int length = strlen(mrEditor.draft);
	if (mrEditor.selectAll) {
		MR_EditorClearSelection();
		return;
	}
	if (backward) {
		if (!mrEditor.cursor) return;
		--mrEditor.cursor;
	}
	if (mrEditor.cursor < length) {
		memmove(mrEditor.draft + mrEditor.cursor,mrEditor.draft + mrEditor.cursor + 1,
			length - mrEditor.cursor);
	}
}

static const char *MR_EditorKeys(void) {
	if (mrEditor.symbols) return mrEditSymbols;
	return mrEditor.upper ? mrEditUpper : mrEditLower;
}

static void MR_EditorClose(qboolean apply) {
	void (*onApply)(void) = mrEditor.onApply;
	if (mrEditor.chatCapacity) {
		if (apply) trap_Cvar_Set("ui_chatEditorText",mrEditor.draft);
		trap_Cvar_Set("ui_chatEditorState",apply ? "commit" : "cancel");
	} else if (apply) {
		Q_strncpyz(mrEditor.target,mrEditor.draft,mrEditor.capacity);
	}
	UI_PopMenu();
	if (apply && onApply) onApply();
}

static void MR_EditorAction(int id) {
	int length = strlen(mrEditor.draft);
	if (id < MR_EDIT_KEY_COUNT) {
		MR_EditorInsert((unsigned char)MR_EditorKeys()[id]);
		return;
	}
	switch (id) {
	case MR_EDIT_SYMBOLS:
		mrEditor.symbols = !mrEditor.symbols;
		break;
	case MR_EDIT_SHIFT:
		mrEditor.upper = !mrEditor.upper;
		mrEditor.symbols = qfalse;
		break;
	case MR_EDIT_LEFT:
	case MR_EDIT_RIGHT:
		if (mrEditor.selectAll) {
			mrEditor.cursor = id == MR_EDIT_LEFT ? 0 : length;
			mrEditor.selectAll = qfalse;
		} else {
			mrEditor.cursor = (int)Com_Clamp(0,length,mrEditor.cursor + (id == MR_EDIT_LEFT ? -1 : 1));
		}
		break;
	case MR_EDIT_DELETE:
		MR_EditorDelete(qtrue);
		break;
	case MR_EDIT_SPACE:
		MR_EditorInsert(' ');
		break;
	case MR_EDIT_APPLY:
		MR_EditorClose(qtrue);
		break;
	case MR_EDIT_CANCEL:
		MR_EditorClose(qfalse);
		break;
	}
}

static void MR_EditorEvent(void *ptr,int event) {
	if (event == QM_ACTIVATED) MR_EditorAction(((menucommon_s *)ptr)->id);
}

static const char *MR_EditorLabel(int id) {
	switch (id) {
	case MR_EDIT_SYMBOLS:
		return va("%s  %s",mrEditor.playstation ? "L2" : "LT",mrEditor.symbols ? "ABC" : "#+=");
	case MR_EDIT_LEFT:
		return mrEditor.playstation ? "L1  <" : "LB  <";
	case MR_EDIT_RIGHT:
		return mrEditor.playstation ? ">  R1" : ">  RB";
	case MR_EDIT_SHIFT:
		return va("%s  %s",mrEditor.playstation ? "L3" : "LS",mrEditor.upper ? "AA" : "Aa");
	case MR_EDIT_DELETE:
		return va("%s  %s",mrEditor.playstation ? UI_SettingsText("Square") : "X",UI_SettingsText("DELETE"));
	case MR_EDIT_SPACE:
		return va("%s  %s",mrEditor.playstation ? UI_SettingsText("Triangle") : "Y",UI_SettingsText("KEYBOARD SPACE"));
	case MR_EDIT_APPLY:
		return mrEditor.pad ? va("%s  %s",mrEditor.playstation ? "Options" : "Menu",UI_SettingsText(mrEditor.chatCapacity > 49 ? "SEND" : "APPLY"))
			: UI_SettingsText(mrEditor.chatCapacity > 49 ? "SEND" : "APPLY");
	default:
		return UI_SettingsText("CANCEL");
	}
}

static void MR_EditorButtonDraw(void *ptr) {
	menucommon_s *item = ptr;
	float w = item->right - item->left;
	float h = item->bottom - item->top;
	qboolean focus = item->menuPosition == mrEditor.menu.cursor;
	qboolean letter = item->id < MR_EDIT_KEY_COUNT;
	qboolean toggled = (item->id == MR_EDIT_SYMBOLS && mrEditor.symbols)
		|| (item->id == MR_EDIT_SHIFT && mrEditor.upper);
	float size = letter ? .46f : .29f;
	char glyph[2] = {0,0};
	const char *label;
	float width;
	if (letter) {
		glyph[0] = MR_EditorKeys()[item->id];
		label = glyph;
	} else {
		label = MR_EditorLabel(item->id);
	}
	SF_Art(item->left,item->top,w,h,focus ? "selected" : letter ? "mini" : "input",NULL);
	width = SF_TextWidthMode(label,size,qfalse);
	if (width > w-6) width = w-6;
	SF_TextMode(item->left + (w-width)*.5f,item->top + (h-size*32)*.5f,w-6,
		label,size,focus || toggled ? mrGold : mrInk,qfalse);
}

static void MR_EditorAdd(int id,int x,int y,int w,int h) {
	menucommon_s *item = &mrEditor.buttons[id].generic;
	MR_Button(item,x,y,w,h,"");
	item->id = id;
	item->callback = MR_EditorEvent;
	item->ownerdraw = MR_EditorButtonDraw;
	Menu_AddItem(&mrEditor.menu,item);
}

static void MR_EditorLayout(void) {
	int i;
	mrEditor.menu.nitems = 0;
	memset(mrEditor.buttons,0,sizeof(mrEditor.buttons));
	if (mrEditor.pad) {
		for (i=0;i<MR_EDIT_KEY_COUNT;i++) MR_EditorAdd(i,123+(i%10)*39,205+(i/10)*35,36,31);
		MR_EditorAdd(MR_EDIT_SYMBOLS,58,205,61,31);
		MR_EditorAdd(MR_EDIT_LEFT,58,240,61,66);
		MR_EditorAdd(MR_EDIT_SHIFT,58,310,61,66);
		MR_EditorAdd(MR_EDIT_DELETE,514,205,68,31);
		MR_EditorAdd(MR_EDIT_RIGHT,514,240,68,66);
		MR_EditorAdd(MR_EDIT_APPLY,514,310,68,66);
		MR_EditorAdd(MR_EDIT_SPACE,123,345,387,31);
		mrEditor.menu.cursor = 20;
	} else {
		MR_EditorAdd(MR_EDIT_APPLY,336,255,102,32);
		MR_EditorAdd(MR_EDIT_CANCEL,448,255,102,32);
		mrEditor.menu.cursor = 0;
	}
	mrEditor.menu.cursor_prev = mrEditor.menu.cursor;
}

/* On detach, retain the draft and turn the panel into a plain text editor. */
static void MR_EditorUpdateMode(void) {
	if (mrEditor.pad && !MR_PadConnected()) {
		mrEditor.pad = qfalse;
		MR_EditorLayout();
	}
}

static void MR_EditorDrawDraft(float x,float y,float w) {
	char visible[sizeof(mrEditor.draft)],prefix[sizeof(mrEditor.draft)];
	int length = strlen(mrEditor.draft), start = 0, i;
	const float size = .42f;
	float caret;
	SF_Art(x,y,w,37,"input",NULL);
	for (i=0;i<length;i++) visible[i] = mrEditor.secret ? '*' : mrEditor.draft[i];
	visible[length] = '\0';
	memcpy(prefix,visible,mrEditor.cursor);
	prefix[mrEditor.cursor] = '\0';
	while (start < mrEditor.cursor && SF_TextWidthMode(prefix+start,size,qfalse) > w-27) ++start;
	caret = SF_TextWidthMode(prefix+start,size,qfalse);
	while (length > mrEditor.cursor && SF_TextWidthMode(visible+start,size,qfalse) > w-23) {
		visible[--length] = '\0';
	}
	if (mrEditor.selectAll) {
		vec4_t selection = {.08f,.37f,.56f,.8f};
		UI_FillRect(x+10,y+8,SF_TextWidthMode(visible+start,size,qfalse),22,selection);
	}
	SF_TextMode(x+10,y+10,w-22,visible+start,size,mrInk,qfalse);
	if ((uis.realtime / 450) % 2 == 0 || mrEditor.pad) UI_FillRect(x+11+caret,y+8,1,21,mrCyan);
}

static void MR_EditorDraw(void) {
	MR_EditorUpdateMode();
	if (mrEditor.pad && mrEditor.repeatKey && uis.realtime >= mrEditor.repeatTime) {
		if (trap_Key_IsDown(mrEditor.repeatKey)) {
			MR_Navigate(&mrEditor.menu,MR_DirectionKey(mrEditor.repeatKey));
			mrEditor.repeatTime = uis.realtime + 75;
		} else {
			mrEditor.repeatKey = 0;
		}
	}
	if (mrEditor.menu.fullscreen) UI_DrawBackdrop(UI_MenuBackdrop());
	UI_BeginPanelEntrance();
	if (mrEditor.pad) {
		char hint[112];
		const char *mode = mrEditor.symbols ? "KEYBOARD SYMBOLS" : mrEditor.upper ? "KEYBOARD CASE" : "KEYBOARD LETTERS";
		SF_Panel(45,100,550,313,qfalse);
		SF_Text(60,114,357,UI_SettingsText("ON-SCREEN KEYBOARD"),.52f,mrInk);
		SF_Text(430,120,150,UI_SettingsText(mode),.29f,mrCyan);
		MR_EditorDrawDraft(58,149,524);
		Com_sprintf(hint,sizeof(hint),UI_SettingsText("%s Select   %s Cancel"),
			mrEditor.playstation ? UI_SettingsText("Cross") : "A",
			mrEditor.playstation ? UI_SettingsText("Circle") : "B");
		SF_Text(58,389,524,hint,.26f,mrCyan);
	} else {
		SF_Panel(78,147,484,160,qfalse);
		SF_Text(94,164,450,UI_SettingsText("EDIT TEXT"),.49f,mrInk);
		MR_EditorDrawDraft(92,194,456);
		SF_Text(94,267,222,UI_SettingsText("Enter Confirm   Esc Cancel"),.26f,mrCyan);
	}
	Menu_Draw(&mrEditor.menu);
}

static void MR_EditorPaste(void) {
	char text[256] = {0};
	int i;
	trap_GetClipboardData(text,sizeof(text));
	for (i=0;text[i];i++) MR_EditorInsert((unsigned char)text[i]);
}

static sfxHandle_t MR_EditorKey(int key) {
	int rawKey = key;
	MR_EditorUpdateMode();
	if (mrEditor.pad) {
		key = MR_DirectionKey(key);
		if (key == K_UPARROW || key == K_DOWNARROW || key == K_LEFTARROW || key == K_RIGHTARROW) {
			if (mrEditor.repeatKey == rawKey && trap_Key_IsDown(rawKey)) return menu_null_sound;
			mrEditor.repeatKey = rawKey;
			mrEditor.repeatTime = uis.realtime + 300;
		}
	}
	switch (key) {
	case K_ESCAPE:
	case K_MOUSE2:
		MR_EditorClose(qfalse);
		return menu_out_sound;
	case K_BACKSPACE:
		MR_EditorDelete(qtrue);
		return menu_move_sound;
	case K_DEL:
	case K_KP_DEL:
		MR_EditorDelete(qfalse);
		return menu_move_sound;
	case K_HOME:
	case K_KP_HOME:
	case K_END:
	case K_KP_END:
		mrEditor.selectAll = qfalse;
		mrEditor.cursor = key == K_HOME || key == K_KP_HOME ? 0 : strlen(mrEditor.draft);
		return menu_move_sound;
	case K_INS:
	case K_KP_INS:
		if (trap_Key_IsDown(K_SHIFT)) MR_EditorPaste();
		return menu_null_sound;
	}
	if (key & K_CHAR_FLAG) {
		int ch = key & ~K_CHAR_FLAG;
		if (ch == 1) mrEditor.selectAll = qtrue;
		else if (ch == 22) MR_EditorPaste();
		else MR_EditorInsert(ch);
		return menu_null_sound;
	}
	if (mrEditor.pad) {
		int action;
		switch (key) {
		case K_JOY16: action = MR_EDIT_SYMBOLS; break;
		case K_JOY9: action = MR_EDIT_SHIFT; break;
		case K_JOY5: action = MR_EDIT_LEFT; break;
		case K_JOY6: action = MR_EDIT_RIGHT; break;
		case K_JOY3: action = MR_EDIT_DELETE; break;
		case K_JOY4: action = MR_EDIT_SPACE; break;
		case K_JOY8: action = MR_EDIT_APPLY; break;
		default:
			if (MR_Navigate(&mrEditor.menu,key)) return menu_move_sound;
			return Menu_DefaultKey(&mrEditor.menu,key);
		}
		MR_EditorAction(action);
		return menu_move_sound;
	}
	if (key == K_LEFTARROW || key == K_RIGHTARROW || key == K_KP_LEFTARROW || key == K_KP_RIGHTARROW) {
		MR_EditorAction(key == K_LEFTARROW || key == K_KP_LEFTARROW ? MR_EDIT_LEFT : MR_EDIT_RIGHT);
		return menu_move_sound;
	}
	return Menu_DefaultKey(&mrEditor.menu,key);
}

static void MR_EditOpenInternal(char *target,int capacity,qboolean secret,qboolean chat) {
	char family[16];
	if (!target || capacity < 1) return;
	memset(&mrEditor,0,sizeof(mrEditor));
	mrEditor.target = chat ? NULL : target;
	mrEditor.chatCapacity = chat ? capacity : 0;
	mrEditor.capacity = capacity < sizeof(mrEditor.draft) ? capacity : sizeof(mrEditor.draft);
	mrEditor.secret = secret;
	mrEditor.pad = MR_WantsPadEditor();
	trap_Cvar_VariableStringBuffer("in_lastInputFamily",family,sizeof(family));
	mrEditor.playstation = !strcmp(family,"ps");
	Q_strncpyz(mrEditor.draft,target,mrEditor.capacity);
	mrEditor.cursor = strlen(mrEditor.draft);
	mrEditor.menu.fullscreen = !chat && !UI_HasLiveBackdrop();
	mrEditor.menu.wrapAround = qtrue;
	mrEditor.menu.draw = MR_EditorDraw;
	mrEditor.menu.key = MR_EditorKey;
	MR_EditorLayout();
	UI_PushMenu(&mrEditor.menu);
	Menu_SetCursor(&mrEditor.menu,mrEditor.pad ? 20 : 0);
}


void MR_EditOpen(char *target,int capacity,qboolean secret) {
	MR_EditOpenInternal(target,capacity,secret,qfalse);
}

void MR_EditOpenWithApply(char *target,int capacity,void (*onApply)(void)) {
	MR_EditOpen(target,capacity,qfalse);
	mrEditor.onApply = onApply;
}

static void MR_ChatEditorOpen(void) {
	char draft[MAX_SAY_TEXT];
	int capacity = (int)trap_Cvar_VariableValue("ui_chatEditorCapacity");
	if (!MR_WantsPadEditor() || capacity < 1 || capacity > sizeof(draft)) return;
	trap_Cvar_VariableStringBuffer("ui_chatEditorText",draft,sizeof(draft));
	MR_EditOpenInternal(draft,capacity,qfalse,qtrue);
	trap_Key_SetCatcher(trap_Key_GetCatcher() | KEYCATCH_MESSAGE);
	trap_Cvar_Set("ui_chatEditorState","open");
}
