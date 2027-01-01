#include "app.hpp"
fs::path dataPath;
static fs::path settings;
static NOTIFYICONDATAW tray{};
static UINT restarted=0;
extern int monitorCount();
void preferences(){
 PWSTR path=nullptr;
 if(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&path))){
  dataPath=fs::path(path)/L"Cove";CoTaskMemFree(path);
  std::error_code ec;fs::create_directories(dataPath,ec);
  if(ec){dataPath.clear();return;}
  settings=dataPath/L"Cove.ini";
 }
 if(settings.empty())return;
 auto read=[](const wchar_t* name,int fallback){return int(GetPrivateProfileIntW(L"Cove",name,fallback,settings.c_str()));};
 ui.online=read(L"OnlineLyrics",0);ui.pinned=read(L"LyricsMode",0);ui.preferSpotify=read(L"Spotify",1);
 ui.offset=std::clamp(read(L"LyricOffset",0),-5000,5000);ui.manualReduce=read(L"ReducedMotion",0);
 ui.monitor=read(L"Monitor",0);ui.tempo=std::clamp(read(L"Tempo",0),0,2);
 ui.replaceFlyout=read(L"ReplaceFlyouts",1);ui.announce=read(L"SongPopup",1);ui.calls=read(L"Calls",1);ui.allowHover=read(L"Hover",1);ui.fullHide=read(L"Fullscreen",1);below=read(L"Below",0);ui.low=read(L"Bottom",0);
 ui.needsSetup=!read(L"Setup",0);
 quiet=read(L"Quiet",0);rememberShelf=read(L"KeepShelf",0);
}
void persist(){
 if(testing||settings.empty())return;
 auto set=[](const wchar_t* key,int value){WritePrivateProfileStringW(L"Cove",key,std::to_wstring(value).c_str(),settings.c_str());};
 set(L"OnlineLyrics",ui.online);set(L"LyricsMode",ui.pinned);set(L"Spotify",ui.preferSpotify);set(L"Monitor",ui.monitor);
 set(L"Tempo",ui.tempo);set(L"ReducedMotion",ui.manualReduce);set(L"Below",below);
 set(L"LyricOffset",ui.offset);set(L"Hover",ui.allowHover);set(L"Fullscreen",ui.fullHide);
 set(L"ReplaceFlyouts",ui.replaceFlyout);set(L"SongPopup",ui.announce);set(L"Calls",ui.calls);set(L"Quiet",quiet);set(L"KeepShelf",rememberShelf);set(L"Bottom",ui.low);set(L"Setup",!ui.needsSetup);
}
void checkMotion(){
 BOOL client=TRUE;SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&client,0);
 ui.reduce=ui.manualReduce||!client;
}
void addTray(){
 restarted=RegisterWindowMessageW(L"TaskbarCreated");
 tray.cbSize=sizeof tray;tray.hWnd=window;tray.uID=1;tray.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP;tray.uCallbackMessage=TRAY;
 tray.hIcon=(HICON)LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(101),IMAGE_ICON,32,32,0);
 if(!tray.hIcon)tray.hIcon=CopyIcon(LoadIconW(nullptr,IDI_APPLICATION));
 wcscpy_s(tray.szTip,L"Cove  ·  Music & Shelf");
 Shell_NotifyIconW(NIM_ADD,&tray);
}
void removeTray(){Shell_NotifyIconW(NIM_DELETE,&tray);if(tray.hIcon)DestroyIcon(tray.hIcon);tray={};}
static void add(HMENU menu,int id,const wstring& name,bool checked=false,bool disabled=false){
 AppendMenuW(menu,MF_STRING|(checked?MF_CHECKED:0)|(disabled?MF_GRAYED:0),id,name.c_str());
}
static void rule(HMENU m){AppendMenuW(m,MF_SEPARATOR,0,nullptr);}
static HMENU sub(HMENU menu,const wchar_t* label){
 HMENU child=CreatePopupMenu();AppendMenuW(menu,MF_POPUP,UINT_PTR(child),label);return child;
}
static int track(HMENU menu){
 POINT pt{};GetCursorPos(&pt);
 ui.menu=true;KillTimer(window,LEAVE_CLOSE);KillTimer(window,HOVER_OPEN);
 ui.hoverOpen=false;ui.peek=false;
 SetForegroundWindow(window);
 int id=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON|TPM_NONOTIFY,pt.x,pt.y,0,window,nullptr);
 DestroyMenu(menu);PostMessageW(window,WM_NULL,0,0);ui.menu=false;
 return id;
}
void openShelfItemMenu(int index){
 HMENU m=CreatePopupMenu();add(m,1,L"Show in Explorer");add(m,2,L"Copy file");rule(m);add(m,3,L"Remove from Shelf");
 switch(track(m)){case 1:shelfReveal(index);break;case 2:shelfCopy(index);break;case 3:shelfRemove(index);break;}
}
void openMenu(){
 auto m=CreatePopupMenu();
 add(m,1,L"Music");add(m,2,L"Shelf   ("+std::to_wstring(shelf.size())+L")");
 add(m,32,L"Settings");
 add(m,3,L"Lyrics Mode",ui.pinned);
 auto lyrics=sub(m,L"Lyrics");
 add(lyrics,4,L"Choose .lrc for this song…");
 add(lyrics,5,L"Look up synced lyrics on LRCLIB",ui.online);
 add(lyrics,6,L"Reload lyrics",false,!ui.song.available);
 add(lyrics,29,L"Forget the .lrc for this song",false,!ui.song.available||!ui.fromFile);
 rule(lyrics);
 add(lyrics,0,L"Timing   "+wstring(ui.offset>0?L"+":L"")+std::to_wstring(ui.offset)+L" ms",false,true);
 add(lyrics,7,L"Show 250 ms earlier");add(lyrics,8,L"Show 250 ms later");add(lyrics,9,L"Reset timing");
 rule(m);
 auto music=sub(m,L"Playback");
 add(music,10,ui.song.playing?L"Pause":L"Play",false,!ui.song.available);
 add(music,11,L"Previous track",false,!ui.song.available);add(music,12,L"Next track",false,!ui.song.available);
 rule(music);add(music,13,L"Prefer Spotify",ui.preferSpotify);add(music,28,L"Show song changes",ui.announce);
 auto files=sub(m,L"Shelf options");
 add(files,14,L"Add files…");add(files,15,L"Remember file paths after exit",rememberShelf);
 add(files,16,L"Clear Shelf",false,shelf.empty());
 auto flags=sub(m,L"Appearance");
 add(flags,17,L"Open on hover",ui.allowHover);
 add(flags,18,L"Events only in fullscreen",ui.fullHide);
 add(flags,33,L"At the bottom of the screen",ui.low);
 add(flags,19,L"Keep off the taskbar",below);
 add(flags,20,L"Reduce motion",ui.manualReduce);
 rule(flags);add(flags,21,L"0.5×   ·   Default",ui.tempo==0);
 add(flags,22,L"0.75×",ui.tempo==1);add(flags,23,L"1×",ui.tempo==2);
 if(monitorCount()>1){
  auto screens=sub(m,L"Display");
  for(int i=0;i<monitorCount();i++)add(screens,200+i,i?L"Display "+std::to_wstring(i+1):L"Primary display",ui.monitor==i);
 }
 auto events=sub(m,L"System events");
 add(events,24,L"Pause alerts",quiet);add(events,27,L"Replace Windows volume and brightness pop-ups",ui.replaceFlyout);add(events,31,L"Show Zoom and Google Meet calls",ui.calls);rule(events);
 auto tools=sub(events,L"Try a control");
 int i=101;
 for(auto name:{L"Caps Lock",L"Num Lock",L"Language",L"Volume",L"Mute",L"Microphone",L"Audio output",L"Brightness",L"Charger",L"Low battery"})add(tools,i++,name);
 add(tools,111,L"Focus");
 tools=sub(events,L"Try a connection");i=131;
 for(auto name:{L"Internet",L"Wi-Fi",L"Ethernet",L"Metered network",L"Windows VPN",L"Bluetooth"})add(tools,i++,name);
 tools=sub(events,L"Try a device event");
 for(auto name:{L"Energy saver",L"Full battery",L"Resume",L"Storage",L"Displays",L"Unlock",L"Startup greeting",L"Call"})add(tools,i++,name);
 rule(m);add(m,30,L"Start with Windows",startsWithWindows());add(m,25,ui.hidden?L"Show Cove":L"Hide Cove");
 add(m,26,L"Exit Cove");
 int cmd=track(m);
 if(cmd==26){exitCove();return;}
 if(!cmd){plan();return;}
 if(cmd>=101&&cmd<200){eventExample(cmd-100);return;}
 if(cmd>=200)ui.monitor=cmd-200;
 switch(cmd){
  case 1:case 2:ui.hidden=false;expand(cmd==2,false,true);break;
  case 32:ui.hidden=false;openSheet(Sheet::Settings);break;
  case 33:choose(OptLow,!ui.low);break;
  case 31:choose(OptCalls,!ui.calls);break;
  case 3:ui.hidden=false;pinLyrics();break;
  case 4:openPicker(true);break;
  case 5:{
   bool turnOn=!ui.online;
   if(turnOn&&MessageBoxW(window,L"Cove will send the track title and artist to lrclib.net over HTTPS to find timed lyrics. No audio or files are uploaded.\n\nEnable automatic lookups?",L"Online lyrics",MB_YESNO|MB_DEFBUTTON2|MB_ICONINFORMATION|MB_TOPMOST)!=IDYES)break;
   ui.online=turnOn;if(!ui.fromFile)loadLyrics();break;
  }
  case 6:loadLyrics();break;
  case 7:case 8:case 9:ui.offset=cmd==9?0:std::clamp(ui.offset+(cmd==7?250:-250),-5000,5000);applyLine(true);break;
  case 10:pressMedia(Control::Toggle);break;
  case 11:pressMedia(Control::Previous);break;
  case 12:pressMedia(Control::Next);break;
  case 13:choose(OptSpotify,!ui.preferSpotify);break;
  case 14:openPicker(false);break;
  case 15:choose(OptShelf,!rememberShelf);break;
  case 16:shelf.clear();resetImages();shelfFirst=0;shelfPersist();shelfChanged(false);break;
  case 17:choose(OptHover,!ui.allowHover);break;
  case 18:choose(OptFull,!ui.fullHide);break;
  case 19:choose(OptClear,!below);break;
  case 20:choose(OptReduce,!ui.manualReduce);break;
  case 21:case 22:case 23:choose(OptSpeed,cmd-21);break;
  case 24:choose(OptAlerts,quiet);break;
  case 25:ui.hidden=!ui.hidden;if(ui.hidden)collapse();break;
  case 27:choose(OptFlyout,!ui.replaceFlyout);break;
  case 28:choose(OptSongs,!ui.announce);break;
  case 29:forgetLRC(ui.song);loadLyrics();break;
  case 30:choose(OptStart,!startsWithWindows());break;
 }
 persist();refreshOverlay(true);syncFlyout();plan();
}
bool trayMessage(UINT msg,LPARAM lp){
 if(msg==restarted&&restarted){removeTray();addTray();refreshOverlay(true);restartFlyout();return true;}
 if(msg!=TRAY)return false;
 if(lp==WM_RBUTTONUP)openMenu();
 if(lp==WM_LBUTTONUP){ui.hidden=false;if(ui.asking())redraw();else if(ui.expanded)collapse();else expand(false);syncFlyout();refreshOverlay(true);}
 return true;
}
