/* Illustrated frames contain no data or language. All content is rendered
 * live, in physical pixels, so glyphs and portraits retain their aspect. */
#include "cg_hud_layout.h"
#include "../../Shared/asc_profile_rank.h"
static qhandle_t ascHudPlayerStatus,ascHudRadar,ascHudScore,ascHudTierSelector;
static qhandle_t ascHudRanks[AP_RANK_FAMILIES*AP_RANK_DIVISIONS];
static const vec4_t ascHudCyan={.06f,.84f,1,1},ascHudGold={1,.77f,.15f,1};
static const vec4_t ascHudInk={.93f,.97f,1,1},ascHudEmpty={.008f,.025f,.05f,1};
static ascHudLayout_t CG_CompactLayout(int rows) {
 static ascHudLayout_t cached[5];
 static int widths[5],heights[5];
 int width=cgs.glconfig.vidWidth,height=cgs.glconfig.vidHeight;
 if(rows<0)rows=0;
 if(rows>4)rows=4;
 if(widths[rows]!=width || heights[rows]!=height){
  cached[rows]=ASC_HudLayout(width,height,rows);
  widths[rows]=width;heights[rows]=height;
 }
 return cached[rows];
}
float CG_CompactHUDScale(void) {
 return CG_CompactLayout(0).scale;
}
void CG_CompactHUDPrecache(void) {
 int i;
 ascHudPlayerStatus=trap_R_RegisterShaderNoMip("interface/ascendant/compact-v5/player-status-frame.png");
 ascHudRadar=trap_R_RegisterShaderNoMip("interface/ascendant/compact-v5/radar.png");
 ascHudScore=trap_R_RegisterShaderNoMip("interface/ascendant/compact-v5/score.png");
 ascHudTierSelector=trap_R_RegisterShaderNoMip("interface/ascendant/compact-v5/tier_selector.png");
 for(i=0;i<AP_RANK_FAMILIES*AP_RANK_DIVISIONS;i++)
  ascHudRanks[i]=trap_R_RegisterShaderNoMip(va(AP_RANK_IMAGE,i));
}
static void CH_Pic(float x,float y,float w,float h,qhandle_t shader) {
 trap_R_SetColor(NULL);trap_R_DrawStretchPic(x,y,w,h,0,0,1,1,shader);
}
static void CH_Fill(float x,float y,float w,float h,const float *color) {
 if(w<=0||h<=0)return;
 trap_R_SetColor(color);trap_R_DrawStretchPic(x,y,w,h,0,0,0,0,cgs.media.whiteShader);trap_R_SetColor(NULL);
}
static void CH_Text(float x,float y,float h,float w,int centered,const char *text,const float *color) {
 CG_DrawHudTextPixels(x,y,h,w,centered,text,color);
}
static void CH_GaugeSegment(ascHudRect_t gauge,float from,float to,const float *color) {
 CH_Fill(gauge.x+gauge.w*from,gauge.y,gauge.w*(to-from),gauge.h,color);
}

