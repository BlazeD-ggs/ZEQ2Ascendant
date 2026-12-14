/*
===========================================================================
Copyright (C) 1999-2005 Id Software, Inc.

This file is part of Quake III Arena source code.

Quake III Arena source code is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.

Quake III Arena source code is distributed in the hope that it will be
useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Quake III Arena source code; if not, write to the Free Software
Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
===========================================================================
*/
//
// cg_ents.c -- present snapshot entities, happens every single frame

#include "cg_local.h"
#include "../Game/bg_shuttle.h"

/*
======================
CG_GetTagPosition

Retrieves the position of a tag directly
======================
*/
void CG_GetTagPosition( refEntity_t *parent, char *tagName, vec3_t outpos) {
	int i;
	orientation_t lerped;

	// lerp the tag
	trap_R_LerpTag( &lerped, parent->hModel, parent->oldframe, parent->frame,
		1.0 - parent->backlerp, tagName );

	VectorCopy( parent->origin, outpos );
	for ( i = 0 ; i < 3 ; i++ ) {
		VectorMA( outpos, lerped.origin[i], parent->axis[i], outpos );
	}
}

/*
======================
CG_GetTagOrientation

Retrieves the orientation of a tag directly
======================
*/
void CG_GetTagOrientation( refEntity_t *parent, char *tagName, vec3_t dir) {
	orientation_t lerped;
	vec3_t	temp_axis[3];

	// lerp the tag
	trap_R_LerpTag( &lerped, parent->hModel, parent->oldframe, parent->frame,
		1.0 - parent->backlerp, tagName );

	MatrixMultiply( lerped.axis, ((refEntity_t *)parent)->axis, temp_axis );
	VectorCopy( temp_axis[0], dir );
}


/*
======================
CG_PositionEntityOnTag

Modifies the entities position and axis by the given
tag location
======================
*/
void CG_PositionEntityOnTag( refEntity_t *entity, const refEntity_t *parent, 
							qhandle_t parentModel, char *tagName ) {
	int				i;
	orientation_t	lerped;
	
	// lerp the tag
	trap_R_LerpTag( &lerped, parentModel, parent->oldframe, parent->frame,
		1.0 - parent->backlerp, tagName );

	// FIXME: allow origin offsets along tag?
	VectorCopy( parent->origin, entity->origin );
	for ( i = 0 ; i < 3 ; i++ ) {
		VectorMA( entity->origin, lerped.origin[i], parent->axis[i], entity->origin );
	}

	// had to cast away the const to avoid compiler problems...
	MatrixMultiply( lerped.axis, ((refEntity_t *)parent)->axis, entity->axis );
	entity->backlerp = parent->backlerp;
}

/*
======================
CG_PositionEntityOnTagMD4

Modifies the entities position and axis by the given
tag location
======================
*/
void CG_PositionEntityOnTagMD4( refEntity_t *entity, const refExtEntity_t *parent, 
							qhandle_t parentModel, char *tagName ) {
	int				i;
	orientation_t	lerped;
	
	// get bone if render flag is set
	if(parent->renderfx & RF_SKEL)
	{
		for(i=0;i<parent->skel.numBones;i++)
		{
			if(!strcmp(parent->skel.bones[i].name,tagName))
			{
				VectorCopy(parent->skel.bones[i].origin,lerped.origin);
				VectorCopy(parent->skel.bones[i].axis[0],lerped.axis[0]);
				VectorCopy(parent->skel.bones[i].axis[1],lerped.axis[1]);
				VectorCopy(parent->skel.bones[i].axis[2],lerped.axis[2]);
			}
		}
	}
	else
	{
		// lerp the tag
		trap_R_LerpTag( &lerped, parentModel, parent->oldframe, parent->frame, 1.0 - parent->backlerp, tagName );
	}

	// FIXME: allow origin offsets along tag?
	VectorCopy( parent->origin, entity->origin );
	for ( i = 0 ; i < 3 ; i++ ) {
		VectorMA( entity->origin, lerped.origin[i], parent->axis[i], entity->origin );
	}

	// had to cast away the const to avoid compiler problems...
	MatrixMultiply( lerped.axis, ((refEntity_t *)parent)->axis, entity->axis );
	entity->backlerp = parent->backlerp;
}

/*
======================
CG_PositionRotatedEntityOnTag

Modifies the entities position and axis by the given
tag location
======================
*/
void CG_PositionRotatedEntityOnTag( refEntity_t *entity, const refEntity_t *parent, 
							qhandle_t parentModel, char *tagName ) {
	int				i;
	orientation_t	lerped;
	vec3_t			tempAxis[3];

//AxisClear( entity->axis );
	// lerp the tag
	trap_R_LerpTag( &lerped, parentModel, parent->oldframe, parent->frame,
		1.0 - parent->backlerp, tagName );

	// FIXME: allow origin offsets along tag?
	VectorCopy( parent->origin, entity->origin );
	for ( i = 0 ; i < 3 ; i++ ) {
		VectorMA( entity->origin, lerped.origin[i], parent->axis[i], entity->origin );
	}

	// had to cast away the const to avoid compiler problems...
	MatrixMultiply( entity->axis, lerped.axis, tempAxis );
	MatrixMultiply( tempAxis, ((refEntity_t *)parent)->axis, entity->axis );
}

/*
======================
CG_PositionRotatedEntityOnTagMD4

Modifies the entities position and axis by the given
tag location
======================
*/
void CG_PositionRotatedEntityOnTagMD4( refEntity_t *entity, const refExtEntity_t *parent, 
							qhandle_t parentModel, char *tagName ) {
	int				i;
	orientation_t	lerped;
	vec3_t			tempAxis[3];

	// get bone if render flag is set
	if(parent->renderfx & RF_SKEL)
	{
		for(i=0;i<parent->skel.numBones;i++)
		{
			if(!strcmp(parent->skel.bones[i].name,tagName))
			{
				VectorCopy(parent->skel.bones[i].origin,lerped.origin);
				VectorCopy(parent->skel.bones[i].axis[0],lerped.axis[0]);
				VectorCopy(parent->skel.bones[i].axis[1],lerped.axis[1]);
				VectorCopy(parent->skel.bones[i].axis[2],lerped.axis[2]);
			}
		}
	}
	else
	{
		// lerp the tag
		trap_R_LerpTag( &lerped, parentModel, parent->oldframe, parent->frame, 1.0 - parent->backlerp, tagName );
	}

	// FIXME: allow origin offsets along tag?
	VectorCopy( parent->origin, entity->origin );
	for ( i = 0 ; i < 3 ; i++ ) {
		VectorMA( entity->origin, lerped.origin[i], parent->axis[i], entity->origin );
	}

	// had to cast away the const to avoid compiler problems...
	MatrixMultiply( entity->axis, lerped.axis, tempAxis );
	MatrixMultiply( tempAxis, ((refEntity_t *)parent)->axis, entity->axis );
}

/*
==========================================================================

FUNCTIONS CALLED EACH FRAME

==========================================================================
*/

/*
======================
CG_SetEntitySoundPosition

Also called by event processing code
======================
*/
void CG_SetEntitySoundPosition( centity_t *cent ) {
	if ( cent->currentState.solid == SOLID_BMODEL ) {
		vec3_t	origin;
		float	*v;

		v = cgs.inlineModelMidpoints[ cent->currentState.modelindex ];
		VectorAdd( cent->lerpOrigin, v, origin );
		trap_S_UpdateEntityPosition( cent->currentState.number, origin );
	} else {
		trap_S_UpdateEntityPosition( cent->currentState.number, cent->lerpOrigin );
	}
}

