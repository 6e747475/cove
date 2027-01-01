#include "platform.hpp"
#include <asyncinfo.h>
#include <wincodec.h>
#include <shcore.h>

// Windows.Media.Control ABI. MinGW lacks the projection. Declarations follow Windows
// metadata order, including methods not needed by Cove. Only used on the MTA thread.
namespace smtc {
#define HR virtual HRESULT STDMETHODCALLTYPE
#define ASYNC(name) HR name(Operation**)=0
#define PROP(name,type) HR name(type*)=0
struct Operation:IInspectable{
 HR putCompleted(IUnknown*)=0; HR getCompleted(IUnknown**)=0;
 HR results(void*)=0;
};
struct Thumbnail:IInspectable{ ASYNC(openRead); };
struct Props:IInspectable{
 PROP(title,HSTRING);PROP(subtitle,HSTRING);PROP(albumArtist,HSTRING);
 PROP(artist,HSTRING);PROP(album,HSTRING);PROP(track,int);PROP(genres,IInspectable*);
 PROP(total,int);PROP(type,IInspectable*);PROP(image,Thumbnail*);
};
struct Timeline:IInspectable{
 PROP(start,INT64);PROP(end,INT64);PROP(minSeek,INT64);PROP(maxSeek,INT64);
 PROP(position,INT64);PROP(updated,INT64);
};
struct Caps:IInspectable{
 PROP(play,BYTE);PROP(pause,BYTE);PROP(stop,BYTE);PROP(record,BYTE);
 PROP(forward,BYTE);PROP(rewind,BYTE);PROP(next,BYTE);PROP(previous,BYTE);
 PROP(up,BYTE);PROP(down,BYTE);PROP(toggle,BYTE);PROP(shuffle,BYTE);
 PROP(repeat,BYTE);PROP(speed,BYTE);PROP(seek,BYTE);
};
struct Speed:IInspectable{PROP(value,double);};
struct Playback:IInspectable{
 PROP(controls,Caps*);PROP(status,int);PROP(type,IInspectable*);
 PROP(repeat,IInspectable*);PROP(rate,Speed*);
};
struct Session:IInspectable{
 PROP(app,HSTRING);ASYNC(metadata);PROP(timeline,Timeline*);PROP(playback,Playback*);
 ASYNC(play);ASYNC(pause);ASYNC(stop);ASYNC(record);ASYNC(forward);ASYNC(rewind);
 ASYNC(next);ASYNC(previous);ASYNC(up);ASYNC(down);ASYNC(toggle);
 HR repeat(int,Operation**)=0;HR changeRate(double,Operation**)=0;HR shuffle(BYTE,Operation**)=0;
 HR seek(INT64,Operation**)=0;
};
struct List:IInspectable{HR at(UINT,Session**)=0;PROP(size,UINT);};
struct Manager:IInspectable{PROP(current,Session*);PROP(sessions,List*);};
struct Factory:IInspectable{ASYNC(request);};
#undef HR
#undef ASYNC
#undef PROP
static constexpr GUID factoryId={0x2050c4ee,0x11a0,0x57de,{0xae,0xd7,0xc9,0x7c,0x70,0x33,0x82,0x45}};
static HWND target;
static std::atomic_bool exiting=false,spotify=false;
static std::thread worker;
static std::mutex lock;
static std::condition_variable wake;
struct Request{Control action;double position;wstring expected;};
static std::deque<Request> commands;
HRESULT wait(Operation* operation,void* out){
 if(!operation)return E_POINTER;
 ComPtr<IAsyncInfo> info;
 auto hr=operation->QueryInterface(__uuidof(IAsyncInfo),reinterpret_cast<void**>(info.GetAddressOf()));
 if(FAILED(hr))return hr;
 double end=nowMs()+2300;
 for(int i=0;;i++){
  AsyncStatus status=Started;
  hr=info->get_Status(&status);if(FAILED(hr))return hr;
  if(status==Completed)return operation->results(out);
  if(status!=Started){info->get_ErrorCode(&hr);return FAILED(hr)?hr:E_ABORT;}
  if(exiting||nowMs()>end){info->Cancel();return E_ABORT;}
  Sleep(i<6?2:15);
 }
}
HRESULT connect(ComPtr<Manager>& manager){
 HStr name(L"Windows.Media.Control.GlobalSystemMediaTransportControlsSessionManager");
 ComPtr<Factory> f;
 auto hr=RoGetActivationFactory(name.h,factoryId,reinterpret_cast<void**>(f.GetAddressOf()));
 if(FAILED(hr))return hr;
 ComPtr<Operation> op;
 if(FAILED(hr=f->request(&op)))return hr;
 return wait(op.Get(),manager.ReleaseAndGetAddressOf());
}
wstring id(Session* s){HStr str;if(s)s->app(&str.h);return str.str();}
bool isSpotify(wstring name){
 CharLowerBuffW(name.data(),DWORD(name.size()));return name.find(L"spotify")!=wstring::npos;
}
bool isPlaying(Session* s){
 ComPtr<Playback> state;int status=0;
 return s&&SUCCEEDED(s->playback(&state))&&state&&SUCCEEDED(state->status(&status))&&status==4;
}
struct Candidate{bool spotify=false,playing=false,current=false,last=false;};
// Preferring Spotify never hides a player that is actually playing. With everything paused,
// stay on the last source so Play resumes what was just heard.
int choose(const std::vector<Candidate>& all){
 auto first=[&](auto test){for(size_t i=0;i<all.size();i++)if(test(all[i]))return int(i);return -1;};
 int i=first([](auto& c){return c.spotify&&c.playing;});
 if(i<0)i=first([](auto& c){return c.current&&c.playing;});
 if(i<0)i=first([](auto& c){return c.playing;});
 if(i<0)i=first([](auto& c){return c.last;});
 if(i<0)i=first([](auto& c){return c.spotify;});
 return i<0?first([](auto& c){return c.current;}):i;
}
ComPtr<Session> selected(Manager* mgr,const wstring& last){
 ComPtr<Session> s;
 if(!mgr)return s;
 mgr->current(&s);
 ComPtr<List> all;UINT n=0;
 if(!spotify||FAILED(mgr->sessions(&all))||!all||FAILED(all->size(&n)))return s;
 auto front=id(s.Get());std::vector<ComPtr<Session>> found;std::vector<Candidate> traits;
 for(UINT i=0;i<n&&i<32;i++){
  ComPtr<Session> next;if(FAILED(all->at(i,&next))||!next)continue;
  auto name=id(next.Get());
  traits.push_back({isSpotify(name),isPlaying(next.Get()),name==front,!last.empty()&&name==last});
  found.push_back(next);
 }
 int pick=choose(traits);return pick<0?s:found[pick];
}
void transport(Session* s,Control action,double pos){
 ComPtr<Operation> op;HRESULT hr=E_FAIL;BYTE ok=0;
 if(s)switch(action){
 case Control::Toggle:hr=s->toggle(&op);break;
 case Control::Next:hr=s->next(&op);break;
 case Control::Previous:hr=s->previous(&op);break;
 case Control::Seek:hr=s->seek(INT64(pos*10000000.),&op);break;
 default:return;
 }
 if(FAILED(hr)||FAILED(wait(op.Get(),&ok))||!ok)PostMessageW(target,MEDIA_FAILURE,0,LPARAM(action));
}
ImagePtr artwork(Props* props){
 ComPtr<Thumbnail> thumbnail;ComPtr<Operation> op;ComPtr<IInspectable> raw;ComPtr<IStream> bytes;
 if(FAILED(props->image(&thumbnail))||!thumbnail||FAILED(thumbnail->openRead(&op)))return {};
 if(FAILED(wait(op.Get(),raw.GetAddressOf()))||!raw)return {};
 if(FAILED(CreateStreamOverRandomAccessStream(raw.Get(),IID_PPV_ARGS(&bytes))))return {};
 auto cover=readImage(bytes.Get(),176);
 if(cover)colorCover(*cover);
 return cover;
}
void timeline(Session* s,Music& n,const Music& last,bool seeking){
 ComPtr<Playback> state;ComPtr<Timeline> time;
 int status=0;INT64 end=0,position=0,updated=0;
 if(SUCCEEDED(s->playback(&state))&&state){
  state->status(&status);n.playing=status==4;
  ComPtr<Caps> caps;BYTE able=0;
  if(SUCCEEDED(state->controls(&caps))&&caps)caps->seek(&able);
  n.seekable=able!=0;
  ComPtr<Speed> rate;
  if(SUCCEEDED(state->rate(&rate))&&rate){double x=1;rate->value(&x);if(x>.05&&x<10)n.rate=x;}
 }
 n.timestamp=nowMs();
 if(SUCCEEDED(s->timeline(&time))&&time){
  time->end(&end);time->position(&position);time->updated(&updated);
  n.duration=std::max(0.,end/1e7);
  n.position=std::max(0.,position/1e7);
  FILETIME utc;GetSystemTimeAsFileTime(&utc);
  INT64 wall=(INT64(utc.dwHighDateTime)<<32)|utc.dwLowDateTime;
  double since=(wall-updated)/1e7;
  if(n.playing&&updated>0&&since>0&&since<3600)n.position+=since*n.rate;
  if(n.playing&&last.playing&&last.key()==n.key()&&!seeking){
   double expected=last.cursor(n.timestamp);
   if(std::abs(expected-n.position)<.35)n.position=expected;
  }
  if(n.duration>0)n.position=std::min(n.position,n.duration);
 }
}
// Sleep until something is due: soon after a track is expected to end, otherwise at a relaxed pace.
int nextPoll(const Music& n,bool settling){
 if(!n.playing)return settling?350:1500;
 double left=n.duration>0?(n.duration-n.cursor(nowMs()))/n.rate*1000:0;
 int pace=settling?350:600;
 return left>0?int(std::clamp(left+70,110.,double(pace))):pace;
}
void publish(const Music& value){
 auto m=std::make_unique<Music>(value);
 if(!exiting&&PostMessageW(target,MEDIA_CHANGE,0,(LPARAM)m.get()))m.release();
}
void run(){
 HRESULT init=RoInitialize(RO_INIT_MULTITHREADED);
 if(FAILED(init)){Music m;m.error=init;publish(m);return;}
 {
 ComPtr<Manager> mgr;
 Music last;bool first=true;double checkArt=0;int recheck=0;
 int sleepMs=0;
 while(!exiting){
  std::deque<Request> actions;
  {
   std::unique_lock guard(lock);
   wake.wait_for(guard,std::chrono::milliseconds(sleepMs),[]{return !commands.empty()||exiting;});
   actions.swap(commands);
  }
  if(exiting)break;
  Music n;
  if(!mgr)n.error=connect(mgr);
  auto session=selected(mgr.Get(),last.source);
  if(session){
   n.source=id(session.Get());n.available=true;
   bool seeking=false;
   ComPtr<Operation> op;ComPtr<Props> p;
   if(SUCCEEDED(session->metadata(&op))&&SUCCEEDED(wait(op.Get(),p.GetAddressOf()))&&p){
    HStr title,artist,album;
    p->title(&title.h);p->artist(&artist.h);p->album(&album.h);
    n.title=trim(title.str());n.artist=trim(artist.str());n.album=trim(album.str());
    if(n.artist.empty()){HStr fallback;p->albumArtist(&fallback.h);n.artist=trim(fallback.str());}
    if(n.key()==last.key())n.art=last.art;
    // Players often publish the new title before the new cover. Look again shortly after a change.
    if(last.key()!=n.key()){recheck=3;checkArt=0;}
    if(nowMs()>checkArt&&(recheck>0||!n.art)){
     auto fresh=artwork(p.Get());
     if(fresh&&(!n.art||fresh->data!=n.art->data))n.art=fresh;
     checkArt=nowMs()+(recheck>0?650:15000);if(recheck>0)--recheck;
    }
   }else if(last.source==n.source){n.title=last.title;n.artist=last.artist;n.album=last.album;n.art=last.art;}
   for(const auto& [cmd,t,expected]:actions)if(cmd!=Control::Refresh){
    if(!expected.empty()&&expected!=n.key()){PostMessageW(target,MEDIA_FAILURE,0,LPARAM(cmd));continue;}
    transport(session.Get(),cmd,t);seeking|=cmd==Control::Seek;
   }
   timeline(session.Get(),n,last,seeking);
  }else if(!actions.empty()&&actions.front().action!=Control::Refresh)PostMessageW(target,MEDIA_FAILURE,0,0);
  if(first||n.key()!=last.key()||n.error!=last.error||n.playing!=last.playing||n.art!=last.art||
     n.duration!=last.duration||n.rate!=last.rate||n.seekable!=last.seekable||std::abs(last.cursor(n.timestamp)-n.position)>.22||!actions.empty()){
    publish(n);last=n;first=false;
  }
  if(!session&&mgr){
   ComPtr<List> probe;
   if(FAILED(mgr->sessions(&probe)))mgr.Reset();
  }
  sleepMs=!mgr?4500:!actions.empty()?175:n.available?nextPoll(n,recheck>0):2200;
 }
 }
 RoUninitialize();
}
}
void startMedia(HWND hwnd,bool prefer){
 smtc::target=hwnd;smtc::spotify=prefer;smtc::exiting=false;smtc::worker=std::thread(smtc::run);
}
void stopMedia(){
 smtc::exiting=true;smtc::wake.notify_one();if(smtc::worker.joinable())smtc::worker.join();
}
void mediaRoute(bool prefer){smtc::spotify=prefer;sendControl(Control::Refresh);}
void sendControl(Control cmd,double pos,const wstring& expectedTrack){
 std::lock_guard guard(smtc::lock);
 if(cmd==Control::Seek&&!smtc::commands.empty()&&smtc::commands.back().action==cmd)smtc::commands.pop_back();
 if(smtc::commands.size()<12)smtc::commands.push_back({cmd,pos,expectedTrack});
 smtc::wake.notify_one();
}
ImagePtr readImage(IStream* stream,UINT bound){
 ComPtr<IWICImagingFactory> f;ComPtr<IWICBitmapDecoder> decoder;ComPtr<IWICBitmapFrameDecode> frame;
 ComPtr<IWICBitmapScaler> scale;ComPtr<IWICFormatConverter> format;
 UINT w=0,h=0;
 if(!stream||FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&f)))||
    FAILED(f->CreateDecoderFromStream(stream,nullptr,WICDecodeMetadataCacheOnDemand,&decoder))||
    FAILED(decoder->GetFrame(0,&frame))||FAILED(frame->GetSize(&w,&h))||!w||!h||w>8192||h>8192)return {};
 auto out=std::make_shared<Pixels>();
 auto d=std::max(w,h);
 out->width=std::max(1u,bound*w/d);out->height=std::max(1u,bound*h/d);
 if(FAILED(f->CreateBitmapScaler(&scale))||FAILED(scale->Initialize(frame.Get(),out->width,out->height,WICBitmapInterpolationModeLinear))||
    FAILED(f->CreateFormatConverter(&format))||FAILED(format->Initialize(scale.Get(),GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom)))return {};
 out->data.resize(out->width*out->height*4);
 if(FAILED(format->CopyPixels(nullptr,out->width*4,UINT(out->data.size()),out->data.data())))return {};
 return out;
}
// The most common vivid hue of a cover, lifted until it reads clearly on black.
DWORD coverAccent(const Pixels& p){
 struct Bin{double w=0,r=0,g=0,b=0;};
 Bin bins[24];double seen=0;
 for(size_t i=0;i+3<p.data.size();i+=12){
  double b=p.data[i]/255.,g=p.data[i+1]/255.,r=p.data[i+2]/255.;
  double hi=std::max({r,g,b}),lo=std::min({r,g,b}),range=hi-lo;++seen;
  if(hi<.16||range<.09||range/hi<.22)continue;
  double hue=hi==r?(g-b)/range:hi==g?2+(b-r)/range:4+(r-g)/range;if(hue<0)hue+=6;
  double w=range*std::sqrt(hi);auto& bin=bins[int(hue*4)%24];
  bin.w+=w;bin.r+=r*w;bin.g+=g*w;bin.b+=b*w;
 }
 Bin best;
 for(int i=0;i<24;i++){
  Bin sum;for(int d:{23,0,1}){auto& x=bins[(i+d)%24];sum.w+=x.w;sum.r+=x.r;sum.g+=x.g;sum.b+=x.b;}
  if(sum.w>best.w)best=sum;
 }
 if(!seen||best.w/seen<.012)return 0xffffffff;
 double c[3]={best.r/best.w,best.g/best.w,best.b/best.w},top=std::max({c[0],c[1],c[2]});
 for(auto& x:c)x/=top;
 auto light=[&]{return .2126*std::pow(c[0],2.2)+.7152*std::pow(c[1],2.2)+.0722*std::pow(c[2],2.2);};
 for(int i=0;i<40&&light()<.33;i++)for(auto& x:c)x+=(1-x)*.05;
 auto byte=[](double x){return DWORD(std::clamp(x*255+.5,0.,255.));};
 return 0xff000000|byte(c[0])<<16|byte(c[1])<<8|byte(c[2]);
}
// Apple's player bars are windows onto the artwork, not one tint. This keeps the position of every
// color in the cover, softens it to a wash and lifts it so even a dark cover glows on black.
ImagePtr coverWash(const Pixels& p){
 constexpr int n=10;if(p.width<2||p.height<2)return {};
 double cell[n][n][3]={},soft[n][n][3];
 for(int y=0;y<n;y++)for(int x=0;x<n;x++){
  UINT x0=x*p.width/n,x1=std::max(x0+1,(x+1)*p.width/n),y0=y*p.height/n,y1=std::max(y0+1,(y+1)*p.height/n);double count=0;
  for(UINT v=y0;v<y1;v++)for(UINT u=x0;u<x1;u++,count++)for(int c=0;c<3;c++)cell[y][x][c]+=p.data[(size_t(v)*p.width+u)*4+2-c]/255.;
  for(auto& c:cell[y][x])c/=count;
 }
 for(int y=0;y<n;y++)for(int x=0;x<n;x++)for(int c=0;c<3;c++){
  double sum=0,total=0;
  for(int v=0;v<n;v++)for(int u=0;u<n;u++){double w=std::exp(-((u-x)*(u-x)+(v-y)*(v-y))/5.);sum+=cell[v][u][c]*w;total+=w;}
  soft[y][x][c]=sum/total;
 }
 auto out=std::make_shared<Pixels>();out->width=out->height=n;out->data.resize(n*n*4);
 for(int y=0;y<n;y++)for(int x=0;x<n;x++){
  auto c=soft[y][x];double hi=std::max({c[0],c[1],c[2],1e-4}),lo=std::min({c[0],c[1],c[2]});
  double sat=(hi-lo)/hi*std::min(1.,hi/.12),level=.80+.20*std::sqrt(hi),want=std::min(.64,sat*.85);
  double scale=hi>lo?want*hi/(hi-lo):0;auto at=&out->data[(y*n+x)*4];
  for(int k=0;k<3;k++)at[2-k]=BYTE(std::clamp((1-(hi-c[k])/hi*scale)*level*255+.5,0.,255.));
  at[3]=255;
 }
 return out;
}
void colorCover(Pixels& p){p.accent=coverAccent(p);p.wash=coverWash(p);}
// Original artwork for the demo and the self-check: a plum sky over a warm glow.
ImagePtr exampleCover(){
 auto p=std::make_shared<Pixels>();constexpr int n=144;p->width=p->height=n;p->data.resize(n*n*4);
 for(int y=0;y<n;y++)for(int x=0;x<n;x++){
  double u=(x+.5)/n,v=(y+.5)/n;
  auto glow=[&](double cx,double cy,double r){double d=((u-cx)*(u-cx)+(v-cy)*(v-cy))/(r*r);return std::exp(-d);};
  double warm=glow(.22,.98,.46),rose=glow(.5,.5,.4),blue=glow(1.02,.3,.42),ring=std::hypot(u-.5,v-.46);
  double c[3]={.20+.80*warm+.62*rose-.12*blue,.07+.58*warm+.10*rose+.10*blue,.27-.16*warm+.24*rose+.42*blue};
  double shade=1-.42*std::clamp((ring-.30)*24,0.,1.)*(1-std::clamp((ring-.36)*3,0.,1.));
  auto at=&p->data[(y*n+x)*4];for(int k=0;k<3;k++)at[2-k]=BYTE(std::clamp(c[k]*shade,0.,1.)*255+.5);
  at[3]=255;
 }
 colorCover(*p);return p;
}
bool testMedia(){
 using smtc::Candidate;auto pick=[](std::vector<Candidate> all){return smtc::choose(all);};
 Candidate pausedSpotify{true,false,false,false},playingSpotify{true,true,false,false};
 Candidate video{false,true,true,false},pausedVideo{false,false,true,true};
 if(pick({pausedSpotify,video})!=1||pick({video,playingSpotify})!=1||pick({pausedSpotify,pausedVideo})!=1||
    pick({{false,false,true,false},pausedSpotify})!=1||pick({})!=-1)return false;
 auto cover=[](BYTE r,BYTE g,BYTE b){
  Pixels p;p.width=p.height=30;p.data.assign(3600,255);
  for(size_t i=0;i<3600;i+=4)if(i%16){p.data[i]=b;p.data[i+1]=g;p.data[i+2]=r;}else p.data[i]=p.data[i+1]=p.data[i+2]=20;
  return coverAccent(p);
 };
 DWORD red=cover(120,14,20),blue=cover(20,40,150);
 auto part=[](DWORD c,int s){return int(c>>s&255);};
 // The wash keeps places: plum on top, warm below, and never darker than it can be read.
 auto art=exampleCover();auto wash=art->wash;if(!wash)return false;
 auto cell=[&](int x,int y,int c){return int(wash->data[(y*wash->width+x)*4+2-c]);};
 for(UINT i=0;i<wash->data.size();i+=4)if(std::max({wash->data[i],wash->data[i+1],wash->data[i+2]})<185)return false;
 if(cell(2,0,2)<=cell(2,9,2)+40||cell(2,9,1)<=cell(2,0,1)+20)return false;
 return cover(90,90,90)==0xffffffff&&part(red,16)>part(red,8)+50&&part(red,16)>part(red,0)+50&&
        part(blue,0)>part(blue,16)+50&&part(blue,8)>60;
}
