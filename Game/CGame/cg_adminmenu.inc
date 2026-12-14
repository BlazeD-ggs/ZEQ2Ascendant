/* Only private reliable commands from the connected server reach this bridge. */
static void CG_AdminMenuResponse(void){
 char arg[1024],kind[32],expected[24];int nonce,i;
 trap_Argv(1,arg,sizeof(arg));nonce=atoi(arg);trap_Cvar_VariableStringBuffer("ui_adminNonce",expected,sizeof(expected));
 if(nonce!=atoi(expected)||nonce<=0)return;
 trap_Argv(2,kind,sizeof(kind));trap_Argv(3,arg,sizeof(arg));
 if(!strcmp(kind,"begin")){
  for(i=0;i<MAX_CLIENTS;i++)trap_Cvar_Set(va("ui_adminPlayer%d",i),"");
  trap_Cvar_Set("ui_adminSnapshot",arg);trap_Cvar_Set("ui_adminSnapshotNonce",va("%d",nonce));trap_Cvar_Set("ui_adminMessage","");
 }else if(!strcmp(kind,"done"))trap_Cvar_Set("ui_adminState","ready");
 else if(!strcmp(kind,"rows")){
  trap_Argv(3,arg,sizeof(arg));i=atoi(arg);trap_Argv(4,arg,sizeof(arg));if(i>=0&&i<MAX_CLIENTS)trap_Cvar_Set(va("ui_adminPlayer%d",i),arg);
  trap_Argv(5,arg,sizeof(arg));i=atoi(arg);trap_Argv(6,arg,sizeof(arg));if(i>=0&&i<MAX_CLIENTS)trap_Cvar_Set(va("ui_adminPlayer%d",i),arg);
 }else if(!Q_strncmp(kind,"row",3)){
  i=atoi(kind+3);if(i>=0&&i<MAX_CLIENTS)trap_Cvar_Set(va("ui_adminPlayer%d",i),arg);
 }else if(!strcmp(kind,"lobbyerror")){trap_Cvar_Set("ui_adminMessage",arg);trap_Cvar_Set("ui_adminState","ready");}
 else if(!strcmp(kind,"error")){trap_Cvar_Set("ui_adminMessage",arg);if(!strcmp(arg,"ADMIN PASSWORD REJECTED"))trap_Cvar_Set("ui_adminState","error");}
 else if(!strcmp(kind,"message"))trap_Cvar_Set("ui_adminMessage",arg);
}