/*
==================
CG_EntityEffects

Add continuous entity effects, like local entity emission and lighting
==================
*/
static void CG_EntityEffects( centity_t *cent ) {

	// update sound origins
	CG_SetEntitySoundPosition( cent );

	// add loop sound
	if ( cent->currentState.loopSound ) {
		if (cent->currentState.eType != ET_SPEAKER) {
			trap_S_AddLoopingSound( cent->currentState.number, cent->lerpOrigin, vec3_origin, 
				cgs.gameSounds[ cent->currentState.loopSound ] );
		} else {
			trap_S_AddRealLoopingSound( cent->currentState.number, cent->lerpOrigin, vec3_origin, 
				cgs.gameSounds[ cent->currentState.loopSound ] );
		}
	}


	// constant light glow
	if ( cent->currentState.constantLight ) {
		int		cl;
		int		i, r, g, b;

		cl = cent->currentState.constantLight;
		r = cl & 255;
		g = ( cl >> 8 ) & 255;
		b = ( cl >> 16 ) & 255;
		i = ( ( cl >> 24 ) & 255 ) * 4;
		trap_R_AddLightToScene( cent->lerpOrigin, i, r, g, b );
	}

}


/*
==================
CG_General
==================
*/
/* One bounded plume per damaged hull. Use the local model axes for the
 * vent so a different vehicle can supply its own exhaust position/scale. */
static qboolean CG_VehicleSmoke(centity_t *cent,vec3_t aft,float offset,float height,float size){
    entityState_t *s=&cent->currentState;
    float hp=s->angles2[1];
    qboolean wreck=s->time>0 && hp<=0;
    int now=cg.time,i;
    vec3_t vent,drift;
    if(!wreck && (hp<=0 || hp>65))return qfalse;
    if(wreck && now-s->time>1150)return qtrue;
    VectorMA(cent->lerpOrigin,-offset,aft,vent);
    vent[2]+=height;
    if(wreck && now-s->time<360)
        trap_R_AddLightToScene(cent->lerpOrigin,2*size,1,.46f,.09f);
    if(cent->miscTime<=now || cent->miscTime>now+300){
        cent->miscTime=now+(wreck?95:(hp<30?65:145));
        for(i=0;i<(wreck?4:1);i++){
            vec3_t pos;
            float spread=wreck?size:40;
            if(wreck)VectorCopy(cent->lerpOrigin,pos);else VectorCopy(vent,pos);
            pos[0]+=crandom()*spread;
            pos[1]+=crandom()*spread;
            VectorScale(aft,-size*.6f,drift);
            drift[2]=size*(1+random());
            CG_SmokePuff(pos,drift,size*(hp<30?1.4f:.84f),.20f,.19f,.18f,
                hp<30?.92f:.65f,1450,now,now+90,0,cgs.media.blastSmoke);
            if(wreck && now-s->time<480)
                CG_SmokePuff(pos,drift,size*2,1,.48f,.10f,.9f,470,now,0,0,cgs.media.blastEmission);
        }
    }
    return wreck;
}

/* Sample actual movement, including strafing and coasting. TR_INTERPOLATE
 * vehicles have no useful trDelta. Probe each shoulder separately at shores. */
static void CG_VehicleWake(centity_t *cent,float radius,float bottom,float top) {
    vec3_t delta,side,from,to;
    trace_t tr;
    int elapsed=cg.time-cent->wakeSampleTime,sign,scale;
    localEntity_t *spray;
    vec3_t drift;
    float length;
    float speed,k;
    if(cgs.clientPaused || DistanceSquared(cent->lerpOrigin,cg.refdef.vieworg)>Square(radius*24))return;
    if(elapsed>=0 && elapsed<55)return;
    VectorSubtract(cent->lerpOrigin,cent->wakeSampleOrigin,delta);
    VectorCopy(cent->lerpOrigin,cent->wakeSampleOrigin);
    cent->wakeSampleTime=cg.time;
    if(elapsed<=0 || elapsed>220)return;
    speed=VectorLength(delta)*1000.0f/elapsed;
    if(speed<45 || speed>34000)return;
    VectorSet(side,-delta[1],delta[0],0);
    if(VectorNormalize(side)<1)VectorSet(side,0,1,0);
    k=Com_Clamp(0,1,speed/(radius*6));
    scale=(int)(1+radius*(.003f+.004f*k));
    length=Com_Clamp(scale,scale*9,VectorLength(delta)*.086f);
    for(sign=-1;sign<=1;sign+=2){
        VectorMA(cent->lerpOrigin,sign*.87f*radius,side,from);
        VectorCopy(from,to);
        from[2]+=top;
        to[2]+=bottom-radius*.045f;
        trap_CM_BoxTrace(&tr,from,to,NULL,NULL,0,CONTENTS_WATER|CONTENTS_SOLID);
        if(tr.startsolid || tr.allsolid || tr.fraction>=1 || !(tr.contents&CONTENTS_WATER))continue;
        tr.endpos[2]+=2;
        spray=CG_WaterSpray(tr.endpos,scale,235+(int)(120*k));
        if(!spray)continue;
        /* Elongate along the path and throw the crest outwards. */
        VectorSet(spray->refEntity.axis[0],side[1]*length,-side[0]*length,0);
        VectorScale(side,scale,spray->refEntity.axis[1]);
        VectorScale(side,sign*scale*.85f,spray->refEntity.axis[2]);
        spray->refEntity.axis[2][2]=scale*1.65f;
        spray->refEntity.shaderRGBA[0]=197;
        spray->refEntity.shaderRGBA[1]=233;
        spray->refEntity.origin[2]+=scale*8;
        /* The foam fans out behind the hull, with lighter airborne spray. */
        spray->pos.trType=TR_LINEAR;
        spray->pos.trTime=cg.time;
        VectorCopy(spray->refEntity.origin,spray->pos.trBase);
        VectorScale(side,sign*radius*(.22f+.48f*k),spray->pos.trDelta);
        VectorScale(side,sign*radius*(.45f+.8f*k),drift);
        drift[2]=radius*(.35f+.6f*random());
        CG_SmokePuff(spray->refEntity.origin,drift,radius*(.02f+.026f*random()),
            .84f,.95f,1,.9f,310,cg.time,0,LEF_PUFF_DONT_SCALE,cgs.media.waterBubbleTinyShader);
        if(cg.time>=cent->wakeRippleTime || cent->wakeRippleTime>cg.time+650){
            CG_WaterRipple(tr.endpos,scale/2+1,qfalse);
            cent->wakeRippleTime=cg.time+600;
        }
    }
}

/* A seated pose for full-body rigs. Rotate each subtree rigidly from its
 * current direction onto the seat target, preserving lengths and skinning. */
static int CG_SeatBone(skel_t *s,const char *name){
    int i;
    for(i=0;i<s->numBones;i++)if(!Q_stricmp(s->bones[i].name,name))return i;
    return -1;
}
static void CG_SeatBend(skel_t *s,const char *joint,const char *child,float x,float y,float z){
    int root=CG_SeatBone(s,joint),tip=CG_SeatBone(s,child),i,j,k;
    vec3_t a,b,v,w,t,u;
    float c;
    if(root<0||tip<0)return;
    VectorSubtract(s->bones[tip].origin,s->bones[root].origin,a);
    VectorSet(b,x,y,z);
    if(VectorNormalize(a)<.01f)return;
    VectorNormalize(b);
    c=DotProduct(a,b);
    if(c<-.999f)return;
    CrossProduct(a,b,v);
    for(i=root;i<s->numBones;i++){
        for(j=i;j>root && s->bones[j].parent<j;j=s->bones[j].parent){}
        if(j!=root)continue;
        for(k=0;k<4;k++){
            if(k==3){VectorSubtract(s->bones[i].origin,s->bones[root].origin,w);}
            else VectorCopy(s->bones[i].axis[k],w);
            CrossProduct(v,w,t);
            CrossProduct(v,t,u);
            VectorAdd(w,t,w);
            VectorMA(w,1/(1+c),u,w);
            if(k==3){VectorAdd(s->bones[root].origin,w,s->bones[i].origin);}
            else VectorCopy(w,s->bones[i].axis[k]);
        }
    }
}
static void CG_SeatPose(refExtEntity_t *mesh,refEntity_t *body,vec3_t anchor){
    skel_t *s=&mesh->skel;
    int pelvis=CG_SeatBone(s,"lower_pelvis"),neck=CG_SeatBone(s,"tag_head"),i;
    float scale=.93f;
    if(pelvis<0)return;
    if(neck>=0){
        float height=Distance(s->bones[pelvis].origin,s->bones[neck].origin);
        if(height>1)scale=Com_Clamp(.48f,1.20f,22/height);
    }
    CG_SeatBend(s,"lower_thigh.L","lower_shin.L",1,.18f,.05f);
    CG_SeatBend(s,"lower_thigh.R","lower_shin.R",1,-.18f,.05f);
    CG_SeatBend(s,"lower_shin.L","lower_foot.L",.28f,0,-1);
    CG_SeatBend(s,"lower_shin.R","lower_foot.R",.28f,0,-1);
    CG_SeatBend(s,"upper_upper_arm.L","upper_forearm.L",.1f,.28f,-1);
    CG_SeatBend(s,"upper_upper_arm.R","upper_forearm.R",.1f,-.28f,-1);
    CG_SeatBend(s,"upper_forearm.L","upper_hand.L",1,.06f,.08f);
    CG_SeatBend(s,"upper_forearm.R","upper_hand.R",1,-.06f,.08f);
    VectorMA(anchor,-15,body->axis[2],mesh->origin);
    for(i=0;i<3;i++){
        VectorScale(body->axis[i],scale,mesh->axis[i]);
        VectorMA(mesh->origin,-s->bones[pelvis].origin[i],mesh->axis[i],mesh->origin);
    }
    VectorCopy(mesh->origin,mesh->oldorigin);
}

