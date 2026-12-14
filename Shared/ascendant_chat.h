#ifndef ASCENDANT_CHAT_H
#define ASCENDANT_CHAT_H
enum { ASC_CHAT_GLOBAL, ASC_CHAT_TEAM, ASC_CHAT_PRIVATE, ASC_CHAT_GROUP };
static const char *Asc_ChatBadge(int relation) {
	return relation==2?"[+]":relation==3?"[-]":relation==1?"[.]":"";
}
static const char *Asc_ChatChannelBadge(int channel,int relation) {
	if (channel == ASC_CHAT_GLOBAL && (relation == 1 || relation == 3)) return "";
	return Asc_ChatBadge(relation);
}
/* Protocol fields are always quoted: remove escapes/control bytes, not user
 * punctuation such as semicolons. No text is ever fed to a command buffer. */
static void Asc_ChatClean(char *out,int capacity,const char *in) {
	int i=0;unsigned char c;
	while(*in && i<capacity-1) {
		c=(unsigned char)*in++;
		if(c<32 || c==127) {out[i++]=' ';continue;}
		out[i++]=c=='"'?'\'':(c=='\\'?'/':c);
	}
	out[i]=0;
}
static int Asc_ChatId(const char *text) {
	int n=0;if(!text || !*text) return -1;
	while(*text) {if(*text<'0'||*text>'9'||n>10000000) return -1;n=n*10+*text++-'0';}
	return n;
}
#endif
