#ifndef ASC_SONY_REPORT_H
#define ASC_SONY_REPORT_H
/* Sony input report layouts verified against Sony's hid-playstation driver
 * and SDL's HIDAPI PS4/PS5 drivers. Independent bounded input-only decoder. */
typedef struct {
    unsigned char axis[4],trigger[2];
    unsigned short buttons; /* A B X Y L1 R1 Share Options L3 R3 */
    unsigned char hat; /* clockwise bit order: up right down left */
} ascSonyState_t;
static int ASC_SonyFamily(unsigned short vendor,unsigned short product) {
    if(vendor!=0x054c) return 0;
    if(product==0x05c4 || product==0x09cc) return 1;
    if(product==0x0ce6 || product==0x0df2) return 2;
    return 0;
}
static unsigned int ASC_SonyCRC(const unsigned char *data,int length) {
    unsigned int crc=0xffffffffu;
    int i,j;
    for(i=-1;i<length;i++) {
        crc^=i<0 ? 0xa1 : data[i];
        for(j=0;j<8;j++) crc=(crc>>1)^((crc&1) ? 0xedb88320u : 0);
    }
    return ~crc;
}
static int ASC_SonyDecode(int family,const unsigned char *data,int length,ascSonyState_t *state) {
    const unsigned char *p;
    int start,buttons,triggers,i,hat;
    static const unsigned char hats[9]={1,3,2,6,4,12,8,9,0};
    ascSonyState_t next;
    if(!data || !state || length<1 || (family!=1 && family!=2)) return 0;
    /* Windows pads DS4 BT reads to the collection's maximum report size.
     * Decode only the known input prefix; extended CRC stays mandatory. */
    if(family==1 && length==547 && (data[0]==1 || data[0]==0x11)) length=78;
    if(data[0]==1 && (length==10 || length==64 || length==78)) {
        start=1;
        /* BT simple reports are padded to the collection's maximum length
         * by Windows. A DualSense full USB report is exactly 64 bytes. */
        buttons=(family==2 && length==64) ? 7 : 4;
        triggers=buttons==7 ? 4 : 7;
    } else if(length==78 && ((family==1 && data[0]==0x11) || (family==2 && data[0]==0x31))) {
        unsigned int actual=(unsigned int)data[74]|((unsigned int)data[75]<<8)|
            ((unsigned int)data[76]<<16)|((unsigned int)data[77]<<24);
        if(ASC_SonyCRC(data,74)!=actual) return 0;
        start=family==1 ? 3 : 2; buttons=family==1 ? 4 : 7; triggers=family==1 ? 7 : 4;
    } else return 0;
    if(length<start+buttons+2 || length<start+triggers+2) return 0;
    p=data+start;
    for(i=0;i<4;i++) next.axis[i]=p[i];
    next.trigger[0]=p[triggers]; next.trigger[1]=p[triggers+1];
    next.buttons=0;
    if(p[buttons]&0x20) next.buttons|=1<<0; /* Cross -> A */
    if(p[buttons]&0x40) next.buttons|=1<<1; /* Circle -> B */
    if(p[buttons]&0x10) next.buttons|=1<<2; /* Square -> X */
    if(p[buttons]&0x80) next.buttons|=1<<3; /* Triangle -> Y */
    for(i=0;i<2;i++) if(p[buttons+1]&(1<<i)) next.buttons|=1<<(4+i);
    for(i=4;i<8;i++) if(p[buttons+1]&(1<<i)) next.buttons|=1<<(i+2);
    hat=p[buttons]&15; next.hat=hats[hat<8 ? hat : 8];
    *state=next;
    return 1;
}
#endif