/* Use the pod's interpolated transform for every part, including remote pilots. */
static void CG_SeatRider(centity_t *pod,refEntity_t *body,int id,char *seat){
    int tier,i;
    centity_t *person;
    clientInfo_t *ci;
    vec3_t anchor,angles;
    refEntity_t legs,torso,head;
    orientation_t hip;
    if(id<0 || id>=MAX_CLIENTS || !cgs.clientinfo[id].infoValid)return;
    person=id==cg.predictedPlayerState.clientNum?&cg.predictedPlayerEntity:&cg_entities[id];
    if(person->currentState.clientNum!=id || person->currentState.eType!=ET_PLAYER)return;
    ci=&cgs.clientinfo[id];
    tier=CG_PlayerModelTier(person);
    ci->tierCurrent=tier;
    if(!seat){
        CG_GetTagPosition(body,"tag_aura",anchor);
        CG_PodAura(person,pod,anchor,tier);
    }
    if((id==cg.predictedPlayerState.clientNum&&!cg.renderingThirdPerson) ||
       DistanceSquared(body->origin,cg.refdef.vieworg)>1600*1600)return;
    memset(&legs,0,sizeof(legs));
    legs.renderfx=RF_NOSHADOW;
    legs.nonNormalizedAxes=qtrue;
    head=torso=legs;
    legs.hModel=ci->modelDamageState[tier][2][0];
    legs.customSkin=ci->skinDamageState[tier][2][0];
    legs.frame=legs.oldframe=ci->animations[ANIM_LAND_UP].firstFrame;
    if(!legs.hModel)return;
    CG_GetTagPosition(body,seat?seat:"tag_pilot",anchor);
    if(seat)anchor[2]+=22;
    if(ci->fullBodyIQM[tier] || ci->usingMD4){
        static refExtEntity_t mesh;
        int frames[3];
        float lerps[3]={1,1,1};
        vec3_t joints[3];
        memset(joints,0,sizeof(joints));
        frames[0]=frames[1]=frames[2]=ci->animations[ANIM_IDLE].firstFrame;
        VectorCopy(anchor,legs.origin);
        legs.origin[2]-=8;
        for(i=0;i<3;i++)VectorScale(body->axis[i],.82f,legs.axis[i]);
        memcpy(&mesh,&legs,sizeof(legs));
        if(trap_R_SetBlendPose(&mesh.skel,mesh.hModel,frames,frames,lerps,joints)){
            CG_SeatPose(&mesh,body,anchor);
            mesh.renderfx|=RF_SKEL;
            trap_R_AddRefExtendedEntityToScene(&mesh);
        }
        return;
    }
    torso.hModel=ci->modelDamageState[tier][1][0];
    torso.customSkin=ci->skinDamageState[tier][1][0];
    torso.frame=torso.oldframe=ci->animations[ANIM_IDLE_LOCKED].firstFrame;
    head.hModel=ci->modelDamageState[tier][0][0];
    head.customSkin=ci->skinDamageState[tier][0][0];
    if(!torso.hModel || !head.hModel)return;
    VectorMA(anchor,-15,body->axis[2],torso.origin);
    VectorSet(angles,pod->lerpAngles[PITCH]-58,pod->lerpAngles[YAW],0);
    AnglesToAxis(angles,legs.axis);
    VectorCopy(torso.origin,legs.origin);
    if(!trap_R_LerpTag(&hip,legs.hModel,legs.frame,legs.frame,1,"tag_torso"))return;
    for(i=0;i<3;i++){
        VectorScale(body->axis[i],.88f,torso.axis[i]);
        VectorScale(legs.axis[i],.88f,legs.axis[i]);
        VectorMA(legs.origin,-hip.origin[i],legs.axis[i],legs.origin);
    }
    AxisClear(head.axis);
    CG_PositionRotatedEntityOnTag(&head,&torso,torso.hModel,"tag_head");
    trap_R_AddRefEntityToScene(&legs);
    trap_R_AddRefEntityToScene(&torso);
    trap_R_AddRefEntityToScene(&head);
}

static int CG_CarOccupant(entityState_t *s,int slot){
    return (slot?(int)s->origin2[slot-1]:s->generic1)-1;
}

/* Two nested flame cones, with independent pulses at each exhaust. */
static void CG_CarJets(refEntity_t *car,float speed){
    static char *tags[]={"tag_jet_fl","tag_jet_fr","tag_jet_rl","tag_jet_rr"};
    static polyVert_t plume[4*2*8*4];
    int i,j,k,layer,n=0;
    float throttle,phase,radius,length;
    vec3_t root,tip;
    qhandle_t shader;
    if(speed<5 || DistanceSquared(car->origin,cg.refdef.vieworg)>4200*4200)return;
    shader=trap_R_RegisterShader("ascendant/auraStudioVfx");
    throttle=Com_Clamp(0,1,speed/10000);
    for(i=0;i<4;i++){
        CG_GetTagPosition(car,tags[i],root);
        phase=cg.time*.042f+i*2.15f;
        for(layer=0;layer<2;layer++){
            radius=(layer?5:9)*(1+.12f*sin(phase));
            length=(layer?.62f:1)*(53+throttle*85+8*sin(phase)+5*cos(phase*.58f));
            VectorMA(root,-length,car->axis[0],tip);
            VectorMA(tip,2.1f*sin(phase*.4f),car->axis[1],tip);
            tip[2]-=6;
            for(j=0;j<8;j++)for(k=0;k<4;k++){
                polyVert_t *v=&plume[n++];
                float a=(j+(k==1||k==2))*M_PI*.25f;
                float r=k<2?radius:.45f;
                VectorMA((k<2?root:tip),cos(a)*r,car->axis[1],v->xyz);
                VectorMA(v->xyz,sin(a)*r,car->axis[2],v->xyz);
                v->modulate[0]=255;
                v->modulate[1]=layer?217:74;
                v->modulate[2]=layer?103:10;
                v->modulate[3]=k<2?(layer?224:178):0;
            }
        }
    }
    trap_R_AddPolysToScene(shader,4,plume,n/4);
}

