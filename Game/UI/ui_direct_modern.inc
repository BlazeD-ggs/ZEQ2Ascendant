/* Direct connection shares the server-flow controls and original background. */
#include "ui_remake.h"
static struct {menuframework_s menu;menuaction_s address,port,back,connect;char host[81],service[6],error[96];} direct;
static qboolean Direct_Valid(void){
 int i,port=0;
 if(!direct.host[0]){Q_strncpyz(direct.error,"ENTER A SERVER ADDRESS",sizeof(direct.error));return qfalse;}
 for(i=0;direct.host[i];i++){int c=(unsigned char)direct.host[i];if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='.'||c=='-'||c=='_'||c==':'||c=='['||c==']'||c=='%')){Q_strncpyz(direct.error,"INVALID SERVER ADDRESS",sizeof(direct.error));return qfalse;}}
 for(i=0;direct.service[i];i++){if(direct.service[i]<'0'||direct.service[i]>'9'){port=0;break;}port=port*10+direct.service[i]-'0';}
 if(port<1||port>65535){Q_strncpyz(direct.error,"PORT MUST BE BETWEEN 1 AND 65535",sizeof(direct.error));return qfalse;}
 direct.error[0]=0;return qtrue;
}
static void Direct_Save(void){trap_Cvar_Set("ui_directAddress",direct.host);trap_Cvar_Set("ui_directPort",direct.service);}
static void Direct_Event(void *ptr,int event){
 int id=((menucommon_s*)ptr)->id;if(event!=QM_ACTIVATED)return;direct.error[0]=0;
 if(id==1){MR_EditOpen(direct.host,sizeof(direct.host),qfalse);return;}
 if(id==2){MR_EditOpen(direct.service,sizeof(direct.service),qfalse);return;}
 if(id==3){Direct_Save();UI_PopMenu();return;}
 if(id==4&&Direct_Valid()){char command[128];Com_sprintf(command,sizeof(command),"connect \"%s:%d\"\n",direct.host,atoi(direct.service));Direct_Save();UI_ForceMenuOff();trap_Cmd_ExecuteText(EXEC_APPEND,command);}
}
static sfxHandle_t Direct_Key(int key){
 if(key==K_ESCAPE||key==K_MOUSE2||key==K_JOY2){Direct_Save();UI_PopMenu();return menu_out_sound;}
 if(MR_Navigate(&direct.menu,key))return menu_move_sound;
 return Menu_DefaultKey(&direct.menu,key);
}
static void Direct_Item(void *ptr){
 menucommon_s *g=ptr;const char *value=g->id==1?(direct.host[0]?direct.host:"server.example.com"):g->id==2?direct.service:UI_SettingsText(g->id==3?"BACK":"CONNECT");
 SF_Art(g->left,g->top,g->right-g->left,g->bottom-g->top,g->parent->cursor==g->menuPosition?"selected":g->id==4?"outline":"input",NULL);
 SF_Text(g->left+10,g->top+9,g->right-g->left-(g->id==4?34:20),value,.34f,mrInk);
 if(g->id==4)SF_Icon(g->right-22,g->top+9,12,"chevron",mrGold);
}
static void Direct_Add(menuaction_s *a,int id,int x,int y,int w,int h,const char *label){SF_Button(&a->generic,x,y,w,h,label);a->generic.id=id;a->generic.callback=Direct_Event;a->generic.ownerdraw=Direct_Item;Menu_AddItem(&direct.menu,a);}
static void Direct_Draw(void){
 SF_Background("DIRECT CONNECTION");SF_Panel(148,110,344,282,qfalse);
 UI_DrawRect(173,127,8,8,mrCyan);UI_FillRect(176,135,1,9,mrCyan);UI_FillRect(166,144,23,1,mrCyan);UI_FillRect(166,144,1,6,mrCyan);UI_FillRect(188,144,1,6,mrCyan);UI_DrawRect(162,150,8,8,mrCyan);UI_DrawRect(184,150,8,8,mrCyan);
 SF_Text(208,126,265,UI_SettingsText("Connect to a server"),.46f,mrInk);
 SF_Text(208,148,265,UI_SettingsText("Enter the address and port."),.27f,mrCyan);SF_Line(170,173,300);
 SF_Text(172,187,296,UI_SettingsText("IP address or hostname"),.32f,mrInk);
 SF_Text(172,258,68,UI_SettingsText("Port"),.32f,mrInk);
 SF_Text(172,302,296,UI_SettingsText("The usual port is 27960."),.26f,mrCyan);SF_Line(170,326,300);
 Menu_Draw(&direct.menu);
 if(direct.error[0])SF_Text(148,403,344,UI_SettingsText(direct.error),.28f,mrGold);
}
void SpecifyServer_Cache(void){}
void SpecifyServer_MenuInit(void){
 memset(&direct,0,sizeof(direct));direct.menu.fullscreen=qtrue;direct.menu.wrapAround=qtrue;direct.menu.draw=Direct_Draw;direct.menu.key=Direct_Key;
 trap_Cvar_Register(NULL,"ui_directAddress","",CVAR_ARCHIVE);trap_Cvar_Register(NULL,"ui_directPort","27960",CVAR_ARCHIVE);
 trap_Cvar_VariableStringBuffer("ui_directAddress",direct.host,sizeof(direct.host));trap_Cvar_VariableStringBuffer("ui_directPort",direct.service,sizeof(direct.service));
 Direct_Add(&direct.address,1,172,208,296,32,"IP address or hostname");Direct_Add(&direct.port,2,247,251,108,32,"Port");
 Direct_Add(&direct.back,3,172,342,100,32,"BACK");Direct_Add(&direct.connect,4,322,342,146,32,"CONNECT");
}
void UI_SpecifyServerMenu(void){SpecifyServer_MenuInit();UI_PushMenu(&direct.menu);}
