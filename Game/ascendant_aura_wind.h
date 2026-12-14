/* Cosmetic world-up bending: the base stays anchored, the tip trails motion. */
#ifndef ASC_AURA_WIND_H
#define ASC_AURA_WIND_H
static void AW_Target(const vec3_t velocity,vec3_t wind){
 float length;
 VectorSet(wind,-velocity[0]*.055f,-velocity[1]*.055f,0);
 length=VectorLength(wind);if(length>24)VectorScale(wind,24/length,wind);
}
static void AW_Deform(const vec3_t origin,const vec3_t wind,float size,vec3_t point){
 float height=(point[2]-origin[2])/size;
 float t=Com_Clamp(0,1,(height+26)/96);
 VectorMA(point,t*t*size,wind,point);
}
#endif