static void CH_Gauge(ascHudRect_t gauge,playerState_t *ps,qboolean enemy) {
 const vec4_t power={.04f,.57f,.87f,1},dull={.03f,.08f,.14f,1},fatigueColor={.23f,.29f,.36f,1};
 const vec4_t limit={.34f,.105f,.13f,1},beyond={.9f,.5f,0,1},healthColor={.8f,.2f,.2f,1};
 const vec4_t overlap={.50f,.16f,.16f,1},healthFatigue={1,.4f,.2f,1};
 const vec4_t rivalPower={0,.61f,1,1},rivalDull={.18f,.28f,.35f,1},rivalLimit={1,.1f,0,1};
 const vec4_t tick={.015f,.035f,.075f,.68f};
 float maximum=ps->powerLevel[plMaximum],current,fatigue,health;
 int i;

 CH_GaugeSegment(gauge,0,1,enemy?rivalDull:dull);
 if(maximum<=0) return;
 current=Com_Clamp(0,1,ps->powerLevel[plCurrent]/maximum);
 fatigue=Com_Clamp(0,1,ps->powerLevel[plFatigue]/maximum);
 health=Com_Clamp(0,1,ps->powerLevel[plHealth]/maximum);
 CH_GaugeSegment(gauge,0,current,enemy?rivalPower:power);
 if(!enemy) CH_GaugeSegment(gauge,fatigue,1,fatigueColor);
 CH_GaugeSegment(gauge,health,1,enemy?rivalLimit:limit);
 if(!enemy){
  CH_GaugeSegment(gauge,fatigue,current,beyond);
  CH_GaugeSegment(gauge,health,fatigue,overlap);
 }
 CH_GaugeSegment(gauge,health,current,healthColor);
 if(!enemy&&current>fatigue&&fatigue>health) CH_GaugeSegment(gauge,fatigue,current,healthFatigue);
 for(i=1;i<10;i++)
  CH_Fill(gauge.x+gauge.w*i/10.0f,gauge.y,1,gauge.h,tick);
}
static void CH_TierMarkers(ascHudRect_t gauge,float s,playerState_t *ps,clientInfo_t *ci) {
 tierConfig_cg *t;float low=32767,high=0,x=gauge.x,w=gauge.w;int current=ps->powerLevel[plTierCurrent];
 if(ps->powerLevel[plMaximum]<=0)return;
 if(current){
 t=&ci->tierConfig[ci->tierCurrent];
 if(t->sustainCurrent>0&&t->sustainCurrent<low)low=t->sustainCurrent;
 if(t->sustainFatigue>0&&t->sustainFatigue<low)low=t->sustainFatigue;
 if(t->sustainHealth>0&&t->sustainHealth<low)low=t->sustainHealth;
 if(t->sustainMaximum>0&&t->sustainMaximum<low)low=t->sustainMaximum;
 if(low<32767 && low<ps->powerLevel[plMaximum])CH_Pic(x+w*low/ps->powerLevel[plMaximum]-3*s,gauge.y-2*s,6*s,14*s,cgs.media.markerDescendShader);
 }
 if(current<ps->powerLevel[plTierTotal]){
 t=&ci->tierConfig[ci->tierCurrent+1];
 if(t->requirementCurrent>high)high=t->requirementCurrent;
 if(t->requirementFatigue>high)high=t->requirementFatigue;
 if(t->requirementHealth>high)high=t->requirementHealth;
 if(t->requirementMaximum>high)high=t->requirementMaximum;
 if(high>0&&high<ps->powerLevel[plMaximum])CH_Pic(x+w*high/ps->powerLevel[plMaximum]-3*s,gauge.y-2*s,6*s,14*s,cgs.media.markerAscendShader);
 }
 if(ps->powerLevel[plCurrent]==ps->powerLevel[plMaximum]&&(ps->bitFlags&usingAlter))CH_Pic(x+w-9*s,gauge.y,9*s,gauge.h,cgs.media.breakLimitShader);
}
enum { CH_ZANZOKEN, CH_KI, CH_SPECIAL };

