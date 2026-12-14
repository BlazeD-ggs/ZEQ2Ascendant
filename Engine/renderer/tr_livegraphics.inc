/* Preserve world, shaders, VM handles and snapshots for compatible changes. */
static qboolean RE_ApplySettings(glconfig_t *out){
 cvar_t *context[]={r_allowExtensions,r_vertexLight,r_subdivisions,r_ext_multisample,r_colorbits,r_depthbits,r_stencilbits,r_texturebits};
 static const char *live[]={"r_mode","r_customwidth","r_customheight","r_noborder","r_picmip","r_swapInterval","r_ext_texture_filter_anisotropic","r_ext_max_anisotropy"};
 int i,width,height;float aspect;
 if(!tr.registered)return qfalse;
 R_SyncRenderThread();
 for(i=0;i<sizeof(context)/sizeof(context[0]);i++){
  if(context[i]->latchedString&&strcmp(context[i]->string,context[i]->latchedString)){ri.Printf(PRINT_ALL,"LIVE GRAPHICS: pending context setting %s\n",context[i]->name);return qfalse;}
 }
 for(i=0;i<sizeof(live)/sizeof(live[0]);i++)ri.Cvar_Get(live[i],"",0);
 if(!R_GetModeInfo(&width,&height,&aspect,r_mode->integer)||width<320||height<200||width>16384||height>16384)return qfalse;
 if(!GLimp_ApplyLiveVideo(width,height,r_fullscreen->integer,r_noborder->integer,appliedSwapInterval!=r_swapInterval->integer))return qfalse;
 if(width!=glConfig.vidWidth||height!=glConfig.vidHeight){
  glConfig.vidWidth=width;glConfig.vidHeight=height;glConfig.windowAspect=aspect;
  R_ResizeScreenImages();R_BloomResize();
 }
 if(appliedPicmip!=r_picmip->integer)R_ReloadPicmipImages();
 appliedPicmip=r_picmip->integer;
 appliedSwapInterval=r_swapInterval->integer;
 R_RefreshImageFiltering();
 *out=glConfig;
 ri.Printf(PRINT_ALL,"LIVE GRAPHICS: %dx%d picmip %d; world and VM handles preserved\n",width,height,r_picmip->integer);
 return qtrue;
}
