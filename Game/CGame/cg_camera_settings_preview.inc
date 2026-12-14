/* Menu-only viewport of the existing scene. Never changes player state,
 * active camera mode, render history, bindings or archived gameplay settings. */
qboolean CG_CameraSettingsPreviewActive(void) {
 char value[32];int stamp,age;
 if(!(trap_Key_GetCatcher()&KEYCATCH_UI))return qfalse;
 trap_Cvar_VariableStringBuffer("ui_cameraPreviewActive",value,sizeof(value));if(atoi(value)!=1)return qfalse;
 trap_Cvar_VariableStringBuffer("ui_cameraPreviewTime",value,sizeof(value));stamp=atoi(value);
 age=trap_Milliseconds()-stamp;return stamp>0&&age>=0&&age<500;
}
#define CSP_VEHICLE_PAGE 7
qboolean CG_VehiclePreviewActive(void) {
 char value[32];
 if(!CG_CameraSettingsPreviewActive())return qfalse;
 trap_Cvar_VariableStringBuffer("ui_cameraPreviewPage",value,sizeof(value));
 return atoi(value)==CSP_VEHICLE_PAGE;
}

/* Use a separate scene for the sample when the player has no chase camera.
 * Do not add an entity to the world or change the saved cockpit choice. */
static void CSP_Vehicle(refdef_t *view) {
 playerState_t *ps=&cg.predictedPlayerState;
 refEntity_t car;
 vec3_t pivot={0,0,21},angles;
 if((ps->pm_flags & PMF_CAPSULE) || (AIR_RIDING(ps) && ps->stats[stVehicleType]>=SHUTTLE_HELM))return;
 memset(&car,0,sizeof(car));
 car.hModel=trap_R_RegisterModel("models/vehicles/ef_sky_red.md3");
 if(!car.hModel)car.hModel=trap_R_RegisterModel("models/vehicles/capsule_car.md3");
 if(!car.hModel)return;
 AxisClear(car.axis);
 car.renderfx=RF_NOSHADOW;
 car.frame=car.oldframe=0;
 view->rdflags=RDF_NOWORLDMODEL;
 CG_VehicleFraming(pivot,21,0,308,view->vieworg,angles);
 AnglesToAxis(angles,view->viewaxis);
 view->fov_x=Com_Clamp(60,135,cg_vehicleCameraFov.value);
 trap_R_ClearScene();
 trap_R_AddRefEntityToScene(&car);
}
static float CSP_Value(const char *prefix,const char *suffix,float lo,float hi) {
 char value[32];trap_Cvar_VariableStringBuffer(va("%s%s",prefix,suffix),value,sizeof(value));return Com_Clamp(lo,hi,atof(value));
}
static void CG_DrawCameraSettingsPreview(void) {
 static const char *prefixes[]={"cg_thirdPerson","cg_locked","cg_soarCamera","cg_photo","cg_cinematic1","cg_cinematic2","cg_spectator"};
 char value[32];int page;float range,height,slide,yaw,pitch,fov;vec3_t anchor,forward,right,angles,end,delta;
 vec3_t mins={-4,-4,-4},maxs={4,4,4};trace_t tr;refdef_t view;
 float screenWidth=cgs.glconfig.vidWidth,screenHeight=cgs.glconfig.vidHeight;
 float canvasWidth=Com_Clamp(0,screenWidth,screenHeight*16.0f/9.0f);
 trap_Cvar_VariableStringBuffer("ui_cameraPreviewPage",value,sizeof(value));page=(int)Com_Clamp(0,CSP_VEHICLE_PAGE,atoi(value));
 view=cg.refdef;
 if(page==CSP_VEHICLE_PAGE){
    CSP_Vehicle(&view);
    fov=view.fov_x;
 }else{
    range=page==6?160:CSP_Value(prefixes[page],"Range",15,1200);
    height=CSP_Value(prefixes[page],"Height",-100,500);
    slide=page<4?CSP_Value(prefixes[page],"Slide",-150,150):0;
    yaw=page<4?CSP_Value(prefixes[page],"Angle",0,359):0;
    pitch=page<4?CSP_Value(prefixes[page],"Pitch",-80,80):10;
    fov=CSP_Value(prefixes[page],"Fov",40,140);
    VectorCopy(cg.predictedPlayerState.origin,anchor);anchor[2]+=24;
    VectorSet(angles,pitch,cg.predictedPlayerState.viewangles[YAW]+yaw,0);
    AngleVectors(angles,forward,right,NULL);
    VectorMA(anchor,-range,forward,end);VectorMA(end,slide,right,end);end[2]+=height;
    CG_Trace(&tr,anchor,mins,maxs,end,cg.predictedPlayerState.clientNum,MASK_SOLID|CONTENTS_PLAYERCLIP);
    VectorCopy(tr.endpos,view.vieworg);VectorSubtract(anchor,view.vieworg,delta);vectoangles(delta,angles);
    angles[ROLL]=page==6?CSP_Value(prefixes[page],"Roll",-45,45):0;AnglesToAxis(angles,view.viewaxis);
 }
 /* The live viewport shares the centered, aspect-limited menu canvas. */
 view.x=(int)((screenWidth-canvasWidth)*.5f+330*canvasWidth/640.0f);
 view.y=(int)(102*screenHeight/480.0f);
 view.width=(int)(290*canvasWidth/640.0f)&~1;
 view.height=(int)(216*screenHeight/480.0f)&~1;
 if(page==CSP_VEHICLE_PAGE && cg.refdef.width>0 && cg.refdef.height>0){
    /* Clear the previous HUD behind the isolated model. Fit the real
     * viewport instead of cropping the top and bottom on wide monitors. */
    vec4_t backdrop={.047f,.094f,.15f,1};
    float aspect=(float)cg.refdef.width/cg.refdef.height;
    int w,h;
    trap_R_SetColor(backdrop);
    trap_R_DrawStretchPic(view.x,view.y,view.width,view.height,0,0,0,0,cgs.media.whiteShader);
    trap_R_SetColor(NULL);
    w=(int)Com_Clamp(2,view.width,view.height*aspect)&~1;
    h=(int)Com_Clamp(2,view.height,view.width/aspect)&~1;
    view.x+=(view.width-w)/2;view.y+=(view.height-h)/2;
    view.width=w;view.height=h;
    if((view.rdflags & RDF_NOWORLDMODEL) && aspect>16.0f/9.0f)
        fov=360.0f/M_PI*atan2(tan(fov*M_PI/360.0f)*aspect/(16.0f/9.0f),1.0f);
 }
 /* Active gameplay page uses the actual camera pose and horizontal FOV. */
 if (cg.refdef.fov_x>0 && ((page==2 && (cg.predictedPlayerState.bitFlags & usingSoar))
     || (page==1 && !(cg.predictedPlayerState.bitFlags & usingSoar) && cg.predictedPlayerState.lockedTarget>0)
     || (page==0 && !(cg.predictedPlayerState.bitFlags & usingSoar) && cg.predictedPlayerState.lockedTarget<=0))) {
     VectorCopy(cg.refdef.vieworg,view.vieworg);
     AxisCopy(cg.refdef.viewaxis,view.viewaxis);
     fov=cg.refdef.fov_x;
     if(canvasWidth<screenWidth && view.height>0 && cg.refdef.fov_y>0)
         fov=atan2(view.width*tan(cg.refdef.fov_y*M_PI/360.0f),view.height)*360.0f/M_PI;
 }
 view.fov_x=fov;view.fov_y=atan2(view.height,view.width/tan(fov*M_PI/360.0f))*360.0f/M_PI;
 trap_R_RenderScene(&view);
}
