// System notifications. No global keystroke capture or microphone recording.
#include "app.hpp"
#include <initguid.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <netioapi.h>
#include <ras.h>
#include <raserror.h>
#include <dbt.h>
#include <wtsapi32.h>
#include <bthdef.h>
#include <bluetoothapis.h>
#include <shellapi.h>
#include <setupapi.h>
#include <devpropdef.h>

#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <functiondiscoverykeys_devpkey.h>

bool caps=false,num=false;
HKL layout=nullptr;
DWORD ac=255,batt=255,light=255;
std::vector<HPOWERNOTIFY> powerHooks;
ULONGLONG btHold=0,routeSettles=0;
// Read-only Windows Focus sessions, when this version of Windows supports them.
struct FocusReader:IInspectable{virtual HRESULT STDMETHODCALLTYPE active(BYTE*)=0;};
struct FocusFactory:IInspectable{
 virtual HRESULT STDMETHODCALLTYPE get(FocusReader**)=0;
 virtual HRESULT STDMETHODCALLTYPE supported(BYTE*)=0;
};
static ComPtr<FocusReader> focusReader;
static int lastFocus=-1;
static void focusAlert(bool enabled){
 show({0xe708,L"Focus",enabled?L"On":L"Off",enabled?0xffa49bff:gray});
}
static void checkFocus(){
 BYTE enabled=0;
 if(focusReader&&SUCCEEDED(focusReader->active(&enabled))){
  if(lastFocus!=-1&&enabled!=lastFocus)focusAlert(enabled);
  lastFocus=enabled;
 }
}
static void watchFocus(){
 HStr cls(L"Windows.UI.Shell.FocusSessionManager");
 constexpr GUID iid={0x834df764,0xcb9a,0x5d0a,{0xaa,0x9f,0x73,0xdf,0x4f,0x24,0x93,0x95}};
 ComPtr<FocusFactory> factory;BYTE supported=0;
 if(SUCCEEDED(RoGetActivationFactory(cls.h,iid,reinterpret_cast<void**>(factory.GetAddressOf())))&&
    SUCCEEDED(factory->supported(&supported))&&supported&&SUCCEEDED(factory->get(&focusReader))&&focusReader){
   checkFocus();SetTimer(window,42,1850,nullptr);
 }
}
wstring percent(DWORD n){return n<=100?std::to_wstring(n)+L"%":L"";}
static HWND flyout=nullptr;
static double flyoutAt=0,levelAt=0;
static void hideFlyout();
void level(bool sound,float value,float from=-1){
  View v;v.glyph=sound?L'\ue995':L'\ue706';v.meter=value;v.audio=sound;v.from=from;
  levelAt=nowMs();hideFlyout();show(std::move(v));
}
void keyboard(bool isCaps,bool state){
  show({isCaps?L'\ue752':L'\ue765',isCaps?L"Caps Lock":L"Num Lock",state?L"On":L"Off",state?green:gray});
}
void muted(bool mic,bool state){
  show({mic?(state?L'\uf781':L'\ue720'):(state?L'\ue74f':L'\ue995'),mic?L"Microphone":L"Sound",state?L"Muted":L"On",state?red:green,-1,238});
}
void power(DWORD plugged,DWORD charge){
  show({plugged?L'\ue945':L'\ue83f',plugged?L"Charging":L"On battery",L"",plugged?0xff3ddc74:fg,-1,404,2,charge<=100?(int)charge:-1,!!plugged});
}
void low(DWORD charge){show({L'\ue851',L"Low battery",L"",charge<=10?red:orange,-1,404,2,(int)charge});}
void output(const Output& o){if(GetTickCount64()<btHold)return;show({outputGlyph(o.place),L"Sound output",o.name,blue});}
void keys(bool init=false){
  // Read only Windows toggle flags and the foreground thread's layout identifier.
  bool a=GetKeyState(VK_CAPITAL)&1,b=GetKeyState(VK_NUMLOCK)&1;
  HWND front=GetForegroundWindow();
  HKL l=front?GetKeyboardLayout(GetWindowThreadProcessId(front,nullptr)):layout;
  if(!init){
    if(a!=caps)keyboard(true,a);
    if(b!=num)keyboard(false,b);
    if(layout&&l&&l!=layout){
      wchar_t lang[32]=L"";
      GetLocaleInfoW(MAKELCID(LOWORD((ULONG_PTR)l),SORT_DEFAULT),LOCALE_SISO639LANGNAME,lang,32);
      CharUpperBuffW(lang,(DWORD)wcslen(lang));
      show({L'\ue774',L"Input language",lang,blue,-1,242});
    }
  }
  caps=a;num=b;layout=l;
}
struct Listener: IAudioEndpointVolumeCallback {
  bool mic;
  Listener(bool isMic):mic(isMic){}
  // These sinks are process-lifetime singletons, unregistered before COM teardown.
  ULONG STDMETHODCALLTYPE AddRef() override{return 2;}
  ULONG STDMETHODCALLTYPE Release() override{return 1;}
  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out) override{
    if(!out)return E_POINTER;
    *out=(id==IID_IUnknown||id==__uuidof(IAudioEndpointVolumeCallback))?this:nullptr;
    if(!*out)return E_NOINTERFACE;AddRef();return S_OK;
  }
  HRESULT STDMETHODCALLTYPE OnNotify(PAUDIO_VOLUME_NOTIFICATION_DATA data) override{
    if(data)PostMessageW(window,AUDIO,(mic?1:0)|(data->guidEventContext==ownChange?2:0),MAKELPARAM(int(data->fMasterVolume*10000+.5f),!!data->bMuted));return S_OK;
  }
} speaker(false),microphone(true);
struct Devices: IMMNotificationClient{
  static HRESULT listed(){PostMessageW(window,DEVICE,OUTPUT_LIST,0);return S_OK;}
  ULONG STDMETHODCALLTYPE AddRef() override{return 2;}
  ULONG STDMETHODCALLTYPE Release() override{return 1;}
  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out) override{
    if(!out)return E_POINTER;*out=(id==IID_IUnknown||id==__uuidof(IMMNotificationClient))?this:nullptr;
    if(!*out)return E_NOINTERFACE;AddRef();return S_OK;
  }
  HRESULT STDMETHODCALLTYPE OnDefaultDeviceChanged(EDataFlow flow,ERole role,LPCWSTR) override{
    if(role==eMultimedia)PostMessageW(window,DEVICE,flow==eCapture,0);return S_OK;}
  HRESULT STDMETHODCALLTYPE OnDeviceAdded(LPCWSTR) override{return listed();}
  HRESULT STDMETHODCALLTYPE OnDeviceRemoved(LPCWSTR) override{return listed();}
  HRESULT STDMETHODCALLTYPE OnDeviceStateChanged(LPCWSTR,DWORD) override{return listed();}
  HRESULT STDMETHODCALLTYPE OnPropertyValueChanged(LPCWSTR,const PROPERTYKEY) override{return S_OK;}
} devices;
IMMDeviceEnumerator* enumerator=nullptr;
IAudioEndpointVolume* ends[2]{};
bool wasMuted[2]{};
float volume=-1;
void detach(int i){
  if(!ends[i])return;
  ends[i]->UnregisterControlChangeNotify(i?&microphone:&speaker);
  ends[i]->Release();ends[i]=nullptr;
}
void attach(int i,bool notify=false){
  detach(i);
  IMMDevice* dev=nullptr;
  if(!enumerator||FAILED(enumerator->GetDefaultAudioEndpoint(i?eCapture:eRender,eMultimedia,&dev)))return;
  if(SUCCEEDED(dev->Activate(__uuidof(IAudioEndpointVolume),CLSCTX_ALL,nullptr,(void**)&ends[i]))){
    BOOL m=FALSE;ends[i]->GetMute(&m);wasMuted[i]=!!m;
    if(!i){float f=0;ends[i]->GetMasterVolumeLevelScalar(&f);volume=f*100;}
    auto hr=ends[i]->RegisterControlChangeNotify(i?&microphone:&speaker);
    if(FAILED(hr)){ends[i]->Release();ends[i]=nullptr;}
  }
  if(notify&&!i){
    routeSettles=GetTickCount64()+850;
    // An open player shows the new device in its own row, and closes that again if nobody had opened it.
    if(ui.playerOpen()){
      if(!ui.mix){ui.mix=true;ui.mixKept=false;SetTimer(window,HIDE,2600,nullptr);}
      plan();
    }else output(currentOutput());
  }
  dev->Release();
}
// Events for connectivity, battery, displays, storage, Bluetooth and sessions.
// MinGW's nldef.h currently omits the connectivity-hint declarations.
constexpr UINT NET=WM_APP+4,LINK=WM_APP+5,VPN=WM_APP+6;
constexpr UINT NETWORK_TIMER=5,VPN_TIMER=6,RADIO_TIMER=7,DISPLAY_TIMER=8,LINK_TIMER=9;
struct Hint{int level,cost;BOOLEAN approaching,over,roaming;};
using Observe=DWORD(WINAPI*)(void(WINAPI*)(void*,Hint),void*,BOOLEAN,HANDLE*);
HANDLE hintCookie=nullptr,linkCookie=nullptr,rasEvent=nullptr,rasWait=nullptr;
bool sessionWatch=false;
int monitors=0,net=-1,cost=-1,saving=-1,vpn=-1,links=-1;
int oldNet=-1,oldCost=-1;

