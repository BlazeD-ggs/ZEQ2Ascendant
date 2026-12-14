#define MUSICTYPES 10
typedef struct{
	char *playlist[MUSICTYPES][32];
	int trackLength[MUSICTYPES][32];
	qboolean random;
	qboolean started;
	int typeSize[MUSICTYPES];
	int lastTrack[MUSICTYPES];
	int currentType;
	int fadeAmount;
	int endTime;
}musicSystem;
typedef enum {
	battle,
	idle,
	idleWater,
	idleDanger,
	struggle,
	standoff,
	standoffDanger,
	victoryGood,
	victoryEvil,
	transform
}trackTypes;
void CG_CheckMusic(void);
