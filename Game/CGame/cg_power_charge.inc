/* Presentation only: launch permission comes from the server's weapon flags,
 * not an assumed percentage shared by powers with different requirements. */
static int ASC_PowerChargeStatus(const playerState_t *ps,int *percent) {
	int flags;
	qboolean secondary;
	*percent=0;
	if (ps->stats[stMeleeState]==stMeleeChargingDown
		&& !(ps->bitFlags & (isDead|isUnconcious|usingZanzoken|usingSoar|isTransforming))) {
		*percent=ps->timers[tmMeleeCharge]*100/ASC_DOWN_CHARGE_MS;
		if (*percent>100) *percent=100;
		if (*percent<0) *percent=0;
		return *percent>=100 ? 2 : 0;
	}
	if ((ps->weaponstate!=WEAPON_CHARGING && ps->weaponstate!=WEAPON_ALTCHARGING)
		|| ps->weapon<=WP_NONE || ps->currentSkill[WPSTAT_NUMCHECK]!=ps->weapon
		|| (ps->bitFlags & (isDead|isUnconcious|usingMelee|usingSoar|isTransforming))) return -1;
	secondary=ps->weaponstate==WEAPON_ALTCHARGING;
	flags=ps->currentSkill[secondary && (ps->currentSkill[WPSTAT_BITFLAGS] & WPF_ALTWEAPONPRESENT)
		? WPSTAT_ALT_BITFLAGS : WPSTAT_BITFLAGS];
	*percent=ps->stats[secondary?stChargePercentSecondary:stChargePercentPrimary];
	if (*percent<0) *percent=0;
	if (*percent>100) *percent=100;
	if (!(flags & WPF_READY)) return 0;
	return *percent>=100 ? 2 : 1;
}
