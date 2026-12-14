/* Physical launches and deliberate contact can interrupt an active caster.
 * Already-emitted projectiles keep their independent lifecycle. */
static qboolean G_InterruptPower(gentity_t *victim,qboolean directHit) {
 playerState_t *ps;gentity_t *shot;
 if(!victim||!victim->inuse||!victim->client)return qfalse;
 ps=&victim->client->ps;shot=victim->client->guidetarget;
 if((ps->bitFlags&(isStruggling|isDead|isUnconcious))
    || (directHit ? !BG_KiMeleeInterruptible(ps) : ps->timers[tmKnockback]<=0))return qfalse;
 if(shot&&shot->inuse&&G_UserWeaponOwnerSafe(shot)==victim&&shot->strugglingAttack)return qfalse;
 if(!(ps->bitFlags&(usingWeapon|isGuiding|isPreparing))&&ps->weaponstate==WEAPON_READY&&!shot)return qfalse;
 if(shot&&shot->inuse&&G_UserWeaponOwnerSafe(shot)==victim)G_DetachUserWeapon(shot);
 if(victim->client->guidetarget==shot)victim->client->guidetarget=NULL;
 ps->bitFlags&=~(usingWeapon|isGuiding|isPreparing);
 ps->weaponstate=WEAPON_READY;ps->weaponTime=0;
 ps->timers[tmAttackLife]=0;ps->timers[tmFreeze]=0;
 ps->stats[stChargePercentPrimary]=0;ps->stats[stChargePercentSecondary]=0;
 ps->powerLevel[plKiReserveWindup]=0;
 ps->attackPowerCurrent=0;ps->eFlags&=~EF_FIRING;
 if(directHit){
  ps->timers[tmAttack1]=ps->timers[tmAttack2]=0;
  ps->timers[tmImpede]=0;
  ps->currentSkill[WPSTAT_BITFLAGS]&=~WPF_READY;
  ps->currentSkill[WPSTAT_ALT_BITFLAGS]&=~WPF_READY;
  ps->pm_flags|=PMF_ATTACK1_HELD|PMF_ATTACK2_HELD;
  ps->timers[tmFreeze]=220;
 }
 return qtrue;
}

void G_InterruptPowerForMelee(gentity_t *victim) {
 G_InterruptPower(victim,qfalse);
}

qboolean G_InterruptPowerForMeleeHit(int victim) {
 return victim>=0 && victim<level.maxclients && G_InterruptPower(&g_entities[victim],qtrue);
}
