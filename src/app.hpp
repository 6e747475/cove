#pragma once
#include "platform.hpp"
#include "../assets/version.h"

constexpr UINT TRAY=WM_APP+1, AUDIO=WM_APP+2, DEVICE=WM_APP+3;
constexpr UINT HIDE=2,KEYS=3,TEST=4;
constexpr UINT HEARTBEAT=21,HOVER_OPEN=22,LEAVE_CLOSE=23,CHECK_SCREEN=24,CUE_CLOCK=25,
               SPLIT_END=27,TOP_REFRESH=28,OUTSIDE=29,WELCOME=30,HANDOFF=32,INSTALL_END=33;
constexpr UINT FOREGROUND=WM_APP+33,FRAME=WM_APP+34,CALL_CHANGE=WM_APP+35,CALL_STAYS=WM_APP+36,INSTALLED=WM_APP+37;
constexpr UINT CALL_DEMO=31;
constexpr WPARAM OUTPUT_LIST=2,OUTPUT_CHOSEN=3; // DEVICE messages: 0 and 1 are a new default output and microphone.
// Marks sound changes made by Cove, so their echo is not announced and never fights the slider.
constexpr GUID ownChange={0x6b1f6a52,0x5a0e,0x4f0e,{0x9c,0x21,0x43,0x6f,0x76,0x65,0x56,0x6f}};
enum class CallApp{None,Zoom,Meet};
struct CallState{
 CallApp app=CallApp::None;HWND window=nullptr;double started=0;bool muted=false,mic=false;
 bool operator==(const CallState&)const=default;
};
struct CallSigns{bool zoomWindow=false,zoomSound=false,zoomMic=false,meetPage=false,webSound=false,webMic=false;};
struct CallJudge{
 CallApp app=CallApp::None;double alive=0;
 CallApp update(const CallSigns&,double now);
};
extern std::atomic<float> callLevels[2]; // The others, you
void startCalls();
void stopCalls();
void muteCall(bool);
void showCallWindow();
void leaveCall();
constexpr float callTall=84;
void setCall(CallState);
void demoCall(bool);
wstring callClock(double seconds);
const wchar_t* callName(CallApp);
bool testCalls();
// The device the sound plays on.
enum class Place{Computer,Headphones,Speaker,Display};
// Not online: a paired Bluetooth device that is not connected right now.
struct Output{wstring id,name;Place place=Place::Speaker;bool current=false,online=true;bool operator==(const Output&)const=default;};
extern std::vector<Output> outputs;
extern Output outputBefore;
extern wstring connectingOutput,failedOutput; // Identifiers, empty most of the time.
Output currentOutput();
wchar_t outputGlyph(Place);
bool isLaptop();
void refreshOutputs();
void chooseOutput(int index);
bool routeSound(const wstring& id);
void outputDone(bool ok,int attempt);
bool connectingHere();
int outputAttempt();
void setExampleOutputs(int count);
bool testOutputs();
// The speaker button opens the volume and, below it, a row for the device. The row opens a list: one
// line per device, or a hint.
constexpr float deviceRow=30,deviceLine=34;
inline float deviceList(){return 8+deviceLine*std::max<size_t>(1,outputs.size());}
constexpr DWORD fg=0xffffffff,green=0xff60e68a,gray=0xffaaaab0,orange=0xffffb14c,red=0xffff6961,blue=0xff8ac8ff;
using Tick=ULONGLONG;
enum Style{Plain=0,Accessory=1,Battery=2,Song=4,Hello=5};
struct View{
 wchar_t glyph=0;
 wstring title,value;
 DWORD tint=fg;
 float meter=-1;
 int width=228;
 int style=Plain,percent=-1;
 bool state=false,audio=false;
 float from=-1;
 float lead=0,trail=0;
};
extern HWND window;
extern bool testing,locked,quiet,below,rememberShelf,fullscreen;
extern View current;
extern float volume;
extern bool wasMuted[2];
void show(View);
void redraw();
void startEvents();
void stopEvents();
bool eventMessage(UINT,WPARAM,LPARAM);
void setVolume(float,bool unmute=true);
void silence(bool);
void syncFlyout();
void restartFlyout();
void greet(bool thenOpen=false);
bool startsWithWindows(const wchar_t* name=L"Cove");
bool startWithWindows(bool on,const wchar_t* name=L"Cove",const wstring& program={});
wstring startupProgram(const wchar_t* name=L"Cove");
wstring ownPath();
void refreshStartup();
// Everything that can be changed on the Settings page. The order is only used to index the switches.
enum Option{OptStart,OptLow,OptClear,OptDisplay,OptShelf,OptSpeed,OptReduce,OptHover,OptFull,OptLyrics,OptMode,OptTiming,
            OptSpotify,OptSongs,OptAlerts,OptFlyout,OptCalls,OptData,CountOption};