static void CG_General( centity_t *cent ) {
	refEntity_t			ent;
	entityState_t		*s1;

	s1 = &cent->currentState;

	// if set to invisible, skip
	if (!s1->modelindex) {
		return;
	}

	memset (&ent, 0, sizeof(ent));

	// set frame

	ent.frame = s1->frame;
	ent.oldframe = ent.frame;
	ent.backlerp = 0;

	VectorCopy( cent->lerpOrigin, ent.origin);
	VectorCopy( cent->lerpOrigin, ent.oldorigin);

	ent.hModel = cgs.gameModels[s1->modelindex];

	// player model
	if (s1->number == cg.snap->ps.clientNum) {
		ent.renderfx |= RF_THIRD_PERSON;	// only draw from mirrors
	}

	// convert angles to axis
	AnglesToAxis( cent->lerpAngles, ent.axis );
    if(s1->time2==SKY_MODEL){
        static char *seats[]={"tag_seat_fl","tag_seat_fr","tag_seat_rl","tag_seat_rr"};
        int k;
        if(CG_VehicleSmoke(cent,ent.axis[0],75,21,42))return;
        CG_VehicleWake(cent,68,-31,43);
        for(k=0;k<4;k++)CG_SeatRider(cent,&ent,CG_CarOccupant(s1,k),seats[k]);
        if(s1->frame==1)CG_CarJets(&ent,s1->angles2[0]);
    }
    else if(s1->time2==POD_MODEL){
        if(CG_VehicleSmoke(cent,ent.axis[0],34,26,32))return;
        CG_VehicleWake(cent,58,-55,54);
        if(cent->interpolate && s1->frame<=12 && cent->nextState.frame<=12){
            ent.frame=cent->nextState.frame;
            ent.backlerp=1-cg.frameInterpolation;
        }
        /* Keep the viewport aligned to local steering between snapshots. */
        if(s1->otherEntityNum2==cg.predictedPlayerState.clientNum+1 && !cg.renderingThirdPerson)
            AnglesToAxis(cg.refdefViewAngles,ent.axis);
        CG_SeatRider(cent,&ent,s1->otherEntityNum2-1,NULL);
    }
    else if(s1->time2==SHUTTLE_MODEL){
        int axis;
        if(CG_VehicleSmoke(cent,ent.axis[0],840,202,340))return;
        CG_VehicleWake(cent,SHUTTLE_WIDTH,SHUTTLE_BOTTOM,SHUTTLE_TOP);
        for(axis=0;axis<3;axis++)VectorScale(ent.axis[axis],3,ent.axis[axis]);
        ent.nonNormalizedAxes=qtrue;
    }
    else if(s1->otherEntityNum<MAX_CLIENTS && s1->pos.trType==TR_INTERPOLATE &&
       !Q_stricmp(CG_ConfigString(CS_MODELS+s1->modelindex),"models/vehicles/capsule_car.md3"))
        CG_VehicleWake(cent,152,-48,80);
    if(s1->time2==27491 && s1->generic1>0) {
        int axis;float scale=s1->generic1*.01f;
        for(axis=0;axis<3;axis++)VectorScale(ent.axis[axis],scale,ent.axis[axis]);
        ent.nonNormalizedAxes=qtrue;
    }

	// add to refresh list
	trap_R_AddRefEntityToScene (&ent);
}

/*
==================
CG_Speaker

Speaker entities can automatically play sounds
==================
*/
static void CG_Speaker( centity_t *cent ) {
	if ( ! cent->currentState.clientNum ) {	// FIXME: use something other than clientNum...
		return;		// not auto triggering
	}

	if ( cg.time < cent->miscTime ) {
		return;
	}

	trap_S_StartSound (NULL, cent->currentState.number, CHAN_ITEM, cgs.gameSounds[cent->currentState.eventParm] );

	//	ent->s.frame = ent->wait * 10;
	//	ent->s.clientNum = ent->random * 10;
	cent->miscTime = cg.time + cent->currentState.frame * 100 + cent->currentState.clientNum * 100 * crandom();
}

/*
==================
CG_Item
==================
*/
static void CG_Item( centity_t *cent ) {}

//============================================================================


/*
===============
JUHOX: CG_AddMissileLensFlare
===============
*/
static void CG_AddMissileLensFlare(centity_t* cent) {
	lensFlareEntity_t lfent;

	if (!cg_lensFlare.integer) return;

	memset(&lfent, 0, sizeof(lfent));
	lfent.lfeff = cgs.lensFlareEffectEnergyGlowDarkBackground; //cgs.lensFlareEffectSolarFlare;
	lfent.angle = -1;
	//VectorNegate(cent->currentState.pos.trDelta, lfent.dir);
	VectorCopy(cent->currentState.pos.trDelta, lfent.dir);
	VectorNormalize(lfent.dir);

	if (!lfent.lfeff) return;

	VectorCopy(cent->lerpOrigin, lfent.origin);

	CG_ComputeMaxVisAngle(&lfent);

	CG_AddLensFlare(&lfent, 1);
}

/*
===========================
CG_TrailFunc_StraightBeam
===========================
*/
void CG_TrailFunc_StraightBeam( centity_t *ent ) {
	entityState_t	*es;
	centity_t		*owner_ent;
	cg_userWeapon_t	*weaponGraphics;
	float			radius;
	orientation_t	orient;
	int			beamPowerLevelCurrent;
	int			beamPowerLevelTotal;
	float		radiusScale;

	// Initialize some things for quick reference
	es = &ent->currentState;
	owner_ent = &cg_entities[es->clientNum];
	weaponGraphics = CG_FindUserWeaponGraphics( es->clientNum, es->weapon );

	if (!weaponGraphics->missileTrailShader) {
		return;
	}

	// The beam's power level was stored in this field. We hijacked it on the
	// server to be able to transmit the beam's own power level.
	beamPowerLevelTotal = es->dashDir[0];
	beamPowerLevelCurrent = es->dashDir[1];

	/* A few weapon states (including newly spawned beam entities) can briefly
	 * report a zero total. Avoid NaN/undefined widths, which can make the core
	 * disappear or become a huge polygon. */
	if (beamPowerLevelTotal > 0) {
		radiusScale = (float)beamPowerLevelCurrent / (float)beamPowerLevelTotal;
		if (radiusScale > 1.0f) radiusScale = 1.0f;
		else if (radiusScale < 0.0f) radiusScale = 0.0f;
	} else {
		radiusScale = 1.0f;
	}

	if (weaponGraphics->missileTrailRadius) {
		radius = weaponGraphics->missileTrailRadius * radiusScale;
	} else {
		radius = 10.0f;
	}

	if ( CG_GetTagOrientationFromPlayerEntity( &cg_entities[es->clientNum], weaponGraphics->chargeTag[0], &orient )) {
		CG_DrawLine (orient.origin, ent->lerpOrigin, radius, weaponGraphics->missileTrailShader, 1/*radiusScale*/);
	}
}

/*
========================
CG_TrailFunc_BendyBeam
========================
*/
void CG_TrailFunc_BendyBeam( centity_t *ent ) {
	entityState_t	*es;
	cg_userWeapon_t	*weaponGraphics;
	float			radius;
	//vec3_t			tangent;
	int			beamPowerLevelCurrent;
	int			beamPowerLevelTotal;
	float		radiusScale;

	// Set up shortcut references
	es = &ent->currentState;
	weaponGraphics = CG_FindUserWeaponGraphics( es->clientNum, es->weapon );
	
	// The beam's power level was stored in this field. We hijacked it on the
	// server to be able to transmit the beam's own power level.
	beamPowerLevelTotal = es->dashDir[0];
	beamPowerLevelCurrent = es->dashDir[1];

	/* Keep bendy and straight beams consistent for zero/incomplete power data. */
	if (beamPowerLevelTotal > 0) {
		radiusScale = (float)beamPowerLevelCurrent / (float)beamPowerLevelTotal;
		if (radiusScale > 1.0f) radiusScale = 1.0f;
		else if (radiusScale < 0.0f) radiusScale = 0.0f;
	} else {
		radiusScale = 1.0f;
	}

	if (weaponGraphics->missileTrailRadius) {
		radius = weaponGraphics->missileTrailRadius * radiusScale;
	} else {
		radius = 10.0f;
	}

	if ( weaponGraphics->missileTrailShader ) {
		CG_BeamTableUpdate( ent, radius, weaponGraphics->missileTrailShader, weaponGraphics->chargeTag[0] );
	}
}



