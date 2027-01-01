// Where the sound plays: the connected outputs, a short name for each, and switching between them.
#include "app.hpp"
#include <mmdeviceapi.h>
#include <devicetopology.h>

std::vector<Output> outputs;
Output outputBefore;
wstring connectingOutput,failedOutput;
static bool example=false;
static std::atomic<int> attempts{0}; // Every choice gets a number. An older one that is still connecting gives up.
static double quietUntil=0;
constexpr size_t longestList=6;

// Windows documents no call for choosing the default device. This is the interface its own sound settings
// use. Only the last method is ever called. It must not be in an unnamed namespace, see glass.cpp.
namespace sound{struct Policy:IUnknown{
 virtual HRESULT STDMETHODCALLTYPE mixFormat()=0;virtual HRESULT STDMETHODCALLTYPE format()=0;
 virtual HRESULT STDMETHODCALLTYPE resetFormat()=0;virtual HRESULT STDMETHODCALLTYPE setFormat()=0;
 virtual HRESULT STDMETHODCALLTYPE period()=0;virtual HRESULT STDMETHODCALLTYPE setPeriod()=0;
 virtual HRESULT STDMETHODCALLTYPE shareMode()=0;virtual HRESULT STDMETHODCALLTYPE setShareMode()=0;
 virtual HRESULT STDMETHODCALLTYPE property()=0;virtual HRESULT STDMETHODCALLTYPE setProperty()=0;
 virtual HRESULT STDMETHODCALLTYPE makeDefault(PCWSTR id,ERole role)=0;
};
// Kernel streaming properties of a driver. Bluetooth audio drivers connect and disconnect through them.
struct Property{GUID set;ULONG id,flags;};
struct Driver:IUnknown{virtual HRESULT STDMETHODCALLTYPE property(Property*,ULONG,void*,ULONG,ULONG*)=0;};
}
static constexpr GUID driverId={0x28f54685,0x06fd,0x11d2,{0xb2,0x7a,0x00,0xa0,0xc9,0x22,0x31,0x96}},
                      bluetoothAudio={0x7fa06c40,0xb8f6,0x4c7e,{0x85,0x56,0xe8,0xc3,0x3a,0x12,0xe5,0x4d}};
constexpr ULONG askReconnect=0,readProperty=1;
static constexpr GUID policyClass={0x870af99c,0x171d,0x4f9e,{0xaf,0x0d,0xe6,0x3d,0xf4,0x0c,0x2b,0xc9}},
                      policyId={0xf8679f50,0x850a,0x41cf,{0x9c,0x72,0x43,0x0f,0x29,0x02,0x90,0xc8}};
static constexpr GUID deviceKeys={0xa45c254e,0xdf1c,0x4efd,{0x80,0x20,0x67,0xd1,0x46,0xa8,0x50,0xe0}};
static constexpr PROPERTYKEY keyFull={deviceKeys,14},keyKind={deviceKeys,2},keyBus={deviceKeys,24},
 keyDevice={{0x026e516e,0xb814,0x414b,{0x83,0xcd,0x85,0x6d,0x6f,0xef,0x48,0x22}},2},
 keyContainer={{0x8c7ed206,0x3f8a,0x4827,{0xb3,0xab,0xae,0x9e,0x1f,0xae,0xfc,0x6c}},2},
 keyForm={{0x1da5d803,0xd492,0x4edd,{0x8c,0x23,0xe0,0xc0,0xff,0xee,0x7f,0x0e}},0};