const GUID saverId={0xe00958c0,0xc213,0x4ace,{0xac,0x77,0xfe,0xcc,0xed,0x2e,0xee,0xa5}};
void WINAPI netChanged(void*,Hint state){PostMessageW(window,NET,state.level,state.cost);}
void WINAPI linkChanged(void*,PMIB_IPINTERFACE_ROW,MIB_NOTIFICATION_TYPE){PostMessageW(window,LINK,0,0);}
void WINAPI rasChanged(PVOID,BOOLEAN){PostMessageW(window,VPN,0,0);}
void connection(int n){
  if(n==3)show({L'\ue774',L"Internet",L"Online",green});
  else if(n==4)show({L'\ue774',L"Internet",L"Limited",orange});
  else if(n==2||n==1)show({L'\ue774',L"Internet",n==2?L"Local only":L"Offline",orange});
}
void usage(bool limited){show({L'\ue968',L"Metered network",limited?L"On":L"Off",limited?orange:gray,-1,252});}
void netUpdate(){
  if(oldNet>=0&&oldNet!=net)connection(net);
  else if(net==3&&cost>0&&oldCost>0&&(cost>=2)!=(oldCost>=2))usage(cost>=2);
  oldNet=net;oldCost=cost;
}
void access(bool wifi,bool active){
  show({wifi?L'\ue701':L'\ue839',wifi?L"Wi-Fi":L"Ethernet",active?L"Online":L"Offline",active?blue:gray});
}
void adapters(){
  MIB_IF_TABLE2* table=nullptr;if(GetIfTable2(&table)!=NO_ERROR)return;
  int bits=0;
  for(ULONG i=0;i<table->NumEntries;++i){
    auto& row=table->Table[i];
    if(row.OperStatus!=IfOperStatusUp||!row.InterfaceAndOperStatusFlags.HardwareInterface)continue;
    if(row.Type==IF_TYPE_IEEE80211)bits|=1;
    if(row.Type==IF_TYPE_ETHERNET_CSMACD)bits|=2;
  }
  FreeMibTable(table);
  if(links>=0&&bits!=links){
    int mask=bits^links;
    if(mask==3)mask=bits?bits:2;
    access(mask==1,!!(bits&mask));
  }
  links=bits;
}
void tunnel(bool on){show({L'\ue705',L"Windows VPN",on?L"On":L"Off",on?green:orange,-1,244});}
void tunnels(){
  std::vector<RASCONNW> list(4);
  DWORD bytes=DWORD(list.size()*sizeof(RASCONNW)),size=0;
  list[0].dwSize=sizeof(RASCONNW);
  DWORD res=RasEnumConnectionsW(list.data(),&bytes,&size);
  if(res==ERROR_BUFFER_TOO_SMALL){
    list.resize((bytes+sizeof(RASCONNW)-1)/sizeof(RASCONNW));
    res=RasEnumConnectionsW(list.data(),&bytes,&size);
  }
  if(res)return;
  int count=0;for(DWORD i=0;i<size;++i)if(lstrcmpiW(list[i].szDeviceType,L"vpn")==0)count++;
  if(vpn>=0&&!!vpn!=!!count)tunnel(count!=0);
  vpn=count;
}
struct Radio {HANDLE radio;HDEVNOTIFY notify;};
std::vector<Radio> radios;
void closeRadios(){for(auto r:radios){UnregisterDeviceNotification(r.notify);CloseHandle(r.radio);}radios.clear();}
void connectRadios(){
  closeRadios();
  BLUETOOTH_FIND_RADIO_PARAMS args{sizeof(args)};HANDLE r;
  auto finder=BluetoothFindFirstRadio(&args,&r);
  if(!finder)return;
  do{
    DEV_BROADCAST_HANDLE handle{};handle.dbch_size=sizeof(handle);handle.dbch_devicetype=DBT_DEVTYP_HANDLE;handle.dbch_handle=r;
    auto token=RegisterDeviceNotificationW(window,&handle,DEVICE_NOTIFY_WINDOW_HANDLE);
    if(token)radios.push_back({r,token});else CloseHandle(r);
  }while(BluetoothFindNextRadio(finder,&r));
  BluetoothFindRadioClose(finder);
}
// Use Windows' cached battery. Never initiate a Bluetooth pairing or GATT read.
int cachedCharge(BTH_ADDR addr){
  static const DEVPROPKEY battery={{0x104ea319,0x6ee2,0x4701,{0xbd,0x47,0x8d,0xdb,0xf4,0x25,0xbb,0xe5}},2};
  wchar_t match[20];swprintf_s(match,L"%012llX",(unsigned long long)addr);
  HDEVINFO set=SetupDiGetClassDevsW(nullptr,L"BTHENUM",nullptr,DIGCF_PRESENT|DIGCF_ALLCLASSES);
  if(set==INVALID_HANDLE_VALUE)return -1;
  int result=-1;SP_DEVINFO_DATA entry{};entry.cbSize=sizeof(entry);
  for(DWORD n=0;SetupDiEnumDeviceInfo(set,n,&entry);n++){
    wchar_t id[512]={};BYTE pc=0;DEVPROPTYPE typ=0;
    if(!SetupDiGetDeviceInstanceIdW(set,&entry,id,512,nullptr))continue;
    CharUpperBuffW(id,(DWORD)wcslen(id));if(!wcsstr(id,match))continue;
    if(SetupDiGetDevicePropertyW(set,&entry,&battery,&typ,&pc,sizeof(pc),nullptr,0)&&typ==DEVPROP_TYPE_BYTE&&pc<=100){result=pc;break;}
  }
  SetupDiDestroyDeviceInfoList(set);return result;
}
struct Peer{
 BTH_ADDR address=0;wstring name;bool audio=false;
};
std::vector<Peer> known;
bool seeded=false;
constexpr UINT BT_REFRESH=10,BT_LEVEL=11,OUTPUT_TIMER=12;
BTH_ADDR currentBt=0;
int remainingLookups=0;
void bluetooth(bool on,wstring name,int pc=-1,bool audio=true){
  if(name.empty())name=L"Bluetooth";
  if(!testing){btHold=GetTickCount64()+4100;routeSettles=GetTickCount64()+850;}
  // Connected from the list: the player is open and shows it there.
  if(!testing&&on&&connectingHere()&&ui.audioOpen())return;
  show({L'\ue702',name,on?L"Connected":L"Disconnected",on?0xff5acafa:0xff818187,-1,404,1,on?pc:-1,on,audio});
}
void refreshCharge(){
 if(current.style!=1||!current.state||!currentBt||!ui.alert)return;
 int pc=cachedCharge(currentBt);
 if(pc>=0&&pc!=current.percent){
   current.percent=pc;
   redraw();
 }
 if(--remainingLookups>0)SetTimer(window,BT_LEVEL,640,nullptr);
}
void radioSnapshot(){
 std::vector<Peer> next;
 for(auto& r:radios){
   BLUETOOTH_DEVICE_SEARCH_PARAMS params{};params.dwSize=sizeof(params);params.hRadio=r.radio;
   params.fReturnConnected=TRUE;params.fIssueInquiry=FALSE;
   BLUETOOTH_DEVICE_INFO d{};d.dwSize=sizeof(d);
   auto find=BluetoothFindFirstDevice(&params,&d);
   if(!find)continue;
   do{
     if(d.fConnected)next.push_back({d.Address.ullLong,d.szName,((d.ulClassofDevice>>8)&31)==4});
   }while(BluetoothFindNextDevice(find,&d));
   BluetoothFindDeviceClose(find);
 }
 auto has=[](const auto& list,BTH_ADDR a){for(auto& x:list)if(x.address==a)return true;return false;};
 if(seeded){
  for(auto& d:known)if(!has(next,d.address)){currentBt=0;bluetooth(false,d.name,-1,d.audio);}
  for(auto& d:next)if(!has(known,d.address)){
   currentBt=d.address;bluetooth(true,d.name,cachedCharge(d.address),d.audio);
   remainingLookups=3;SetTimer(window,BT_LEVEL,460,nullptr);
  }
 }
 known=next;seeded=true;
}