/*
================================
CG_TrailFunc_SpiralBeam_Helper
================================
*/
// Helper function to make CG_TrailFunc_SpiralBeam
// more readable.
void CG_TrailFunc_SpiralBeam_Helper ( entityState_t *es, centity_t *ent, int time, vec3_t origin) {
	cg_userWeapon_t	*weaponGraphics;
	vec3_t			tmpAxis[3];


	weaponGraphics = CG_FindUserWeaponGraphics( es->clientNum, es->weapon );

	BG_EvaluateTrajectory( es, &es->pos, time, origin );

	// convert direction of travel into axis
	if (VectorNormalize2( es->pos.trDelta, tmpAxis[0] ) == 0 ) {
		tmpAxis[0][2] = 1;
	}
	RotateAroundDirection( tmpAxis, time * 10 );
	
	// upscale the offset of the coil to the main beam
	if ( weaponGraphics->missileTrailSpiralOffset ) {
		VectorScale( tmpAxis[2], weaponGraphics->missileTrailSpiralOffset, tmpAxis[2] );
	}
	VectorAdd( origin, tmpAxis[2], origin );
}
	


/*
=========================
CG_TrailFunc_SpiralBeam
=========================
*/
void CG_TrailFunc_SpiralBeam( centity_t *ent ) {
	vec3_t			lastPos, lastPos2;
	int				step, t;
	int				startTime;
	entityState_t	*es;
	localEntity_t	*le;
	refEntity_t		*re;
	cg_userWeapon_t	*weaponGraphics;

	// Draw the central beam
	CG_TrailFunc_StraightBeam( ent );

	step = cg_tailDetail.value / 4;
	if(step < 1){step =1;}

	es = &ent->currentState;
	weaponGraphics = CG_FindUserWeaponGraphics( es->clientNum, es->weapon );

	if (!weaponGraphics->missileTrailSpiralShader) {
		return;
	}

	startTime = ent->trailTime;
	ent->trailTime = cg.time;
	t = startTime + step;
	
	// if object (e.g. grenade) is stationary, don't show tail
	if ( es->pos.trType == TR_STATIONARY ) {
		return;
	}

	CG_TrailFunc_SpiralBeam_Helper ( es, ent, startTime, lastPos);
	
	// Build segments
		
	for (; t <= ent->trailTime; t += step) {
		CG_TrailFunc_SpiralBeam_Helper ( es, ent, t, lastPos2);

		le = CG_AllocLocalEntity();
		re = &le->refEntity;
		le->leType = LE_FADE_ALPHA;
		le->startTime = t;
		le->endTime = t + 15000;
		le->lifeRate = 1.0 / (le->endTime - le->startTime);
	
		re->reType = RT_RAIL_CORE;
		re->customShader = weaponGraphics->missileTrailSpiralShader;
	 
		VectorCopy(lastPos, re->origin);
		VectorCopy(lastPos2, re->oldorigin);
 
		re->shaderRGBA[0] = 0xff;
	    re->shaderRGBA[1] = 0xff;
	    re->shaderRGBA[2] = 0xff;
	    re->shaderRGBA[3] = 0xff;

		le->color[0] = 1.00f;
		le->color[1] = 1.00f;
		le->color[2] = 1.00f;
		le->color[3] = 1.00f;

		AxisClear( re->axis );
		VectorCopy(lastPos2, lastPos);
	}

	CG_TrailFunc_SpiralBeam_Helper ( es, ent, ent->trailTime, lastPos2);

	le = CG_AllocLocalEntity();
	re = &le->refEntity;
	le->leType = LE_FADE_ALPHA;
	le->startTime = ent->trailTime;
	le->endTime = ent->trailTime + 15000;
	le->lifeRate = 1.0 / (le->endTime - le->startTime);
	
	re->reType = RT_RAIL_CORE;
	re->customShader = weaponGraphics->missileTrailSpiralShader;
	 
	VectorCopy(lastPos, re->origin);
	VectorCopy(lastPos2, re->oldorigin);
 
	re->shaderRGBA[0] = 0xff;
	re->shaderRGBA[1] = 0xff;
	re->shaderRGBA[2] = 0xff;
	re->shaderRGBA[3] = 0xff;

	le->color[0] = 1.00f;
	le->color[1] = 1.00f;
	le->color[2] = 1.00f;
	le->color[3] = 1.00f;

	AxisClear( re->axis );
}


/*
=======================
CG_TrailFunc_FadeTail
=======================
*/
void CG_TrailFunc_FadeTail( centity_t *cent ) {
	entityState_t	*es;
	cg_userWeapon_t	*weaponGraphics;
	vec3_t			delta;

	es = &cent->currentState;
	
	weaponGraphics = CG_FindUserWeaponGraphics( es->clientNum, es->weapon );
	
	if ( !weaponGraphics->missileTrailShader || !weaponGraphics->missileTrailRadius ) {
		return;
	}

	// If we didn't draw the tail last frame this is a new instantiation
	// of the entity and we will have to reset the tail positions.
	if ( cent->lastTrailTime < (cg.time - cg.frametime - 200) ) { // -200; give 0.2 sec leeway, just in case
		BG_EvaluateTrajectoryDelta( es, &es->pos, cg.time, delta );
		CG_ResetTrail( es->number, cent->lerpOrigin, VectorLength( delta ),
			weaponGraphics->missileTrailRadius, weaponGraphics->missileTrailShader, NULL );
	}
	
	CG_UpdateTrailHead( es->number, cent->lerpOrigin );

	cent->lastTrailTime = cg.time;
}


/*
===============
CG_Torch
===============
*/
static void CG_Torch( centity_t *cent ) {
	entityState_t		*s1;
	cg_userWeapon_t		*weaponGraphics;

	s1 = &cent->currentState;
	weaponGraphics = CG_FindUserWeaponGraphics(s1->clientNum, s1->weapon);
}


