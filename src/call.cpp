// Zoom and Google Meet calls. A call is recognized by its window title and by the sound streams its app
// keeps open. Only loudness is read, for the moving bars. No audio is ever captured or stored.
#include "app.hpp"
#include <mmdeviceapi.h>
#include <audiopolicy.h>
#include <endpointvolume.h>
#include <uiautomation.h>

std::atomic<float> callLevels[2]{};
// MinGW only forward-declares this interface. It must not be in an unnamed namespace, see glass.cpp.
namespace sound{struct Meter:IUnknown{virtual HRESULT STDMETHODCALLTYPE peak(float*)=0;};}
static constexpr GUID idMeter={0xc02216f6,0x8c67,0x4b5b,{0x9d,0x00,0xd0,0x08,0xe7,0x3e,0x00,0x64}};

// Meet's page is titled "Meet - " plus the code or name. Its home page is just "Google Meet".
bool meetTitle(const wstring& raw){
 auto s=trim(raw);
 if(s.starts_with(L"Google Meet - "))s=s.substr(14);
 for(wstring start:{L"Meet - ",L"Meet \x2013 "})if(s.starts_with(start)&&s.size()>start.size()+2)return true;
 return false;
}
CallApp CallJudge::update(const CallSigns& s,double now){
 bool zoom=s.zoomMic||(s.zoomWindow&&s.zoomSound);
 // Meet's page keeps its title before joining and after leaving, and any other tab can play sound.
 // The microphone is what separates a call from its page: Meet holds it open for the whole call,
 // muted or not, and lets go of it on leaving. Once the call is on, another tab may be in front.
 if(app==CallApp::None){
  if(zoom)app=CallApp::Zoom;else if(s.meetPage&&s.webSound&&s.webMic)app=CallApp::Meet;
  alive=now;return app;
 }
 if(app==CallApp::Zoom?zoom||s.zoomWindow:s.webMic)alive=now;
 if(now-alive>2200)app=CallApp::None;
 return app;
}
namespace {
std::thread listener;
std::mutex gate;
std::condition_variable wake;
bool quitting=false;
int wantMute=-1;
HWND wantLeave=nullptr;
CallApp leaving=CallApp::None;
struct Scan{
 CallSigns signs;HWND zoom=nullptr,meet=nullptr;
 std::vector<ComPtr<sound::Meter>> others[2],yours[2]; // 0: Zoom, 1: browser
 ComPtr<IAudioEndpointVolume> mic[2];
};
wstring programOf(DWORD pid){
 wchar_t path[MAX_PATH]=L"";DWORD size=MAX_PATH;auto process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
 if(!process)return {};
 if(!QueryFullProcessImageNameW(process,0,path,&size))path[0]=0;
 CloseHandle(process);auto name=wcsrchr(path,L'\\');wstring s=name?name+1:path;
 CharLowerBuffW(s.data(),DWORD(s.size()));return s;
}
int kindOf(const wstring& program){
 if(program==L"zoom.exe")return 0;
 for(auto name:{L"chrome.exe",L"msedge.exe",L"firefox.exe",L"brave.exe",L"opera.exe",L"vivaldi.exe",L"arc.exe"})if(program==name)return 1;
 return -1;
}
BOOL CALLBACK window_(HWND h,LPARAM p){
 auto& scan=*reinterpret_cast<Scan*>(p);if(!IsWindowVisible(h))return TRUE;
 wchar_t title[512]=L"",kind[96]=L"";GetClassNameW(h,kind,96);
 bool zoomKind=!wcscmp(kind,L"ConfMultiTabContentWndClass")||!wcscmp(kind,L"ZPContentViewWndClass");
 if(!InternalGetWindowText(h,title,512)&&!zoomKind)return TRUE;
 bool meet=meetTitle(title),zoom=zoomKind||!wcsncmp(title,L"Zoom Meeting",12)||!wcsncmp(title,L"Zoom Webinar",12);
 if(!meet&&!zoom)return TRUE;
 DWORD pid=0;GetWindowThreadProcessId(h,&pid);int app=kindOf(programOf(pid));
 if(app==0&&zoom){scan.signs.zoomWindow=true;scan.zoom=h;}
 if(app==1&&meet){scan.signs.meetPage=true;if(!scan.meet)scan.meet=h;}
 return TRUE;
}
Scan look(IMMDeviceEnumerator* devices){
 Scan scan;EnumWindows(window_,LPARAM(&scan));
 for(auto flow:{eRender,eCapture}){
  ComPtr<IMMDeviceCollection> all;UINT count=0;
  if(FAILED(devices->EnumAudioEndpoints(flow,DEVICE_STATE_ACTIVE,&all))||FAILED(all->GetCount(&count)))continue;
  for(UINT i=0;i<count;i++){
   ComPtr<IMMDevice> device;ComPtr<IAudioSessionManager2> manager;ComPtr<IAudioSessionEnumerator> sessions;int n=0;
   if(FAILED(all->Item(i,&device))||FAILED(device->Activate(__uuidof(IAudioSessionManager2),CLSCTX_ALL,nullptr,reinterpret_cast<void**>(manager.GetAddressOf())))||
      FAILED(manager->GetSessionEnumerator(&sessions))||FAILED(sessions->GetCount(&n)))continue;
   for(int k=0;k<n;k++){
    ComPtr<IAudioSessionControl> session;ComPtr<IAudioSessionControl2> detail;AudioSessionState state;DWORD pid=0;
    if(FAILED(sessions->GetSession(k,&session))||FAILED(session->GetState(&state))||state!=AudioSessionStateActive||
       FAILED(session.As(&detail))||FAILED(detail->GetProcessId(&pid))||!pid)continue;
    int app=kindOf(programOf(pid));if(app<0)continue;
    ComPtr<sound::Meter> meter;session->QueryInterface(idMeter,reinterpret_cast<void**>(meter.GetAddressOf()));
    if(flow==eRender){(app?scan.signs.webSound:scan.signs.zoomSound)=true;if(meter)scan.others[app].push_back(meter);}
    else{
     (app?scan.signs.webMic:scan.signs.zoomMic)=true;if(meter)scan.yours[app].push_back(meter);
     if(!scan.mic[app])device->Activate(__uuidof(IAudioEndpointVolume),CLSCTX_ALL,nullptr,reinterpret_cast<void**>(scan.mic[app].GetAddressOf()));
    }
   }
  }
 }
 return scan;
}
BOOL CALLBACK pageArea(HWND h,LPARAM list){
 wchar_t kind[64]=L"";GetClassNameW(h,kind,64);
 if(!wcscmp(kind,L"Chrome_RenderWidgetHostHWND")&&IsWindowVisible(h))reinterpret_cast<std::vector<HWND>*>(list)->push_back(h);
 return TRUE;
}
// Leave the way a person would: press the button in the meeting itself. Only a button with exactly
// this name is ever pressed. If it cannot be found, for example because another tab is in front,
// nothing happens except that the meeting window is shown.
bool pressLeave(HWND h){
 ComPtr<IUIAutomation> automation;ComPtr<IUIAutomationCondition> button;VARIANT kind{};kind.vt=VT_I4;kind.lVal=UIA_ButtonControlTypeId;
 if(FAILED(CoCreateInstance(__uuidof(CUIAutomation),nullptr,CLSCTX_INPROC_SERVER,__uuidof(IUIAutomation),reinterpret_cast<void**>(automation.GetAddressOf())))||
    FAILED(automation->CreatePropertyCondition(UIA_ControlTypePropertyId,kind,&button)))return false;
 for(int attempt=0;attempt<13&&IsWindow(h);attempt++){
  // Browsers describe a page only when its own area is asked, and only while it can be seen.
  std::vector<HWND> places;EnumChildWindows(h,pageArea,LPARAM(&places));
  if(places.empty()&&attempt==3){if(IsIconic(h))ShowWindowAsync(h,SW_RESTORE);SetForegroundWindow(h);}
  places.push_back(h);
  for(auto place:places){
   ComPtr<IUIAutomationElement> page;if(FAILED(automation->ElementFromHandle(place,&page))||!page)continue;
   for(auto name:{L"Leave call",L"Rời khỏi cuộc gọi",L"Quitter l'appel",L"Anruf verlassen",L"Salir de la llamada",L"Sair da chamada",L"Keluar dari panggilan"}){
    ComPtr<IUIAutomationCondition> named,both;ComPtr<IUIAutomationElement> found;ComPtr<IUIAutomationInvokePattern> press;
    VARIANT text{};text.vt=VT_BSTR;text.bstrVal=SysAllocString(name);
    auto hr=automation->CreatePropertyCondition(UIA_NamePropertyId,text,&named);SysFreeString(text.bstrVal);
    if(FAILED(hr)||FAILED(automation->CreateAndCondition(button.Get(),named.Get(),&both)))continue;
    if(SUCCEEDED(page->FindFirst(TreeScope_Descendants,both.Get(),&found))&&found&&
       SUCCEEDED(found->GetCurrentPatternAs(UIA_InvokePatternId,__uuidof(IUIAutomationInvokePattern),reinterpret_cast<void**>(press.GetAddressOf())))&&press)
     return SUCCEEDED(press->Invoke());
   }
  }
  Sleep(250);
 }
 return false;
}
void watchCalls(){
 bool com=SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED));
 {
 ComPtr<IMMDeviceEnumerator> devices;
 CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_ALL,IID_PPV_ARGS(&devices));
 CallJudge judge;CallState told;Scan scan;ComPtr<IAudioEndpointVolume> mic;double next=0;bool mutedHere=false;
 auto giveBack=[&]{if(mutedHere&&mic)mic->SetMute(FALSE,&ownChange);mutedHere=false;};
 while(devices){
  int mute;HWND leave;CallApp kind;
  {
   std::unique_lock l(gate);
   wake.wait_for(l,std::chrono::milliseconds(told.app==CallApp::None?1500:40),[]{return quitting||wantMute>=0||wantLeave;});
   if(quitting)break;
   mute=wantMute;wantMute=-1;leave=wantLeave;wantLeave=nullptr;kind=leaving;
  }
  if(leave){
   // Zoom asks for confirmation in its own window.
   bool done=kind==CallApp::Zoom?PostMessageW(leave,WM_CLOSE,0,0)!=0:pressLeave(leave);
   if(!done)PostMessageW(window,CALL_STAYS,0,0);
   next=0;
  }
  double now=nowMs();CallState state=told;
  if(now>=next||mute>=0){
   next=now+(told.app==CallApp::None?1400:1000);scan=look(devices.Get());
   state.app=judge.update(scan.signs,now);
   if(state.app!=told.app){giveBack();mic.Reset();state={};state.app=judge.app;state.started=now;}
   if(state.app!=CallApp::None){
    int app=state.app==CallApp::Zoom?0:1;auto window=app?scan.meet:scan.zoom;
    if(window)state.window=window;
    if(state.window&&!IsWindow(state.window))state.window=nullptr;
    if(scan.mic[app])mic=scan.mic[app];
    if(!mic){ComPtr<IMMDevice> usual;if(SUCCEEDED(devices->GetDefaultAudioEndpoint(eCapture,eCommunications,&usual)))usual->Activate(__uuidof(IAudioEndpointVolume),CLSCTX_ALL,nullptr,reinterpret_cast<void**>(mic.GetAddressOf()));}
    if(mute>=0&&mic&&SUCCEEDED(mic->SetMute(mute,&ownChange)))mutedHere=mute!=0;
    BOOL off=FALSE;state.mic=mic&&SUCCEEDED(mic->GetMute(&off));state.muted=off;if(!off)mutedHere=false;
   }
  }
  if(state.app!=CallApp::None){
   int app=state.app==CallApp::Zoom?0:1;
   auto loudest=[](auto& meters){float top=0;for(auto& m:meters){float p=0;if(SUCCEEDED(m->peak(&p)))top=std::max(top,p);}return top;};
   callLevels[0]=loudest(scan.others[app]);callLevels[1]=state.muted?0:loudest(scan.yours[app]);
  }else callLevels[0]=callLevels[1]=0;
  if(state!=told){
   told=state;auto message=std::make_unique<CallState>(state);
   if(PostMessageW(window,CALL_CHANGE,0,LPARAM(message.get())))message.release();
  }
 }
 giveBack();
 }
 if(com)CoUninitialize();
}
}
void startCalls(){
 if(listener.joinable()||testing)return;
 {std::lock_guard l(gate);quitting=false;wantMute=-1;wantLeave=nullptr;}
 listener=std::thread(watchCalls);
}
void stopCalls(){
 {std::lock_guard l(gate);quitting=true;wake.notify_one();}
 if(listener.joinable())listener.join();
 callLevels[0]=callLevels[1]=0;
}
void muteCall(bool mute){
 ui.call.muted=mute;std::lock_guard l(gate);wantMute=mute;wake.notify_one();
}
void leaveCall(){
 auto h=ui.call.window;
 if(!h||!IsWindow(h)){PostMessageW(window,CALL_STAYS,0,0);return;}
 std::lock_guard l(gate);wantLeave=h;leaving=ui.call.app;wake.notify_one();
}
void showCallWindow(){
 auto h=ui.call.window;if(!h||!IsWindow(h))return;
 if(IsIconic(h))ShowWindowAsync(h,SW_RESTORE);
 SetForegroundWindow(h);
}
wstring callClock(double seconds){
 int s=int(std::max(0.,seconds));wchar_t text[32];
 if(s<3600)swprintf_s(text,L"%d:%02d",s/60,s%60);else swprintf_s(text,L"%d:%02d:%02d",s/3600,s/60%60,s%60);
 return text;
}
bool testCalls(){
 if(!meetTitle(L"Meet - abc-defg-hij - Google Chrome")||!meetTitle(L"Meet \x2013 Weekly review - Microsoft Edge")||!meetTitle(L"Google Meet - Meet - abc-defg-hij")||
    meetTitle(L"Google Meet - Google Chrome")||meetTitle(L"Meet the team - Google Chrome")||meetTitle(L"Meet - ")||meetTitle(L"How to use Google Meet - YouTube"))return false;
 CallSigns page{};page.meetPage=true;auto talking=page;talking.webSound=talking.webMic=true;
 auto left=page;left.webSound=true;CallSigns video{};video.webSound=true;auto away=video;away.webMic=true;auto quietCall=page;quietCall.webMic=true;
 auto run=[](CallJudge& j,const CallSigns& s,double from,double to){for(double t=from;t<=to;t+=500)j.update(s,t);return j.app;};
 CallJudge a;
 if(run(a,video,0,30000)!=CallApp::None||run(a,page,30000,60000)!=CallApp::None)return false;           // Music, then the page before joining.
 if(run(a,talking,60000,60500)!=CallApp::Meet||run(a,away,61000,900000)!=CallApp::Meet||run(a,quietCall,900500,990000)!=CallApp::Meet)return false; // Joined, another tab, nobody speaks.
 // Left: the page is still open under the same title and another tab plays on. That must end the call, for good.
 if(run(a,left,990500,992000)!=CallApp::Meet||run(a,left,992500,994000)!=CallApp::None||run(a,left,994500,2000000)!=CallApp::None)return false;
 if(run(a,talking,2000500,2001000)!=CallApp::Meet)return false;                                          // Joined again.
 CallJudge b;if(run(b,talking,0,1000)!=CallApp::Meet||run(b,left,1500,2500)!=CallApp::Meet||run(b,talking,3000,9000)!=CallApp::Meet)return false; // Switching microphones.
 CallJudge d;CallSigns zoom{};zoom.zoomMic=true;CallSigns idle{};
 return run(d,zoom,0,500)==CallApp::Zoom&&run(d,idle,1000,6000)==CallApp::None&&callClock(754)==L"12:34"&&callClock(3725)==L"1:02:05";
}
