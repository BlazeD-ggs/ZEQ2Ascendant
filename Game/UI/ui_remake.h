#ifndef UI_REMAKE_H
#define UI_REMAKE_H
extern vec4_t mrInk,mrCyan,mrGold,sfGreen;
void MR_Slate(float x,float y,float w,float h,qboolean selected);
void MR_SettingsFrame(const char *heading);
void MR_SettingsBackdrop(void);
void MR_SettingsBox(menucommon_s *item,const char *label,qboolean active);
void MR_SettingsTabs(menuframework_s *menu,menuaction_s *tabs,
	void (*event)(void *,int),void (*draw)(void *));
int MR_PadFamily(void);
void UI_CameraReleaseArrow(int key);
void UI_RosterReleaseArrow(int key);
void MR_TabHints(float x,float y,float width);
void MR_Text(float x,float y,float width,const char *text,float scale,float *color);
void MR_Panel(float x,float y,float w,float h,qboolean selected);
void MR_Background(const char *title);
void MR_Hints(void);
void MR_Control(void *ptr);
void MR_Button(menucommon_s *item,int x,int y,int w,int h,const char *label);
qboolean MR_Contains(const char *value,const char *query);
qboolean MR_WantsPadEditor(void);
void MR_EditOpen(char *target,int capacity,qboolean secret);
qboolean MR_Horizontal(menuframework_s *menu,int key);
qboolean MR_Navigate(menuframework_s *menu,int key);
void SF_Art(float x,float y,float w,float h,const char *name,const float *color);
void SF_Text(float x,float y,float width,const char *text,float size,float *color);
float SF_TextWidth(const char *text,float size);
void SF_Panel(float x,float y,float w,float h,qboolean selected);
void SF_Line(float x,float y,float width);
void SF_Icon(float x,float y,float size,const char *name,float *ink);
qboolean SF_Focused(const menucommon_s *item);
void SF_ButtonFace(const menucommon_s *item,qboolean active);
void SF_Toggle(float x,float y,qboolean on);
void SF_Control(void *ptr);
void SF_Button(menucommon_s *item,int x,int y,int w,int h,const char *label);
void SF_Background(const char *title);
void SF_Steps(int active);
void SF_ClipQuad(float x,float y,float w,float h,float s1,float t1,float s2,float t2,
                 qhandle_t shader,float left,float right);
void SF_ClipText(float x,float y,float width,const char *text,float size,float *color,float left,float right);
#endif