void drive(bool added,wchar_t letter){
  wstring path=L"Drive ";path+=letter;path+=L":";
  show({L'\ue88e',path,added?L"Ready":L"Ejected",added?blue:gray});
}
void hardware(WPARAM evt,LPARAM data){
  if(evt==DBT_DEVNODES_CHANGED){SetTimer(window,RADIO_TIMER,350,nullptr);return;}
  auto hdr=(DEV_BROADCAST_HDR*)data;if(!hdr)return;
  if(evt==DBT_CUSTOMEVENT&&hdr->dbch_devicetype==DBT_DEVTYP_HANDLE){
    auto h=(DEV_BROADCAST_HANDLE*)data;
    if(h->dbch_eventguid!=GUID_BLUETOOTH_HCI_EVENT||hdr->dbch_size<offsetof(DEV_BROADCAST_HANDLE,dbch_data)+offsetof(BTH_HCI_EVENT_INFO,connected)+1)return;
    BTH_HCI_EVENT_INFO info{};memcpy(&info,h->dbch_data,std::min<size_t>(sizeof(info),hdr->dbch_size- offsetof(DEV_BROADCAST_HANDLE,dbch_data)));
    if(info.connectionType!=1)return;
    SetTimer(window,BT_REFRESH,145,nullptr);
  }else if((evt==DBT_DEVICEARRIVAL||evt==DBT_DEVICEREMOVECOMPLETE)&&hdr->dbch_devicetype==DBT_DEVTYP_VOLUME&&hdr->dbch_size>=sizeof(DEV_BROADCAST_VOLUME)){
    auto v=(DEV_BROADCAST_VOLUME*)data;
    if(!(v->dbcv_flags&DBTF_NET))for(int i=0;i<26;i++)if(v->dbcv_unitmask&(1u<<i)){drive(evt==DBT_DEVICEARRIVAL,L'A'+i);break;}
  }
}
void saver(bool state){show({L'\ue8be',L"Energy saver",state?L"On":L"Off",state?green:gray});}
void screens(int total){show({L'\ue7f4',L"Active displays",std::to_wstring(total),blue});}
void wake(){show({L'\ue706',L"Sleep",L"Resumed",blue});}
void unlock(){show({L'\ue785',L"Session",L"Unlocked",green});}
// Replaces Windows' own volume and brightness flyout while Cove shows its own.
// The three volume keys are claimed as hotkeys, so nothing else typed is ever seen by Cove.
constexpr int HOT_MUTE=61,HOT_DOWN=62,HOT_UP=63;
static bool keysClaimed=false;
static HWINEVENTHOOK flyoutHook=nullptr;
static bool replacing(){return !testing&&ui.replaceFlyout&&!quiet&&!ui.hidden&&!locked;}
static void hideFlyout(){
  if(!flyout||!replacing()||std::abs(flyoutAt-levelAt)>700||nowMs()-flyoutAt>700)return;
  ShowWindowAsync(flyout,SW_HIDE);flyout=nullptr;
}
static void CALLBACK flyoutShown(HWINEVENTHOOK,DWORD,HWND h,LONG object,LONG,DWORD,DWORD){
  if(object!=OBJID_WINDOW)return;
  wchar_t name[64]=L"";GetClassNameW(h,name,64);if(wcscmp(name,L"XamlExplorerHostIslandWindow"))return;
  // Task switching uses the same window class. The level flyout is a small strip near the bottom.
  RECT r{};GetWindowRect(h,&r);MONITORINFO m{sizeof m};GetMonitorInfoW(MonitorFromRect(&r,MONITOR_DEFAULTTONEAREST),&m);
  int height=m.rcMonitor.bottom-m.rcMonitor.top;
  if(r.bottom-r.top>height/6||r.right-r.left>(m.rcMonitor.right-m.rcMonitor.left)/3||r.top<m.rcMonitor.top+height*2/3)return;
  flyout=h;flyoutAt=nowMs();hideFlyout();
}
void syncFlyout(){
  bool on=replacing(),keys=on&&ends[0];
  if(keys!=keysClaimed){
    if(keys){
      keys=RegisterHotKey(window,HOT_MUTE,MOD_NOREPEAT,VK_VOLUME_MUTE)&&RegisterHotKey(window,HOT_DOWN,0,VK_VOLUME_DOWN)&&RegisterHotKey(window,HOT_UP,0,VK_VOLUME_UP);
    }
    if(!keys)for(int id:{HOT_MUTE,HOT_DOWN,HOT_UP})UnregisterHotKey(window,id);
    keysClaimed=keys;
  }
  if(on&&!flyoutHook){
    DWORD shell=0;if(auto bar=FindWindowW(L"Shell_TrayWnd",nullptr))GetWindowThreadProcessId(bar,&shell);
    if(shell)flyoutHook=SetWinEventHook(EVENT_OBJECT_SHOW,EVENT_OBJECT_SHOW,nullptr,flyoutShown,shell,0,WINEVENT_OUTOFCONTEXT);
  }else if(!on&&flyoutHook){UnhookWinEvent(flyoutHook);flyoutHook=nullptr;flyout=nullptr;}
}
// Explorer restarted: its process, and so the hook, is new.
void restartFlyout(){if(flyoutHook)UnhookWinEvent(flyoutHook);flyoutHook=nullptr;flyout=nullptr;syncFlyout();}
static void volumeKey(int id){
  if(id==HOT_MUTE){bool mute=!wasMuted[0];silence(mute);wasMuted[0]=mute;muted(false,mute);return;}
  bool up=id==HOT_UP;float from=std::max(0.f,volume),to=std::clamp(roundf(from)+(up?2.f:-2.f),0.f,100.f);
  setVolume(to,up);
  if(wasMuted[0]){muted(false,true);return;}
  level(true,to,from);
  if(to==from){ui.motion[Stretch].v=up?300:-300;ui.motion[Stretch].set(0,20,.55,.02);armFrame();}
}
void full(){show({L'\ue945',L"Fully charged",L"",green,-1,404,2,100,true});}
void startExtras(){
  monitors=GetSystemMetrics(SM_CMONITORS);
  sessionWatch=WTSRegisterSessionNotification(window,NOTIFY_FOR_THIS_SESSION);
  auto observe=(Observe)GetProcAddress(GetModuleHandleW(L"iphlpapi.dll"),"NotifyNetworkConnectivityHintChange");
  if(observe)observe(netChanged,nullptr,TRUE,&hintCookie);
  NotifyIpInterfaceChange(AF_UNSPEC,linkChanged,nullptr,FALSE,&linkCookie);
  adapters();tunnels();
  rasEvent=CreateEventW(nullptr,FALSE,FALSE,nullptr);
  if(rasEvent&&RasConnectionNotificationW((HRASCONN)INVALID_HANDLE_VALUE,rasEvent,RASCN_Connection|RASCN_Disconnection)==0)
    RegisterWaitForSingleObject(&rasWait,rasEvent,rasChanged,nullptr,INFINITE,WT_EXECUTEDEFAULT);
  connectRadios();radioSnapshot();
}
void stopExtras(){
  if(sessionWatch)WTSUnRegisterSessionNotification(window);
  if(hintCookie)CancelMibChangeNotify2(hintCookie);
  if(linkCookie)CancelMibChangeNotify2(linkCookie);
  if(rasWait)UnregisterWaitEx(rasWait,INVALID_HANDLE_VALUE);
  if(rasEvent)CloseHandle(rasEvent);
  closeRadios();
}
void extraTimer(WPARAM id){
  KillTimer(window,id);
  switch(id){
    case LINK_TIMER:adapters();tunnels();break;
    case NETWORK_TIMER:netUpdate();break;
    case VPN_TIMER:tunnels();break;
    case RADIO_TIMER:connectRadios();radioSnapshot();break;
    case BT_REFRESH:radioSnapshot();break;
    case BT_LEVEL:refreshCharge();break;
    case OUTPUT_TIMER:refreshOutputs();break;
    case DISPLAY_TIMER:{
      int n=GetSystemMetrics(SM_CMONITORS);if(n!=monitors)screens(n);monitors=n;break;
    }
  }
}