/*
===============
CG_Missile
===============
*/
static void CG_Missile( centity_t *cent ) {
	refEntity_t			ent;
	entityState_t		*s1;
	cg_userWeapon_t		*weaponGraphics;
	float				missileScale;
	int					missileChargeLvl;
	playerState_t		*ps;
	int					missilePowerLevelCurrent;
	int					missilePowerLevelTotal;
	float				radiusScale;
	qboolean			missileIsStruggling;
	qboolean heldLocal;
	qboolean			splash;
	vec3_t				origin, lastPos;
	int					contents;
	int					lastContents;
	vec3_t				start, end;
	trace_t				trace;
	ps = &cg.predictedPlayerState;
	s1 = &cent->currentState;
	weaponGraphics = CG_FindUserWeaponGraphics(s1->clientNum, s1->weapon);
/*
	// Water bubble/splash setup

	BG_EvaluateTrajectory( s1, &s1->pos, cg.time, origin );
	contents = CG_PointContents( origin, -1 );

	BG_EvaluateTrajectory( s1, &s1->pos, cent->trailTime, lastPos );
	lastContents = CG_PointContents( lastPos, -1 );

	VectorCopy( cent->lerpOrigin, end );
	end[2] -= 64;

	VectorCopy( cent->lerpOrigin, start );
	start[2] += 64;

	// trace down to find the surface
	trap_CM_BoxTrace( &trace, start, end, NULL, NULL, 0, ( CONTENTS_WATER | CONTENTS_SLIME | CONTENTS_LAVA ) );

	splash = qtrue;

	contents = trap_CM_PointContents( end, 0 );
	if ( !( contents & ( CONTENTS_WATER | CONTENTS_SLIME | CONTENTS_LAVA ) ) ) {
		splash = qfalse;
	}

	contents = trap_CM_PointContents( start, 0 );
	if ( contents & ( CONTENTS_SOLID | CONTENTS_WATER | CONTENTS_SLIME | CONTENTS_LAVA ) ) {
		splash = qfalse;
	}

	if ( trace.fraction == 1.0 ) {
		splash = qfalse;
	}

	cent->trailTime = cg.time;
*/
	// The missile's charge level was stored in this field. We hijacked it on the
	// server to be able to transmit the missile's own charge level.
	missileChargeLvl = s1->powerups;
	missilePowerLevelTotal = s1->dashDir[0];
	missilePowerLevelCurrent = s1->dashDir[1];
	missileIsStruggling = s1->time2!=ASC_HELD_POWER_VISUAL_TAG && s1->dashDir[2]!=0;

	// Obtain the scale the missile must have.
	if (weaponGraphics->chargeGrowth) {
		// below the start, we use the lowest form
		if (weaponGraphics->chargeStartPct >= missileChargeLvl) {
			missileScale = weaponGraphics->chargeStartsize;
		} else {
			// above the end, we use the highest form
			if (weaponGraphics->chargeEndPct <= missileChargeLvl) {
				missileScale = weaponGraphics->chargeEndsize;
			} else {
				float	PctRange;
				float	PctVal;
				float	SizeRange;
				float	SizeVal;

				// inbetween, we work out the value
				PctRange = weaponGraphics->chargeEndPct - weaponGraphics->chargeStartPct;
				PctVal = missileChargeLvl - weaponGraphics->chargeStartPct;

				SizeRange = weaponGraphics->chargeEndsize - weaponGraphics->chargeStartsize;
				SizeVal = (PctVal / PctRange) * SizeRange;
				missileScale = SizeVal + weaponGraphics->chargeStartsize;
			}
		}
	} else {
		missileScale = 1;
	}
	missileScale = missileScale * weaponGraphics->missileSize;

	if(missilePowerLevelCurrent >= (missilePowerLevelTotal * 2)){
		missilePowerLevelCurrent = missilePowerLevelTotal * 2;
	}

	radiusScale = (float)missilePowerLevelCurrent / (float)missilePowerLevelTotal;
	missileScale = missileScale * radiusScale;
    if (s1->eType==ET_MISSILE && s1->origin2[2]>0 && s1->time2!=ASC_HELD_POWER_VISUAL_TAG)
        missileScale=s1->origin2[2]*.10f;
	heldLocal = s1->time2 == ASC_HELD_POWER_VISUAL_TAG && cg.snap
		&& (s1->generic1==cg.snap->ps.clientNum+1 || (s1->dashDir[2]>=1
			&& (s1->otherEntityNum==cg.snap->ps.clientNum+1 || s1->otherEntityNum2==cg.snap->ps.clientNum+1)));
	/* Render-only compression at the hands. Server collision and damage are
	 * unchanged; full attack size returns immediately after release. */
	if ( heldLocal && missileScale > 16.0f ) missileScale = 16.0f;

	if (radiusScale > 1.0f){
		radiusScale = 1.0f;
	}else if(radiusScale < 0.0f){
		radiusScale = 0.0f;
	}

	// calculate the axis
	 VectorCopy( s1->angles, cent->lerpAngles);
	
	// If it's a guided missile, and belongs to this client, return its position to cg.
	if((cent->currentState.clientNum == cg.clientNum) && (cent->currentState.eFlags & EF_GUIDED)){
		VectorCopy(cent->lerpOrigin, cg.guide_target);
		cg.guide_view = qtrue;
	}
/*
	if (splash) {
		CG_WaterSplash(trace.endpos, missileScale);
	}
*/
	// add trails
	if ( !heldLocal && weaponGraphics->missileTrailShader && weaponGraphics->missileTrailRadius ) {
		if ( cent->currentState.eType == ET_MISSILE ) {
			CG_TrailFunc_FadeTail( cent );
			if ( contents & lastContents & CONTENTS_WATER ) {
				CG_BubbleTrail( lastPos, origin, 64 );
			}
		} else if ( cent->currentState.eType == ET_BEAMHEAD ) {
			if ( cent->currentState.eFlags & EF_GUIDED  &&
						!weaponGraphics->missileTrailSpiralShader &&
				        !weaponGraphics->missileTrailSpiralRadius &&
						!weaponGraphics->missileTrailSpiralOffset ) {
				CG_TrailFunc_BendyBeam( cent );
			} else if ( weaponGraphics->missileTrailSpiralShader &&
						weaponGraphics->missileTrailSpiralRadius &&
						weaponGraphics->missileTrailSpiralOffset ) {
				CG_TrailFunc_SpiralBeam( cent );
			} else {
				CG_TrailFunc_StraightBeam( cent );
			}
		}
	}

	// add dynamic light
	if ( weaponGraphics->missileDlightRadius ) {
		trap_R_AddLightToScene(cent->lerpOrigin,
			(heldLocal ? 20 : 100) * weaponGraphics->missileDlightRadius, 
			weaponGraphics->missileDlightColor[0],
			weaponGraphics->missileDlightColor[1],
			weaponGraphics->missileDlightColor[2] );
	}

	// add missile sound
	if ( weaponGraphics->missileSound ) {
		vec3_t	velocity;

		BG_EvaluateTrajectoryDelta( &cent->currentState, &cent->currentState.pos, cg.time, velocity );

		trap_S_AddLoopingSound( cent->currentState.number, cent->lerpOrigin, velocity, weaponGraphics->missileSound );
	}

	// create the render entity
	memset (&ent, 0, sizeof(ent));
	VectorCopy( cent->lerpOrigin, ent.origin);
	VectorCopy( cent->lerpOrigin, ent.oldorigin);
	if ( heldLocal ) {
		ent.shaderRGBA[0] = ent.shaderRGBA[1] = ent.shaderRGBA[2] = 190;
		ent.shaderRGBA[3] = 220;
	}

	// JUHOX: draw BeamHead missile lens flare effects
	if ( !heldLocal ) CG_AddMissileLensFlare(cent);

	if ( ! (weaponGraphics->missileModel && weaponGraphics->missileSkin) ) {
		ent.reType = RT_SPRITE;
		ent.radius = 4 * missileScale;
		ent.rotation = 0;
		ent.customShader = weaponGraphics->missileShader;
		//ent.shaderRGBA[0] = radiusScale;
		//ent.shaderRGBA[1] = radiusScale;
		//ent.shaderRGBA[2] = radiusScale;
		//ent.shaderRGBA[3] = radiusScale;
		trap_R_AddRefEntityToScene( &ent );
		if ( !heldLocal ) CG_PlayerSplash(cent, 500 / (missileScale / 4));
	} else {
		ent.reType = RT_MODEL;
		if ( (weaponGraphics->missileStruggleModel && weaponGraphics->missileStruggleSkin) && missileIsStruggling/*(s1->dashDir[2] != 0.0f)*/) {
			ent.hModel = weaponGraphics->missileStruggleModel;
			ent.customSkin = weaponGraphics->missileStruggleSkin;
		} else {
			ent.hModel = weaponGraphics->missileModel;
			ent.customSkin = weaponGraphics->missileSkin;
		}

		ent.renderfx = RF_NOSHADOW;
		if ( heldLocal ) {
			vec3_t mins, maxs, extent;
			float modelRadius;
			trap_R_ModelBounds(ent.hModel,mins,maxs);
			VectorSubtract(maxs,mins,extent);
			modelRadius = VectorLength(extent)*0.5f;
			if ( modelRadius > 0 && modelRadius*missileScale > 64 )
				missileScale = 64/modelRadius;
		}
		//ent.shaderRGBA[0] = radiusScale;
		//ent.shaderRGBA[1] = radiusScale;
		//ent.shaderRGBA[2] = radiusScale;
		//ent.shaderRGBA[3] = radiusScale;

		// We want something simple for simple roll-spinning missiles,
		// but will use quaternions to get a correct yaw rotation for
		// disk attacks and the like.
		if ( !weaponGraphics->missileSpin[0] && !weaponGraphics->missileSpin[1] ) {
					
			// convert direction of travel into axis
			if ( VectorNormalize2( s1->pos.trDelta, ent.axis[0] ) == 0 ) {
				ent.axis[0][2] = 1;
			}
			// spin as it moves
			if ( s1->pos.trType != TR_STATIONARY ) {
				RotateAroundDirection( ent.axis, weaponGraphics->missileSpin[2] * cg.time / 4.0f );
			} else {
				RotateAroundDirection( ent.axis, weaponGraphics->missileSpin[2] * s1->time );
			}
		} else {
			vec3_t tempAngles;
			vec4_t quatOrient;
			vec4_t quatRot;
			vec4_t quatResult;
			vec3_t spinRotate;

			// convert direction of travel into axis
			if ( VectorNormalize2( s1->pos.trDelta, ent.axis[0] ) == 0 ) {
				ent.axis[0][0] = 1;
			}

			if ( s1->pos.trType != TR_STATIONARY ) {
				VectorSet( spinRotate, cg.time / 4.0f, cg.time / 4.0f, cg.time / 4.0f );
			} else {
				VectorSet( spinRotate, s1->time, s1->time, s1->time );
			}
			VectorPieceWiseMultiply( spinRotate, weaponGraphics->missileSpin, spinRotate );

			vectoangles( ent.axis[0], tempAngles );
			AnglesToQuat( tempAngles, quatOrient );
			AnglesToQuat( spinRotate, quatRot );
			QuatMul( quatOrient, quatRot, quatResult );
			QuatToAxis( quatResult, ent.axis );
		}

		ent.nonNormalizedAxes = qtrue;
		VectorScale(ent.axis[0], missileScale, ent.axis[0]);
		VectorScale(ent.axis[1], missileScale, ent.axis[1]);
		VectorScale(ent.axis[2], missileScale, ent.axis[2]);

		trap_R_AddRefEntityToScene( &ent );
		CG_PlayerSplash(cent, 500 / missileScale);
	}

	// Check if the missile is in a struggle, and if so, do effects for it.
	if( missileIsStruggling ){
		CG_AddEarthquake(cent->lerpOrigin, 10000, 1, 0, 1, 50);
	}

	// Check if it is a groundskimmer missile and activate a new debris trail
	// if the entity is a entering into the PVS this frame.
	if ( s1->eType == ET_SKIMMER ) {
		//if ( cent->lastPVSTime < ( cg.time - cg.frametime - 100 )) { // 100 msec leeway for inconsistency in engine timing
		if (!missileIsStruggling){
			if ( !CG_FrameHist_WasInPVS( s1->number )) {
				PSys_SpawnCachedSystem( "TrailDebris", cent->lerpOrigin, NULL, cent, NULL, qfalse, qfalse );
			}
		}
	}

	// Check if we should activate a missile specific particle system
	//if ( cent->lastPVSTime < ( cg.time - cg.frametime - 100) ) {
	if ( !CG_FrameHist_WasInPVS( s1->number )) {
		if ( weaponGraphics->missileParticleSystem[0] ) {
			vec3_t tempAxis[3];

			AnglesToAxis( cent->lerpAngles, tempAxis );
			PSys_SpawnCachedSystem( weaponGraphics->missileParticleSystem, cent->lerpOrigin, tempAxis, cent, NULL, qfalse, qfalse );
		}
	}
}

