// What the switches on the Settings and setup pages do. The tray menu uses the same functions.
#include "app.hpp"
extern int monitorCount();
void checkMotion();

int option(Option o){
 bool asking=ui.sheet==Sheet::Setup; // The setup page only applies its answers at the end.
 switch(o){
 case OptStart:return asking?ui.draftStart:ui.starts;
 case OptLow:return ui.low;
 case OptClear:return below;
 case OptDisplay:return ui.monitor;
 case OptShelf:return rememberShelf;
 case OptSpeed:return ui.tempo;
 case OptReduce:return ui.manualReduce;
 case OptHover:return ui.allowHover;
 case OptFull:return ui.fullHide;
 case OptLyrics:return asking?ui.draftLyrics:ui.online;
 case OptMode:return ui.pinned;
 case OptTiming:return ui.offset;
 case OptSpotify:return ui.preferSpotify;
 case OptSongs:return ui.announce;
 case OptAlerts:return !quiet;
 case OptFlyout:return ui.replaceFlyout;
 case OptCalls:return ui.calls;
 case OptData:return ui.removeData;
 default:return 0;
 }
}
void choose(Option o,int value){
 bool on=value!=0;
 if(ui.sheet==Sheet::Setup&&(o==OptStart||o==OptLyrics)){(o==OptStart?ui.draftStart:ui.draftLyrics)=on;plan();return;}
 switch(o){
 case OptStart:{
  bool worked=testing||startWithWindows(on);ui.starts=testing?on:startsWithWindows();
  if(!worked)show({L'\ue946',L"Startup",L"Not changed",orange});
  break;
 }
 case OptLow:dock(on);break;
 case OptClear:below=on;break;
 case OptDisplay:ui.monitor=std::clamp(value,0,std::max(0,monitorCount()-1));break;
 case OptShelf:rememberShelf=on;if(!testing)shelfPersist();break;
 case OptSpeed:ui.tempo=std::clamp(value,0,2);break;
 case OptReduce:ui.manualReduce=on;checkMotion();break;
 case OptHover:ui.allowHover=on;break;
 case OptFull:ui.fullHide=on;break;
 case OptLyrics:ui.online=on;if(!ui.fromFile)loadLyrics();break;
 case OptMode:ui.pinned=ui.lyrics=on;applyLine(true);break;
 case OptTiming:ui.offset=std::clamp(value,-5000,5000);applyLine(true);break;
 case OptSpotify:ui.preferSpotify=on;if(!testing)mediaRoute(on);break;
 case OptSongs:ui.announce=on;break;
 case OptAlerts:quiet=!on;if(quiet)dismissEvent(true);break;
 case OptFlyout:ui.replaceFlyout=on;break;
 case OptCalls:ui.calls=on;if(on)startCalls();else{stopCalls();ui.callDemo=false;setCall({});}break;
 case OptData:ui.removeData=on;plan();return;
 default:return;
 }
 persist();refreshOverlay(true);syncFlyout();plan();
}
void pressOption(int code){
 auto o=Option(code/16);int part=code%16;
 if(ui.installStage())return; // The answers are already on their way.
 if(part==flip)choose(o,!option(o));
 else if(o==OptTiming)choose(o,part==2?0:ui.offset+(part?250:-250));
 else if(o==OptDisplay)choose(o,(ui.monitor+1)%std::max(1,monitorCount()));
 else choose(o,part);
}
static void keepAnswers(){
 bool look=ui.online!=ui.draftLyrics;ui.online=ui.draftLyrics;ui.needsSetup=false;
 if(look&&!ui.fromFile)loadLyrics();
 persist();
}
// The first answer installs Cove. The second one, or the first in an installed Cove, just keeps the choices.
void finishSetup(bool install){
 if(ui.sheet!=Sheet::Setup||ui.installing==1)return;
 if(install&&!runningInstalled()){
  ui.installing=1;ui.installAt=nowMs();ui.installReady=0;ui.clipUntil=0;plan();if(testing)return;
  std::thread([start=ui.draftStart]{
   bool ready=SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED));auto site=usualSite();
   bool ok=installCove(site)&&startWithWindows(start,L"Cove",(site.folder/L"Cove.exe").wstring());
   if(ready)CoUninitialize();
   PostMessageW(window,INSTALLED,ok,0);
  }).detach();
  return;
 }
 bool start=ui.draftStart;keepAnswers();
 if(!testing&&start!=startsWithWindows())startWithWindows(start);
 ui.starts=start;collapse();
}
double installClock(double since,double ready){
 constexpr double span=slowTo-slowFrom,settle=.2;
 auto lag=[](double t){return t<slowFrom?0:1-exp(-(t-slowFrom)/span);}; // How much the pen has slowed down.
 auto waiting=[&](double t){return t<slowFrom?t:slowFrom+span*lag(t);};
 if(ready<0||since<=ready)return waiting(since);
 // From here on it runs at full speed again, after getting there smoothly.
 double more=since-ready;return waiting(ready)+more-lag(ready)*settle*(1-exp(-more/settle));
}
double installLength(double ready,bool worked){
 if(!worked)return std::max(ready,installFails);
 double from=ready,to=ready+installRest+1;
 for(int i=0;i<40;i++){double t=(from+to)/2;(installClock(t,ready)<installRest?from:to)=t;}
 return std::max(to,installRest);
}
// The copy takes a moment, the animation a little longer. Whichever is last decides.
void installDone(bool ok){
 if(ui.installing!=1||ui.installReady>0)return;
 ui.installed=ok;ui.installReady=nowMs();
 double ready=(ui.installReady-ui.installAt)*.001,left=(installLength(ready,ok)-ready)*1000;
 if(!testing)SetTimer(window,INSTALL_END,UINT(ceil(left))+10,nullptr);
}
void installEnds(){
 KillTimer(window,INSTALL_END);if(ui.installing!=1)return;
 ui.installSeen=ui.installStage();ui.installing=ui.installed?0:2;
 if(!ui.installed){
  if(ui.sheet==Sheet::Setup)plan();else show({0xe946,L"Cove",L"Not installed",orange});
  return;
 }
 // The installed copy takes over as soon as this one is gone.
 keepAnswers();collapse();if(!testing)SetTimer(window,HANDOFF,450,nullptr);
}
void finishRemoval(bool remove){
 if(ui.sheet!=Sheet::Remove)return;
 collapse();if(testing)return;
 if(remove)uninstallCove(usualSite(),ui.removeData);
 if(remove||ui.onlyRemoving){ui.onlyRemoving=true;SetTimer(window,HANDOFF,380,nullptr);}
}