int option(Option);
void choose(Option,int value);
void pressOption(int code);           // Option*16 plus the choice, or 15 to flip a switch.
constexpr int flip=15;
// Pages other than Music, Shelf and Call. Setup and Remove are questions: only an answer or Esc closes them.
enum class Sheet{None,Settings,Setup,Remove};
void openSheet(Sheet);
void finishSetup(bool install);
void finishRemoval(bool remove);
void dock(bool low);
// Installation: a copy in the user's own programs folder, a Start menu shortcut and an entry in Windows'
// list of installed apps. No administrator rights.
struct Site{fs::path folder,menu;wstring key,run;};
Site usualSite();
bool runningInstalled();
bool installedCopy();
bool newerThanInstalled();
bool newerBuild(const wstring& mine,const wstring& other);
bool installCove(const Site&);
bool uninstallCove(const Site&,bool data);
bool launchInstalled(bool announced);
bool testInstall();
void eventExample(int);
void eventReport(FILE*);
void refreshOverlay(bool force=false);
void pressMedia(Control,double=0);
void toggleLyrics();
void loadLyrics();
void openPicker(bool);
void persist();
void openMenu();
void exitCove();
void openShelfItemMenu(int);
void armFrame();
void stopFrames();
void frameDone();
void stopClock();
void backgroundClick();

// Alert layout, shared by the measuring and drawing code.
constexpr float alertText=14.5f,alertIcon=30,alertLabel=48,alertEnd=24,camera=44;
// The song pop-up starts with the cover, which is wider than an icon.
inline float labelStart(const View& v){return v.style==Song?52.f:alertLabel;}
bool clearOfCamera(const View&);
// The greeting opens downward. The area of the small island stays empty and the word is written below it.
constexpr float islandTall=38,helloTall=124,helloWord=islandTall+34;
// At the bottom of the screen the empty strip is below instead, and the word moves up into its place.
constexpr float wordShift=20,setupTall=372,settingsTall=272,removeTall=206;
// Greeting, in seconds: the panel opens, the word is written, rests, fades, and the panel closes.
constexpr double penDown=.34,penTime=2.05,restUntil=3.0,fadedAt=3.5,greetingEnds=3.42;
// Installing, in seconds: the options fold away, the word is written over its own shadow, a tick follows, and the
// panel closes. It always takes this long. If the copy is not ready yet, the pen slows down from slowFrom on and
// waits just before slowTo. The Speed setting does not shorten it.
constexpr float stageWide=300,stageTall=164;
constexpr double inkFrom=.3,inkTime=2.15,slowFrom=1.6,slowTo=2.1,tickFrom=2.5,installRest=3.5,installFails=.9;
double installClock(double since,double ready); // Both in seconds after the click. ready<0: still at work.
double installLength(double ready,bool worked); // When the page moves on.

struct Spring{
 double x=0,v=0,goal=0,omega=15,damping=.82,threshold=.0006;
 void set(double next,double freq=15,double damp=.82,double eps=.0006){
  goal=next;omega=freq;damping=damp;threshold=eps;
 }
 void snap(){x=goal;v=0;}
 bool step(double dt){
  if(x==goal&&v==0)return false;
  double r=x-goal,d=omega*damping,b=sqrt(std::max(0.,omega*omega-d*d));
  double s=b?sin(b*dt)/b:dt,c=cos(b*dt),k=exp(-d*dt),oldV=v;
  x=goal+k*(r*c+(oldV+d*r)*s);v=k*(oldV*c-(d*oldV+omega*omega*r)*s);
  if(std::abs(x-goal)<threshold&&std::abs(v)<threshold*omega){snap();return false;}
  return true;
 }
};
enum Motion{Width,Height,Player,Files,Artwork,Grow,Alert,Old,Morph,Large,Lift,Split,Mix,Readout,Level,Light,
            Slide,LineSlide,Click,Stretch,Grab,Beat,Track,Cover,Tint,Tabs,Tab,Talk,CallPane,Route,Routes,Dock,Page,Side,Turn,Stage,CountMotion};
enum class Action{None,Live,Note,Words,Switch,Pin,Back,Play,Next,Audio,Seek,Sound,Quiet,Loud,
                   Line,Import,Add,File,Remove,PageLeft,PageRight,ShowShelf,Empty,Close,Settings,CallMute,CallSound,CallShow,CallLeave,Output,Device,Option,Section,Finish,Removal};