static void CH_Bank(float x,float y,float s,int shape,int cells,int capacity,int charges,
 int timer,int interval,const float *color,qboolean enabled) {
 int i,row;
 float width=shape==CH_KI?9:shape==CH_SPECIAL?12:13;
 vec4_t ink,track;
 Vector4Copy(color,ink);
 Vector4Copy(color,track);
 if(!enabled) ink[3]=.25f;
 track[3]=.33f;
 for(i=0;i<cells;i++){
  float fill=ASC_HudChargeFill(charges,timer,interval,i,capacity);
  for(row=0;row<7;row++){
   float inset,span,center=fabs(row-3);
   if(shape==CH_KI){inset=center*.65f;span=width-2*inset;}
   else if(shape==CH_SPECIAL){inset=(3-center)*1.5f;span=width-6;}
   else{inset=(6-row)*.5f;span=width-3;}
   CH_Fill(x+inset*s,y+row*s,span*s,s,track);
   if(shape==CH_KI && row>0 && row<6)
    CH_Fill(x+(inset+1)*s,y+row*s,(span-2)*s,s,ascHudEmpty);
   CH_Fill(x+inset*s,y+row*s,Com_Clamp(0,span,width*fill-inset)*s,s,ink);
  }
  x+=(width+4)*s;
 }
}
static void CH_RankBadge(ascHudRect_t r,float scale,int clientNum) {
 const char *summary=Info_ValueForKey(CG_ConfigString(CS_PLAYERS+clientNum),"ap");
 const char *level=strchr(summary,' ');
 int value=level?atoi(level+1):0;
 qhandle_t badge;
 if(value<1)return;
 badge=ascHudRanks[AP_RankForLevel(value)];
 if(badge)CH_Pic(r.x+45*scale,r.y+42*scale,19*scale,19*scale,badge);
}
static void CG_DrawCompactHUD(playerState_t *ps,int clientNum,qboolean enemy) {
 ascHudLayout_t l=CG_CompactLayout(0);
 ascHudRect_t r=enemy?l.enemy:l.player;
 ascHudRect_t gauge;
 clientInfo_t *ci;
 float s=l.scale*(enemy?1:1.18f),multiplier;
 double power;
 int status,percent;
 char value[48],label[64];
 qboolean reserve;

 if(clientNum<0||clientNum>=MAX_CLIENTS)return;
 ci=&cgs.clientinfo[clientNum];
 multiplier=ci->tierConfig[ci->tierCurrent].hudMultiplier;
 if(multiplier<=0) multiplier=1;
 power=(double)ps->powerLevel[plCurrent]*multiplier;
 if(power>=1000000) Com_sprintf(value,sizeof(value),"%.1f mil",power/1000000);
 else Com_sprintf(value,sizeof(value),"%.0f",power);

 if(enemy){
  CH_Pic(r.x,r.y,r.w,r.h,ascHudPlayerStatus);
  CH_Fill(r.x+7*s,r.y+7*s,50*s,50*s,ascHudEmpty);
  CH_Pic(r.x+9*s,r.y+9*s,46*s,46*s,CG_TierPortrait(ci,ci->tierCurrent));
  CH_Text(r.x+66*s,r.y+12*s,12*s,155*s,0,ci->name,ascHudInk);
  CH_Text(r.x+r.w-84*s,r.y+13*s,10*s,72*s,0,value,ascHudCyan);
  gauge.x=r.x+66*s; gauge.y=r.y+33*s; gauge.w=r.w-80*s; gauge.h=10*s;
  CH_Gauge(gauge,ps,qtrue);
  return;
 }

 CH_Pic(r.x,r.y,r.w,r.h,ascHudPlayerStatus);
 CH_Fill(r.x+7*s,r.y+7*s,50*s,50*s,ascHudEmpty);
 CH_Pic(r.x+9*s,r.y+9*s,46*s,46*s,CG_TierPortrait(ci,ci->tierCurrent));
 CH_RankBadge(r,s,clientNum);
 reserve=ps->powerLevel[plKiReserve] || ps->powerLevel[plKiReserveWindup];
 CH_Text(r.x+66*s,r.y+8*s,11*s,(reserve?101:192)*s,0,ci->name,ascHudInk);
 CH_Text(r.x+293*s,r.y+9*s,10*s,56*s,1,value,ascHudCyan);
 if(reserve){
  const qboolean quick=ps->powerLevel[plKiReserveWindup]>0;
  const qboolean full=ps->powerLevel[plKiReserve]>=ASC_KI_RESERVE_MAX;
  if(quick) Q_strncpyz(label,CG_LocalizedText("QUICK CHARGE"),sizeof(label));
  else if(full) Q_strncpyz(label,CG_LocalizedText("QUICK CHARGE READY"),sizeof(label));
  else Q_strncpyz(label,CG_LocalizedText("KI RESERVE"),sizeof(label));
  CH_Text(r.x+171*s,r.y+10*s,8*s,91*s,0,label,(quick||full)?ascHudGold:ascHudCyan);
 }

 gauge.x=r.x+66*s; gauge.y=r.y+26*s; gauge.w=255*s; gauge.h=10*s;
 {
  const vec4_t rail={.08f,.23f,.31f,1};
  CH_Fill(gauge.x-s,gauge.y-s,gauge.w+2*s,gauge.h+2*s,rail);
 }
 CH_Gauge(gauge,ps,qfalse);
 CH_TierMarkers(gauge,s,ps,ci);

 status=ASC_PowerChargeStatus(ps,&percent);
 if(status>=0){
  const vec4_t preparing={1,.36f,.20f,1},maximum={.27f,1,.48f,1};
  Com_sprintf(label,sizeof(label),"%s %d%%",CG_LocalizedText("CHARGE"),percent);
  CH_Text(r.x+144*s,r.y+40*s,7*s,62*s,0,label,ascHudInk);
  CH_Fill(r.x+144*s,r.y+51*s,59*s,3*s,ascHudEmpty);
  CH_Fill(r.x+144*s,r.y+51*s,59*s*percent/100,3*s,status==2?maximum:status==1?ascHudGold:preparing);
 }
 {
  const vec4_t quickKi={.78f,.60f,1,1},soar={1,.57f,.16f,1};
  CH_Text(r.x+66*s,r.y+41*s,6*s,74*s,0,"ZANZOKEN",ascHudCyan);
  CH_Text(r.x+209*s,r.y+41*s,6*s,65*s,0,CG_LocalizedText("QUICK KI"),quickKi);
  CH_Text(r.x+285*s,r.y+41*s,6*s,62*s,0,CG_LocalizedText("SPECIALS"),soar);
  CH_Bank(r.x+66*s,r.y+50*s,s,CH_ZANZOKEN,4,1,ps->stats[stZanzokenCharges],
   ps->timers[tmZanzokenRecharge],ASC_ZANZOKEN_RECHARGE_MS,ascHudCyan,qtrue);
  CH_Bank(r.x+209*s,r.y+50*s,s,CH_KI,ASC_KI_RESERVE_MAX,1,ps->powerLevel[plKiReserve],
   0,1,quickKi,qtrue);
  CH_Bank(r.x+285*s,r.y+50*s,s,CH_SPECIAL,ASC_SPECIAL_MAX_CHARGES,1,ps->stats[stSoarCharges],ps->timers[tmSoarRecharge],
   ASC_SPECIAL_RECHARGE_MS,soar,qtrue);
 }
}
void CG_CompactScore(const char *title,const char *column1,const char *column2,int rows,const char **names,const int *v1,const int *v2) {
 ascHudLayout_t l=CG_CompactLayout(rows);ascHudRect_t r=l.score;float s=l.scale,y;int i;
 if(rows<1)return;if(rows>4)rows=4;
 CH_Pic(r.x,r.y,r.w,r.h,ascHudScore);
 CH_Text(r.x+9*s,r.y+7*s,10*s,106*s,0,title,ascHudInk);
 CH_Text(r.x+139*s,r.y+9*s,7*s,25*s,1,column1,ascHudInk);
 CH_Text(r.x+171*s,r.y+9*s,7*s,26*s,1,column2,ascHudInk);
 for(i=0;i<rows;i++){
  y=r.y+(24+i*15)*s;
  CH_Fill(r.x+7*s,y-3*s,r.w-14*s,s*.45f,ascHudCyan);
  CH_Text(r.x+10*s,y,9*s,12*s,0,va("%d",i+1),i?ascHudInk:ascHudGold);
  CH_Text(r.x+25*s,y,9*s,94*s,0,names[i],i?ascHudInk:ascHudGold);
  CH_Text(r.x+139*s,y,9*s,24*s,1,va("%d",v1[i]),ascHudInk);
  if(v2[i]>=0)CH_Text(r.x+171*s,y,9*s,24*s,1,va("%d",v2[i]),ascHudInk);
 }
}
float CG_CompactOverlayTop(void) {ascHudLayout_t l=CG_CompactLayout(4);return (l.score.y+l.score.h+10*l.scale)/cgs.screenYScale;}
/* Keep the well-tested radar projection and detection in its own coordinate
 * space. Map every glyph/line to the same independent physical screen. */