// What Windows knows about one output, for example "Headphones", "soundcore R50i", "BTHENUM", 3.
struct Facts{wstring full,kind,device,bus;UINT form=10;bool online=true;};
static bool handsFree(const Facts& f){return f.device.find(L"Hands-Free")!=wstring::npos;}
static wstring tidy(wstring s){
 // Windows numbers devices it has seen in more than one port: "2- USB Audio".
 size_t n=0;while(n<s.size()&&iswdigit(s[n]))n++;
 if(n&&s.compare(n,2,L"- ")==0)s=s.substr(n+2);
 for(wstring end:{L" Hands-Free AG Audio",L" Hands-Free",L" Stereo"})if(s.size()>end.size()&&s.ends_with(end))s.resize(s.size()-end.size());
 return trim(s);
}
static Output describe(const Facts& f){
 Output o;bool worn=f.form==Headphones||f.form==Headset||f.form==Handset,outside=false;
 for(auto bus:{L"BTH",L"USB",L"SWD",L"ROOT"})outside=outside||f.bus.starts_with(bus);
 if(f.form==DigitalAudioDisplayDevice){o.place=Place::Display;o.name=tidy(f.kind);}
 else if(!outside&&!worn&&(f.form==Speakers||f.form==UnknownFormFactor)){o.place=Place::Computer;o.name=L"This computer";}
 else{o.place=worn?Place::Headphones:Place::Speaker;o.name=tidy(outside?f.device:f.kind);}
 if(o.name.empty())o.name=f.full.empty()?L"Sound device":f.full;
 return o;
}
static std::vector<Output> describeAll(const std::vector<Facts>& facts,const std::vector<wstring>& ids,const wstring& current){
 std::vector<Output> list;
 for(size_t i=0;i<facts.size();i++){
  auto o=describe(facts[i]);o.id=ids[i];o.online=facts[i].online;o.current=o.online&&ids[i]==current;
  // Older Windows versions list a headset twice. The hands-free half is only useful while it is in use.
  bool twin=false;for(size_t k=0;k<facts.size();k++)twin=twin||(k!=i&&!handsFree(facts[k])&&tidy(facts[k].device)==o.name);
  if(handsFree(facts[i])&&twin&&!o.current)continue;
  // The same device may also be listed as not connected, in another mode.
  auto same=std::find_if(list.begin(),list.end(),[&](auto& other){return other.name==o.name;});
  if(same!=list.end()){
   if(!o.online)continue;
   if(!same->online){*same=std::move(o);continue;}
   if(!facts[i].full.empty())o.name=facts[i].full;
  }
  list.push_back(std::move(o));
 }
 // Windows keeps its order when a device connects, so nothing jumps. Only the computer goes first.
 std::stable_partition(list.begin(),list.end(),[](auto& o){return o.place==Place::Computer;});
 for(size_t i=list.size();i-->0&&list.size()>longestList;)if(!list[i].online)list.erase(list.begin()+i);
 if(list.size()>longestList){
  auto at=std::find_if(list.begin(),list.end(),[](auto& o){return o.current;});
  if(at!=list.end()&&size_t(at-list.begin())>=longestList)std::iter_swap(at,list.begin()+longestList-1);
  list.resize(longestList);
 }
 return list;
}
Output currentOutput(){for(auto& o:outputs)if(o.current)return o;Output none;none.name=L"No sound device";return none;}
bool isLaptop(){
 static const bool battery=[]{SYSTEM_POWER_STATUS p{};return GetSystemPowerStatus(&p)&&!(p.BatteryFlag&128);}();return battery;
}
wchar_t outputGlyph(Place place){
 if(place==Place::Headphones)return 0xe7f6;
 if(place==Place::Speaker)return 0xe7f5;
 if(place==Place::Display)return 0xe7f4;
 return isLaptop()?0xe7f8:0xe977;
}
static void take(std::vector<Output> next){
 auto was=currentOutput();bool known=!outputs.empty(),same=outputs==next;outputs=std::move(next);
 if(same||ui.first)return;
 if(auto now=currentOutput();known&&(was.name!=now.name||was.place!=now.place)){
  outputBefore=was;auto& s=ui.motion[Route];s.x=s.v=0;s.set(1,14,1,.001);if(ui.reduce||!ui.big())s.snap();
 }
 if(ui.big())plan();
}
void refreshOutputs(){
 if(example)return;
 ComPtr<IMMDeviceEnumerator> all;ComPtr<IMMDeviceCollection> found;ComPtr<IMMDevice> device;UINT n=0;wstring current;
 if(FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_ALL,IID_PPV_ARGS(&all)))||
    FAILED(all->EnumAudioEndpoints(eRender,DEVICE_STATE_ACTIVE|DEVICE_STATE_UNPLUGGED,&found))||FAILED(found->GetCount(&n)))return;
 auto idOf=[](IMMDevice* d){LPWSTR s=nullptr;wstring id;if(SUCCEEDED(d->GetId(&s))&&s){id=s;CoTaskMemFree(s);}return id;};
 if(SUCCEEDED(all->GetDefaultAudioEndpoint(eRender,eMultimedia,&device)))current=idOf(device.Get());
 std::vector<Facts> facts;std::vector<wstring> ids;
 for(UINT i=0;i<n;i++){
  ComPtr<IMMDevice> d;ComPtr<IPropertyStore> store;if(FAILED(found->Item(i,&d))||FAILED(d->OpenPropertyStore(STGM_READ,&store)))continue;
  auto id=idOf(d.Get());if(id.empty())continue;
  auto read=[&](const PROPERTYKEY& key,UINT* number=nullptr){
   PROPVARIANT v{};wstring s;
   if(SUCCEEDED(store->GetValue(key,&v))){if(v.vt==VT_LPWSTR&&v.pwszVal)s=v.pwszVal;if(v.vt==VT_UI4&&number)*number=v.ulVal;}
   PropVariantClear(&v);return s;
  };
  Facts f{read(keyFull),read(keyKind),read(keyDevice),read(keyBus)};read(keyForm,&f.form);
  // Unplugged and Bluetooth means paired but not connected. An empty headphone jack is unplugged too.
  DWORD state=0;d->GetState(&state);f.online=state==DEVICE_STATE_ACTIVE;
  if(!f.online&&!f.bus.starts_with(L"BTH"))continue;
  facts.push_back(std::move(f));ids.push_back(std::move(id));
 }
 take(describeAll(facts,ids,current));
}
bool routeSound(const wstring& id){
 ComPtr<sound::Policy> policy;
 if(FAILED(CoCreateInstance(policyClass,nullptr,CLSCTX_ALL,policyId,reinterpret_cast<void**>(policy.GetAddressOf())))||
    FAILED(policy->makeDefault(id.c_str(),eMultimedia)))return false;
 for(auto role:{eConsole,eCommunications})policy->makeDefault(id.c_str(),role);
 return true;
}
static IMMDevice* find(IMMDeviceEnumerator* all,const wstring& id){IMMDevice* d=nullptr;return SUCCEEDED(all->GetDevice(id.c_str(),&d))?d:nullptr;}
static GUID containerOf(IMMDevice* d){
 ComPtr<IPropertyStore> store;PROPVARIANT v{};GUID box{};
 if(SUCCEEDED(d->OpenPropertyStore(STGM_READ,&store))&&SUCCEEDED(store->GetValue(keyContainer,&v))&&v.vt==VT_CLSID&&v.puuid)box=*v.puuid;
 PropVariantClear(&v);return box;
}
// The driver sits on the other end of the endpoint's connector.
static bool reconnect(IMMDeviceEnumerator* all,IMMDevice* endpoint){
 ComPtr<IDeviceTopology> here,there;ComPtr<IConnector> plug,socket;ComPtr<IPart> part;ComPtr<IMMDevice> filter;ComPtr<sound::Driver> driver;LPWSTR id=nullptr;
 if(FAILED(endpoint->Activate(__uuidof(IDeviceTopology),CLSCTX_ALL,nullptr,reinterpret_cast<void**>(here.GetAddressOf())))||
    FAILED(here->GetConnector(0,&plug))||FAILED(plug->GetConnectedTo(&socket))||FAILED(socket.As(&part))||
    FAILED(part->GetTopologyObjects(&there))||FAILED(there->GetDeviceId(&id))||!id)return false;
 bool found=SUCCEEDED(all->GetDevice(id,&filter))&&SUCCEEDED(filter->Activate(driverId,CLSCTX_ALL,nullptr,reinterpret_cast<void**>(driver.GetAddressOf())));
 CoTaskMemFree(id);if(!found)return false;
 sound::Property ask{bluetoothAudio,askReconnect,readProperty};ULONG got=0;
 return SUCCEEDED(driver->property(&ask,sizeof ask,nullptr,0,&got));
}
// Asks a paired device to connect, music first and then its microphone, and waits until it can play.
static bool connectAndRoute(const wstring& id,int mine){
 ComPtr<IMMDeviceEnumerator> all;ComPtr<IMMDevice> target;
 if(FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_ALL,IID_PPV_ARGS(&all))))return false;
 target.Attach(find(all.Get(),id));if(!target)return false;
 auto ready=[&]{DWORD state=0;return SUCCEEDED(target->GetState(&state))&&state==DEVICE_STATE_ACTIVE;};
 auto box=containerOf(target.Get());bool asked=reconnect(all.Get(),target.Get());
 if(box!=GUID{})for(auto flow:{eRender,eCapture}){
  ComPtr<IMMDeviceCollection> found;UINT n=0;if(FAILED(all->EnumAudioEndpoints(flow,DEVICE_STATE_UNPLUGGED,&found))||FAILED(found->GetCount(&n)))continue;
  for(UINT i=0;i<n;i++){
   ComPtr<IMMDevice> other;LPWSTR name=nullptr;if(FAILED(found->Item(i,&other))||FAILED(other->GetId(&name)))continue;
   bool self=id==name;CoTaskMemFree(name);
   if(!self&&containerOf(other.Get())==box)asked=reconnect(all.Get(),other.Get())||asked;
  }
 }
 // A device that is off or out of reach takes Windows several seconds to give up on.
 for(int i=0;i<(asked?60:8)&&attempts==mine;i++){
  if(ready()){Sleep(300);return attempts==mine&&ready()&&routeSound(id);}
  Sleep(200);
 }
 return false;
}
// The row changes at once. Windows does the work on another thread, so the animation never waits for it.
void chooseOutput(int index){
 if(index<0||index>=int(outputs.size()))return;
 auto pick=outputs[index];if(pick.current||pick.id==connectingOutput)return;
 int mine=++attempts;connectingOutput.clear();failedOutput.clear();
 if(!pick.online){
  connectingOutput=pick.id;quietUntil=nowMs()+20000;redraw();
  if(!example&&!testing)std::thread([id=pick.id,mine]{
   bool done=false;
   if(SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED))){done=connectAndRoute(id,mine);CoUninitialize();}
   PostMessageW(window,DEVICE,OUTPUT_CHOSEN,mine*2|int(done));
  }).detach();
  return;
 }
 auto next=outputs;for(auto& o:next)o.current=false;next[index].current=true;
 if(!example&&!testing)std::thread([id=pick.id,mine]{
  bool done=false;
  if(SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED))){done=routeSound(id);CoUninitialize();}
  PostMessageW(window,DEVICE,OUTPUT_CHOSEN,mine*2|int(done));
 }).detach();
 take(std::move(next));
}
int outputAttempt(){return attempts;}
bool connectingHere(){return nowMs()<quietUntil;}
void outputDone(bool ok,int attempt){
 if(attempt!=attempts){refreshOutputs();return;}
 auto id=std::move(connectingOutput);connectingOutput.clear();
 if(id.empty()){refreshOutputs();if(!ok)show({L'\ue946',L"Sound output",L"Not changed",orange});return;}
 quietUntil=ok?nowMs()+3000:0;
 Output device;for(auto& o:outputs)if(o.id==id)device=o;
 if(ok){
  ui.routes=false;refreshOutputs();
  if(example){auto next=outputs;for(auto& o:next){o.current=o.id==id;if(o.current)o.online=true;}take(std::move(next));}
  plan();return;
 }
 failedOutput=id;refreshOutputs();
 if(ui.audioOpen()&&ui.routes)redraw();
 else show({outputGlyph(device.place),device.name,L"Not reachable",orange});
}
void setExampleOutputs(int count){
 example=true;std::vector<Output> list={{L"1",L"This computer",Place::Computer,true},{L"2",L"soundcore R50i",Place::Headphones},{L"3",L"Living room TV",Place::Display},{L"4",L"Kitchen speaker",Place::Speaker}};
 if(count<0){count=-count;for(auto& o:list)o.online=o.place!=Place::Headphones&&o.place!=Place::Speaker;}
 connectingOutput.clear();failedOutput.clear();list.resize(std::clamp(count,1,4));take(std::move(list));
}
bool testOutputs(){
 auto named=[](Facts f,const wchar_t* name,Place place){auto o=describe(f);return o.name==name&&o.place==place;};
 bool names=named({L"Speakers (Senary Audio)",L"Speakers",L"Senary Audio",L"INTELAUDIO",1},L"This computer",Place::Computer)&&
  named({L"Speakers (Realtek(R) Audio)",L"Speakers",L"Realtek(R) Audio",L"HDAUDIO",1},L"This computer",Place::Computer)&&
  named({L"Headphones (Senary Audio)",L"Headphones",L"Senary Audio",L"INTELAUDIO",3},L"Headphones",Place::Headphones)&&
  named({L"Headphones (soundcore R50i)",L"Headphones",L"soundcore R50i",L"BTHENUM",3},L"soundcore R50i",Place::Headphones)&&
  named({L"Speakers (HK Onyx Studio 5)",L"Speakers",L"HK Onyx Studio 5",L"BTHENUM",1},L"HK Onyx Studio 5",Place::Speaker)&&
  named({L"Headset Earphone (2- Wireless Controller)",L"Headset Earphone",L"2- Wireless Controller",L"USB",5},L"Wireless Controller",Place::Headphones)&&
  named({L"Mi TV (HD Audio Driver for Display Audio)",L"Mi TV",L"HD Audio Driver for Display Audio",L"HDAUDIO",9},L"Mi TV",Place::Display)&&
  named({L"",L"",L"",L"",10},L"This computer",Place::Computer)&&named({L"",L"",L"",L"USB",1},L"Sound device",Place::Speaker);
 Facts pair{L"Headphones (WH-1000 Stereo)",L"Headphones",L"WH-1000 Stereo",L"BTHENUM",3},talk{L"Headset (WH-1000 Hands-Free AG Audio)",L"Headset",L"WH-1000 Hands-Free AG Audio",L"BTHHFENUM",5},
  desk{L"Speakers (Realtek(R) Audio)",L"Speakers",L"Realtek(R) Audio",L"HDAUDIO",1};
 auto one=describeAll({pair,talk,desk},{L"a",L"b",L"c"},L"c"),calling=describeAll({pair,talk,desk},{L"a",L"b",L"c"},L"b"),twins=describeAll({desk,desk},{L"a",L"b"},L"b");
 bool pairs=one.size()==2&&one[0].current&&one[1].name==L"WH-1000"&&calling.size()==3&&calling[2].current&&calling[2].name==talk.full&&twins[0].name==L"This computer"&&twins[1].name==desk.full;
 std::vector<Facts> many(9,desk);std::vector<wstring> ids;for(int i=0;i<9;i++)ids.push_back(std::to_wstring(i));
 auto cut=describeAll(many,ids,L"8");
 // Paired devices that are not connected: listed after the computer, never current, first to go when space is short.
 Facts away{L"Headphones (soundcore R50i)",L"Headphones",L"soundcore R50i",L"BTHENUM",3,false},back=away;back.online=true;
 auto offline=describeAll({away,desk},{L"a",L"b"},L"a"),both=describeAll({away,back},{L"a",L"b"},L"b");
 bool paired=offline.size()==2&&offline[0].place==Place::Computer&&!offline[1].online&&!offline[1].current&&both.size()==1&&both[0].online&&both[0].current;
 many.insert(many.begin(),away);ids.insert(ids.begin(),L"x");auto full=describeAll(many,ids,L"0");
 for(auto& o:full)paired=paired&&o.online;
 return names&&pairs&&paired&&cut.size()==longestList&&cut.back().current&&describeAll({},{},L"").empty();
}
