/* Windows input-only Sony HID backend. No driver, output report, pairing,
 * device settings, touchpad, audio or adaptive-trigger modifications. */
#include <windows.h>
#include <setupapi.h>
#include "asc_sony_report.h"
typedef struct {ULONG Size; USHORT VendorID,ProductID,VersionNumber;} ascHidAttributes_t;
typedef struct {
    USHORT Usage,UsagePage,InputReportByteLength,OutputReportByteLength,FeatureReportByteLength;
    USHORT Reserved[17];
    USHORT NumberLinkCollectionNodes,NumberInputButtonCaps,NumberInputValueCaps,NumberInputDataIndices;
    USHORT NumberOutputButtonCaps,NumberOutputValueCaps,NumberOutputDataIndices;
    USHORT NumberFeatureButtonCaps,NumberFeatureValueCaps,NumberFeatureDataIndices;
} ascHidCaps_t;
static struct {
    HMODULE hid,setup;
    HANDLE handle,event;
    OVERLAPPED read;
    /* DS4 Bluetooth collections advertise 547 bytes (largest report),
     * even though gameplay input uses the simple/78-byte reports. */
    unsigned char buffer[1024];
    DWORD reportLength;
    int family,nextScan,pending,lastPacket;
    ascSonyState_t state;
    qboolean buttons[10],triggers[2],dpad[4];
    int dpadKey[4];
    void (__stdcall *guid)(GUID*);
    BOOLEAN (__stdcall *attributes)(HANDLE,ascHidAttributes_t*);
    BOOLEAN (__stdcall *preparsed)(HANDLE,void**);
    BOOLEAN (__stdcall *freePreparsed)(void*);
    LONG (__stdcall *caps)(void*,ascHidCaps_t*);
    HDEVINFO (WINAPI *getDevices)(const GUID*,PCSTR,HWND,DWORD);
    BOOL (WINAPI *enumInterfaces)(HDEVINFO,PSP_DEVINFO_DATA,const GUID*,DWORD,PSP_DEVICE_INTERFACE_DATA);
    BOOL (WINAPI *detail)(HDEVINFO,PSP_DEVICE_INTERFACE_DATA,PSP_DEVICE_INTERFACE_DETAIL_DATA_A,DWORD,PDWORD,PSP_DEVINFO_DATA);
    BOOL (WINAPI *destroyDevices)(HDEVINFO);
} sony;
static cvar_t *in_sony,*in_sonyNo;

