#ifndef BG_GROUNDPROFILES_H
#define BG_GROUNDPROFILES_H
/* ZEQ2 adaptation layer for wheeled/tracked ground vehicles. The original
 * Military Forces source is kept separately, without replacing this game's
 * player state, weapon system, or network protocol. Model-independent tuning. */
typedef struct {float maxSpeed,reverseSpeed,acceleration,turnRate;} groundProfile_t;
static const groundProfile_t groundProfiles[3]={
    {1400,300,900,85}, /* light wheeled vehicle / Capsule test body */
    {900,220,500,60},  /* heavy wheeled transport */
    {600,180,300,45}   /* tracked vehicle, supports stationary pivot */
};
static const groundProfile_t *GroundProfile(int type) {
    return &groundProfiles[type>=0 && type<3 ? type : 0];
}
#endif
