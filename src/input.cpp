#include "paint.hpp"
static POINT start{};
static bool inWindow=false,pickerOpen=false,wasHover=false;
static void cursor(LPARAM lp){
 ui.mouseX=GET_X_LPARAM(lp)/ui.scale-pad;ui.mouseY=GET_Y_LPARAM(lp)/ui.scale-pad-ui.above;
 ui.hot=hitTest(ui.mouseX,ui.mouseY);
}
static void resetHover(){
 ui.hoverOpen=ui.peek=false;KillTimer(window,LEAVE_CLOSE);KillTimer(window,HOVER_OPEN);
}
void openPicker(bool lyrics){
 if(pickerOpen)return;
 resetHover();pickerOpen=ui.menu=true;browseFiles(window,lyrics);ui.menu=pickerOpen=false;
 refreshOverlay(true);plan();
}
static void dragValue(const Hit& area,bool released){
 if(area.w<=12)return;
 // The hit area is 6 units wider than the bar at both ends.
 double at=(ui.mouseX-area.x-6)/(area.w-12),fraction=std::clamp(at,0.,1.);
 stretch(released?0:(at-fraction)*(area.w-12));
 if(area.action==Action::Seek&&released)seekTo(fraction*ui.song.duration);
 if(area.action==Action::Sound){
  // Applied once per frame, however fast the mouse reports.
  ui.wantVolume=float(fraction*100);
  if(released||!frameTimer){setVolume(ui.wantVolume);ui.wantVolume=-1;}
 }
}
// Touchpads and smooth wheels send many small deltas. Only a full notch counts as one step.
static int wheelSteps(int delta){
 static int sum=0;static double last=0;
 double now=nowMs();
 if(now-last>400||(sum>0)!=(delta>0))sum=0;
 last=now;sum+=delta;int steps=sum/WHEEL_DELTA;sum-=steps*WHEEL_DELTA;return steps;
}
static void page(int d){
 int first=int(shelfFirst)+d;
 shelfFirst=size_t(std::clamp(first,0,std::max(0,int(shelf.size())-4)));redraw();
}
static void click(Hit target){
 switch(target.action){
 case Action::Live:case Action::Words:expand(false);break;
 // A panel that opened by hovering stays open after the first click. The next one closes it.
 case Action::Empty:case Action::Close:if(!wasHover&&!ui.page())collapse();break;
 case Action::ShowShelf:expand(true);break;
 case Action::Switch:{
  // 0: Music, 1: Shelf, 2: Call, 3: Settings
  if(target.index==3){if(ui.sheet!=Sheet::Settings)openSheet(Sheet::Settings);break;}
  bool files=target.index==1,call=target.index==2;
  if(!ui.expanded||ui.page()||files!=ui.files||call!=ui.callPane())expand(files,false,target.index==0);else ui.hoverOpen=false;
  break;
 }
 case Action::CallMute:if(!ui.callDemo)muteCall(!ui.call.muted);else ui.call.muted=!ui.call.muted;redraw();break;
 case Action::CallSound:if(!ui.callDemo)silence(!wasMuted[0]);redraw();break;
 case Action::CallShow:showCallWindow();collapse();break;
 case Action::CallLeave:if(ui.callDemo)demoCall(false);else leaveCall();collapse();break;
 case Action::Note:if(ui.song.available)pressMedia(Control::Toggle);else expand(false);break;
 case Action::Pin:if(target.index==1)toggleLyrics();else pinLyrics();break;
 case Action::Back:pressMedia(Control::Previous);break;
 case Action::Next:pressMedia(Control::Next);break;
 case Action::Play:pressMedia(Control::Toggle);break;
 case Action::Audio:KillTimer(window,HIDE);ui.mix=ui.mixKept=!ui.mix;ui.routes=false;plan();break;
 // Two connected devices swap with one click. Anything else opens the list.
 case Action::Output:
  KillTimer(window,HIDE);ui.mixKept=true;
  if(!ui.routes&&outputs.size()==2&&outputs[0].online&&outputs[1].online)chooseOutput(outputs[0].current?1:0);
  else{ui.routes=!ui.routes;failedOutput.clear();plan();}
  break;
 case Action::Device:
  // A device that has to connect first keeps the list open, so its progress is visible.
  KillTimer(window,HIDE);ui.mixKept=true;
  if(size_t(target.index)<outputs.size()&&outputs[target.index].online)ui.routes=false;
  chooseOutput(target.index);plan();break;
 case Action::Quiet:silence(!wasMuted[0]);break;
 case Action::Loud:setVolume(100);break;
 case Action::Line:if(size_t(target.index)<ui.lines.size())seekTo(ui.lines[target.index].at-ui.offset*.001);break;
 case Action::Import:openPicker(true);break;
 case Action::Add:openPicker(false);break;
 case Action::File:shelfReveal(target.index);break;
 case Action::Remove:shelfRemove(target.index);break;
 case Action::PageLeft:page(-4);break;
 case Action::PageRight:page(4);break;
 case Action::Settings:openMenu();break;
 case Action::Option:pressOption(target.index);break;
 case Action::Section:if(ui.section!=target.index){ui.section=target.index;ui.motion[Turn].x=ui.motion[Turn].v=0;plan();}break;
 case Action::Finish:if(target.index==2)openSheet(Sheet::Setup);else finishSetup(target.index==0);break;
 case Action::Removal:if(target.index==2)openSheet(Sheet::Remove);else finishRemoval(target.index==0);break;
 default:break;
 }
}
bool inputMessage(UINT msg,WPARAM wp,LPARAM lp){
 switch(msg){
 case WM_MOUSEACTIVATE:return false;
 case WM_MOUSEMOVE:{
  Hit old=ui.hot;cursor(lp);
  if(!inWindow){
   inWindow=true;TRACKMOUSEEVENT e{sizeof e,TME_LEAVE,window,0};TrackMouseEvent(&e);
   KillTimer(window,LEAVE_CLOSE);
   if(!ui.expanded&&!ui.changing()&&!ui.reading()&&!ui.split&&ui.allowHover&&!ui.menu&&!dragOver){
    ui.peek=true;plan();SetTimer(window,HOVER_OPEN,UINT(std::max(175.,295./ui.speed())),nullptr);
   }
  }
  if(ui.down.action==Action::File){
   if(std::abs(GET_X_LPARAM(lp)-start.x)>=5||std::abs(GET_Y_LPARAM(lp)-start.y)>=5){
    auto index=ui.down.index;ui.down={};ReleaseCapture();shelfDrag(index);redraw();
   }
  }else if(ui.down.action==Action::Sound||ui.down.action==Action::Seek){dragValue(ui.down,false);armFrame();}
  else if(ui.hot.action!=old.action||ui.hot.index!=old.index){grab(ui.hot.action);redraw();}
  return true;
 }
 case WM_MOUSELEAVE:
  inWindow=false;ui.mouseX=ui.mouseY=-1;ui.hot={};grab(Action::None);KillTimer(window,HOVER_OPEN);
  if(ui.peek){ui.peek=false;plan();}
  if(ui.hoverOpen&&!ui.menu)SetTimer(window,LEAVE_CLOSE,340,nullptr);
  redraw();return true;
 case WM_LBUTTONDOWN:
  if(fullscreen||ui.menu)return true;
  cursor(lp);wasHover=ui.hoverOpen;resetHover();
  if(ui.changing()){bool song=current.style==Song;dismissEvent(true);if(song)expand(false,false,true);else plan();return true;}
  ui.down=ui.hot;start={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
  if(ui.down.action!=Action::None)SetCapture(window);
  if(ui.down.action==Action::Sound||ui.down.action==Action::Seek){grab(ui.down.action);dragValue(ui.down,false);armFrame();}
  if(!ui.expanded){ui.pressed=true;plan();}
  return true;
 case WM_LBUTTONUP:{
  cursor(lp);auto down=ui.down;ui.down={};if(GetCapture()==window)ReleaseCapture();
  if(ui.pressed)pulse();
  if(down.action==Action::Sound||down.action==Action::Seek){dragValue(down,true);grab(ui.hot.action);}
  else if(ui.hot.action==down.action&&ui.hot.index==down.index)click(down);
  return true;
 }
 case WM_CAPTURECHANGED:
  ui.down={};ui.wantVolume=-1;stretch(0);if(ui.pressed)pulse();return true;
 case WM_MBUTTONUP:
  if(!fullscreen&&!ui.asking())expand(!ui.files);return true;
 case WM_RBUTTONUP:
  cursor(lp);resetHover();
  if(ui.hot.action==Action::File)openShelfItemMenu(ui.hot.index);
  else openMenu();return true;
 case WM_MOUSEWHEEL:{
  int delta=GET_WHEEL_DELTA_WPARAM(wp);
  if(!delta||nowMs()<ui.wheelMute||ui.page())return true;
  if(ui.audioOpen()){
   KillTimer(window,HIDE);setVolume(volume+delta*(4.f/WHEEL_DELTA));armFrame();return true;
  }
  int steps=wheelSteps(delta);if(!steps)return true;
  if(ui.files)page(-steps);
  else if(ui.expanded&&ui.lyrics&&!ui.lines.empty()){
   int idx=std::clamp(ui.line-steps,0,int(ui.lines.size())-1);seekTo(ui.lines[idx].at-ui.offset*.001);
  }else if(!fullscreen){expand(steps<0);ui.wheelMute=nowMs()+450;}return true;
 }
 case WM_MOUSEHWHEEL:
  if(!fullscreen&&!ui.page()&&nowMs()>=ui.wheelMute)if(int steps=wheelSteps(GET_WHEEL_DELTA_WPARAM(wp))){expand(steps>0);ui.wheelMute=nowMs()+450;}
  return true;
 case WM_TIMER:
  if(wp==HOVER_OPEN){
   KillTimer(window,HOVER_OPEN);
   if(inWindow&&ui.peek&&!ui.changing()&&!fullscreen&&!ui.menu&&!ui.expanded)expand(false,true);
   return true;
  }
  if(wp==LEAVE_CLOSE){
   KillTimer(window,LEAVE_CLOSE);if(!inWindow&&ui.hoverOpen&&!ui.menu&&!dragOver)collapse();
   return true;
  }
  if(wp==OUTSIDE&&ui.expanded&&!ui.menu&&!dragOver&&GetCapture()!=window){
   // Non-activating windows do not receive the foreground application's clicks.
   // Check mouse button state only while the panel is open.
   if((GetAsyncKeyState(VK_LBUTTON)&0x8000)||(GetAsyncKeyState(VK_ESCAPE)&0x8000)){
    POINT p;GetCursorPos(&p);
    if(GetAsyncKeyState(VK_ESCAPE)&0x8000){if(ui.sheet==Sheet::Remove)finishRemoval(false);else collapse();}
    else if(!PtInRect(&pixelBounds,p)&&!ui.asking())collapse();
   }
  }
  break;
 }
 return false;
}
