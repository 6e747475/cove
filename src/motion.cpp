#include "app.hpp"
UI ui;
View current;
static wstring announced;
static double startedAt=nowMs();
static double greetBefore=0;
static bool openAfter=false;

// Geometry springs follow the opening and closing curves measured from Apple's launch footage:
// half way after about 130 ms, settled by 350 ms, almost no overshoot.
constexpr double openRate=12.75,closeRate=10.5,bounce=.82;

void redraw(){render();}
void configureClock(){
 KillTimer(window,HEARTBEAT);
 KillTimer(window,OUTSIDE);
 if(ui.expanded&&!testing&&!ui.hidden&&!locked&&!fullscreen)SetTimer(window,OUTSIDE,40,nullptr);
 if(testing||ui.hidden||locked||fullscreen||ui.changing())return;
 if(ui.inCall()&&(!ui.expanded||ui.callPane())){SetTimer(window,HEARTBEAT,ui.reduce?500:33,nullptr);return;}
 if(ui.files||ui.page()||!ui.song.playing)return;
 // The lyrics panel has no moving bars, only a clock and a seek bar.
 if(!ui.reduce&&!(ui.expanded&&ui.lyrics))SetTimer(window,HEARTBEAT,33,nullptr);
 else if(ui.expanded)SetTimer(window,HEARTBEAT,220,nullptr);
}
// Phone and timer left, voices right, and the middle stays free as everywhere else.
static double callWidth(){
 double left=32+measure(callClock(nowMs()*.001-ui.call.started*.001).size()>5?L"0:00:00":L"00:00",14.5f,false);
 return std::max(238.,2*ceil(left+camera/2));
}
static double alertHeight(){return current.style==Hello?helloTall:current.meter>=0?42:44;}
void plan(bool instant){
 bool event=ui.alert,big=ui.big(),page=ui.page(),talk=ui.callPane(),player=ui.playerOpen(),files=big&&ui.files&&!page;
 bool talking=ui.inCall()&&!big&&!event;
 bool wide=player&&ui.lyrics,lift=ui.peek&&!big&&!ui.changing()&&!ui.reading();
 bool reading=ui.reading(),volumeRow=player&&ui.mix;
 double w=event?current.width:reading?ui.stripWidth:page?(ui.sheet==Sheet::Settings?564:ui.installStage()?stageWide:384):files?564:talk?384:talking?callWidth()+(lift?14:0):wide?lyricsW:player?playerW:lift?222:ui.split?184:208;
 double h=event?alertHeight():reading?44:page?(ui.sheet==Sheet::Settings?settingsTall:ui.installStage()?stageTall:ui.sheet==Sheet::Setup?setupTall:removeTall):files?204:talk?callTall:player?(wide?lyricsH:playerH)+(volumeRow?(wide?56:42)+deviceRow+(ui.routes?deviceList():0):0):lift?42:38;
 if(int spot=reading?1:wide?2:0;spot!=ui.spot){ui.linked=spot&&ui.spot;ui.spot=spot;}
 auto& m=ui.motion;
 bool opening=w*h>=m[Width].x*m[Height].x;
 double rate=opening?openRate:closeRate;
 // Between two lyric lines the pill only glides. A bounce on every line would be restless.
 bool gliding=reading&&m[Readout].x>.6;
 m[Width].set(w,gliding?(w>m[Width].x?13:8.5):rate,gliding?1:bounce,.06);m[Height].set(h,rate,bounce,.06);
 // Content waits for the shape on the way in and clears out ahead of it on the way out.
 auto content=[&](Motion k,bool on){m[k].set(on,on?13:30,1,.001);};
 content(Player,player);content(Files,files);content(Artwork,event?current.style==Song:!files&&!page&&!talk&&!talking);
 content(Page,page);m[Side].set(ui.section,15,.8,.002);m[Turn].set(1,14,1,.002);m[Dock].set(ui.low,8.5,1,.0004);
 // It keeps its value while the page closes, so the options do not come back for a moment.
 if(page&&ui.sheet==Sheet::Setup)m[Stage].set(ui.installing==1,11,1,.001);
 for(int o=0;o<CountOption;o++)ui.knob[o].set(option(Option(o)),20,.86,.002);
 content(Talk,talking);content(CallPane,talk);
 content(Alert,event);content(Readout,reading);m[Old].set(0,30,1,.001);
 // Opened from the island the player already has the right layout. Only a click on the bubble turns one into the other.
 if(player){if(m[Grow].x<.02)m[Morph].x=wide,m[Morph].v=0;m[Morph].set(wide,rate,bounce);}
 m[Grow].set(player,rate,bounce);m[Large].set(big,rate,bounce);m[Lift].set(lift,rate,bounce);
 m[Split].set(ui.split,ui.split?9:13);m[Mix].set(volumeRow,rate,bounce);m[Routes].set(volumeRow&&ui.routes,rate,bounce);m[Click].set(ui.pressed,26,.7);
 m[Beat].set(ui.song.playing,9,1);
 // The switcher follows the panel out and is the first thing to go.
 bool tabs=big&&!ui.asking();
 m[Tabs].set(tabs,tabs?11:32,1,.001);m[Tab].set(talk?0:(ui.inCall()?1:0)+(page?2:files?1:0),15,.8,.002);
 bool meter=event&&current.meter>=0;
 m[Level].set(meter&&current.audio?current.meter:std::max(0.f,volume),24,1,.02);
 if(meter&&!current.audio)m[Light].set(current.meter,24,1,.02);
 // Nothing to cross-fade from yet: show the current track itself.
 if(ui.first)for(auto k:{Track,Cover,Tint,Route})m[k].set(1);
 if(ui.first||ui.reduce||instant){
  for(auto& s:m)s.snap();
  for(auto& s:ui.knob)s.snap();
  ui.first=false;stopFrames();render();
  if(ui.reduce)ui.clipUntil=0;
  if(ui.installStage())armFrame(); // The pen shows progress, so it also moves with reduced motion.
 }else armFrame();
 configureClock();
}
void animate(){
 if(!frameTimer)return;
 // A stalled frame slows the motion down for an instant; it never makes it jump.
 double now=nowMs(),dt=std::clamp(now-ui.last,0.,50.)*.001*ui.speed();ui.last=now;
 bool any=now<ui.clipUntil||ui.installStage()||ui.down.action==Action::Sound||ui.down.action==Action::Seek;
 if(ui.wantVolume>=0){setVolume(ui.wantVolume);ui.wantVolume=-1;}
 for(auto& q:ui.motion)if(q.step(dt))any=true;
 for(auto& q:ui.knob)if(q.step(dt))any=true;
 render();
 if(!any)stopFrames();
}
void grab(Action a){
 bool on=a==Action::Sound||a==Action::Seek;
 if(on)ui.grabbed=a;
 auto& s=ui.motion[Grab];if(s.goal==on)return;
 s.set(on,18,.75);if(ui.reduce)s.snap();else armFrame();
}
// Pulling a slider past its end, or a volume key at the limit, stretches the bar and lets it spring back.
void stretch(double over){
 auto& s=ui.motion[Stretch];
 double pull=std::abs(over);pull=pull>0?16*(1-1/(pull*.55/16+1)):0;
 s.set(over<0?-pull:pull,20,.55,.02);
 if(ui.reduce)s.snap();else armFrame();
}
// Cove leaves the middle free, as if a camera the size of a taskbar icon sat there. An alert puts
// its label on the left and its value on the right, and both halves are equally wide.
// Lyrics Mode is the only place where text runs through the center.
static void fit(View& v){
 constexpr float longest=212;
 if(v.style==Hello){v.width=278;return;}
 if(v.meter>=0&&v.title.empty())v.title=v.audio?L"Volume":L"Brightness";
 v.lead=std::min(longest,ceilf(measure(v.title,alertText))+2);
 float right=0;
 if(v.meter>=0)right=108;
 else if(v.percent>=0)right=ceilf(measure(std::to_wstring(v.percent)+L"%",alertText))+38;
 else if(!v.value.empty()&&v.style!=Battery)right=v.trail=std::min(longest,ceilf(measure(v.value,alertText))+2);
 v.width=2*int(ceilf(std::max(labelStart(v)+v.lead,right+alertEnd)+camera/2));
}
// True when neither side reaches into the free middle.
bool clearOfCamera(const View& v){
 float left=labelStart(v)+v.lead,right=v.width-alertEnd-(v.meter>=0?108:v.percent>=0?70:v.trail);
 return left<=(v.width-camera)/2+.5f&&(right>=(v.width+camera)/2-.5f||(v.trail<=0&&v.meter<0&&v.percent<0));
}
void show(View v){
 if(quiet||locked||ui.hidden)return;
 const bool meter=v.meter>=0;auto& m=ui.motion;
 if(ui.asking()&&v.style!=Hello)return; // Setup and removal are not interrupted.
 if(meter&&v.audio&&ui.playerOpen()&&!fullscreen&&!testing){
  // Opened by a volume key it closes by itself. Opened by hand it stays.
  if(!ui.mix)ui.mixKept=false;
  ui.mix=true;plan();if(!ui.mixKept)SetTimer(window,HIDE,1900,nullptr);return;
 }
 // The greeting is short. Only something the person just did, like a volume key, may cut it off.
 if(ui.alert&&current.style==Hello&&!meter)return;
 bool replacing=ui.alert,same=replacing&&v.style==current.style&&v.glyph==current.glyph&&meter==(current.meter>=0)&&v.audio==current.audio;
 if(same&&meter){
  // A held key arrives many times a second: only move the target.
  current.meter=v.meter;auto& bar=m[v.audio?Level:Light];bar.set(v.meter,24,1,.02);
  if(ui.reduce){bar.snap();render();}else armFrame();
  SetTimer(window,HIDE,1600,nullptr);return;
 }
 fit(v);
 if(!same){
  if(replacing){ui.before=current;m[Old].x=m[Alert].x;m[Old].v=0;}
  ui.eventTime=nowMs();m[Alert].x=0;m[Alert].v=0;
  if(meter&&v.from>=0)m[v.audio?Level:Light].x=v.from;
 }
 current=std::move(v);ui.alert=true;ui.split=false;
 ui.clipUntil=current.style==Hello?ui.eventTime+fadedAt*1000/ui.speed():current.percent>=0?ui.eventTime+1000/ui.speed():0;
 KillTimer(window,SPLIT_END);KillTimer(window,HOVER_OPEN);KillTimer(window,LEAVE_CLOSE);
 if(fullscreen&&!replacing){
  m[Width].x=112;m[Height].x=38;m[Artwork].x=0;m[Readout].x=0;
 }
 plan();
 UINT stay=current.style==Song?5000:current.style==Hello?UINT((ui.needsSetup?penDown+penTime+.12:greetingEnds)*1000/ui.speed()):current.style==Battery?4350:current.style==Accessory?4100:meter?1600:2360;
 SetTimer(window,HIDE,stay,nullptr);
 refreshOverlay(true);
}
// Cove introduces itself every time it is opened, even while alerts are paused. Whatever the island
// is showing makes way. If it cannot be seen right now, the greeting waits for up to two minutes.
void greet(bool thenOpen){
 openAfter|=thenOpen;
 if(ui.alert&&current.style==Hello)return;
 double now=nowMs();if(greetBefore<=0)greetBefore=now+120000;
 if(locked||ui.hidden||fullscreen||ui.menu){
  if(now<greetBefore)SetTimer(window,WELCOME,500,nullptr);else{greetBefore=0;openAfter=false;}
  return;
 }
 greetBefore=0;KillTimer(window,WELCOME);KillTimer(window,HOVER_OPEN);KillTimer(window,LEAVE_CLOSE);
 ui.expanded=ui.files=ui.hoverOpen=ui.peek=ui.mix=ui.routes=ui.split=false;ui.sheet=Sheet::None;
 bool paused=quiet;quiet=false;
 View hello;hello.style=Hello;show(std::move(hello));quiet=paused;
}
void dismissEvent(bool instant){
 KillTimer(window,HIDE);
 if(!ui.alert){ui.mix=ui.routes=false;plan();return;}
 ui.alert=false;ui.clipUntil=0;
 if(ui.hoverOpen){ui.expanded=false;ui.hoverOpen=false;}
 bool open=openAfter&&current.style==Hello&&!locked&&!fullscreen;openAfter=false;
 // The first time, the setup page unfolds from the greeting.
 if(current.style==Hello&&ui.needsSetup&&!locked&&!fullscreen){openSheet(Sheet::Setup);return;}
 if(fullscreen){plan(true);refreshOverlay(true);return;}
 if(open)expand(false);else if(!instant)plan();
}
void expand(bool files,bool autoClose,bool music){
 dismissEvent(true);ui.sheet=Sheet::None;KillTimer(window,SPLIT_END);KillTimer(window,HOVER_OPEN);KillTimer(window,LEAVE_CLOSE);
 ui.expanded=true;ui.files=files;ui.callOpen=ui.inCall()&&!files&&!music;ui.hoverOpen=autoClose;ui.split=ui.peek=ui.mix=ui.routes=false;
 if(!files&&ui.pinned)ui.lyrics=true;
 applyLine(true);plan();
}
void collapse(){
 if(ui.changing())dismissEvent(true);
 KillTimer(window,LEAVE_CLOSE);KillTimer(window,HOVER_OPEN);ui.sheet=Sheet::None;
 if(ui.expanded&&ui.files&&!shelf.empty()){
  ui.split=true;SetTimer(window,SPLIT_END,4400,nullptr);
 }
 ui.expanded=ui.files=ui.peek=ui.mix=ui.routes=ui.hoverOpen=false;
 applyLine(true);plan();
}
// Lyrics turned off in the island are off in the panel too, and the other way round.
void pinLyrics(){
 ui.pinned=ui.lyrics=!ui.pinned;
 ui.files=false;ui.split=false;
 persist();collapse();
}
void openSheet(Sheet page){
 if(ui.alert){ui.alert=false;KillTimer(window,HIDE);}
 for(auto id:{SPLIT_END,HOVER_OPEN,LEAVE_CLOSE})KillTimer(window,id);
 if(ui.shown!=page){ui.motion[Page].x=ui.motion[Page].v=0;}
 ui.motion[Stage].x=ui.installing==1;ui.motion[Stage].v=0;
 ui.sheet=ui.shown=page;ui.expanded=true;
 ui.files=ui.callOpen=ui.hoverOpen=ui.split=ui.peek=ui.mix=ui.routes=false;
 ui.starts=startsWithWindows();ui.copy=installedCopy();
 if(page==Sheet::Setup&&ui.installing!=1){
  ui.draftStart=ui.starts;ui.draftLyrics=ui.online;ui.installing=0;
  // The pen may still be writing.
  ui.clipUntil=ui.eventTime+restUntil*1000/ui.speed();
 }
 if(page==Sheet::Remove)ui.removeData=false;
 for(int o=0;o<CountOption;o++){ui.knob[o].goal=option(Option(o));ui.knob[o].snap();}
 plan();refreshOverlay(true);
}
// Top or bottom of the screen. The panel glides over; its switcher fades in again on the other side.
void dock(bool low){
 if(ui.low==low)return;
 ui.low=low;ui.motion[Tabs].x=ui.motion[Tabs].v=0;plan();
}
void toggleLyrics(){
 ui.lyrics=!ui.lyrics;
 if(!ui.lyrics&&ui.pinned){ui.pinned=false;persist();}
 plan();
}
void pulse(){ui.pressed=false;plan();}
void shelfChanged(bool dropped){
 if(dropped&&!ui.asking())expand(true);
 if(shelf.empty())ui.split=false;
 plan();
}
void dropHint(bool entered){
 if(ui.asking())entered=false;
 dragOver=entered;
 if(entered&&!fullscreen){expand(true);ui.hoverOpen=false;}
 else redraw();
}
static wstring lyricPhrase(wstring text,int index,double t,double& next){
 if(text.empty())return ui.song.title.empty()?L"Instrumental":ui.song.title;
 if(measure(text,stripType)<=stripLongest)return text;
 std::vector<wstring> chunks;wstring part;
 for(size_t i=0;i<text.size();){
  auto j=text.find(L' ',i);if(j==wstring::npos)j=text.size();
  auto word=text.substr(i,j-i);i=j+1;
  if(!part.empty()&&measure(part+L" "+word,stripType)>stripLongest-18){chunks.push_back(part);part.clear();}
  if(!part.empty())part+=L" ";part+=word;
 }
 if(!part.empty())chunks.push_back(part);
 if(chunks.size()<2)return text;
 const double begin=ui.lines[index].at;
 double span=std::clamp(next-begin,.5,16.)/chunks.size();
 int k=std::clamp(int((t-begin)/span),0,int(chunks.size())-1);
 if(k+1<int(chunks.size()))next=begin+(k+1)*span;
 return chunks[k];
}
void applyLine(bool refresh){
 KillTimer(window,CUE_CLOCK);
 double t=ui.position()+ui.offset*.001;
 int idx=lineAt(ui.lines,t);
 double next=idx+1<int(ui.lines.size())?ui.lines[idx+1].at:ui.song.duration>0?ui.song.duration:t+10;
 wstring text;
 if(idx>=0)text=lyricPhrase(ui.lines[idx].text,idx,t,next);
 else if(!ui.song.title.empty())text=ui.song.title;
 else text=ui.song.available?L"Now playing":L"Waiting for music";
 if(ui.song.playing&&!ui.lines.empty()&&!testing){
  // Window timers can fire a little early. Always schedule the next look, even a moment before a line is due.
  double wait=next>t?(next-t)*1000/ui.song.rate+2:250;
  SetTimer(window,CUE_CLOCK,UINT(std::clamp(wait,10.,60000.)),nullptr);
 }
 if(idx!=ui.line){
  int prior=ui.line;ui.line=idx;
  auto& s=ui.motion[LineSlide];s.x=std::abs(prior-idx)==1?idx-prior:0;
  s.v=0;s.set(0,13.4,.91);if(ui.reduce)s.snap();
  if(ui.big()&&ui.lyrics)armFrame();
 }
 if(text!=ui.strip||refresh){
  if(text!=ui.strip){
   ui.oldStrip=ui.strip;ui.strip=text;
   auto& s=ui.motion[Slide];s.x=ui.oldStrip.empty()?1:0;s.v=0;s.set(1,11,1);
   if(ui.reduce||!ui.reading())s.snap();
   ui.oldLineWidth=ui.lineWidth;
  }
  ui.lineWidth=ceilf(measure(text,stripType));
  // Size the pill for this line and the ones about to follow, so it holds still through a passage and has
  // already grown when a longer line arrives. It gives space back only when there is plenty to spare.
  float need=ui.lineWidth;
  for(int k=1;k<=4&&idx+k<int(ui.lines.size())&&ui.lines[idx+k].at-t<10;k++)need=std::max(need,std::min(stripLongest,ceilf(measure(ui.lines[idx+k].text,stripType))));
  double fit=std::clamp(double(stripText+2+stripTail)+need,240.,double(stripText+stripTail+stripLongest+4));
  if(refresh||!ui.reading()||fit>ui.stripWidth||fit<ui.stripWidth-96)ui.stripWidth=fit;
  if(ui.reading()&&!ui.first)plan();
 }
}
void loadLyrics(){
 cancelLyrics();ui.lines.clear();ui.line=-1;ui.fromFile=ui.otherVersion=false;ui.localFile.clear();
 if(auto file=recallLRC(ui.song);!file.empty()){
  auto lines=loadLRC(file);
  if(!lines.empty()){
   ui.lines=std::move(lines);ui.fromFile=true;ui.localFile=file;ui.notice.clear();
   applyLine(true);plan();return;
  }
 }
 if(ui.online&&!ui.song.title.empty()&&!ui.song.artist.empty()&&!ui.playingDemo){
  ui.notice=L"Looking up lyrics…";ui.lookedUp=ui.song.duration;requestLyrics(window,ui.song);
 }else ui.notice=ui.song.available?L"Open a timed .lrc file":L"Play a song to get started";
 applyLine(true);plan();
}
void assignLyrics(const wstring& path){
 auto lines=loadLRC(path);
 if(lines.empty()){show({L'\ue946',L"Lyrics file",L"No timing found",orange});return;}
 cancelLyrics();ui.lines=std::move(lines);ui.notice.clear();ui.otherVersion=false;ui.fromFile=true;ui.localFile=path;ui.pinned=true;ui.lyrics=true;
 if(ui.song.available&&!ui.playingDemo)rememberLRC(ui.song,path);
 ui.files=false;ui.split=false;collapse();persist();
}
// A new song slides out sideways: note, title in white, artist in the cover color.
static void announce(){
 const auto& song=ui.song;
 if(!song.available||song.title.empty()||!song.playing)return;
 auto name=song.title+L"\n"+song.artist;if(name==announced)return;
 bool starting=announced.empty()&&nowMs()-startedAt<5000;
 announced=name;
 if(starting||!ui.announce||fullscreen||ui.expanded||ui.menu||ui.inCall())return;
 if(ui.alert&&current.style!=Song&&current.style!=Plain)return;
 View v;v.title=song.title;v.value=song.artist;v.style=Song;show(std::move(v));
}
const wchar_t* callName(CallApp app){return app==CallApp::Zoom?L"Zoom":L"Google Meet";}
void setCall(CallState next){
 auto before=ui.call;bool changed=before.app!=next.app;ui.call=next;
 if(!changed){if(before.muted!=next.muted||before.mic!=next.mic)redraw();return;}
 if(ui.callOpen&&!ui.inCall()){ui.callOpen=false;ui.expanded=ui.hoverOpen=false;}
 ui.peek=false;plan();
 double lasted=(nowMs()-before.started)/1000;
 if(before.app!=CallApp::None&&!ui.inCall()&&lasted>=5){
  View v;v.glyph=0xe778;v.title=callName(before.app);v.value=L"Ended "+callClock(lasted);v.tint=gray;show(std::move(v));
 }
 refreshOverlay(true);
}
// A make-believe call from the menu. It never touches a real one, or any sound setting.
void demoCall(bool on){
 if(on&&(ui.inCall()||!ui.calls))return;
 ui.callDemo=on;KillTimer(window,CALL_DEMO);
 if(on){CallState s;s.app=CallApp::Meet;s.started=nowMs()-754000;s.mic=true;setCall(s);SetTimer(window,CALL_DEMO,12000,nullptr);}
 else{callLevels[0]=callLevels[1]=0;setCall({});}
}
void loadTrack(Music song){
 if(ui.playingDemo)return;
 bool change=song.key()!=ui.song.key(),cover=song.art!=ui.song.art;auto& m=ui.motion;
 if(!change&&nowMs()<ui.seekUntil&&std::abs(song.cursor(nowMs())-ui.position())>1.2)return;
 bool keepLocal=ui.fromFile&&!ui.song.available&&song.available;
 auto begin=[&](Motion k,double rate){m[k].x=0;m[k].v=0;m[k].set(1,rate,1,.001);if(ui.reduce||ui.first)m[k].snap();else armFrame();};
 if(change){ui.past.title=ui.song.title;ui.past.artist=ui.song.artist;begin(Track,9);}
 if(cover){
  ui.past.art=ui.song.art;begin(Cover,9);
  ui.tintFrom=accent();ui.tintTo=song.art?song.art->accent:fg;begin(Tint,7);
 }
 bool beat=song.playing!=ui.song.playing;
 ui.song=std::move(song);
 if(change){if(keepLocal)rememberLRC(ui.song,ui.localFile);else loadLyrics();}
 else if(ui.online&&!ui.fromFile&&ui.song.duration>0&&!ui.song.title.empty()&&std::abs(ui.song.duration-ui.lookedUp)>2){
  // Players often report the length late, or the previous song's length first. Look again with the right one.
  if(ui.lines.empty())loadLyrics();else{ui.lookedUp=ui.song.duration;requestLyrics(window,ui.song);}
 }
 if(beat){m[Beat].set(ui.song.playing,9,1);if(ui.reduce)m[Beat].snap();else armFrame();}
 applyLine(cover);configureClock();announce();redraw();
}
void pressMedia(Control cmd,double position){
 if(!ui.song.available){show({L'\ue8d6',L"No music",L"Open a player",gray});return;}
 if(ui.playingDemo){
  ui.song.position=ui.position();ui.song.timestamp=nowMs();
  if(cmd==Control::Toggle)ui.song.playing=!ui.song.playing;
  if(cmd==Control::Seek)ui.song.position=position;
  if(cmd==Control::Next||cmd==Control::Previous)ui.song.position=0;
  applyLine(true);plan();redraw();return;
 }
 sendControl(cmd,position,ui.song.key());
}
void seekTo(double value){
 if(ui.song.duration<=0)return;
 if(!ui.song.seekable){show({L'\ue946',L"Seeking",L"Unavailable",gray});return;}
 ui.song.position=std::clamp(value,0.,ui.song.duration);ui.song.timestamp=nowMs();ui.seekUntil=nowMs()+1000;
 pressMedia(Control::Seek,ui.song.position);applyLine(true);redraw();
}
void setExampleTrack(){
 ui.playingDemo=true;ui.song={};ui.song.source=L"Cove";ui.song.title=L"Bên Kia Vịnh";
 ui.song.artist=L"An Miên";ui.song.available=true;ui.song.duration=216;ui.song.position=86;
 ui.song.timestamp=nowMs();ui.song.playing=ui.song.seekable=true;
 ui.lines={{0,L"Đêm nghiêng trên mái ngói"},{72,L"Chuyến tàu vừa rời bến"},{84,L"Mình còn nghe tiếng sóng"},
 {90,L"Em để đèn bên cửa"},{96,L"Chờ màu xanh trở lại"},{102,L"Gió lùa qua con ngõ"}};
 setExampleOutputs(2);
 ui.song.art=exampleCover();ui.tintFrom=ui.tintTo=ui.song.art->accent;ui.notice=L"";applyLine(true);
}