void updatePower(){
  SYSTEM_POWER_STATUS p{};
  if(!GetSystemPowerStatus(&p))return;
  if(ac!=255&&p.ACLineStatus<=1&&ac!=p.ACLineStatus)power(p.ACLineStatus,p.BatteryLifePercent);
  if(p.ACLineStatus==0&&batt<=100&&p.BatteryLifePercent<batt){
    for(auto t:{5,10,20})if(batt>(DWORD)t&&p.BatteryLifePercent<=t){low(p.BatteryLifePercent);break;}
  }
  if(batt<100&&p.BatteryLifePercent==100&&p.ACLineStatus==1)full();
  ac=p.ACLineStatus;batt=p.BatteryLifePercent;
}


void startEvents(){
  watchFocus();
  if(SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_ALL,IID_PPV_ARGS(&enumerator)))){
    enumerator->RegisterEndpointNotificationCallback(&devices);attach(0);attach(1);refreshOutputs();
  }
  keys(true);updatePower();startExtras();
  for(auto id:{&GUID_VIDEO_CURRENT_MONITOR_BRIGHTNESS,&GUID_ACDC_POWER_SOURCE,&GUID_BATTERY_PERCENTAGE_REMAINING,&saverId}){
    auto handle=RegisterPowerSettingNotification(window,id,DEVICE_NOTIFY_WINDOW_HANDLE);
    if(handle)powerHooks.push_back(handle);
  }
  SetTimer(window,KEYS,160,nullptr);
  syncFlyout();
}
void stopEvents(){
 KillTimer(window,42);focusReader.Reset();
 if(keysClaimed)for(int id:{HOT_MUTE,HOT_DOWN,HOT_UP})UnregisterHotKey(window,id);
 if(flyoutHook)UnhookWinEvent(flyoutHook);
 keysClaimed=false;flyoutHook=nullptr;
 stopExtras();
 for(auto h:powerHooks)UnregisterPowerSettingNotification(h);
 if(enumerator){enumerator->UnregisterEndpointNotificationCallback(&devices);detach(0);detach(1);enumerator->Release();}
}
void setVolume(float n,bool unmute){
 if(!ends[0])return;
 n=std::clamp(n,0.f,100.f);
 ends[0]->SetMasterVolumeLevelScalar(n*.01f,&ownChange);
 if(unmute&&n>0&&wasMuted[0]){ends[0]->SetMute(FALSE,&ownChange);wasMuted[0]=false;}
 volume=n;auto& bar=ui.motion[Level];bar.set(n,24,1,.02);
 // Under the pointer the bar follows exactly. Everything else glides.
 if(ui.down.action==Action::Sound||ui.reduce)bar.snap();
}
void silence(bool mute){
 if(ends[0]){ends[0]->SetMute(mute,&ownChange);wasMuted[0]=mute;redraw();}
}
bool eventMessage(UINT message,WPARAM wp,LPARAM lp){
 switch(message){
  case WM_TIMER:
   if(wp==42){if(!locked)checkFocus();return true;}
   if(wp>=NETWORK_TIMER&&wp<=OUTPUT_TIMER){extraTimer(wp);return true;}
   if(wp==KEYS){keys();return true;}return false;
  case AUDIO:{
      int i=wp&1;bool own=wp&2,mute=HIWORD(lp)!=0;float now=LOWORD(lp)/100.f;
      if(own&&i)wasMuted[1]=mute;
      if(!ends[i]||own)return true;
      float from=std::max(0.f,volume);bool toggled=wasMuted[i]!=mute;
      wasMuted[i]=mute;if(!i&&ui.down.action!=Action::Sound)volume=now;
      if(toggled)muted(i,mute);
      else if(!i&&std::abs(from-now)>.4f&&!mute&&GetTickCount64()>routeSettles)level(true,now,from);
      if(!i&&ui.expanded&&!ui.changing())plan();
      return true;}
    case WM_HOTKEY:if(wp<HOT_MUTE||wp>HOT_UP)return false;volumeKey(int(wp));return true;
    case DEVICE:
      // Plugging in one device reports several changes in a row.
      if(wp==OUTPUT_LIST){SetTimer(window,OUTPUT_TIMER,220,nullptr);return true;}
      if(wp==OUTPUT_CHOSEN){outputDone(lp&1,int(lp>>1));return true;}
      if(!wp)refreshOutputs();
      radioSnapshot();attach(!!wp,true);syncFlyout();SetTimer(window,BT_REFRESH,700,nullptr);return true;
    case WM_DEVICECHANGE:hardware(wp,lp);return TRUE;
    case WM_DISPLAYCHANGE:SetTimer(window,DISPLAY_TIMER,650,nullptr);refreshOverlay(true);return true;
    case WM_WTSSESSION_CHANGE:
      if(wp==WTS_SESSION_LOCK){locked=true;KillTimer(window,KEYS);dismissEvent(true);stopFrames();ShowWindow(window,SW_HIDE);hideHalo();syncFlyout();}
      if(wp==WTS_SESSION_UNLOCK){locked=false;keys(true);SetTimer(window,KEYS,160,nullptr);plan(true);refreshOverlay(true);syncFlyout();unlock();}return true;
    case NET:net=int(wp);cost=int(lp);SetTimer(window,NETWORK_TIMER,1050,nullptr);return true;
    case LINK:SetTimer(window,LINK_TIMER,420,nullptr);return true;
    case VPN:SetTimer(window,VPN_TIMER,850,nullptr);return true;
    case WM_POWERBROADCAST:
      if(wp==PBT_POWERSETTINGCHANGE&&lp){
        auto ps=(POWERBROADCAST_SETTING*)lp;
        if(ps->PowerSetting==saverId&&ps->DataLength>=4){int x=0;memcpy(&x,ps->Data,4);if(saving!=-1&&saving!=x)saver(x);saving=x;}
        else if(ps->PowerSetting==GUID_VIDEO_CURRENT_MONITOR_BRIGHTNESS&&ps->DataLength>=sizeof(DWORD)){
          DWORD next=0;memcpy(&next,ps->Data,4);
          if(next<=100&&light!=next){if(light!=255)level(false,float(next),float(light));light=next;}
        }else updatePower();
      }else if(wp==PBT_APMPOWERSTATUSCHANGE)updatePower();
      else if(wp==PBT_APMRESUMEAUTOMATIC){updatePower();attach(0);attach(1);refreshOutputs();keys(true);connectRadios();radioSnapshot();if(!locked)wake();}
      return TRUE;

 }
 return false;
}
void eventExample(int cmd){
 bool old=quiet;quiet=false;
 switch(cmd){
  case 11:focusAlert(true);break;
  case 1:{static bool on=true;keyboard(true,on);on=!on;break;}
    case 2:keyboard(false,false);break;
    case 3:show({L'\ue774',L"Input language",L"VI",blue});break;
    case 4:level(true,68);break;
    case 5:muted(false,true);break;
    case 6:muted(true,true);break;
    case 7:output({L"",L"Headphones",Place::Headphones});break;
    case 8:level(false,75);break;
    case 9:{static bool on=true;power(on,batt<=100?batt:79);on=!on;break;}
    case 10:low(10);break;
    case 31:connection(3);break;case 32:access(true,true);break;case 33:access(false,true);break;case 34:usage(true);break;case 35:tunnel(true);break;case 36:{static bool on=true;bluetooth(on,L"soundcore R50i",70);on=!on;break;}case 37:saver(true);break;case 38:full();break;case 39:wake();break;case 40:drive(true,L'E');break;case 41:screens(2);break;case 42:unlock();break;case 43:greet();break;case 44:demoCall(true);break;

 }
 quiet=old;
}
void eventReport(FILE* f){
 fprintf(f,"focus_supported=%d\n",lastFocus!=-1);
 fprintf(f,"audio=%d mic=%d power_handlers=%zu brightness=%lu battery=%lu layout=%d\n",
    !!ends[0],!!ends[1],powerHooks.size(),light,batt,!!layout);
  fprintf(f,"internet=%d adapters=%d ras=%d rasScan=%d radios=%zu saver=%d session=%d\n",!!hintCookie,!!linkCookie,!!rasWait,vpn>=0,radios.size(),saving>=0,sessionWatch);
  for(auto& d:known)fprintf(f,"bluetooth battery=%d audio=%d\n",cachedCharge(d.address),d.audio);

}
