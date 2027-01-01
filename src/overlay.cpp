#include "app.hpp"
#include <dwmapi.h>
#include <shellscalingapi.h>

bool fullscreen=false,below=false,locked=false,quiet=false,testing=false,rememberShelf=false;
HWND window=nullptr;
static HWINEVENTHOOK foregroundHook;
static HMONITOR screen;
static HWND foreground=nullptr;
static HWND testForeground=nullptr;
static RECT display{},bar{};
static int topTaskbar=0,bottomTaskbar=0;
// Distance from the edge of the screen: centered in a taskbar if there is one, else a small margin.
// With "clear" the island stays off the taskbar.
static float insetFor(int taskbar,float scale,float zoom,bool clear){
 if(clear)return std::max(64.f*scale,taskbar+8.f*scale);
 return taskbar>=36*scale?std::max(2.f,(taskbar-38*zoom)/2.f):8*zoom;
}
static bool isClass(HWND hwnd,const wchar_t* name){
 wchar_t value[128]{};GetClassNameW(hwnd,value,128);return !wcscmp(name,value);
}
static bool background(HWND h){
 return h==GetDesktopWindow()||h==GetShellWindow()||isClass(h,L"WorkerW")||isClass(h,L"Progman")||
        isClass(h,L"Shell_TrayWnd")||isClass(h,L"Shell_SecondaryTrayWnd");
}
static bool fits(RECT r,RECT m){
 return r.left<=m.left+1&&r.right>=m.right-1&&r.top<=m.top+1&&r.bottom>=m.bottom-1;
}
static bool covers(HWND hwnd,HMONITOR mon){
 if(!hwnd||hwnd==window||background(hwnd)||IsIconic(hwnd)||!IsWindowVisible(hwnd))return false;
 MONITORINFO mi{sizeof mi};if(!GetMonitorInfoW(mon,&mi))return false;
 DWORD cloaked=0;DwmGetWindowAttribute(hwnd,DWMWA_CLOAKED,&cloaked,sizeof cloaked);if(cloaked)return false;
 // The client area excludes borders and title bars. Maximized desktop windows with
 // a reserved taskbar still leave a strip of the monitor available.
 RECT r{};if(!GetClientRect(hwnd,&r))return false;
 MapWindowPoints(hwnd,nullptr,(POINT*)&r,2);
 if(!fits(r,mi.rcMonitor))return false;
 return true;
}
static BOOL CALLBACK collect(HMONITOR m,HDC,LPRECT,LPARAM list){
 ((std::vector<HMONITOR>*)list)->push_back(m);return TRUE;
}
static std::vector<HMONITOR> screens(){
 std::vector<HMONITOR> result;
 EnumDisplayMonitors(nullptr,nullptr,collect,LPARAM(&result));
 auto primary=MonitorFromPoint({0,0},MONITOR_DEFAULTTOPRIMARY);
 auto item=std::find(result.begin(),result.end(),primary);
 if(item!=result.end())std::iter_swap(item,result.begin());return result;
}
int monitorCount(){return int(screens().size());}
static void layout(){
 auto all=screens();
 if(ui.monitor<0||size_t(ui.monitor)>=all.size())ui.monitor=0;
 screen=all.empty()?MonitorFromWindow(window,MONITOR_DEFAULTTOPRIMARY):all[ui.monitor];
 MONITORINFO info{sizeof info};GetMonitorInfoW(screen,&info);display=info.rcMonitor;
 UINT dpi=96,dy=96;GetDpiForMonitor(screen,MDT_EFFECTIVE_DPI,&dpi,&dy);
 float scale=dpi/96.f;
 ui.scale=std::min({scale,float(display.right-display.left-24)/800,float(display.bottom-display.top-20)/410});
 ui.scale=std::max(.65f,ui.scale);
 ui.x=(display.left+display.right)*.5f;
 topTaskbar=info.rcWork.top-display.top;
 HWND task=FindWindowW(L"Shell_TrayWnd",nullptr);
 if(task&&GetWindowRect(task,&bar)&&bar.left<=ui.x&&bar.right>=ui.x&&abs(bar.top-display.top)<5&&bar.bottom-bar.top<180*scale)
  topTaskbar=bar.bottom-bar.top;
 if(topTaskbar>160*scale)topTaskbar=0;
 bottomTaskbar=display.bottom-info.rcWork.bottom;
 if(task&&bar.left<=ui.x&&bar.right>=ui.x&&abs(bar.bottom-display.bottom)<5&&bar.bottom-bar.top<180*scale)bottomTaskbar=bar.bottom-bar.top;
 if(bottomTaskbar>160*scale)bottomTaskbar=0;
 ui.y=display.top+insetFor(topTaskbar,scale,ui.scale,below);
 ui.floor=roundf(display.bottom-insetFor(bottomTaskbar,scale,ui.scale,below));
 ui.right=float(display.right);ui.bottom=float(display.bottom);
}
static void CALLBACK foregroundChanged(HWINEVENTHOOK,DWORD,HWND hwnd,LONG,LONG,DWORD,DWORD){
 if(hwnd&&hwnd!=window)PostMessageW(window,FOREGROUND,0,0);
}
void watchOverlay(){
 layout();if(testing)return;
 foregroundHook=SetWinEventHook(EVENT_SYSTEM_FOREGROUND,EVENT_SYSTEM_FOREGROUND,nullptr,foregroundChanged,0,0,WINEVENT_OUTOFCONTEXT|WINEVENT_SKIPOWNPROCESS);
 // An app can enter F11 without changing the foreground window.
 SetTimer(window,CHECK_SCREEN,550,nullptr);
}
void unwatchOverlay(){if(foregroundHook)UnhookWinEvent(foregroundHook);}
void refreshOverlay(bool force){
 if(!window||ui.drawing)return;
 if(!screen||force)layout();
 auto front=testForeground?testForeground:GetForegroundWindow();bool moved=front!=foreground;
 if(!ui.menu&&front!=window)foreground=front;
 bool full=(!testing||testForeground)&&ui.fullHide&&covers(foreground,screen);
 if(full!=fullscreen){
  fullscreen=full;force=true;
  if(full){
   KillTimer(window,HOVER_OPEN);KillTimer(window,LEAVE_CLOSE);
   if(!ui.asking())ui.sheet=Sheet::None;
   ui.expanded=ui.hoverOpen=ui.files=ui.split=ui.peek=ui.mix=ui.routes=false;
  }else if(ui.sheet!=Sheet::None)ui.expanded=true; // A question that was still open comes back.
  plan(true);
 }
 if(testing&&!testForeground)return;
 if(ui.hidden||locked||(fullscreen&&!ui.alert)){
  if(IsWindowVisible(window))ShowWindow(window,SW_HIDE);
  hideHalo();configureClock();return;
 }
 if(force||!IsWindowVisible(window))render();
 bool covered=!ui.menu&&WindowFromPoint(ui.middle())!=window;
 // Its own menu and file picker are topmost too. Do not climb over them while one is open.
 if(ui.menu&&IsWindowVisible(window))return;
 if(force||moved||covered||!IsWindowVisible(window)||(GetWindowLongPtrW(window,GWL_EXSTYLE)&WS_EX_TOPMOST)==0){
  SetWindowPos(window,HWND_TOPMOST,0,0,0,0,SWP_NOSIZE|SWP_NOMOVE|SWP_NOACTIVATE|SWP_SHOWWINDOW);
  raiseHalo();
 }
}
void overlayReport(FILE* f){
 fprintf(f,"monitor=%ldx%ld top_taskbar_px=%d top_inset=%.1f dpi_scale=%.2f topmost=%d\n",
  display.right-display.left,display.bottom-display.top,topTaskbar,ui.y-display.top,ui.scale,
  !!(GetWindowLongPtrW(window,GWL_EXSTYLE)&WS_EX_TOPMOST));
 RECT full=display,desktop=display,almost=display;
 desktop.top+=48;almost.bottom-=32;
 // A 48 pixel taskbar at 100% and at 150%, none, and staying clear of one.
 bool places=insetFor(48,1,1,false)==5&&insetFor(72,1.5f,1.5f,false)==7.5f&&insetFor(0,1,1,false)==8&&insetFor(48,1,1,true)==64&&insetFor(120,2,2,true)==136;
 fprintf(f,"fullscreen_geometry=%d edge_distance=%d\n",fits(full,display)&&!fits(desktop,display)&&!fits(almost,display),places);
}
// Exercise real window visibility, hit testing and z-order without taking keyboard focus.
// The transparent fixture is passed directly to the same monitor classifier used for F11.
bool checkOverlay(FILE* f){
 if(!testing)return false;
 auto front=GetForegroundWindow();
 auto fixture=CreateWindowExW(WS_EX_LAYERED|WS_EX_NOACTIVATE|WS_EX_TRANSPARENT|WS_EX_TOOLWINDOW,
  L"STATIC",L"Cove layout fixture",WS_POPUP,0,0,1,1,nullptr,nullptr,GetModuleHandle(nullptr),nullptr);
 if(!fixture)return false;
 SetLayeredWindowAttributes(fixture,0,0,LWA_ALPHA);
 testForeground=fixture;
 auto place=[&](RECT r){
  SetWindowPos(fixture,HWND_BOTTOM,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_NOACTIVATE|SWP_SHOWWINDOW);
  refreshOverlay(true);
 };
 RECT desktop=display;desktop.top+=std::max(48,topTaskbar);
 place(desktop);
 bool above=IsWindowVisible(window)&&WindowFromPoint(ui.middle())==window;
 // The same at the bottom: on screen, in front, just inside the edge, and growing upward.
 RECT small_{},tall{};dock(true);plan(true);refreshOverlay(true);GetWindowRect(window,&small_);
 bool docked=IsWindowVisible(window)&&WindowFromPoint(ui.middle())==window&&small_.bottom<=display.bottom+8*ui.scale&&small_.top>display.bottom-120*ui.scale;
 expand(false);plan(true);GetWindowRect(window,&tall);docked=docked&&std::abs(tall.bottom-small_.bottom)<=1&&tall.top<small_.top-100*ui.scale;
 collapse();dock(false);plan(true);refreshOverlay(true);above=above&&docked&&WindowFromPoint(ui.middle())==window;
 fprintf(f,"bottom_dock=%d (%ld..%ld, open from %ld, screen ends at %ld)\n",docked,small_.top,small_.bottom,tall.top,display.bottom);
 place(display);bool hidden=fullscreen&&!IsWindowVisible(window);
 eventExample(1);bool alert=fullscreen&&IsWindowVisible(window)&&ui.alert;
 dismissEvent();bool restored=fullscreen&&!IsWindowVisible(window);
 place(desktop);bool normal=!fullscreen&&IsWindowVisible(window)&&GetForegroundWindow()==front;
 ShowWindow(window,SW_HIDE);testForeground=nullptr;DestroyWindow(fixture);
 fprintf(f,"live_topmost=%d fullscreen_hide=%d alert_visible=%d alert_auto_hide=%d restored_no_focus=%d\n",
         above,hidden,alert,restored,normal);
 return above&&hidden&&alert&&restored&&normal;
}
