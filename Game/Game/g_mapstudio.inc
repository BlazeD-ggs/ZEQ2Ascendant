/* Map Studio sidecar. The normal EarthFrontiers spawn tables stay immutable. */
typedef struct { vec3_t origin; int yaw,paint; } studioPad_t;
static studioPad_t studioCars[SKY_COUNT],studioPods[POD_COUNT],studioShips[SHIP_COUNT];
static int numCars,numPods,numShips;
static qboolean studioMode;
static int StudioNumber(char **text, int limit, qboolean *ok) {
    char *s=COM_Parse(text);
    int n=0,sign=1;
    if(*s=='-'){s++;sign=-1;}
    if(!*s)*ok=qfalse;
    for(;*s;s++){
        if(*s<'0'||*s>'9'||n>limit/10){*ok=qfalse;return 0;}
        n=n*10+*s-'0';
        if(n>limit){*ok=qfalse;return 0;}
    }
    return n*sign;
}
static qboolean StudioLoadFleet(const char *map) {
    char file[MAX_QPATH],data[2048],*text=data;
    fileHandle_t f=0;
    int len,i,j,n,type;
    qboolean ok=qtrue;
    studioMode=qfalse;
    numCars=SKY_COUNT;numPods=POD_COUNT;numShips=SHIP_COUNT;
    if(!Q_stricmp(map,"EarthFrontiers"))return qtrue;
    numCars=numShips=numPods=0;
    if(Q_stricmpn(map,"ams_",4))return qfalse;
    Com_sprintf(file,sizeof(file),"maps/%s.fleet",map);
    len=trap_FS_FOpenFile(file,&f,FS_READ);
    if(len<=0||len>=sizeof(data)){if(f)trap_FS_FCloseFile(f);return qfalse;}
    trap_FS_Read(data,len,f);trap_FS_FCloseFile(f);data[len]=0;
    if(Q_stricmp(COM_Parse(&text),"ams1"))return qfalse;
    n=StudioNumber(&text,SKY_COUNT+POD_COUNT+SHIP_COUNT,&ok);
    for(i=0;i<n&&ok;i++){
        studioPad_t *p;
        type=StudioNumber(&text,5,&ok);
        if(type>=0&&type<=3&&numCars<SKY_COUNT)p=&studioCars[numCars++];
        else if(type==4&&numPods<POD_COUNT)p=&studioPods[numPods++];
        else if(type==5&&numShips<SHIP_COUNT)p=&studioShips[numShips++];
        else {ok=qfalse;break;}
        p->paint=type;
        for(j=0;j<3;j++)p->origin[j]=StudioNumber(&text,265000,&ok);
        p->yaw=StudioNumber(&text,360,&ok);
    }
    if(!ok||n<=0){numCars=numShips=numPods=0;return qfalse;}
    studioMode=qtrue;
    G_Printf("Map Studio fleet: %i cars, %i pods, %i shuttles\n",numCars,numPods,numShips);
    return qtrue;
}
static const float *ShipPadAt(int i){return studioMode?studioShips[i].origin:shuttlePads[i];}

