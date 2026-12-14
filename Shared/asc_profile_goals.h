#define AP_MAX_TITLE 43
#define AP_MAX_COUNTRY 252
#define AP_PROGRESS_COUNT 10
#define AP_CLEAN_WINS 9
#define AP_SECRET "asc_profileSecret"

typedef struct {
	int stat, goal, points;
} ascProfileGoal_t;

static const ascProfileGoal_t AP_Goals[AP_MAX_TITLE+1]={
	{0,0,0},
	{6,5,250}, {7,1,100}, {8,1,100},
	{9,1,25}, {9,10,100}, {9,50,400}, {10,10,250},
	{0,2500,150}, {0,10000,500}, {6,10,500},
	{7,5,350}, {8,5,350},
	{9,25,200}, {9,100,750}, {10,25,550}, {10,50,1000},
	{0,25000,750}, {0,50000,1250}, {6,1,80}, {6,25,1100},
	{7,10,700}, {8,10,700}, {5,1,60}, {5,25,650},
	{9,5,80},{10,5,120},{7,3,180},{6,3,180},{7,15,900},{11,1,400},
	{0,9000,160},{0,15000,300},{6,7,360},{8,3,240},{9,75,550},{10,15,360},
	{0,35000,850},{5,50,1000},{11,3,700},{9,150,1300},{7,20,1200},{8,20,1200},{12,1,125}
};

static int AP_GoalProgress(int title,const int *stats) {
	int i, stat=AP_Goals[title].stat, sum=0;
	if (stat<9) return stats[stat];
	if (stat==11) return stats[AP_CLEAN_WINS];
	if (stat==12) return stats[AP_PROGRESS_COUNT];
	for (i=stat==9?1:5;i<(stat==9?5:9);i++) sum+=stats[i];
	return sum;
}

static int AP_HasTitle(int title,const int *stats) {
	return AP_GoalProgress(title,stats)>=AP_Goals[title].goal;
}

static int AP_RewardPoints(const int *stats) {
	int i,points=0;
	for (i=1;i<=AP_MAX_TITLE;i++)
		if (!stats || AP_HasTitle(i,stats)) points+=AP_Goals[i].points;
	return points;
}

#define AP_BACKGROUND "asc_profileBackground"
#define AP_FRAME "asc_profileFrame"
#define AP_STYLE_COUNT 18

static const int AP_StyleGoals[2][AP_STYLE_COUNT]={
	{0,0,0,3,11,19,13,15,24,20,22,25,27,29,33,39,42,43},
	{0,4,7,9,10,19,13,15,17,20,22,26,28,30,31,37,40,39}
};

static int AP_StyleSelection(int kind,int id,const int *stats) {
	if (id<0 || id>=AP_STYLE_COUNT) return 0;
	return AP_HasTitle(AP_StyleGoals[kind][id],stats)?id:0;
}