/*
===============
CG_Mover
===============
*/
/*static*/ void CG_Mover( centity_t *cent ) {	// JUHOX: also called from cg_draw.c for lens flare editor
	refEntity_t			ent;
	entityState_t		*s1;

	s1 = &cent->currentState;

	// create the render entity
	memset (&ent, 0, sizeof(ent));
	VectorCopy( cent->lerpOrigin, ent.origin);
	VectorCopy( cent->lerpOrigin, ent.oldorigin);
	AnglesToAxis( cent->lerpAngles, ent.axis );
    if(s1->time2==27491 && s1->generic1>0) {
        int axis;float scale=s1->generic1*.01f;
        for(axis=0;axis<3;axis++)VectorScale(ent.axis[axis],scale,ent.axis[axis]);
        ent.nonNormalizedAxes=qtrue;
    }

	ent.renderfx = RF_NOSHADOW;

	// flicker between two skins (FIXME?)
	ent.skinNum = ( cg.time >> 6 ) & 1;

	// get the model, either as a bmodel or a modelindex
	if ( s1->solid == SOLID_BMODEL ) {
		ent.hModel = cgs.inlineDrawModel[s1->modelindex];
	} else {
		ent.hModel = cgs.gameModels[s1->modelindex];
	}

	// add to refresh list
	trap_R_AddRefEntityToScene(&ent);

	// add the secondary model
	if ( s1->modelindex2 ) {
		ent.skinNum = 0;
		ent.hModel = cgs.gameModels[s1->modelindex2];
		trap_R_AddRefEntityToScene(&ent);
	}

}

/*
===============
CG_Beam

Also called as an event
===============
*/
void CG_Beam( centity_t *cent ) {
	refEntity_t			ent;
	entityState_t		*s1;

	s1 = &cent->currentState;

	// create the render entity
	memset (&ent, 0, sizeof(ent));
	VectorCopy( s1->pos.trBase, ent.origin );
	VectorCopy( s1->origin2, ent.oldorigin );
	AxisClear( ent.axis );
	ent.reType = RT_BEAM;

	ent.renderfx = RF_NOSHADOW;

	// add to refresh list
	trap_R_AddRefEntityToScene(&ent);
}


/*
===============
CG_Portal
===============
*/
static void CG_UltimateWave(centity_t *cent) {
    const entityState_t *state=&cent->currentState;
    float radius=state->dashDir[0], fade=1;
    if (cent->ultimateVisualTime!=state->time) {
        const vec3_t up={0,0,1};
        cent->ultimateVisualTime=state->time;
        if (cg.time-state->time<850)
            CG_SpawnAscBlast(cent->lerpOrigin,up,Com_Clamp(480,1550,state->origin2[0]*.076f),
                (int)state->dashDir[1],NULL,state->origin2[2]<=0);
    }
    if (cent->interpolate && cent->nextState.eType==ET_EXPLOSION
        && cent->nextState.time2==ASC_ULTIMATE_WAVE_TAG
        && cent->nextState.time==state->time)
        radius+=(cent->nextState.dashDir[0]-radius)*cg.frameInterpolation;
    if (state->origin2[1]>0)
        fade=Com_Clamp(0,1,1-(cg.time-state->origin2[1])/(float)ASC_ULTIMATE_WAVE_TAIL_MS);
    CG_DrawAscWave(cent->lerpOrigin,radius,fade,(int)state->dashDir[1],
        state->dashDir[2]!=0,state->origin2[2]);
}

static void CG_Portal( centity_t *cent ) {
	refEntity_t			ent;
	entityState_t		*s1;

	s1 = &cent->currentState;

	// create the render entity
	memset (&ent, 0, sizeof(ent));
	VectorCopy( cent->lerpOrigin, ent.origin );
	VectorCopy( s1->origin2, ent.oldorigin );
	ByteToDir( s1->eventParm, ent.axis[0] );
	PerpendicularVector( ent.axis[1], ent.axis[0] );

	// negating this tends to get the directions like they want
	// we really should have a camera roll value
	VectorSubtract( vec3_origin, ent.axis[1], ent.axis[1] );

	CrossProduct( ent.axis[0], ent.axis[1], ent.axis[2] );
	ent.reType = RT_PORTALSURFACE;
	ent.oldframe = s1->powerups;
	ent.frame = s1->frame;		// rotation speed
	ent.skinNum = s1->clientNum/256.0 * 360;	// roll offset

	// add to refresh list
	trap_R_AddRefEntityToScene(&ent);
}


/*
=========================
CG_AdjustPositionForMover

Also called by client movement prediction code
=========================
*/
void CG_AdjustPositionForMover( const vec3_t in, int moverNum, int fromTime, int toTime, vec3_t out ) {
	centity_t	*cent;
	vec3_t	oldOrigin, origin, deltaOrigin;
	vec3_t	oldAngles, angles, deltaAngles;

	if ( moverNum <= 0 || moverNum >= ENTITYNUM_MAX_NORMAL ) {
		VectorCopy( in, out );
		return;
	}

	cent = &cg_entities[ moverNum ];
	if ( cent->currentState.eType != ET_MOVER ) {
		VectorCopy( in, out );
		return;
	}

	BG_EvaluateTrajectory( &cent->currentState, &cent->currentState.pos, fromTime, oldOrigin );
	BG_EvaluateTrajectory( &cent->currentState, &cent->currentState.apos, fromTime, oldAngles );

	BG_EvaluateTrajectory( &cent->currentState, &cent->currentState.pos, toTime, origin );
	BG_EvaluateTrajectory( &cent->currentState, &cent->currentState.apos, toTime, angles );

	VectorSubtract( origin, oldOrigin, deltaOrigin );
	VectorSubtract( angles, oldAngles, deltaAngles );

	VectorAdd( in, deltaOrigin, out );

	// FIXME: origin change when on a rotating object
}


