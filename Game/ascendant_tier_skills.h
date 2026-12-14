/* Only Studio characters with a published tier skill manifest opt in. */
typedef struct {
 char directory[ASC_UNIFORM_PATH];
 int active;
} ascTierSkills_t;

static void Asc_InitTierSkills(ascTierSkills_t *set,const char *root) {
 char path[ASC_UNIFORM_PATH], *slash;
 set->active=0;
 Q_strncpyz(path,root,sizeof(path));
 slash=path+strlen(path);
 while (slash>path && *slash!='/') --slash;
 if (*slash!='/') slash=NULL;
 if (slash) *slash=0;
 set->directory[0]=0;
 if (slash && Asc_UniformExists(va("%s/studio_tiers.cfg",path)))
  Q_strncpyz(set->directory,path,sizeof(set->directory));
}

static qboolean Asc_SelectTierSkills(ascTierSkills_t *set,int tier,const char *extension,char *path) {
 if (!set->directory[0] || tier<0 || tier>=ASC_TIER_COUNT || set->active==tier) return qfalse;
 set->active=tier;
 if (tier) {
  Com_sprintf(path,ASC_UNIFORM_PATH,"%s/tier%d/default.%s",set->directory,tier+1,extension);
  if (Asc_UniformExists(path)) return qtrue;
 }
 Com_sprintf(path,ASC_UNIFORM_PATH,"%s/default.%s",set->directory,extension);
 return qtrue;
}
