#include "paint.hpp"
#include <psapi.h>
#include <objbase.h>

void preferences();
void checkMotion();
void addTray();
void removeTray();
bool trayMessage(UINT,LPARAM);
bool inputMessage(UINT,WPARAM,LPARAM);
void watchOverlay();
void unwatchOverlay();
void overlayReport(FILE*);
bool checkOverlay(FILE*);
void installDone(bool);
void installEnds();
static bool announced=false;
bool liveTest=false;
static bool mounted=false,mediaStarted=false,eventsStarted=false,silentDemo=false;
static UINT openExisting;
static int result=0;
void exitCove(){if(window)DestroyWindow(window);}
static bool exerciseControls(FILE* f){
 // Drive only this hidden window, with synthetic media and no system volume writes.
 ui.pinned=false;ui.expanded=false;ui.lyrics=false;ui.split=false;
 ui.files=false;ui.mix=false;ui.reduce=true;
 plan(true);
 auto tap=[&](Action id,int index=-1){
  auto it=std::find_if(ui.hits.rbegin(),ui.hits.rend(),[&](Hit a){return a.action==id&&a.index==index;});
  if(it==ui.hits.rend()){fprintf(f,"missing action %d index %d\n",int(id),index);return false;}
  float x=(it->x+it->w/2+pad)*ui.scale,y=(it->y+it->h/2+pad+ui.above)*ui.scale;
  LPARAM point=MAKELPARAM(int(x),int(y));
  SendMessageW(window,WM_LBUTTONDOWN,MK_LBUTTON,point);
  SendMessageW(window,WM_LBUTTONUP,0,point);
  fprintf(f,"tap=%d:%d resolved=%d:%d position=%.2f player=%d shelf=%d lyrics=%d pin=%d volume=%d split=%d\n",
          int(id),index,int(ui.hot.action),ui.hot.index,ui.position(),ui.expanded,ui.files,ui.lyrics,ui.pinned,ui.mix,ui.split);
  return true;
 };
 if(!tap(Action::Live)||!ui.expanded||!tap(Action::Play)||ui.song.playing)return false;
 if(!tap(Action::Seek)||std::abs(ui.position()-108)>1)return false;
 if(!tap(Action::Audio)||!ui.mix||!tap(Action::Audio)||ui.mix)return false;
 // Two devices swap at once, three open the list, and one alone explains itself.
 auto plays=[](int i){return int(outputs.size())>i&&outputs[i].current&&std::count_if(outputs.begin(),outputs.end(),[](auto& o){return o.current;})==1;};
 if(std::any_of(ui.hits.begin(),ui.hits.end(),[](Hit& a){return a.action==Action::Output;}))return false;
 setExampleOutputs(2);if(!tap(Action::Audio)||!ui.mix)return false;
 if(!tap(Action::Output)||!plays(1)||ui.routes||!tap(Action::Output)||!plays(0))return false;
 setExampleOutputs(3);
 if(!tap(Action::Output)||!ui.routes||!plays(0)||!tap(Action::Device,2)||!plays(2)||ui.routes||!ui.big())return false;
 if(!tap(Action::Output)||!ui.routes||!tap(Action::Device,2)||!plays(2)||ui.routes)return false;
 setExampleOutputs(1);
 if(!tap(Action::Output)||!ui.routes||!tap(Action::Output)||ui.routes||!ui.big())return false;
 // A paired device connects first. The sound moves when that worked, and stays when it did not.
 setExampleOutputs(-2);
 if(!tap(Action::Output)||!ui.routes||!plays(0)||!tap(Action::Device,1)||!plays(0)||!ui.routes||connectingOutput!=L"2")return false;
 int first=outputAttempt();outputDone(false,first);if(!plays(0)||!ui.routes||failedOutput!=L"2"||ui.alert)return false;
 if(!tap(Action::Device,1)||connectingOutput!=L"2")return false;
 outputDone(true,first);if(!plays(0)||connectingOutput!=L"2")return false; // Too late: that attempt is over.
 outputDone(true,outputAttempt());if(!plays(1)||ui.routes||!outputs[1].online||!connectingOutput.empty())return false;
 if(!tap(Action::Audio)||ui.mix)return false;
 setExampleOutputs(2);
 // The lyrics panel has its own places for the same buttons, and every line is one too.
 if(!tap(Action::Pin,1)||!ui.lyrics||!tap(Action::Line,5)||std::abs(ui.position()-102)>1)return false;
 seekTo(73);if(!tap(Action::Line,3)||std::abs(ui.position()-90)>1||ui.line!=3)return false;
 {bool on=ui.song.playing;if(!tap(Action::Play)||ui.song.playing==on||!tap(Action::Play)||ui.song.playing!=on)return false;}
 if(!tap(Action::Audio)||!ui.mix||!tap(Action::Output)||!plays(1)||!tap(Action::Output)||!plays(0)||!tap(Action::Audio)||ui.mix)return false;
 if(!tap(Action::Pin)||!ui.reading()||!tap(Action::Words)||!ui.big())return false;
 // Lyrics turned off in one place are off in the other: first with the pin, then with the bubble.
 if(!ui.lyrics||!tap(Action::Pin)||ui.pinned||ui.lyrics||ui.reading()||!tap(Action::Live)||!ui.playerOpen()||ui.lyrics)return false;
 if(!tap(Action::Pin,1)||!ui.lyrics||ui.pinned||!tap(Action::Pin)||!ui.reading()||!tap(Action::Words)||!tap(Action::Pin,1)||ui.lyrics||ui.pinned||!ui.playerOpen())return false;
 if(!tap(Action::Switch,1)||!ui.files||!tap(Action::Switch,0)||ui.files||!tap(Action::Switch,1)||!ui.files)return false;
 shelfAdd({L"C:\\Cove\\Example.txt"});collapse();
 if(!tap(Action::ShowShelf)||!ui.files)return false;
 ui.mouseX=100;ui.mouseY=70;redraw();
 if(!tap(Action::Remove,0)||!shelf.empty())return false;
 shelf.clear();
 // Opened by hovering: the first click on a blank part keeps the panel open, the second closes it.
 auto blank=[&]{
  LPARAM point=MAKELPARAM(int((12+pad)*ui.scale),int((ui.p(Height)/2+pad+ui.above)*ui.scale));
  SendMessageW(window,WM_LBUTTONDOWN,MK_LBUTTON,point);SendMessageW(window,WM_LBUTTONUP,0,point);plan(true);
 };
 collapse();plan(true);expand(false,true);plan(true);blank();if(!ui.expanded||ui.hoverOpen){fprintf(f,"hover click closed the panel\n");return false;}
 blank();if(ui.expanded){fprintf(f,"second click did not close the panel\n");return false;}
 // Settings: the tab, every section, a switch, a choice, and the same clicks at the bottom of the screen.
 for(bool low:{false,true}){
  dock(low);plan(true);expand(false);plan(true);
  if(!tap(Action::Switch,3)||ui.sheet!=Sheet::Settings)return false;
  blank();if(ui.sheet!=Sheet::Settings){fprintf(f,"a blank click closed Settings\n");return false;}
  bool hover=ui.allowHover,songs=ui.announce;
  if(!tap(Action::Section,1)||!tap(Action::Option,OptHover*16+flip)||ui.allowHover==hover||!tap(Action::Option,OptSpeed*16+2)||ui.tempo!=2||!tap(Action::Option,OptSpeed*16))return false;
  if(!tap(Action::Section,2)||!tap(Action::Option,OptSongs*16+flip)||ui.announce==songs||!tap(Action::Option,OptTiming*16+1)||ui.offset!=250||!tap(Action::Option,OptTiming*16+2)||ui.offset)return false;
  if(!tap(Action::Option,OptMode*16+flip)||!ui.pinned||!ui.lyrics||!tap(Action::Option,OptMode*16+flip)||ui.pinned||ui.lyrics)return false;
  if(!tap(Action::Section,3)||!tap(Action::Section,4)||!tap(Action::Section,0)||!tap(Action::Option,OptLow*16+!low)||ui.low==low||!tap(Action::Option,OptLow*16+low)||ui.low!=low)return false;
  ui.allowHover=hover;ui.announce=songs;
  if(!tap(Action::Switch,0)||ui.page()||!ui.playerOpen())return false;
 }
 dock(false);
 // Setup keeps its answers to itself until the end. Nothing is installed here.
 ui.needsSetup=true;ui.online=ui.starts=false;openSheet(Sheet::Setup);ui.draftStart=false;plan(true);
 blank();if(ui.sheet!=Sheet::Setup)return false;
 if(!tap(Action::Option,OptLyrics*16+flip)||!ui.draftLyrics||ui.online||!tap(Action::Option,OptStart*16+flip)||!ui.draftStart||!tap(Action::Option,OptLow*16+1)||!ui.low||!tap(Action::Option,OptLow*16)||ui.low)return false;
 // The installed copy has nothing left to install, so there the button only says Done.
 bool home=runningInstalled();
 if(!home){
  if(!tap(Action::Finish,0)||!ui.installStage())return false;
  installDone(false);if(!ui.installStage())return false;
  installEnds();if(ui.installing!=2||ui.sheet!=Sheet::Setup)return false;
 }
 if(!tap(Action::Finish,home?0:1)||ui.needsSetup||!ui.online||ui.expanded)return false;
 if(!home){
  ui.needsSetup=true;openSheet(Sheet::Setup);plan(true);if(!tap(Action::Finish,0)||!ui.installStage())return false;
  // The answers can no longer change, and closing the page does not stop the work.
  bool start=ui.draftStart;pressOption(OptStart*16+flip);if(ui.draftStart!=start)return false;
  installDone(true);if(!ui.installStage()||!ui.needsSetup)return false;
  installEnds();if(ui.installing||ui.expanded||ui.needsSetup||!ui.installSeen)return false;
 }
 // At least three seconds however fast the copy is, never the last stroke before it is ready, and no step back.
 for(double ready:{0.,.05,1.,1.7,2.4,3.,9.}){
  double length=installLength(ready,true),last=0;bool good=length>=3&&length>=ready&&installLength(ready,false)>=ready;
  for(double t=0;t<=length;t+=.01){double now=installClock(t,t<ready?-1:ready);good=good&&now>=last&&now<=t+1e-9&&(t>=ready||now<inkFrom+inkTime);last=now;}
  if(!good||std::abs(last-installRest)>.02){fprintf(f,"install animation: ready=%.2f length=%.2f clock=%.2f\n",ready,length,last);return false;}
 }
 ui.online=false;
 openSheet(Sheet::Remove);plan(true);if(!tap(Action::Option,OptData*16+flip)||!ui.removeData||!tap(Action::Removal,1)||ui.expanded)return false;
 ui.mouseX=ui.mouseY=-1;
 return true;
}
static void check(){
 FILE* f=_wfopen(L"cove-check.txt",L"w");
 if(!f){result=7;exitCove();return;}
 bool media=SUCCEEDED(ui.song.error);
 fprintf(f,"media=0x%08lx session=%d live_artwork=%d cover_color=%06lx\n",ui.song.error,ui.song.available,!!ui.song.art,ui.tintTo&0xffffff);
 eventReport(f);overlayReport(f);
 bool type=typeReady()&&testType();
 bool settled=ui.motion[Track].goal==1&&ui.motion[Cover].goal==1&&ui.motion[Tint].goal==1;
 bool lyrics=testLyrics(),ole=testShelf(),sources=testMedia(),calls=testCalls(),routes=testOutputs(),installs=testInstall();
 fprintf(f,"lyrics_parse_and_match=%d file_roundtrip=%d drop_target=%d source_and_color=%d track_shown=%d font=%d (%ls) calls=%d outputs=%d install_round_trip=%d\n",lyrics,ole,mounted,sources,settled,type,typeName(),calls,routes,installs);
 if(liveTest&&!checkOverlay(f))++result;
 ui.scale=2;ui.reduce=false;ui.first=true;
 ui.song=Music{};plan(true);expand(false);plan(true);snapshot(L"waiting.png");
 setExampleTrack();ui.pinned=false;ui.expanded=false;ui.lyrics=false;ui.alert=false;
 plan(true);
 auto picture=[&](const wchar_t* name){ui.scale=2;plan(true);if(!snapshot(name)){fprintf(f,"snapshot_error\n");++result;}};
 picture(L"compact.png");
 expand(false);
 int total=0;
 for(int i=0;i<6;i++)for(auto& q:ui.motion)q.step(1./60);
 float progress=(ui.p(Width)-208)/176;
 fprintf(f,"open_100ms=%.2f%%\n",100*progress);
 if(progress>.38f&&progress<.46f)++total;
 picture(L"music.png");
 ui.mix=true;picture(L"device-volume.png");setExampleOutputs(4);ui.routes=true;chooseOutput(1);picture(L"device-list.png");
 setExampleOutputs(-4);picture(L"device-paired.png");chooseOutput(1);picture(L"device-connecting.png");outputDone(false,outputAttempt());picture(L"device-failed.png");
 setExampleOutputs(1);picture(L"device-alone.png");ui.mix=ui.routes=false;setExampleOutputs(2);
 ui.lyrics=true;picture(L"words.png");
 ui.mix=true;picture(L"words-volume.png");ui.mix=false;
 ui.pinned=true;collapse();picture(L"strip.png");
 ui.pinned=false;
 eventExample(1);picture(L"caps.png");total+=current.title==L"Caps Lock";
 eventExample(4);picture(L"volume.png");total+=current.meter==68;
 eventExample(36);picture(L"bluetooth.png");total+=current.style==1;
 eventExample(9);picture(L"power.png");total+=current.style==2;
 eventExample(8);picture(L"brightness.png");
 ui.alert=false;
 // From the small island, from an open player and from the menu of a hovering one: it always plays.
 bool greets=true;auto greeting=[&]{return ui.alert&&current.style==Hello&&!ui.expanded;};
 greet();greets=greets&&greeting();dismissEvent();greets=greets&&!ui.alert&&!ui.expanded;
 expand(false,true);eventExample(43);greets=greets&&greeting();dismissEvent();greets=greets&&!ui.expanded;
 // Opening Cove while it is already running greets, then shows the player.
 expand(true);SendMessageW(window,openExisting,0,0);greets=greets&&greeting();dismissEvent();greets=greets&&ui.big()&&!ui.files;collapse();
 greet();total+=greets&&greeting();
 for(int ms:{700,1200,1800,2600,3250}){ui.eventTime=nowMs()-ms;picture((L"hello-"+std::to_wstring(ms)+L".png").c_str());}
 ui.alert=false;
 bool middle=true;
 for(int id:{1,2,3,4,5,6,7,8,9,10,11,31,32,33,34,35,36,37,38,39,40,41,42}){
  eventExample(id);if(!clearOfCamera(current)){middle=false;fprintf(f,"middle_not_clear event=%d width=%d\n",id,current.width);}
 }
 for(auto name:{L"A",L"A fairly ordinary song title",L"An extremely long song title that could never fit in half of the island"}){
  View v;v.title=name;v.value=L"Another quite long artist name, and a guest";v.style=Song;show(v);middle=middle&&clearOfCamera(current);
 }
 total+=middle;
 {View v;v.title=ui.song.title;v.value=ui.song.artist;v.style=Song;show(std::move(v));}
 picture(L"song.png");total+=current.style==Song;
 // A call takes over the small island and gets its own page. Music and Shelf stay one click away.
 dismissEvent(true);ui.expanded=ui.pinned=false;
 {
  CallState talk;talk.app=CallApp::Meet;talk.started=nowMs()-754000;talk.mic=true;setCall(talk);picture(L"call.png");
  bool right=ui.inCall()&&!ui.expanded;
  expand(false);picture(L"call-open.png");right=right&&ui.callPane();
  talk.muted=true;setCall(talk);picture(L"call-muted.png");right=right&&ui.callPane();
  expand(false,false,true);picture(L"call-music.png");right=right&&ui.big()&&!ui.callPane()&&!ui.files;
  expand(true);right=right&&ui.files&&!ui.callPane();
  expand(false);plan(true);setCall({});picture(L"call-ended.png");right=right&&!ui.expanded&&ui.alert&&current.title==L"Google Meet"&&clearOfCamera(current);
  total+=right;dismissEvent(true);
 }
 // The pages, at the top and at the bottom of the screen.
 for(bool low:{false,true}){
  dock(low);wstring at=low?L"low-":L"";
  openSheet(Sheet::Settings);for(int i=0;i<5;i++){ui.section=i;picture((at+L"settings-"+std::to_wstring(i)+L".png").c_str());}
  ui.section=0;openSheet(Sheet::Setup);ui.eventTime=nowMs()-9000;picture((at+L"setup.png").c_str());
  ui.installing=1;ui.installReady=0;ui.installAt=nowMs()-1300;picture((at+L"installing.png").c_str());
  ui.installAt=nowMs()-3200;ui.installReady=ui.installAt+200;picture((at+L"installed.png").c_str());ui.installing=0;
  openSheet(Sheet::Remove);picture((at+L"remove.png").c_str());
  expand(false);picture((at+L"player.png").c_str());collapse();picture((at+L"island.png").c_str());
  greet();ui.eventTime=nowMs()-2600;picture((at+L"greeting.png").c_str());ui.alert=false;
 }
 dock(false);plan(true);
 expand(true);picture(L"empty.png");
 shelfAdd({L"C:\\Cove\\Brief.pdf",L"C:\\Cove\\Notes.txt",L"C:\\Cove\\Draft.zip"});
 picture(L"shelf.png");total+=shelf.size()==3;
 collapse();picture(L"badge.png");total+=ui.split;
 shelfRemove(0);total+=shelf.size()==2;
 shelf.clear();
 fprintf(f,"state_checks=%d/12 layered_window_error=%d\n",total,ui.debug);
 PROCESS_MEMORY_COUNTERS_EX mem{};mem.cb=sizeof mem;
 GetProcessMemoryInfo(GetCurrentProcess(),(PROCESS_MEMORY_COUNTERS*)&mem,sizeof mem);
 fprintf(f,"test_private_KiB=%llu\n",(unsigned long long)mem.PrivateUsage/1024);
 bool controls=exerciseControls(f);fprintf(f,"control_hit_testing=%d\n",controls);
 if(!media||!lyrics||!ole||!sources||!settled||!type||!calls||!routes||!installs||!mounted||total!=12||ui.debug||!controls)++result;
 fprintf(f,"result=%d\n",result);
 fclose(f);exitCove();
}
static void cleanup(){
 stopClock();unwatchOverlay();
 if(mounted)unmountShelf(window);
 if(!testing)removeTray();
 if(eventsStarted)stopEvents();
 stopCalls();if(mediaStarted)stopMedia();stopLyrics();
 MSG msg;
 while(PeekMessageW(&msg,window,MEDIA_CHANGE,LYRIC_CHANGE,PM_REMOVE)){
  if(msg.message==MEDIA_CHANGE)delete (Music*)msg.lParam;
  if(msg.message==LYRIC_CHANGE)delete (Lyrics*)msg.lParam;
 }
 while(PeekMessageW(&msg,window,CALL_CHANGE,CALL_CHANGE,PM_REMOVE))delete (CallState*)msg.lParam;
 PostQuitMessage(result);
}
static LRESULT CALLBACK proc(HWND hwnd,UINT message,WPARAM wp,LPARAM lp){
 if(!window)return DefWindowProcW(hwnd,message,wp,lp);
 if(message==openExisting&&openExisting){ui.hidden=false;syncFlyout();if(wp==1)openSheet(Sheet::Remove);else if(!ui.asking())greet(true);refreshOverlay(true);return 0;}
 if(trayMessage(message,lp))return 0;
 if(inputMessage(message,wp,lp))return 0;
 if(eventsStarted&&eventMessage(message,wp,lp))return message==WM_POWERBROADCAST||message==WM_DEVICECHANGE?TRUE:0;
 switch(message){
 case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
 case WM_SETCURSOR:
  if(LOWORD(lp)==HTCLIENT){SetCursor(LoadCursorW(nullptr,ui.hot.action==Action::Empty?IDC_ARROW:IDC_HAND));return TRUE;}break;
 case WM_TIMER:
  if(wp==HIDE)dismissEvent();
  if(wp==HEARTBEAT&&!frameTimer)renderWave();
  if(wp==CUE_CLOCK)applyLine();
  if(wp==CHECK_SCREEN)refreshOverlay(false);
  if(wp==TOP_REFRESH){KillTimer(window,TOP_REFRESH);refreshOverlay(true);}
  if(wp==CALL_DEMO)demoCall(false);
  if(wp==WELCOME){
   KillTimer(window,WELCOME);
   if(ui.onlyRemoving)openSheet(Sheet::Remove);
   else if(ui.fresh){ui.fresh=false;if(!announced)show({0xe73e,L"Cove",L"Installed",green});}
   else greet();
  }
  if(wp==HANDOFF){KillTimer(window,HANDOFF);if(ui.onlyRemoving||launchInstalled(ui.installSeen))exitCove();else show({0xe946,L"Cove",L"Not started",orange});}
  if(wp==INSTALL_END)installEnds();
  if(wp==SPLIT_END){KillTimer(window,SPLIT_END);ui.split=false;applyLine(true);plan();}
  if(wp==TEST&&testing){KillTimer(window,TEST);check();}
  return 0;
 case FRAME:animate();frameDone();return 0;
 case FOREGROUND:refreshOverlay(true);SetTimer(window,TOP_REFRESH,120,nullptr);return 0;
 case WM_DPICHANGED:case WM_SETTINGCHANGE:checkMotion();checkGlass();SetTimer(window,TOP_REFRESH,90,nullptr);return 0;
 case MEDIA_CHANGE:{
  std::unique_ptr<Music> music((Music*)lp);if(music)loadTrack(std::move(*music));return 0;
 }
 case CALL_CHANGE:{
  std::unique_ptr<CallState> state((CallState*)lp);
  // A real call replaces the make-believe one.
  if(state&&ui.calls&&(!ui.callDemo||state->app!=CallApp::None)){if(ui.callDemo){ui.callDemo=false;KillTimer(window,CALL_DEMO);}setCall(*state);}
  return 0;
 }
 case INSTALLED:installDone(wp);return 0;
 case CALL_STAYS:showCallWindow();show({0xe778,callName(ui.call.app),L"Leave it there",orange});return 0;
 case LYRIC_CHANGE:{
  std::unique_ptr<Lyrics> lyric((Lyrics*)lp);
  if(lyric&&ui.online&&!ui.fromFile&&lyric->key==ui.song.key()&&lyric->replaces(ui.lines)){
   ui.lines=std::move(lyric->lines);ui.notice=std::move(lyric->notice);ui.otherVersion=lyric->otherVersion;
   ui.line=-1;applyLine(true);plan();redraw();
  }return 0;
 }
 case MEDIA_FAILURE:ui.seekUntil=0;show({0xe946,L"Player",L"Not supported",orange});return 0;
 case WM_CLOSE:exitCove();return 0;
 case WM_DESTROY:cleanup();return 0;
 }
 return DefWindowProcW(hwnd,message,wp,lp);
}
static wstring programOf(HWND h){
 DWORD pid=0,size=32768;wstring path(size,0);GetWindowThreadProcessId(h,&pid);
 auto process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);bool ok=process&&QueryFullProcessImageNameW(process,0,path.data(),&size);
 if(process)CloseHandle(process);
 path.resize(ok?size:0);return path;
}
// Without any window, for scripts and for Windows' own silent uninstall. An open Cove is asked to close first.
static int silently(bool install){
 auto site=usualSite();auto running=FindWindowW(L"CoveNative",nullptr);
 if(running&&(install||!_wcsicmp(programOf(running).c_str(),(site.folder/L"Cove.exe").c_str()))){
  PostMessageW(running,WM_CLOSE,0,0);for(int i=0;i<80&&IsWindow(running);i++)Sleep(100);Sleep(300);
 }
 if(FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)))return 2;
 bool ok=install?installCove(site)&&launchInstalled(false):uninstallCove(site,false);
 CoUninitialize();return ok?0:9;
}
int WINAPI wWinMain(HINSTANCE app,HINSTANCE,PWSTR args,int){
 auto mode=trim(args);
 liveTest=mode==L"--integration";testing=mode==L"--check"||liveTest;silentDemo=mode==L"--demo";bool atSignIn=mode==L"--startup";
 if(mode==L"--quit"||mode==L"--status"){
  HWND other=FindWindowW(L"CoveNative",nullptr);
  if(!other)return 6;
  if(mode==L"--quit"){PostMessageW(other,WM_CLOSE,0,0);return 0;}
  RECT bounds{};GetWindowRect(other,&bounds);
  auto style=GetWindowLongPtrW(other,GWL_EXSTYLE);
  FILE* out=_wfopen(L"cove-status.txt",L"w");
  if(!out)return 8;
  fprintf(out,"visible=%d topmost=%d nonactivating=%d first_at_center=%d rectangle=%ld,%ld,%ld,%ld\n",
    !!IsWindowVisible(other),!!(style&WS_EX_TOPMOST),!!(style&WS_EX_NOACTIVATE),
    WindowFromPoint({(bounds.left+bounds.right)/2,(bounds.top+bounds.bottom)/2})==other,
    bounds.left,bounds.top,bounds.right,bounds.bottom);
  fclose(out);return 0;
 }
 if(mode==L"--install")return silently(true);
 if(mode==L"--uninstall --quiet")return silently(false);
 bool removing=mode==L"--uninstall";announced=mode==L"--continued";ui.fresh=announced||mode==L"--installed";
 SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
 openExisting=RegisterWindowMessageW(L"Cove.Activate.1");
 HANDLE instance=nullptr;bool waiting=ui.fresh;
 for(int i=0;;i++){
  instance=CreateMutexW(nullptr,FALSE,testing?L"Local\\Cove.Native.Check":L"Local\\Cove.Native.App");
  if(!instance)return 1;
  if(GetLastError()!=ERROR_ALREADY_EXISTS)break;
  CloseHandle(instance);if(testing)return 0;
  auto other=FindWindowW(L"CoveNative",nullptr);
  // A newer build replaces the one that is running. The installed copy waits for the installer to close.
  if(!i&&!waiting&&!removing&&other&&newerBuild(ownPath(),programOf(other))){waiting=true;PostMessageW(other,WM_CLOSE,0,0);}
  if(!waiting||i>=100){if(!atSignIn&&other)PostMessageW(other,openExisting,removing,0);return 0;}
  Sleep(100);
 }
 if(FAILED(OleInitialize(nullptr)))return 2;
 auto ro=RoInitialize(RO_INIT_SINGLETHREADED);
 if(!testing&&!silentDemo){
  preferences();ui.onlyRemoving=removing;ui.starts=startsWithWindows();
  if(removing||ui.fresh)ui.needsSetup=false;
  else if(!runningInstalled()&&newerThanInstalled())ui.needsSetup=true; // Offers the update.
 }
 checkMotion();
 WNDCLASSW wc{};wc.hInstance=app;wc.lpszClassName=testing?L"CoveCheck":L"CoveNative";wc.lpfnWndProc=proc;
 wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hIcon=LoadIconW(app,MAKEINTRESOURCEW(101));
 if(!RegisterClassW(&wc))return 3;
 window=CreateWindowExW(WS_EX_LAYERED|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TOPMOST,wc.lpszClassName,L"Cove",WS_POPUP,0,0,1,1,nullptr,nullptr,app,nullptr);
 if(!window||!startGraphics())return 4;
 watchOverlay();mounted=mountShelf(window);
 if(!testing&&!silentDemo)loadShelf();
 if(!testing)addTray();
 if(!silentDemo){
  startEvents();eventsStarted=true;
  startMedia(window,ui.preferSpotify);mediaStarted=true;
  if(ui.calls)startCalls();
 }else{setExampleTrack();ui.pinned=true;}
 applyLine(true);plan(true);refreshOverlay(true);
 if(testing)SetTimer(window,TEST,1950,nullptr);
 else if(!silentDemo){
  // Right after signing in, give the desktop a moment to appear first.
  refreshStartup();SetTimer(window,WELCOME,atSignIn?1800:450,nullptr);
 }
 MSG msg{};
 while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
 stopGraphics();if(SUCCEEDED(ro))RoUninitialize();OleUninitialize();CloseHandle(instance);
 return result;
}
