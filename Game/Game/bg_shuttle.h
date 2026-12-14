/* Shared contract for the EarthFrontiers cabin. No protocol or stat layout change.
 * stVehicleType identifies the seat, stVehicleYaw is in tenths of a degree,
 * stVehicleSpeed holds quantized deck coordinates while on foot in the cabin. */
#define SHUTTLE_MODEL 27492
#define POD_MODEL 27493
#define POD_SEAT 120
#define POD_COUNT 8
#define POD_RIDING(ps) ((ps)->stats[stVehicleType]>=POD_SEAT && (ps)->stats[stVehicleType]<POD_SEAT+POD_COUNT)
#define SKY_MODEL 27494
#define SKY_CLIP 27495
#define SKY_COUNT 12
#define SKY_SEAT 130
#define SKY_RIDING(ps) ((ps)->stats[stVehicleType]>=SKY_SEAT && (ps)->stats[stVehicleType]<SKY_SEAT+SKY_COUNT*4)
#define SKY_INDEX(ps) (((ps)->stats[stVehicleType]-SKY_SEAT)/4)
#define SKY_SLOT(ps) (((ps)->stats[stVehicleType]-SKY_SEAT)%4)
#define AIR_RIDING(ps) (POD_RIDING(ps) || SHUTTLE_RIDING(ps) || SKY_RIDING(ps))
#define SHUTTLE_SEAT 100
#define SHUTTLE_HELM 110
#define SHUTTLE_RIDING(ps) ((ps)->stats[stVehicleType] >= SHUTTLE_SEAT && (ps)->stats[stVehicleType] < SHUTTLE_HELM+10)
#define SHUTTLE_WIDTH 1340
#define SHUTTLE_BOTTOM -490
#define SHUTTLE_TOP 282
#define SHUTTLE_CONSOLE 972
#define SHUTTLE_DOOR 670
#define SHUTTLE_LOCAL_X(ps) (600 + ((ps)->stats[stVehicleSpeed] & 511))
#define SHUTTLE_LOCAL_Y(ps) (3 * ((ps)->stats[stVehicleSpeed] >> 9) - 66)
#define SHUTTLE_YAW(ps) ((ps)->stats[stVehicleYaw] * .1f)
#define SHUTTLE_NEAR(d) (fabs((d)[0]) <= 1770 && fabs((d)[1]) <= 1770 && (d)[2] >= -820 && (d)[2] <= 670 && (d)[0]*(d)[0]+(d)[1]*(d)[1] < 1770.0f*1770.0f)

