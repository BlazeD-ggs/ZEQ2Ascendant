#ifndef ASC_CLAN_TAG_H
#define ASC_CLAN_TAG_H

#define ASC_CLAN_KEY "asc_clan"
#define ASC_CLAN_MAX 8
#define ASC_DISPLAY_NAME_SIZE 36

/* A tag has no Quake color escapes or userinfo delimiters. The brackets are
 * added by presentation, so typing the clan's wrapped form also works. */
static void Asc_CleanClanTag(const char *input,char tag[ASC_CLAN_MAX+1]){
 int n=0;
 unsigned char c;
 while(*input && n<ASC_CLAN_MAX){
  c=(unsigned char)*input++;
  if((c>='A'&&c<='Z') || (c>='a'&&c<='z') || (c>='0'&&c<='9')
     || c=='*' || c=='_' || c=='-' || c=='+' || c=='.')tag[n++]=c;
 }
 tag[n]=0;
}

static void Asc_FormatClanName(const char *name,const char *input,char *out,int size){
 char tag[ASC_CLAN_MAX+1];
 Asc_CleanClanTag(input,tag);
 if(tag[0]){
  char prefix[ASC_CLAN_MAX+4];
  Com_sprintf(prefix,sizeof(prefix),"[%s] ",tag);
  Q_strncpyz(out,prefix,size);
  Q_strcat(out,size,name);
 } else Q_strncpyz(out,name,size);
}

#endif