struct Hit{Action action{};int index=-1;float x=0,y=0,w=0,h=0;};
struct UI{
 Spring motion[CountMotion],knob[CountOption];
 bool expanded=false,files=false,lyrics=false,pinned=false,mix=false,
      split=false,peek=false,pressed=false,alert=false,replaceFlyout=true,announce=true,
      hoverOpen=false,allowHover=true,reduce=false,manualReduce=false,
      playingDemo=false,menu=false,preferSpotify=true,online=false,fromFile=false,
      hidden=false,otherVersion=false,calls=true,callOpen=false,callDemo=false,routes=false,mixKept=false,
      low=false,starts=false,needsSetup=false,draftStart=false,draftLyrics=false,removeData=false,onlyRemoving=false,fresh=false,copy=false,fullHide=true,linked=false,installed=false,installSeen=false,debug=false,drawing=false,first=true;
 Sheet sheet=Sheet::None,shown=Sheet::None; // The open page, and the one still being drawn while it fades.
 int section=0,installing=0;               // 1: at work, 2: failed.
 int offset=0,tempo=0,monitor=0;
 int spot=0; // 1: a lyric in the island, 2: the lyrics panel. linked: the shape is on its way from one to the other.
 // y: top edge of the small island. floor: its bottom edge when it sits at the bottom of the screen.
 // above: room for the switcher over the panel, in units, in the current frame.
 float scale=1,x=0,y=0,floor=0,above=0,right=0,bottom=0,mouseX=-1,mouseY=-1,level=0;
 int line=-1;double last=0,delta=0;
 double installAt=0,installReady=0; // Milliseconds. installReady stays 0 until the copy is made or has failed.
 double eventTime=0,clipUntil=0,lookedUp=0,seekUntil=0,wheelMute=0;
 float wantVolume=-1;
 DWORD tintFrom=fg,tintTo=fg;
 wstring strip,oldStrip,notice,localFile;
 double stripWidth=240;
 float lineWidth=0,oldLineWidth=0;
 CallState call;
 Music song,past;View before;Lines lines;
 std::vector<Hit> hits;
 Hit hot{},down{};
 Action grabbed=Action::None;
 bool inCall()const{return call.app!=CallApp::None;}
 bool reading()const{return pinned&&!expanded&&!split&&!alert&&!inCall();}
 bool big()const{return expanded&&!alert;}
 bool page()const{return big()&&sheet!=Sheet::None;}
 bool asking()const{return expanded&&(sheet==Sheet::Setup||sheet==Sheet::Remove);}
 bool callPane()const{return big()&&callOpen&&inCall()&&!files&&sheet==Sheet::None;}
 bool playerOpen()const{return big()&&!files&&!callPane()&&sheet==Sheet::None;}
 bool installStage()const{return page()&&sheet==Sheet::Setup&&installing==1;}
 bool audioOpen()const{return playerOpen()&&mix;}
 bool changing()const{return alert;}
 double speed()const{return tempo==0?1.:tempo==1?1.5:2.;}
 double position()const{return song.cursor(nowMs());}
 float p(Motion m)const{return float(motion[m].x);}
 float p(Option o)const{return float(knob[o].x);}
 POINT middle()const{return {LONG(x),LONG(low?floor-16:y+16)};} // A point on the small island.
};
extern UI ui;
// Lyrics Mode: cover, line, playing bars. The line starts at a fixed distance from the cover.
constexpr float stripText=48,stripTail=56,stripType=15,stripLongest=516;
// The open player, and the wider one that puts the lyrics first.
constexpr float playerW=384,playerH=204,lyricsW=560,lyricsH=264;
extern bool frameTimer;
void plan(bool instant=false);
void animate();
void applyLine(bool refresh=false);
void dismissEvent(bool instant=false);
void grab(Action);
void stretch(double);
void expand(bool files,bool autoClose=false,bool music=false);
void collapse();
void pinLyrics();
void configureClock();
void seekTo(double n);
void loadTrack(Music song);
void pulse();
void setExampleTrack();
void setExampleShelf();

bool startGraphics();
void stopGraphics();
float measure(const wstring&,float size,bool bold=true);
int rowsOf(const wstring&,float size,float width); // Rows the text takes when it wraps.
void render();
void renderWave();
void hideHalo();
void startGlass();
void stopGlass();
void checkGlass();
void hideGlass();
void placeGlass(float x,float y,float w,float h,float opacity);
bool glassReady();
void raiseHalo();
bool snapshot(const fs::path&);
bool typeReady();
bool testType();
const wchar_t* typeName();
Hit hitTest(float x,float y);
void resetImages();
DWORD accent();
