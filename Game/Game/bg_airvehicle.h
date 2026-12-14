#ifndef BG_AIRVEHICLE_H
#define BG_AIRVEHICLE_H

/* Hover flight. Units/s, units/s^2, degrees/s, degrees/s^2.
 * The caller owns position, collision response, input and replication.
 * Pass a normalized world throttle (length <= 1), and dt in seconds. */
typedef struct {
    float cruise, turbo, lift;
    float thrust, boostThrust, liftThrust;
    float coast, liftCoast, brake;
    float yawLimit, yawAcceleration;
} airVehicleProfile_t;

static float AirApproach(float v,float target,float step) {
    return v+Com_Clamp(-step,step,target-v);
}

/* Angular speed ramps up, then eases out before reaching the heading. */
static float AirSteer(const airVehicleProfile_t *p,float *rate,float error,float dt) {
    float target=Com_Clamp(-p->yawLimit,p->yawLimit,error*4);
    float step;
    *rate=AirApproach(*rate,target,p->yawAcceleration*dt);
    step=*rate*dt;
    if(step*error>=0 && fabs(step)>=fabs(error)){
        *rate=0;
        return error;
    }
    return step;
}

static void AirAccelerate(const airVehicleProfile_t *p,vec3_t velocity,
                          const vec3_t input,qboolean boost,qboolean brake,float dt) {
    float speed=brake?0:(boost?p->turbo:p->cruise);
    float ax=input[0]*speed-velocity[0], ay=input[1]*speed-velocity[1];
    float change=sqrt(ax*ax+ay*ay);
    float thrust=boost?p->boostThrust:p->thrust;
    float vertical=brake?0:input[2]*p->lift;
    float limit;
    if(brake)thrust=p->brake;
    else if(input[0]==0 && input[1]==0)thrust=p->coast;
    else if(input[0]*velocity[0]+input[1]*velocity[1]<0)thrust=p->brake;
    limit=change>thrust*dt ? thrust*dt/change : 1;
    velocity[0]+=ax*limit;
    velocity[1]+=ay*limit;
    thrust=brake?p->brake:(vertical==0?p->liftCoast:p->liftThrust);
    velocity[2]=AirApproach(velocity[2],vertical,thrust*dt);
}
#endif
