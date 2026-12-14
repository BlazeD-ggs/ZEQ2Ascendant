#include "ascendant_uniforms.h"

/* Folder IDs never become paths unless they satisfy this narrow grammar. */
qboolean Asc_UniformId(const char *s){int i;if(!s||!s[0])return qfalse;for(i=0;s[i];i++){if(i>=16)return qfalse;if(!((s[i]>='a'&&s[i]<='z')||(s[i]>='0'&&s[i]<='9')||s[i]=='_'))return qfalse;}return qtrue;}
qboolean Asc_UniformOnlyChange(const char *a,const char *b){
 const char *x=strchr(a,'/'),*y=strchr(b,'/');int n;
 if(!x||!y)return qfalse;n=x-a;if(y-b!=n||Q_stricmpn(a,b,n))return qfalse;
 x++;y++;
 if(strcmp(x,"default")&&(Q_stricmpn(x,"uniform_",8)||!Asc_UniformId(x+8)))return qfalse;
 if(strcmp(y,"default")&&(Q_stricmpn(y,"uniform_",8)||!Asc_UniformId(y+8)))return qfalse;
 return strcmp(x,y)!=0;
}

#if defined(ASC_UNIFORM_ENGINE)
#define ASC_UNIFORM_OPEN(path, handle) FS_FOpenFileRead(path, handle, qfalse)
#define ASC_UNIFORM_READ FS_Read
#define ASC_UNIFORM_CLOSE FS_FCloseFile
#else
#define ASC_UNIFORM_OPEN(path, handle) trap_FS_FOpenFile(path, handle, FS_READ)
#define ASC_UNIFORM_READ trap_FS_Read
#define ASC_UNIFORM_CLOSE trap_FS_FCloseFile
#endif

static qboolean Asc_UniformCharacterId(const char *name) {
 int i;
 for(i=0;name[i];i++) {
  char c=name[i];
  if(i>=MAX_QPATH-1 || !(Q_isalpha(c) || (c>='0'&&c<='9') || c=='_' || c=='-' || c=='(' || c==')'))
   return qfalse;
 }
 return i>0;
}

qboolean Asc_UniformExists(const char *path) {
 return ASC_UNIFORM_OPEN(path,NULL)>0;
}

qboolean Asc_UniformRootFile(const ascUniform_t *uniform, const char *file, char *path) {
 if(!uniform->folder[0]) return qfalse;
 Com_sprintf(path,ASC_UNIFORM_PATH,"%s/%s",uniform->folder,file);
 return Asc_UniformExists(path);
}

qboolean Asc_UniformTierFile(const ascUniform_t *uniform, int tier, const char *file, char *path) {
 if(!uniform->folder[0]) return qfalse;
 Com_sprintf(path,ASC_UNIFORM_PATH,"%s/tier%d/%s",uniform->folder,tier,file);
 return Asc_UniformExists(path);
}

void Asc_ResolveUniform(ascUniform_t *uniform, const char *model, const char *skin) {
 char path[ASC_UNIFORM_PATH], data[512], *cursor, *token;
 fileHandle_t file=0;
 int length;
 memset(uniform,0,sizeof(*uniform));
 Q_strncpyz(uniform->character,model,sizeof(uniform->character));
 if(Q_stricmpn(skin,"uniform_",8) || !Asc_UniformId(skin+8) || !Asc_UniformCharacterId(model)) return;
 Com_sprintf(uniform->folder,sizeof(uniform->folder),"players/%s/uniforms/%s",model,skin+8);
 Com_sprintf(path,sizeof(path),"%s/uniform.cfg",uniform->folder);
 length=ASC_UNIFORM_OPEN(path,&file);
 if(!file) return;
 if(length<=0 || length>=sizeof(data)) {
  ASC_UNIFORM_CLOSE(file);
  return;
 }
 ASC_UNIFORM_READ(data,length,file);
 ASC_UNIFORM_CLOSE(file);
 data[length]=0;
 cursor=data;
 token=COM_Parse(&cursor);
 if(Q_stricmp(token,"character")) return;
 token=COM_ParseExt(&cursor,qfalse);
 if(!Asc_UniformCharacterId(token) || !Q_stricmp(token,model)) return;
 Com_sprintf(path,sizeof(path),"players/%s/tier1/tier.cfg",token);
 if(!Asc_UniformExists(path)) return;
 Com_sprintf(path,sizeof(path),"players/%s/animation.cfg",token);
 if(!Asc_UniformExists(path)) return;
 Q_strncpyz(uniform->character,token,sizeof(uniform->character));
 uniform->linked=qtrue;
}

void Asc_ResolveUniformIdentity(ascUniform_t *uniform, const char *identity) {
 char model[MAX_QPATH], *skin;
 Q_strncpyz(model,identity,sizeof(model));
 skin=strchr(model,'/');
 if(skin)*skin++=0;
 Asc_ResolveUniform(uniform,model,skin?skin:"default");
}

/* A one-piece body is preferred. A complete segmented set can replace a
 * one-piece character; segmented characters can also override individual parts. */
qboolean Asc_UniformPart(const ascUniform_t *uniform, int tier, const char *part, char *path) {
 char file[24];
 Com_sprintf(file,sizeof(file),"%s.iqm",part);
 if(Asc_UniformTierFile(uniform,tier,file,path)) return qtrue;
 Com_sprintf(file,sizeof(file),"%s.md3",part);
 return Asc_UniformTierFile(uniform,tier,file,path);
}

qboolean Asc_UniformSegmented(const ascUniform_t *uniform, int tier) {
 char path[ASC_UNIFORM_PATH];
 return Asc_UniformPart(uniform,tier,"lower",path) && Asc_UniformPart(uniform,tier,"upper",path)
  && Asc_UniformPart(uniform,tier,"head",path);
}

qboolean Asc_UniformChangesGameplay(const ascUniform_t *uniform) {
 char path[ASC_UNIFORM_PATH];
 int tier;
 if(uniform->linked || Asc_UniformRootFile(uniform,"default.phys",path)) return qtrue;
 for(tier=1;tier<=8;tier++)
  if(Asc_UniformTierFile(uniform,tier,"tier.cfg",path)) return qtrue;
 return qfalse;
}

#undef ASC_UNIFORM_OPEN
#undef ASC_UNIFORM_READ
#undef ASC_UNIFORM_CLOSE