void CG_CompactRadarPic(qboolean stretch,float x,float y,float w,float h,qhandle_t shader) {
 ascHudLayout_t l=CG_CompactLayout(0);ascHudRect_t r=l.radar;float s=l.scale;
 trap_R_DrawStretchPic(r.x+8*s+(x-545)/90*(r.w-16*s),r.y+7*s+(y-5)/90*(r.h-14*s),w/90*(r.w-16*s),h/90*(r.h-14*s),0,0,1,1,shader);
}
void CG_CompactRadarFill(float x,float y,float w,float h,const float *color) {
 trap_R_SetColor(color);CG_CompactRadarPic(qfalse,x,y,w,h,cgs.media.whiteShader);trap_R_SetColor(NULL);
}
void CG_CompactRadarText(int junk,int x,int y,const char *text,const float *color,qboolean force,qboolean shadow,int cw,int ch,int max) {
 ascHudLayout_t l=CG_CompactLayout(0);float s=l.scale;
 CH_Text(l.radar.x+8*s+(x-545)/90.0f*(l.radar.w-16*s),l.radar.y+7*s+(y-5)/90.0f*(l.radar.h-14*s),ch*s*.8f,30*s,0,text,color);
}
void CG_CompactRadarBase(void) {
 ascHudLayout_t l=CG_CompactLayout(0);ascHudRect_t r=l.radar;float s=l.scale;int i;
 vec4_t dark={.015f,.075f,.035f,1},grid={.11f,.31f,.13f,.75f};
 CH_Pic(r.x,r.y,r.w,r.h,ascHudRadar);
 CH_Fill(r.x+8*s,r.y+7*s,r.w-16*s,r.h-14*s,dark);
 for(i=1;i<8;i++)CH_Fill(r.x+8*s+(r.w-16*s)*i/8,r.y+7*s,.5f*s,r.h-14*s,grid);
 for(i=1;i<5;i++)CH_Fill(r.x+8*s,r.y+7*s+(r.h-14*s)*i/5,r.w-16*s,.5f*s,grid);
 CH_Fill(r.x+r.w/2-s,r.y+r.h/2-s,2*s,2*s,ascHudGold);
}
