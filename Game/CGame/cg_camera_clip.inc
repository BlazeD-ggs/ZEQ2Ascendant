/* Final collision resolution starts inside the fighter's free volume, not
 * at a shoulder/head offset that may already be beyond a ceiling or wall.
 * No new camera settings; normal unobstructed framing stays unchanged. */
static qboolean ASC_ResolveCameraClip(const vec3_t anchor,const vec3_t desired,
	int clientNum,vec3_t result) {
	vec3_t mins={-4,-4,-4}, maxs={4,4,4};
	vec3_t direction,side,end,offset,best;
	trace_t tr;
	float distance,length,bestScore,score;
	int i;
	CG_Trace(&tr,anchor,mins,maxs,desired,clientNum,MASK_CAMERACLIP);
	VectorCopy(desired,result);
	VectorSubtract(desired,anchor,direction); distance=VectorNormalize(direction);
	if (!tr.startsolid && !tr.allsolid && tr.fraction>=1) {
		if(distance>=64 || distance<1) return qfalse;
		/* A preceding camera style may already have collapsed its arm against
		 * a wall. Only seek a wider frame if that short arm is obstructed. */
		VectorMA(anchor,128,direction,end);
		CG_Trace(&tr,anchor,mins,maxs,end,clientNum,MASK_CAMERACLIP);
		if(!tr.startsolid && !tr.allsolid && tr.fraction>=1) return qfalse;
	}
	/* Never accept endpos from a startsolid trace. */
	VectorCopy(anchor,best); bestScore=0;
	if (distance<1) VectorSet(direction,-1,0,0);
	VectorSet(side,-direction[1],direction[0],0);
	if (VectorNormalize(side)<0.01f) VectorSet(side,1,0,0);
	for(i=0;i<10;i++) {
		if(i==0) VectorCopy(desired,end);
		else if(i>=6) {
			/* Slide along a wall rather than keeping every alternative aimed
			 * partly into the same surface. */
			VectorMA(anchor,(i&1)?-128:128,side,end);
			if(i>=8) end[2]-=64;
		}
		else {
			VectorMA(anchor,96,direction,end);
			if(i==1 || i==2) VectorMA(end,i==1?96:-96,side,end);
			if(i>=3) end[2]-=64;
			if(i==4 || i==5) VectorMA(end,i==4?96:-96,side,end);
		}
		CG_Trace(&tr,anchor,mins,maxs,end,clientNum,MASK_CAMERACLIP);
		if(tr.startsolid || tr.allsolid) continue;
		VectorSubtract(tr.endpos,anchor,offset); length=VectorNormalize(offset);
		if(length<=6) continue;
		/* Retreat from the surface instead of lifting into it. */
		length-=4;
		VectorMA(anchor,length,offset,end);
		score=length;
		if(i==0) score+=32; /* retain authored framing whenever usable */
		if(score>bestScore) { bestScore=score; VectorCopy(end,best); }
	}
	VectorCopy(best,result);
	return qtrue;
}
