#ifndef ZEQ_AI_SOCIAL_POLICY_H
#define ZEQ_AI_SOCIAL_POLICY_H
/* Rolls are event-level: never retry per frame until success. */
static int ASC_SocialRoll(int roll,int percent) {return roll>=0 && roll<percent;}
#endif