/*
=============================
CG_InterpolateEntityPosition
=============================
*/
static void CG_InterpolateEntityPosition( centity_t *cent ) {
	vec3_t		current, next;
	float		f;

	// it would be an internal error to find an entity that interpolates without
	// a snapshot ahead of the current one
	if ( cg.nextSnap == NULL ) {
		CG_Error( "CG_InterpolateEntityPosition: cg.nextSnap == NULL" );
	}

	f = cg.frameInterpolation;

	// this will linearize a sine or parabolic curve, but it is important
	// to not extrapolate player positions if more recent data is available
	BG_EvaluateTrajectory( &cent->currentState, &cent->currentState.pos, cg.snap->serverTime, current );
	BG_EvaluateTrajectory( &cent->nextState, &cent->nextState.pos, cg.nextSnap->serverTime, next );

	cent->lerpOrigin[0] = current[0] + f * ( next[0] - current[0] );
	cent->lerpOrigin[1] = current[1] + f * ( next[1] - current[1] );
	cent->lerpOrigin[2] = current[2] + f * ( next[2] - current[2] );

	BG_EvaluateTrajectory( &cent->currentState, &cent->currentState.apos, cg.snap->serverTime, current );
	BG_EvaluateTrajectory( &cent->nextState, &cent->nextState.apos, cg.nextSnap->serverTime, next );

	cent->lerpAngles[0] = LerpAngle( current[0], next[0], f );
	cent->lerpAngles[1] = LerpAngle( current[1], next[1], f );
	cent->lerpAngles[2] = LerpAngle( current[2], next[2], f );
}


/*
===============
CG_CalcEntityLerpPositions

===============
*/
static void CG_CalcEntityLerpPositions( centity_t *cent ) {

	// if this player does not want to see extrapolated players
	if ( !cg_smoothClients.integer ) {
		// make sure the clients use TR_INTERPOLATE
		if ( cent->currentState.number < MAX_CLIENTS ) {
			cent->currentState.pos.trType = TR_INTERPOLATE;
			cent->nextState.pos.trType = TR_INTERPOLATE;
		}
	}

	if ( cent->interpolate && cent->currentState.pos.trType == TR_INTERPOLATE ) {
		CG_InterpolateEntityPosition( cent );
		return;
	}

	// first see if we can interpolate between two snaps for
	// linear extrapolated clients
	if ( cent->interpolate && cent->currentState.pos.trType == TR_LINEAR_STOP &&
											cent->currentState.number < MAX_CLIENTS) {
		CG_InterpolateEntityPosition( cent );
		return;
	}

	// just use the current frame and evaluate as best we can
	BG_EvaluateTrajectory( &cent->currentState, &cent->currentState.pos, cg.time, cent->lerpOrigin );
	BG_EvaluateTrajectory( &cent->currentState, &cent->currentState.apos, cg.time, cent->lerpAngles );

	// adjust for riding a mover if it wasn't rolled into the predicted
	// player state
	if ( cent != &cg.predictedPlayerEntity ) {
		CG_AdjustPositionForMover( cent->lerpOrigin, cent->currentState.groundEntityNum, 
		cg.snap->serverTime, cg.time, cent->lerpOrigin );
	}
}

/*
===============
CG_TeamBase
===============
*/
static void CG_TeamBase( centity_t *cent ){}

/*
===============
CG_AddCEntity

===============
*/
static void CG_AddCEntity( centity_t *cent ) {
	// event-only entities will have been dealt with already
	if ( cent->currentState.eType >= ET_EVENTS ) {
		return;
	}

	// calculate the current origin
	CG_CalcEntityLerpPositions( cent );

	// add automatic effects
	CG_EntityEffects( cent );

	switch ( cent->currentState.eType ) {
	default:
		CG_Error( "Bad entity type: %i\n", cent->currentState.eType );
		break;
	case ET_GENERAL:
		CG_General( cent );
		break;
	case ET_PLAYER:
		//CG_CalcEntityLerpWeaponCharges( cent );
		CG_Player( cent );
		break;
	case ET_ITEM:
		CG_Item( cent );
		break;
	case ET_MISSILE:
		CG_Missile( cent );		
		break;
	case ET_MOVER:
		CG_Mover( cent );
		break;
	case ET_BEAM:
		CG_Beam( cent );
		break;
	case ET_EXPLOSION:
		if (cent->currentState.time2==ASC_ULTIMATE_WAVE_TAG) {
			CG_UltimateWave(cent);
			break;
		}
	case ET_PORTAL:
		CG_Portal( cent );
		break;
	case ET_SPEAKER:
		CG_Speaker( cent );
		break;
	case ET_INVISIBLE:
		break;
	case ET_PUSH_TRIGGER:
		break;
	case ET_TELEPORT_TRIGGER:
		break;
	case ET_BEAMHEAD:
		CG_Missile( cent );
		break;
	case ET_FORCEFIELD:
		CG_Missile( cent );
		break;
	case ET_SKIMMER:
		CG_Missile( cent );
		break;
	case ET_TORCH:
		CG_Torch( cent );
		break;
	}

	//cent->lastPVSTime = cg.time;
	CG_FrameHist_SetPVS( cent->currentState.number );
}

/*
===============
CG_AddPacketEntities

===============
*/
void CG_AddPacketEntities( void ) {
	int					num;
	centity_t			*cent;
	playerState_t		*ps;

	// set cg.frameInterpolation
	if ( cg.nextSnap ) {
		int		delta;

		delta = (cg.nextSnap->serverTime - cg.snap->serverTime);
		if ( delta == 0 ) {
			cg.frameInterpolation = 0;
		} else {
			cg.frameInterpolation = (float)( cg.time - cg.snap->serverTime ) / delta;
		}
	} else {
		cg.frameInterpolation = 0;	// actually, it should never be used, because 
									// no entities should be marked as interpolating
	}

	// the auto-rotating items will all have the same axis
	cg.autoAngles[0] = 0;
	cg.autoAngles[1] = ( cg.time & 2047 ) * 360 / 2048.0;
	cg.autoAngles[2] = 0;

	cg.autoAnglesFast[0] = 0;
	cg.autoAnglesFast[1] = ( cg.time & 1023 ) * 360 / 1024.0f;
	cg.autoAnglesFast[2] = 0;

	AnglesToAxis( cg.autoAngles, cg.autoAxis );
	AnglesToAxis( cg.autoAnglesFast, cg.autoAxisFast );

    memset(cg.seatedRider,0,sizeof(cg.seatedRider));
    for(num=0;num<cg.snap->numEntities;num++){
        entityState_t *b=&cg.snap->entities[num];
        if(b->eType==ET_GENERAL && b->time2==POD_MODEL &&
           b->otherEntityNum2>0 && b->otherEntityNum2<=MAX_CLIENTS)
            cg.seatedRider[b->otherEntityNum2-1]=qtrue;
        if(b->eType==ET_GENERAL && b->time2==SKY_MODEL){
            int k;
            for(k=0;k<4;k++){
                int rider=CG_CarOccupant(b,k);
                if(rider>=0 && rider<MAX_CLIENTS)cg.seatedRider[rider]=b->otherEntityNum+2;
            }
        }
    }
	// generate and add the entity from the playerstate
	ps = &cg.predictedPlayerState;
	BG_PlayerStateToEntityState( ps, &cg.predictedPlayerEntity.currentState, qfalse );
	/*
	 * El playerState copiado por FOLLOW es la representacion mas fiable del
	 * jugador observado. Se dibuja siempre; mas abajo se omite solamente su
	 * duplicado del snapshot para evitar el antiguo "jugador fantasma".
	 */
	CG_AddCEntity( &cg.predictedPlayerEntity );

	// lerp the non-predicted value for lightning gun origins
	CG_CalcEntityLerpPositions( &cg_entities[ cg.snap->ps.clientNum ] );

	// add each entity sent over by the server
	for ( num = 0 ; num < cg.snap->numEntities ; num++ ) {
		cent = &cg_entities[ cg.snap->entities[ num ].number ];
		if (
			( cg.snap->ps.pm_flags & PMF_FOLLOW )
			&& cent->currentState.number == cg.snap->ps.clientNum
		) {
			continue;
		}
		CG_AddCEntity( cent );
	}
}