static void IN_SonyRelease(void) {
    int i;
    IN_PadTestPublish(0,0,0,0,0,0,0);
    for(i=0;i<10;i++) if(sony.buttons[i]) {
        Com_QueueEvent(0,SE_KEY,K_JOY1+i,qfalse,0,NULL);sony.buttons[i]=qfalse;
    }
    for(i=0;i<2;i++) if(sony.triggers[i]) {
        Com_QueueEvent(0,SE_KEY,K_JOY16+i,qfalse,0,NULL);sony.triggers[i]=qfalse;
    }
    for(i=0;i<4;i++) if(sony.dpad[i]) {
        Com_QueueEvent(0,SE_KEY,sony.dpadKey[i],qfalse,0,NULL);sony.dpad[i]=qfalse;
    }
    for(i=0;i<MAX_JOYSTICK_AXIS;i++) IN_QueueAnalogAxis(i,0);
}
static void IN_SonyClose(void) {
    IN_SonyRelease();
    if(sony.handle && sony.handle!=INVALID_HANDLE_VALUE) {
        /* Cancel on the same input thread, then wait only for cancellation
         * before freeing OVERLAPPED storage / its event. */
        CancelIo(sony.handle);
        if(sony.pending) {DWORD bytes; GetOverlappedResult(sony.handle,&sony.read,&bytes,TRUE);}
        CloseHandle(sony.handle);
    }
    if(sony.event) CloseHandle(sony.event);
    sony.handle=NULL;sony.event=NULL;sony.pending=0;sony.family=0;
    Cvar_Set("in_padConnected","0");
    Cvar_Set("in_padDeviceName","");
}
static void IN_SonyShutdown(void) {
    IN_SonyClose();
    if(sony.hid) FreeLibrary(sony.hid);
    if(sony.setup) FreeLibrary(sony.setup);
    memset(&sony,0,sizeof(sony));
}
static void IN_SonyScan(void) {
    GUID guid;
    HDEVINFO devices;
    SP_DEVICE_INTERFACE_DATA iface;
    DWORD i;
    int index=0;
    if(!sony.hid || !sony.setup) return;
    sony.guid(&guid);
    devices=sony.getDevices(&guid,NULL,NULL,DIGCF_PRESENT|DIGCF_DEVICEINTERFACE);
    if(devices==INVALID_HANDLE_VALUE) return;
    for(i=0;i<128;i++) {
        char detailBuffer[2048];
        PSP_DEVICE_INTERFACE_DETAIL_DATA_A detail=(PSP_DEVICE_INTERFACE_DETAIL_DATA_A)detailBuffer;
        HANDLE handle;
        ascHidAttributes_t attrs;
        ascHidCaps_t caps;
        void *preparsed=NULL;
        int family;
        memset(&iface,0,sizeof(iface));iface.cbSize=sizeof(iface);
        if(!sony.enumInterfaces(devices,NULL,&guid,i,&iface)) break;
        memset(detailBuffer,0,sizeof(detailBuffer));detail->cbSize=sizeof(*detail);
        if(!sony.detail(devices,&iface,detail,sizeof(detailBuffer),NULL,NULL)) continue;
        handle=CreateFileA(detail->DevicePath,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,FILE_FLAG_OVERLAPPED,NULL);
        if(handle==INVALID_HANDLE_VALUE) continue;
        memset(&attrs,0,sizeof(attrs));attrs.Size=sizeof(attrs);
        if(!sony.attributes(handle,&attrs) || !(family=ASC_SonyFamily(attrs.VendorID,attrs.ProductID))) {CloseHandle(handle);continue;}
        memset(&caps,0,sizeof(caps));
        if(!sony.preparsed(handle,&preparsed)) {CloseHandle(handle);continue;}
        if(sony.caps(preparsed,&caps)<0) {sony.freePreparsed(preparsed);CloseHandle(handle);continue;}
        sony.freePreparsed(preparsed);
        if(caps.UsagePage!=1 || (caps.Usage!=4 && caps.Usage!=5) || caps.InputReportByteLength<10 || caps.InputReportByteLength>sizeof(sony.buffer)) {CloseHandle(handle);continue;}
        if(index++!=in_sonyNo->integer) {CloseHandle(handle);continue;}
        sony.event=CreateEvent(NULL,TRUE,FALSE,NULL);
        if(!sony.event) {CloseHandle(handle);break;}
        sony.handle=handle;sony.family=family;sony.reportLength=caps.InputReportByteLength;
        memset(&sony.read,0,sizeof(sony.read));sony.read.hEvent=sony.event;
        sony.lastPacket=Sys_Milliseconds();
        Cvar_Set("in_padConnected","1");
        Cvar_Set("in_padDeviceName",family==1 ? "DualShock 4 (HID)" : "DualSense (HID)");
        Com_Printf("Ascendant: native %s input opened.\n",family==1 ? "DualShock 4" : "DualSense");
        break;
    }
    sony.destroyDevices(devices);
}
static void IN_SonyInit(void) {
    memset(&sony,0,sizeof(sony));
    sony.hid=LoadLibraryA("hid.dll");sony.setup=LoadLibraryA("setupapi.dll");
#define SONY_PROC(member,module,name) *(FARPROC*)&sony.member=GetProcAddress(sony.module,name)
    if(sony.hid && sony.setup) {
        SONY_PROC(guid,hid,"HidD_GetHidGuid");SONY_PROC(attributes,hid,"HidD_GetAttributes");
        SONY_PROC(preparsed,hid,"HidD_GetPreparsedData");SONY_PROC(freePreparsed,hid,"HidD_FreePreparsedData");SONY_PROC(caps,hid,"HidP_GetCaps");
        SONY_PROC(getDevices,setup,"SetupDiGetClassDevsA");SONY_PROC(enumInterfaces,setup,"SetupDiEnumDeviceInterfaces");
        SONY_PROC(detail,setup,"SetupDiGetDeviceInterfaceDetailA");SONY_PROC(destroyDevices,setup,"SetupDiDestroyDeviceInfoList");
    }
#undef SONY_PROC
    if(!sony.guid || !sony.attributes || !sony.preparsed || !sony.freePreparsed || !sony.caps ||
        !sony.getDevices || !sony.enumInterfaces || !sony.detail || !sony.destroyDevices) {IN_SonyShutdown();return;}
    IN_SonyScan();sony.nextScan=Sys_Milliseconds()+2000;
}
static void IN_SonyEmit(const ascSonyState_t *s) {
    int i,key,threshold=(int)(in_joystickThreshold->value*255);
    unsigned int testButtons=s->buttons;
    qboolean down;
    if(threshold<1) threshold=1;
    if(s->trigger[0]>threshold) testButtons|=1u<<10;
    if(s->trigger[1]>threshold) testButtons|=1u<<11;
    testButtons|=(unsigned int)s->hat<<12;
    IN_PadTestPublish(testButtons,IN_ScaleJoystickAxis((Sint16)((int)s->axis[0]*257-32768)),
        IN_ScaleJoystickAxis((Sint16)((int)s->axis[1]*257-32768)),
        IN_ScaleJoystickAxis((Sint16)((int)s->axis[2]*257-32768)),
        IN_ScaleJoystickAxis((Sint16)((int)s->axis[3]*257-32768)),s->trigger[0],s->trigger[1]);
    if(in_joystickUseAnalog->integer) {
        IN_QueueAnalogAxis(AXIS_SIDE,IN_ScaleJoystickAxis((Sint16)((int)s->axis[0]*257-32768)));
        IN_QueueAnalogAxis(AXIS_FORWARD,-IN_ScaleJoystickAxis((Sint16)((int)s->axis[1]*257-32768)));
        IN_QueueAnalogAxis(AXIS_YAW,IN_ScaleJoystickAxis((Sint16)((int)s->axis[2]*257-32768)));
        IN_QueueAnalogAxis(AXIS_PITCH,IN_ScaleJoystickAxis((Sint16)((int)s->axis[3]*257-32768)));
    }
    for(i=0;i<10;i++) {
        down=(s->buttons&(1<<i))!=0;
        if(down!=sony.buttons[i]) {Com_QueueEvent(0,SE_KEY,K_JOY1+i,down,0,NULL);sony.buttons[i]=down;}
    }
    for(i=0;i<2;i++) {
        down=s->trigger[i]>threshold;
        if(down!=sony.triggers[i]) {Com_QueueEvent(0,SE_KEY,K_JOY16+i,down,0,NULL);sony.triggers[i]=down;}
    }
    for(i=0;i<4;i++) {
        down=(s->hat&(1<<i))!=0;key=IN_HatKey(0,i);
        /* Retain the key used on press across gameplay/menu transitions. */
        if(sony.dpad[i] && (!down || key!=sony.dpadKey[i])) {
            Com_QueueEvent(0,SE_KEY,sony.dpadKey[i],qfalse,0,NULL);sony.dpad[i]=qfalse;
        }
        if(down && !sony.dpad[i]) {sony.dpadKey[i]=key;sony.dpad[i]=qtrue;Com_QueueEvent(0,SE_KEY,key,qtrue,0,NULL);}
    }
}
static void IN_SonyMove(void) {
    int i,now=Sys_Milliseconds();
    DWORD bytes,error;
    if(!sony.handle) {
        if(now>=sony.nextScan) {sony.nextScan=now+2000;IN_SonyScan();}
        return;
    }
    /* Bounded drain: input must never stall the render/server loop. */
    for(i=0;i<32;i++) {
        if(sony.pending) {
            if(!GetOverlappedResult(sony.handle,&sony.read,&bytes,FALSE)) {
                if(GetLastError()==ERROR_IO_INCOMPLETE) break;
                IN_SonyClose();return;
            }
            sony.pending=0;
        } else {
            ResetEvent(sony.event);
            if(!ReadFile(sony.handle,sony.buffer,sony.reportLength,&bytes,&sony.read)) {
                error=GetLastError();
                if(error==ERROR_IO_PENDING) {sony.pending=1;break;}
                IN_SonyClose();return;
            }
        }
        if(ASC_SonyDecode(sony.family,sony.buffer,bytes,&sony.state)) {
            sony.lastPacket=now;IN_SonyEmit(&sony.state);
        }
    }
    /* A radio disconnect may leave a pending read instead of an error. */
    if(now-sony.lastPacket>1500) {IN_SonyClose();sony.nextScan=now+2000;}
}
