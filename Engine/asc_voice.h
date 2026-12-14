/* Ascendant: mono IMA ADPCM, independent 50 ms blocks at 8 kHz.
 * Fixed-length messages. No negotiated allocation, codec input or packet sizes. */
#define ASC_VOICE_CMD 39
#define ASC_VOICE_RULE 73
#define ASC_SAMPLES 400
#define ASC_PACKET (3+ASC_SAMPLES/2)
#define ASC_VOICE_RADIUS 2200.0f
#ifdef ASC_AUDIO_CODEC
static const int ascSteps[89]={
7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,
97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,
658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,
3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,
13899,15289,16818,18500,20350,22385,24623,27086,29794,32767};
static int AV_Apply(int nibble,int sample,int *index) {
    static const int shift[]={-1,-1,-1,-1,2,4,6,8};
    int step=ascSteps[*index], amount=step>>3;
    if(nibble&4)amount+=step;
    if(nibble&2)amount+=step>>1;
    if(nibble&1)amount+=step>>2;
    *index+=shift[nibble&7];
    if(*index<0)*index=0;
    if(*index>88)*index=88;
    sample+=(nibble&8)?-amount:amount;
    return sample>32767?32767:sample< -32768?-32768:sample;
}
static void AV_Encode(const short *pcm,unsigned char *dst) {
    int i, sample=pcm[0], index=32;
    dst[0]=(unsigned char)sample;dst[1]=(unsigned char)((unsigned short)sample>>8);dst[2]=index;
    for(i=0;i<ASC_SAMPLES;i++){
        int d=pcm[i]-sample,n=d<0?8:0,step=ascSteps[index];
        if(d<0)d=-d;
        if(d>=step){n|=4;d-=step;}
        if(d>=step/2){n|=2;d-=step/2;}
        if(d>=step/4)n|=1;
        sample=AV_Apply(n,sample,&index);
        if(i&1)dst[3+i/2]|=(n<<4);else dst[3+i/2]=(unsigned char)n;
    }
}
static int AV_Decode(const unsigned char *src,short *pcm) {
    int i, sample=(short)(src[0]|(src[1]<<8)),index=src[2];
    if(index>88)return 0;
    for(i=0;i<ASC_SAMPLES;i++){
        sample=AV_Apply((src[3+i/2]>>((i&1)*4))&15,sample,&index);
        pcm[i]=(short)sample;
    }
    return 1;
}
#endif
