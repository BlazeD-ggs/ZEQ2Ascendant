#ifndef ASC_PROFILE_RANK_H
#define ASC_PROFILE_RANK_H

#define AP_RANK_FAMILIES 5
#define AP_RANK_DIVISIONS 4
#define AP_RANK_LEVELS 5
#define AP_RANK_IMAGE "interface/ascendant/profile-ranks/rank-%d.png"

/* Rank represents profile XP, using the same level in the menu and player info. */
static int AP_RankForLevel(int level) {
	int ranks=AP_RANK_FAMILIES*AP_RANK_DIVISIONS;
	int rank=level>1?(level-1)/AP_RANK_LEVELS:0;
	return rank<ranks?rank:ranks-1;
}

#endif
