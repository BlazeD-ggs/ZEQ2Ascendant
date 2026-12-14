/* Physical-pixel layout: every module scales uniformly, anchored separately.
 * No gameplay state or renderer dependencies, also used by native tests. */
#ifndef ASC_COMPACT_HUD_LAYOUT
#define ASC_COMPACT_HUD_LAYOUT
typedef struct { float x,y,w,h; } ascHudRect_t;
typedef struct {float scale;ascHudRect_t player,enemy,radar,score;} ascHudLayout_t;
static ascHudLayout_t ASC_HudLayout(float width,float height,int rows) {
 ascHudLayout_t l;float s=width/1280.0f,floor=width>=800?1.0f:.8f;
 if(height/720.0f<s)s=height/720.0f;
 if(s<floor)s=floor;
 if(rows<0)rows=0;if(rows>4)rows=4;
 l.scale=s;
 l.player.x=20*s;l.player.y=height-(20+64*1.18f)*s;l.player.w=335*1.18f*s;l.player.h=64*1.18f*s;
 l.enemy=l.player;l.enemy.y=20*s;l.enemy.w=310*s;l.enemy.h=64*s;
 l.radar.x=width-154*s;l.radar.y=20*s;l.radar.w=134*s;l.radar.h=92*s;
 l.score.x=width-210*s;l.score.y=132*s;l.score.w=190*s;l.score.h=(25+15*rows)*s;
 return l;
}
/* Fill a resource cell, including fractional recharge of the next charge. */
static float ASC_HudChargeFill(int charges,int timer,int interval,int cell,int capacity) {
 float n=charges,progress=0,fill;
 if(n<0)n=0;if(n>4)n=4;
 if(timer>0 && interval>0 && n<4){progress=1.0f-(float)timer/interval;if(progress<0)progress=0;if(progress>1)progress=1;}
 fill=(n+progress-cell*capacity)/capacity;
 return fill<0?0:fill>1?1:fill;
}
#endif
