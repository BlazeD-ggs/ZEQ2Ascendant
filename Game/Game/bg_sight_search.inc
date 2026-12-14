/* A blind scan depends only on the observer's last facing and elapsed time,
 * never on the hidden opponent's position. Cover the full azimuth and poles. */
static void ASC_BlindSearchAngles(const vec3_t base,int elapsed,vec3_t angles) {
	if(elapsed<0) elapsed=0;
	VectorCopy(base,angles);
	angles[YAW]=AngleNormalize360(base[YAW]+(elapsed%7200)*0.05f);
	angles[PITCH]=Com_Clamp(-85,85,AngleNormalize180(base[PITCH])
		+70.0f*sin((elapsed%3600)*(2.0f*M_PI/3600.0f)));
	angles[ROLL]=base[ROLL];
}
