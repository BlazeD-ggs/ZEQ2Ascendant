/* Keep the selector focused on the actual techniques and the active name. */

static void CG_DrawTechniqueCarousel(void) {
 int slots[16],count=1,i,selected=0,first,shown;
 float s,x,y,w,h;
 cg_userWeapon_t *info;
 const vec4_t ink={.93f,.97f,1,1},gold={1,.75f,.1f,1};
 const vec4_t navy={.01f,.035f,.065f,.95f},focused={.07f,.20f,.30f,1};
 if(!cg.snap || cg.weaponSelectTime<=0 || cg.time<cg.weaponSelectTime || cg.time-cg.weaponSelectTime>=1800)return;
 slots[0]=0;
 for(i=1;i<16;i++)if(CG_WeaponSelectable(i))slots[count++]=i;
 for(i=0;i<count;i++)if(slots[i]==cg.weaponSelect)selected=i;

 s=CG_CompactHUDScale();
 shown=count<5?count:5;
 first=selected-shown/2;
 if(first<0)first=0;
 if(first>count-shown)first=count-shown;
 w=(18+shown*39+(shown-1)*5)*s;
 h=65*s;
 x=cgs.glconfig.vidWidth-w-20*s;
 y=cgs.glconfig.vidHeight-h-20*s;
 trap_R_SetColor(NULL);
 trap_R_DrawStretchPic(x,y,w,h,0,0,1,1,cgs.media.ascTechniqueFrame);
 for(i=0;i<shown;i++){
  int slot=slots[first+i];
  qboolean active=first+i==selected;
  float cx=x+(9+i*44)*s,cy=y+8*s;
  qhandle_t icon=slot?CG_FindUserWeaponGraphics(cg.snap->ps.clientNum,slot)->weaponIcon:cgs.media.ascTechniqueMelee;
  CG_FillRect(cx/cgs.screenXScale,cy/cgs.screenYScale,39*s/cgs.screenXScale,37*s/cgs.screenYScale,active?focused:navy);
  if(active)CG_FillRect((cx+4*s)/cgs.screenXScale,(cy+35*s)/cgs.screenYScale,31*s/cgs.screenXScale,1.5f*s/cgs.screenYScale,gold);
  trap_R_SetColor(NULL);
  trap_R_DrawStretchPic(cx+4.5f*s,cy+2*s,30*s,30*s,0,0,1,1,icon);
 }
 info=slots[selected]?CG_FindUserWeaponGraphics(cg.snap->ps.clientNum,slots[selected]):NULL;
 CG_DrawHudTextPixels(x+w*.5f,y+49*s,9*s,w-18*s,1,
  info&&info->weaponName[0]?info->weaponName:CG_LocalizedText("MELEE"),ink);
 trap_R_SetColor(NULL);
}
