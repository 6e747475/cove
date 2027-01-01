// The Settings page, the first-start setup page and the question before removing Cove.
#include "paint.hpp"
extern int monitorCount();
namespace gfx {
constexpr DWORD onColor=0xff34c759,offColor=0xff3a3a3f;
static void label(const wstring& title,const wchar_t* note,float x,float y,float width){
 bool two=note&&*note;
 text(title,x,two?y-8:y,width,14.5f,white,0,false);
 if(two)text(note,x,y+10,width,12,secondary,0,false);
}
static void toggle(Option o,float right,float y){
 float t=sat(ui.p(o)),x=right-40;
 box(x,y-12,40,24,12,blend(offColor,onColor,t));dot(x+12+16*t,y,9.8f,white);
}
// The whole row can be clicked, not only the switch.
static void switchRow(Option o,const wstring& title,const wchar_t* note,float x,float right,float y){
 hit(Action::Option,x-8,y-19,right-x+16,38,o*16+flip);
 label(title,note,x,y,right-x-54);toggle(o,right,y);
}
static void choices(Option o,float right,float y,float each,std::initializer_list<const wchar_t*> names){
 float n=float(names.size()),x=right-each*n,at=std::clamp(ui.p(o),0.f,n-1);
 box(x-2,y-15,each*n+4,30,10,0xff26262a);box(x+at*each,y-13,each,26,8,0xff636369);
 int i=0;for(auto name:names){
  bool over=hit(Action::Option,x+i*each,y-17,each,34,o*16+i);
  text(name,x+i*each,y,each,13,over||option(o)==i?white:secondary,1,false);i++;
 }
}
static void button(Action act,int index,float x,float y,float w,float h,const wstring& name,DWORD fill,DWORD ink,bool live=true){
 bool over=live&&hit(act,x,y-h/2,w,h,index);
 box(x,y-h/2,w,h,h/2,fill,live?1:.55f);if(over)box(x,y-h/2,w,h,h/2,fill==white?black:white,.12f);
 text(name,x,y,w,14.5f,ink,1,true,live?1:.75f);
}
static void settingsPage(){
 constexpr float left=196,right=564-32,first=48,step=44;
 struct Side_{const wchar_t* name;wchar_t icon;};
 static const Side_ sides[]={{L"General",0xe713},{L"Behavior",0xec4a},{L"Music",0xe8d6},{L"Alerts",0xea8f},{L"About",0xe946}};
 box(18,first-19+std::clamp(ui.p(Side),0.f,4.f)*step,146,38,11,white,.14f);
 for(int i=0;i<5;i++){
  float y=first+i*step;bool over=hit(Action::Section,18,y-step/2,146,step,i);
  DWORD c=over||ui.section==i?white:secondary;
  glyph(sides[i].icon,40,y,15,c);text(sides[i].name,60,y,100,14.5f,c,0,false);
 }
 line(178,30,178,settingsTall-30,1,white,.13f);
 float turn=ease(ui.p(Turn),0,1),outer=opacity;opacity*=turn;
 float y=first+4*(1-turn);auto next=[&]{float at=y;y+=step;return at;};
 auto flipRow=[&](Option o,const wchar_t* name,const wchar_t* note=nullptr){switchRow(o,name,note,left,right,next());};
 switch(ui.section){
 case 0:
  flipRow(OptStart,L"Start with Windows");
  {float at=next();label(L"Position",nullptr,left,at,150);choices(OptLow,right,at,72,{L"Top",L"Bottom"});}
  flipRow(OptClear,L"Keep off the taskbar",ui.low?L"Sits just above it":L"Sits just below it");
  flipRow(OptShelf,L"Remember Shelf files",L"Only where they are, after Cove exits");
  if(monitorCount()>1){
   float at=next();label(L"Display",nullptr,left,at,150);
   button(Action::Option,OptDisplay*16,right-130,at,130,30,ui.monitor?L"Display "+std::to_wstring(ui.monitor+1):L"Primary",0xff2f2f33,white);
  }
  break;
 case 1:
  {float at=next();label(L"Speed",nullptr,left,at,120);choices(OptSpeed,right,at,58,{L"0.5\u00d7",L"0.75\u00d7",L"1\u00d7"});}
  flipRow(OptReduce,L"Reduce motion");
  flipRow(OptHover,L"Open on hover");
  flipRow(OptFull,L"Hide in fullscreen",L"Alerts still appear");
  break;
 case 2:
  flipRow(OptLyrics,L"Online lyrics",L"Sends title and artist to lrclib.net");
  flipRow(OptMode,L"Lyrics Mode",L"Shows the current line in the island");
  {
   float at=next();label(L"Lyrics timing",L"Higher shows lines earlier",left,at,170);
   auto value=(ui.offset>0?L"+":ui.offset<0?L"\u2212":L"")+std::to_wstring(std::abs(ui.offset))+L" ms";
   button(Action::Option,OptTiming*16,right-148,at,30,30,L"\u2212",0xff2f2f33,white);
   if(hit(Action::Option,right-116,at-15,84,30,OptTiming*16+2)&&ui.offset)value=L"Reset";
   text(value,right-116,at,84,13.5f,white,1,false);
   button(Action::Option,OptTiming*16+1,right-30,at,30,30,L"+",0xff2f2f33,white);
  }
  flipRow(OptSpotify,L"Prefer Spotify");
  flipRow(OptSongs,L"Show song changes");
  break;
 case 3:
  flipRow(OptAlerts,L"Show alerts",L"Volume, battery, Bluetooth and more");
  flipRow(OptFlyout,L"Replace Windows pop-ups",L"For volume and brightness");
  flipRow(OptCalls,L"Zoom and Google Meet calls",L"Mute, speaker and leave buttons");
  break;
 case 4:{
  bool home=runningInstalled(),copy=ui.copy;
  text(L"Cove "+wide(COVE_VERSION),left,first,200,17);
  text(home?L"Installed for you on this computer":L"Running without being installed",left,first+23,right-left,13,secondary,0,false);
  button(Action::Finish,2,left,first+68,150,34,home?L"Set up again":L"Set up or install",0xff2f2f33,white);
  if(copy)button(Action::Removal,2,left+160,first+68,150,34,L"Uninstall…",0xff2f2f33,red);
  text(L"Lyrics come from LRCLIB. The typeface is Inter.",left,settingsTall-46,right-left,12.5f,secondary,0,false);
  break;
 }}
 opacity=outer;
}
static void setupPage(float top){
 constexpr float left=36,right=384-36;float y=top+94;
 switchRow(OptStart,L"Start with Windows",L"Opens quietly when you sign in",left,right,y);
 label(L"Position",L"Where the island sits",left,y+48,160);choices(OptLow,right,y+48,72,{L"Top",L"Bottom"});
 switchRow(OptLyrics,L"Online lyrics",L"Sends title and artist to lrclib.net",left,right,y+96);
 for(float at:{y+24,y+72})line(left,at,right,at,1,white,.09f);
 bool home=runningInstalled(),copy=ui.copy;
 auto name=ui.installing==2?L"Try again":home?L"Done":copy?L"Update Cove":L"Install Cove";
 button(Action::Finish,0,left,y+154,right-left,42,name,white,0xff101012);
 if(home)return;
 bool over=hit(Action::Finish,96,y+180,192,30,1);
 if(ui.installing==2)text(L"That did not work. Cove also runs from here.",24,y+196,336,13,over?white:orange,1,false);
 else text(L"Use without installing",96,y+196,192,13.5f,over?white:secondary,1,false);
}
static void removePage(){
 constexpr float left=36,right=384-36;
 text(L"Uninstall Cove?",left,42,right-left,18,white,1);
 text(L"Your music and files stay where they are.",left,68,right-left,13.5f,secondary,1,false);
 switchRow(OptData,L"Delete my settings too",nullptr,left,right,108);
 button(Action::Removal,1,left,158,150,40,L"Cancel",0xff2f2f33,white);
 button(Action::Removal,0,right-150,158,150,40,L"Uninstall",0xffff453a,white);
}
void drawPages(float w,float h){
 auto page=ui.shown;if(page==Sheet::None)return;
 bool setup=page==Sheet::Setup;float shown=sat(ui.p(Page)),wide=page==Sheet::Settings?564.f:384.f;
 float top=islandTall-wordShift*std::clamp(ui.p(Dock),0.f,1.f),outer=opacity;
 float stage=setup?sat(ui.p(Stage)):0;
 if(setup){
  // The word is already on screen when this page opens, so it does not fade in with the rest.
  bool here=ui.sheet==page&&!ui.alert;float seen=here?1:shown,cy=top+helloWord-islandTall;
  if(seen>.01f){
   opacity=outer*seen*(1-.8f*stage);greeting(w/2,cy,here?std::min(float((nowMs()-ui.eventTime)*.001*ui.speed()),float(restUntil)):float(restUntil));
   opacity=outer;
   if(stage>.01f)installing(w/2,cy,float(installClock((nowMs()-ui.installAt)*.001,ui.installReady>0?(ui.installReady-ui.installAt)*.001:-1)),seen*stage,seen*ease(stage,.62f,1));
  }
 }
 float p=ease(shown,.22f,1)*(setup?ease(h,150,setupTall-20)*(1-ease(stage,0,.6f)):ease(h,64,150));if(p<.012f)return;
 float k=setup?1:std::clamp(w/wide,.55f,1.02f);if(std::abs(k-1)<.002f)k=1;
 reveal(p,k,wide/2,0,w/2,0,[&]{if(setup)setupPage(top);else if(page==Sheet::Remove)removePage();else settingsPage();});
}
}
