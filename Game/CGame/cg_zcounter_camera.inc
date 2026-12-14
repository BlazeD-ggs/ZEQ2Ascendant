/* Local presentation only. Timings come from the authoritative exchange;
 * camera cuts never alter input, parry windows, animation or game speed. */
typedef struct {
	qboolean initialized;
	int client, target, lastTime, lastRole, lastRemaining, cutAt, shot, sequence;
	vec3_t axis, eye, from;
	float fov, fromFov;
} ascZShotCamera_t;

static float ASC_ZShotEase(float t) {
	t=Com_Clamp(0,1,t);
	return t*t*(3-2*t);
}

/* Keep a conservative body box for both participants inside the lens. Back
 * the eye away along its existing ray rather than changing the cinematic
 * angle/FOV. This also supports ultrawide views with less vertical space. */
static void ASC_ZShotFit(const vec3_t self,const vec3_t other,const vec3_t focus,
	float fov,float aspect,vec3_t eye) {
	vec3_t forward, right, up, delta, centers[2], relative;
	float distance, required, tangent, depth, horizontal, vertical;
	float depthRadius, horizontalRadius, verticalRadius, gap;
	int i;
	VectorSubtract(focus,eye,forward); distance=VectorNormalize(forward);
	if (distance<1) return;
	VectorSet(right,-forward[1],forward[0],0);
	if (VectorNormalize(right)<0.01f) VectorSet(right,1,0,0);
	CrossProduct(right,forward,up);
	VectorCopy(self,centers[0]); VectorSubtract(other,self,delta);
	gap=VectorLength(delta);
	if (gap>120) VectorScale(delta,120/gap,delta);
	VectorAdd(self,delta,centers[1]);
	/* Close-up framing protects heads/upper torsos, not both full bodies.
	 * Full-body fitting was silently undoing every cinematic dolly-in. */
	depthRadius=(fabs(forward[0])+fabs(forward[1]))*14+fabs(forward[2])*14;
	horizontalRadius=(fabs(right[0])+fabs(right[1]))*14+fabs(right[2])*14;
	verticalRadius=(fabs(up[0])+fabs(up[1]))*14+fabs(up[2])*14;
	tangent=tan(fov*0.5f*M_PI/180.0f)*0.90f;
	aspect=Com_Clamp(1,4,aspect); required=distance;
	for(i=0;i<2;i++) {
		VectorSubtract(centers[i],focus,relative);
		depth=DotProduct(relative,forward)-depthRadius;
		horizontal=(fabs(DotProduct(relative,right))+horizontalRadius)/tangent-depth;
		vertical=(fabs(DotProduct(relative,up))+verticalRadius)*aspect/tangent-depth;
		if (horizontal>required) required=horizontal;
		if (vertical>required) required=vertical;
	}
	VectorMA(focus,-required,forward,eye);
}

static void ASC_ZShotFrame(ascZShotCamera_t *s,int now,int client,int target,
	int role,int remaining,const vec3_t self,const vec3_t other,const vec3_t fallback,
	vec3_t eye,vec3_t focus,float *fov) {
	/* Same side of the action axis across cuts: do not spin 180 degrees
	 * whenever the fighters exchange places during a Zanzoken. */
	static const float shots[4][3]={{80,52,18},{92,64,26},{70,72,12},{86,56,34}};
	vec3_t delta, right, orbitAxis, orbitRight, goal;
	float distance, phase, impact, until, dolly, angle, c, sn, transition, lens;
	qboolean reset, cut;
	int shot, sequence;
	reset=!s->initialized || s->client!=client || s->target!=target
		|| now<s->lastTime || now-s->lastTime>250;
	if (reset) {
		sequence=s->initialized && s->client==client && s->target==target && now>=s->lastTime
			? (s->sequence+1)%4 : 0;
		memset(s,0,sizeof(*s)); s->initialized=qtrue;
		s->sequence=sequence;
		s->client=client; s->target=target; s->cutAt=now;
		VectorSubtract(other,self,s->axis); s->axis[2]=0;
		if (VectorNormalize(s->axis)<0.01f) {
			VectorCopy(fallback,s->axis); s->axis[2]=0;
			if (VectorNormalize(s->axis)<0.01f) VectorSet(s->axis,1,0,0);
		}
		s->shot=(sequence+(role>0 ? 0 : 1))%4;
	}
	cut=!reset && (role!=s->lastRole || remaining>s->lastRemaining+80);
	if (cut) {
		s->shot=(s->shot+1)%4; s->cutAt=now;
		VectorCopy(s->eye,s->from); s->fromFov=s->fov;
	}
	VectorSubtract(other,self,delta); distance=VectorLength(delta);
	/* Frame both fighters during the exchange; after the launch do not
	 * drag the camera hundreds of units down after the falling opponent. */
	if (distance>120) { VectorScale(delta,120/distance,delta); distance=120; }
	VectorMA(self,role>0 ? 0.44f : 0.56f,delta,focus);
	until=remaining-ASC_ZCOUNTER_RECOVERY_MS;
	phase=ASC_ZShotEase(1-until/ASC_DOWN_STRIKE_MS);
	impact=until>=0 ? ASC_ZShotEase(1-until/150.0f) : 1-ASC_ZShotEase(-until/220.0f);
	/* Tight forward three-quarter shots; hull framing may back the eye away
	 * when separation/height requires it, without widening the normal lens. */
	lens=32-4*impact;
	angle=(phase-0.5f)*0.14f;
	c=cos(angle); sn=sin(angle);
	VectorSet(right,-s->axis[1],s->axis[0],0);
	VectorScale(s->axis,c,orbitAxis); VectorMA(orbitAxis,sn,right,orbitAxis);
	VectorScale(right,c,orbitRight); VectorMA(orbitRight,-sn,s->axis,orbitRight);
	shot=s->shot;
	dolly=(1-0.08f*impact)*(1+Com_Clamp(0,180,distance-80)*0.0025f);
	VectorMA(focus,shots[shot][0]*dolly,orbitAxis,goal);
	VectorMA(goal,shots[shot][1]*dolly,orbitRight,goal);
	goal[2]+=shots[shot][2];
	if (reset) { VectorCopy(goal,s->from); s->fromFov=lens; }
	transition=ASC_ZShotEase((now-s->cutAt)/90.0f);
	VectorSubtract(goal,s->from,eye); VectorMA(s->from,transition,eye,eye);
	*fov=s->fromFov+transition*(lens-s->fromFov);
	ASC_ZShotFit(self,other,focus,*fov,16.0f/9.0f,eye);
	VectorCopy(eye,s->eye); s->fov=*fov;
	s->lastTime=now; s->lastRole=role; s->lastRemaining=remaining;
}
