#define ASC_AUDIO_CODEC
#include "../asc_voice.h"

#ifdef _WIN32
#include <windows.h>
#include <mmsystem.h>
static HWAVEIN avMic;
static WAVEHDR avHeaders[4];
static short avBuffer[4][ASC_SAMPLES];
static int avRead;
static void AV_Close(void){
    int i;
    if(!avMic)return;
    waveInReset(avMic);
    for(i=0;i<4;i++)if(avHeaders[i].dwFlags&WHDR_PREPARED)
        waveInUnprepareHeader(avMic,avHeaders+i,sizeof(WAVEHDR));
    waveInClose(avMic);avMic=NULL;avRead=0;
}
static int AV_Open(void){
    int i;
    WAVEFORMATEX fmt={WAVE_FORMAT_PCM,1,8000,16000,2,16,0};
    if(waveInOpen(&avMic,WAVE_MAPPER,&fmt,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR){avMic=NULL;return 0;}
    memset(avHeaders,0,sizeof(avHeaders));
    for(i=0;i<4;i++){
        avHeaders[i].lpData=(LPSTR)avBuffer[i];avHeaders[i].dwBufferLength=sizeof(avBuffer[i]);
        if(waveInPrepareHeader(avMic,avHeaders+i,sizeof(WAVEHDR)) ||
           waveInAddBuffer(avMic,avHeaders+i,sizeof(WAVEHDR))){AV_Close();return 0;}
    }
    if(waveInStart(avMic)){AV_Close();return 0;}
    return 1;
}
static int AV_Capture(short *samples){
    WAVEHDR *h=avHeaders+avRead;
    if(!avMic || !(h->dwFlags&WHDR_DONE))return 0;
    if(h->dwBytesRecorded!=sizeof(avBuffer[0])){AV_Close();return 0;}
    memcpy(samples,avBuffer[avRead],sizeof(avBuffer[0]));
    avRead=(avRead+1)%4;h->dwBytesRecorded=0;
    if(waveInAddBuffer(avMic,h,sizeof(WAVEHDR)))AV_Close();
    return 1;
}
#elif defined(__ANDROID__)
#include <dlfcn.h>
/* Dynamically resolve AAudio on Android 8 and newer. The engine also runs
 * on older devices, where voice input remains unavailable. */
static void *avLib,*avStream;
static int (*avCreate)(void **),(*avDelete)(void *),(*avStart)(void *),(*avStop)(void *);
static int (*avOpen)(void *,void **),(*avClose)(void *),(*avRead)(void *,void *,int,int64_t);
static void (*avDirection)(void *,int),(*avFormat)(void *,int),(*avChannels)(void *,int),(*avRate)(void *,int);
static short avPCM[ASC_SAMPLES*6];
static int avCount;
static void AV_Close(void){
    if(avStream){avStop(avStream);avClose(avStream);avStream=NULL;}
    avCount=0;
}
static int AV_Open(void){
    void *b=NULL;
    int result;
    if(!avLib)avLib=dlopen("libaaudio.so",RTLD_NOW|RTLD_LOCAL);
    if(!avLib)return 0;
#define ASC_GET(fn,name) if(!(fn=dlsym(avLib,"AAudio" name)))return 0
    ASC_GET(avCreate,"_createStreamBuilder");ASC_GET(avDelete,"StreamBuilder_delete");
    ASC_GET(avStart,"Stream_requestStart");ASC_GET(avStop,"Stream_requestStop");
    ASC_GET(avOpen,"StreamBuilder_openStream");ASC_GET(avClose,"Stream_close");ASC_GET(avRead,"Stream_read");
    ASC_GET(avDirection,"StreamBuilder_setDirection");ASC_GET(avFormat,"StreamBuilder_setFormat");
    ASC_GET(avChannels,"StreamBuilder_setChannelCount");ASC_GET(avRate,"StreamBuilder_setSampleRate");
#undef ASC_GET
    if(avCreate(&b)!=0 || !b)return 0;
    avDirection(b,1);avFormat(b,1);avChannels(b,1);avRate(b,48000);
    result=avOpen(b,&avStream);avDelete(b);
    if(result || !avStream){avStream=NULL;return 0;}
    if(avStart(avStream)){AV_Close();return 0;}
    return 1;
}
static int AV_Capture(short *samples){
    int i,n;
    if(!avStream)return 0;
    n=avRead(avStream,avPCM+avCount,ASC_SAMPLES*6-avCount,0);
    if(n<0 || n>ASC_SAMPLES*6-avCount){AV_Close();return 0;}
    avCount+=n;
    if(avCount!=ASC_SAMPLES*6)return 0;
    for(i=0;i<ASC_SAMPLES;i++){
        short *p=avPCM+6*i;samples[i]=(p[0]+p[1]+p[2]+p[3]+p[4]+p[5])/6;
    }
    avCount=0;return 1;
}
#else
static void AV_Close(void){}
static int AV_Open(void){return 0;}
static int AV_Capture(short *samples){return 0;}
#endif
static int avSpeaking;
extern qboolean Key_IsDown(int keynum);
void CL_AscVoiceStop(void){
    if(avSpeaking)AV_Close();
    avSpeaking=0;
}
static int AV_Enabled(void){
    int mode=Cvar_VariableIntegerValue("ascVoice");
    const char *info;
    if(mode<1 || mode>3 || AV_STATE!=CA_ACTIVE || clc.demoplaying)return 0;
    info=cl.gameState.stringData+cl.gameState.stringOffsets[CS_SERVERINFO];
    return !strcmp(Info_ValueForKey(info,"sv_ascVoice"),"1")?mode:0;
}
void CL_AscVoiceFrame(void){
    int channel;
    if(Cvar_VariableIntegerValue("ascMicMute") || !Key_IsDown('v') || Key_GetCatcher() || !(channel=AV_Enabled())){
        CL_AscVoiceStop();return;
    }
    if(avSpeaking && avSpeaking!=channel)CL_AscVoiceStop();
    if(!avSpeaking){
        avSpeaking=channel;
        if(!AV_Open())Com_Printf("Ascendant: microphone unavailable. Check input permissions.\n");
    }
}
static void CL_SendAscVoice(msg_t *msg){
    byte data[ASC_PACKET]; short pcm[ASC_SAMPLES];
    if(!avSpeaking || Cvar_VariableIntegerValue("ascMicMute") || Key_GetCatcher() || !Key_IsDown('v') || AV_Enabled()!=avSpeaking || msg->cursize+ASC_PACKET*2+512>=msg->maxsize || !AV_Capture(pcm))return;
    AV_Encode(pcm,data);
    MSG_WriteByte(msg,ASC_VOICE_CMD);MSG_WriteByte(msg,avSpeaking);
    MSG_WriteData(msg,data,ASC_PACKET);
}
void CL_ReceiveAscVoice(msg_t *msg){
    int src=MSG_ReadByte(msg),channel=MSG_ReadByte(msg),gain=MSG_ReadByte(msg);
    short pcm[ASC_SAMPLES]; byte data[ASC_PACKET];
    static unsigned int next[MAX_CLIENTS];
    unsigned int now=cls.realtime;
    int vol,i;
    extern int CL_AscVoiceVolume(int);
    MSG_ReadData(msg,data,ASC_PACKET);
    if(msg->readcount>msg->cursize || src<0 || src>=MAX_CLIENTS || gain<1 ||
       channel<1 || channel!=AV_Enabled() || !(vol=CL_AscVoiceVolume(src)))return;
    if((int)(next[src]-now)>100 && next[src]-now<1000)return;
    if((int)(now-next[src])>50 || next[src]-now>=1000)next[src]=now;
    next[src]+=50;
    if(!AV_Decode(data,pcm))return;
    if(vol!=100)for(i=0;i<ASC_SAMPLES;i++){
        int value=(int)pcm[i]*vol/100;
        pcm[i]=(short)(value>32767?32767:value< -32768?-32768:value);
    }
#ifdef __ANDROID__
    S_RawSamples(src+1,ASC_SAMPLES,8000,2,1,(const byte*)pcm,gain/255.0f,-1);
#else
    S_RawSamples(src+1,ASC_SAMPLES,8000,2,1,(const byte*)pcm,gain/255.0f);
#endif
}
