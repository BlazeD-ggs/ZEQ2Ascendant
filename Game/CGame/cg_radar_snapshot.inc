/* Reliable bounded chunks; publish only a complete snapshot, including empty. */
static radar_t ascRadarPending[MAX_CLIENTS];
static int ascRadarSequence=-1,ascRadarReceived;
void CG_RadarSnapshotReset(void) {
    ascRadarSequence=-1;ascRadarReceived=0;
    memset(ascRadarPending,0,sizeof(ascRadarPending));
}
static qboolean CG_RadarEntry(const char *s,radar_t *entry) {
    int values[8],field,digit,negative,value;
    for(field=0;field<8;field++) {
        negative=*s=='-';if(negative) s++;
        if(*s<'0' || *s>'9') return qfalse;
        value=0;
        while(*s>='0' && *s<='9') {
            digit=*s++-'0';
            if(value>(2147483647-digit)/10) return qfalse;
            value=value*10+digit;
        }
        values[field]=negative?-value:value;
        if(field<7) {if(*s++!=',') return qfalse;} else if(*s) return qfalse;
    }
    if(values[0]<0 || values[0]>=MAX_CLIENTS || values[1]<0 || values[2]<0
        || values[3]<TEAM_FREE || values[3]>=TEAM_SPECTATOR
        || values[4]<0 || (values[4]&~(RADAR_WARN|RADAR_BURST|RADAR_KNOCKOUT|RADAR_HELP))) return qfalse;
    memset(entry,0,sizeof(*entry));
    entry->clientNum=values[0];entry->pl=values[1];entry->plMax=values[2];
    entry->team=values[3];entry->properties=values[4];
    VectorSet(entry->pos,values[5],values[6],values[7]);entry->valid=qtrue;
    return qtrue;
}
static qboolean CG_RadarNumber(const char *s,int *out) {
    int value=0,digit;
    if(!*s) return qfalse;
    while(*s) {
        if(*s<'0' || *s>'9') return qfalse;
        digit=*s++-'0';if(value>(2147483647-digit)/10) return qfalse;
        value=value*10+digit;
    }
    *out=value;return qtrue;
}
static void CG_RadarReceive(void) {
    int sequence,offset,count,final,i,j;
    radar_t entry;
    if(!CG_RadarNumber(CG_Argv(1),&sequence) || !CG_RadarNumber(CG_Argv(2),&offset)
        || !CG_RadarNumber(CG_Argv(3),&count) || !CG_RadarNumber(CG_Argv(4),&final)) {
        CG_RadarSnapshotReset();return;
    }
    if(sequence<0 || offset<0 || count<0 || offset>MAX_CLIENTS
        || count>MAX_CLIENTS-offset || (final!=0 && final!=1)
        || trap_Argc()!=count+5) {CG_RadarSnapshotReset();return;}
    if(!offset) {
        CG_RadarSnapshotReset();ascRadarSequence=sequence;
    }
    if(sequence!=ascRadarSequence || offset!=ascRadarReceived) {CG_RadarSnapshotReset();return;}
    for(i=0;i<count;i++) {
        if(!CG_RadarEntry(CG_Argv(i+5),&entry)) {CG_RadarSnapshotReset();return;}
        for(j=0;j<ascRadarReceived;j++)
            if(ascRadarPending[j].clientNum==entry.clientNum) {CG_RadarSnapshotReset();return;}
        ascRadarPending[ascRadarReceived++]=entry;
    }
    if(final) {
        memcpy(cg_playerOrigins,ascRadarPending,sizeof(ascRadarPending));
        CG_RadarSnapshotReset();
    }
}
static void CG_RadarReceiveLegacy(void) {
    int count,i;
    CG_RadarSnapshotReset();
    if(!CG_RadarNumber(CG_Argv(1),&count) || count>MAX_CLIENTS || trap_Argc()!=count+2) return;
    for(i=0;i<count;i++) if(!CG_RadarEntry(CG_Argv(i+2),&ascRadarPending[i])) return;
    memcpy(cg_playerOrigins,ascRadarPending,sizeof(ascRadarPending));
    CG_RadarSnapshotReset();
}
