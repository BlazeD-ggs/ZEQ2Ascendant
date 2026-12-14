#ifndef ZEQ_AI_RETREAT_POLICY_H
#define ZEQ_AI_RETREAT_POLICY_H
typedef struct {
    int decided;
    int lastDanger;
} zeqAIRetreatChance_t;

/* One decision per danger episode, not per AI tick. Two seconds without
 * danger rearm the roll; changing threat/reason alone does not. */
static int ZEQ_AI_RetreatChanceReady(zeqAIRetreatChance_t *state, int reason, int now) {
    if (!reason) {
        if (now - state->lastDanger >= 2000) state->decided = 0;
        return 0;
    }
    state->lastDanger = now;
    return !state->decided;
}
static int ZEQ_AI_RetreatChanceRoll(zeqAIRetreatChance_t *state, int roll) {
    if (state->decided) return 0;
    state->decided = 1;
    return roll >= 0 && roll < 20;
}
/* Pure tactical policy: 0 stay, 1 survival, 2 pressure, 3 burst, 4 emergency.
 * No random roll every frame and no movement/resource privileges. */
static int ZEQ_AI_RetreatReason(float health, float fatigue, float powerRatio,
    int aggressors, float recentDamage, float aggression, float retreat) {
    float threshold;
    if (aggression<0) aggression=0;
    if (aggression>1) aggression=1;
    if (retreat<0) retreat=0;
    if (retreat>1) retreat=1;
    threshold=0.30f-0.10f*aggression+0.10f*retreat;
    if (health<=0.10f && (powerRatio>1.05f || aggressors>=2)) return 4;
    if (health<threshold) return 1;
    if (aggressors>=2 && (health<0.65f || fatigue<0.40f)) return 2;
    if (recentDamage>=0.15f && fatigue<0.45f) return 3;
    return 0;
}
#endif
