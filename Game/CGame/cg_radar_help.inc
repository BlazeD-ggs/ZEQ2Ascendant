/* Direction and soft pulsing trail stay visible for a requesting KO too.
 * Caller verifies alliance; this is not an enemy-location reveal. */
static void CG_DrawRadarHelp(float cx,float cy,float x,float y) {
	vec4_t color={0.10f,0.65f,1.0f,0.0f};
	float dx=x-cx,dy=y-cy,length=sqrt(dx*dx+dy*dy),pulse;
	int i;
	if(length<1) return;
	dx/=length;dy/=length;pulse=0.65f+0.35f*sin(cg.time*0.008f);
	for(i=0;i<12;i++) {
		float t=0.45f+i*0.04f;
		color[3]=pulse*(i+1)*0.018f;
		CG_FillRect(cx+(x-cx)*t-3,cy+(y-cy)*t-3,6,6,color);
	}
	color[3]=0.45f+0.4f*pulse;
	for(i=0;i<6;i++) {
		CG_FillRect(x-dx*i-dy*i*.7f-1,y-dy*i+dx*i*.7f-1,2,2,color);
		CG_FillRect(x-dx*i+dy*i*.7f-1,y-dy*i-dx*i*.7f-1,2,2,color);
	}
}
