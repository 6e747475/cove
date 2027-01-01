#include "paint.hpp"
// Layout: every panel keeps its content at least 24 units from the sides and clear of the rounded
// corners. White is the control color; the cover color marks the artist and the playing bars.
DWORD accent(){return gfx::blend(ui.tintFrom,ui.tintTo,gfx::sat(ui.p(Tint)));}
namespace gfx {
constexpr float edge=26,filesW=564;
constexpr DWORD done=0xff3ddc74,phoneGreen=0xff71e872,yourOrange=0xfffd962a,hangUp=0xffff4f3a;
static wstring clockLabel(double secs){
 int s=int(std::max(0.,secs));wchar_t str[32];
 swprintf_s(str,L"%d:%02d",s/60,s%60);return str;
}
static bool active(Action action,int index=-1){return ui.hot.action==action&&ui.hot.index==index;}
static void iconButton(Action act,wchar_t sym,float x,float y,float size,float area,DWORD color,bool selected=false){
 bool hot=hit(act,x-area/2,y-area/2,area,area);
 if(hot||selected)dot(x,y,area*.46f,white,hot?.15f:.1f);
 glyph(sym,x,y,size,hot?white:color);
}
static void arc(float cx,float cy,float r,float from,float to,float thick,DWORD c,float alpha=1){
 if(to-from<.01f)return;
 ComPtr<ID2D1PathGeometry> geo;ComPtr<ID2D1GeometrySink> sink;
 if(FAILED(d2->CreatePathGeometry(&geo))||FAILED(geo->Open(&sink)))return;
 sink->BeginFigure(Point2F(cx+r*cosf(from),cy+r*sinf(from)),D2D1_FIGURE_BEGIN_HOLLOW);
 sink->AddArc(ArcSegment(Point2F(cx+r*cosf(to),cy+r*sinf(to)),SizeF(r,r),0,D2D1_SWEEP_DIRECTION_CLOCKWISE,
   to-from>3.14159f?D2D1_ARC_SIZE_LARGE:D2D1_ARC_SIZE_SMALL));
 sink->EndFigure(D2D1_FIGURE_END_OPEN);
 if(SUCCEEDED(sink->Close()))canvas->DrawGeometry(geo.Get(),brush(c,alpha),thick,stroke.Get());
}
static void note(float x,float y,float s,DWORD c){
 float a=s/20;
 line(x-2.9f*a,y+5*a,x-2.9f*a,y-6*a,2*a,c);
 line(x+7.9f*a,y+2.5f*a,x+7.9f*a,y-8.5f*a,2*a,c);
 line(x-2.15f*a,y-5*a,x+7.2f*a,y-7.3f*a,3.55f*a,c);
 for(float f:{0.f,1.f})canvas->FillEllipse(Ellipse(Point2F(x+(-5.6f+10.8f*f)*a,y+(6.2f-2.4f*f)*a),3.7f*a,2.8f*a),brush(c));
}
// Solid speaker. Its waves follow the level continuously instead of switching between glyphs.
static void speaker(float x,float y,float s,float level,bool mute,DWORD c){
 float a=s/20;x-=(mute?0:2.6f)*a;
 ComPtr<ID2D1PathGeometry> geo;ComPtr<ID2D1GeometrySink> sink;
 if(FAILED(d2->CreatePathGeometry(&geo))||FAILED(geo->Open(&sink)))return;
 auto p=[&](float u,float v){return Point2F(x+u*a,y+v*a);};
 sink->SetSegmentFlags(D2D1_PATH_SEGMENT_FORCE_ROUND_LINE_JOIN);
 sink->BeginFigure(p(-7.6f,-2.6f),D2D1_FIGURE_BEGIN_FILLED);
 for(auto q:{p(-4.6f,-2.6f),p(-.4f,-6.4f),p(-.4f,6.4f),p(-4.6f,2.6f),p(-7.6f,2.6f)})sink->AddLine(q);
 sink->EndFigure(D2D1_FIGURE_END_CLOSED);if(FAILED(sink->Close()))return;
 canvas->FillGeometry(geo.Get(),brush(c));canvas->DrawGeometry(geo.Get(),brush(c),2.2f*a,stroke.Get());
 if(mute){
  line(x+4.4f*a,y-3.4f*a,x+11.2f*a,y+3.4f*a,1.9f*a,c);line(x+11.2f*a,y-3.4f*a,x+4.4f*a,y+3.4f*a,1.9f*a,c);return;
 }
 for(int i=0;i<3;i++){
  float on=sat((level-(i*30+.5f))/14);
  arc(x-.6f*a,y,(5.2f+3.6f*i)*a,-.82f,.82f,1.9f*a,c,.24f+.76f*on);
 }
}
static void sun(float x,float y,float s,float level,DWORD c){
 float a=s/20,t=sat(level/100);
 dot(x,y,(3.3f+.9f*t)*a,c);
 for(int i=0;i<8;i++){
  float u=cosf(i*.785398f),v=sinf(i*.785398f),in=6.5f*a,out=in+(.4f+2.2f*t)*a;
  line(x+u*in,y+v*in,x+u*out,y+v*out,1.9f*a,c);
 }
}
// Open tray for the Shelf: one outline and a lip, drawn at any size.
static void tray(float x,float y,float s,DWORD c,float thick=1.75f){
 float a=s/20;ComPtr<ID2D1PathGeometry> geo;ComPtr<ID2D1GeometrySink> sink;
 if(FAILED(d2->CreatePathGeometry(&geo))||FAILED(geo->Open(&sink)))return;
 auto p=[&](float u,float v){return Point2F(x+u*a,y+v*a);};
 auto turn=[&](float u,float v,float ex,float ey){sink->AddQuadraticBezier(QuadraticBezierSegment(p(u,v),p(ex,ey)));};
 sink->BeginFigure(p(-8.6f,1),D2D1_FIGURE_BEGIN_HOLLOW);
 sink->AddLine(p(-6.7f,-4.9f));turn(-6.1f,-6.8f,-4.2f,-6.8f);sink->AddLine(p(4.2f,-6.8f));turn(6.1f,-6.8f,6.7f,-4.9f);
 sink->AddLine(p(8.6f,1));sink->AddLine(p(8.6f,4.2f));turn(8.6f,6.8f,6,6.8f);sink->AddLine(p(-6,6.8f));turn(-8.6f,6.8f,-8.6f,4.2f);
 sink->EndFigure(D2D1_FIGURE_END_CLOSED);
 sink->BeginFigure(p(-8.6f,1),D2D1_FIGURE_BEGIN_HOLLOW);
 sink->AddLine(p(-4.3f,1));turn(-3.3f,1,-3,2);turn(-2.6f,3.6f,-1,3.6f);sink->AddLine(p(1,3.6f));turn(2.6f,3.6f,3,2);turn(3.3f,1,4.3f,1);sink->AddLine(p(8.6f,1));
 sink->EndFigure(D2D1_FIGURE_END_OPEN);
 if(SUCCEEDED(sink->Close()))canvas->DrawGeometry(geo.Get(),brush(c),thick*a,stroke.Get());
}
static void cover(const ImagePtr& art,float x,float y,float side,float r){
 if(art){image(art,x,y,side,r,true);return;}
 box(x,y,side,side,r,0xff26262b);
 note(x+side*.47f,y+side*.52f,side*.5f,0xffd9d9de);
}
static void record(float x,float y,float side,float r){
 float t=sat(ui.p(Cover)),outer=opacity;
 if(t<.995f){cover(ui.past.art,x,y,side,r);opacity=outer*t;}
 cover(ui.song.art,x,y,side,r);opacity=outer;
 border(x+.5f,y+.5f,side-1,side-1,r,white,1,.1f);
}
void waveform(float x,float y,float scale){
 // Proportions measured from Apple's player: six bars, 57% of their pitch wide, up to four pitches tall.
 // Two slow sines per bar, never in step, so the motion stays fluid and does not visibly loop.
 constexpr float pitch=4.4f,peak[6]={10,14,17.5f,17.5f,13,9};
 double t=ui.reduce?1.3:nowMs()*.001;float beat=sat(ui.p(Beat)),n[6];
 for(int i=0;i<6;i++){
  float a=.5f+.5f*float(sin(t*(6.1+i*.83)+i*1.9)),b=.5f+.5f*float(sin(t*(9.7-i*.61)+i*2.7));
  n[i]=(2.6f+beat*peak[i]*(.2f+.5f*a+.3f*b)*.87f)*scale;
 }
 washed(x-3*pitch*scale,y-9*scale,6*pitch*scale,18*scale,[&](DWORD c){
  for(int i=0;i<6;i++)box(x+(i-2.5f)*pitch*scale-1.25f*scale,y-n[i]*.5f,2.5f*scale,n[i],1.25f*scale,c);
 });
}
// A solid handset. Upright it is hung up; turned, it is the familiar call symbol.
static void handset(float x,float y,float s,DWORD c,bool down=false){
 Matrix3x2F before;canvas->GetTransform(&before);
 canvas->SetTransform(Matrix3x2F::Rotation(down?0.f:225.f,Point2F(x,y))*before);
 float a=s/20;y-=(down?-1.5f:1.f)*a;
 ComPtr<ID2D1PathGeometry> geo;ComPtr<ID2D1GeometrySink> sink;
 if(SUCCEEDED(d2->CreatePathGeometry(&geo))&&SUCCEEDED(geo->Open(&sink))){
  auto p=[&](float u,float v){return Point2F(x+u*a,y+v*a);};
  auto curve=[&](float b,float d,float e,float f,float g,float h){sink->AddBezier(BezierSegment(p(b,d),p(e,f),p(g,h)));};
  sink->BeginFigure(p(-10,1.1f),D2D1_FIGURE_BEGIN_FILLED);
  curve(-10,-2.7f,-5.6f,-4.4f,0,-4.4f);curve(5.6f,-4.4f,10,-2.7f,10,1.1f);
  sink->AddLine(p(10,2.3f));curve(10,3.4f,9.2f,3.9f,8.2f,3.7f);sink->AddLine(p(5.6f,3.1f));curve(4.7f,2.9f,4.2f,2.4f,4.2f,1.5f);
  sink->AddLine(p(4.2f,.2f));curve(2.9f,-.35f,1.5f,-.6f,0,-.6f);curve(-1.5f,-.6f,-2.9f,-.35f,-4.2f,.2f);
  sink->AddLine(p(-4.2f,1.5f));curve(-4.2f,2.4f,-4.7f,2.9f,-5.6f,3.1f);sink->AddLine(p(-8.2f,3.7f));curve(-9.2f,3.9f,-10,3.4f,-10,2.3f);
  sink->EndFigure(D2D1_FIGURE_END_CLOSED);
  if(SUCCEEDED(sink->Close()))canvas->FillGeometry(geo.Get(),brush(c));
 }
 canvas->SetTransform(before);
}
static void microphone_(float x,float y,float s,DWORD c,bool off){
 float a=s/20;
 box(x-3*a,y-8.6f*a,6*a,11*a,3*a,c);
 arc(x,y-.9f*a,5.9f*a,.12f,3.02f,1.7f*a,c);line(x,y+5.2f*a,x,y+7.8f*a,1.7f*a,c);line(x-3*a,y+8*a,x+3*a,y+8*a,1.7f*a,c);
 if(off)line(x-7.6f*a,y-7.6f*a,x+7.6f*a,y+7.6f*a,2*a,c);
}
// Proportions and colors measured from Apple's launch film: 14 bars, 57% of their pitch wide. Every bar
// holds both voices. Where they overlap it is white, and the louder one shows at the ends: green for
// the others, orange for you.
void voices(float x,float y,float scale){
 constexpr int count=14;constexpr float pitch=3.28f;
 static float smooth[2]{};static double last=0;double now=nowMs();
 float dt=float(std::clamp(now-last,0.,120.));last=now;
 auto chance=[](unsigned n){n=(n^61)^(n>>16);n*=9;n^=n>>4;n*=0x27d4eb2d;n^=n>>15;return (n&0xffff)/65535.f;};
 for(int who=0;who<2;who++){
  float level=callLevels[who];
  if(testing)level=who?(ui.call.muted?0:.30f):.42f;
  else if(ui.callDemo){
   double t=now*.001,turn=std::fmod(t,9.);bool yours=turn>5.2,both=turn>4.2&&turn<5.8;
   level=(yours==(who==1)||both)&&!(who&&ui.call.muted)?float(.12+.5*std::abs(std::sin(t*5.3+who)*std::sin(t*2.3+1))):.004f;
  }
  level=level<.012f?0:std::pow(sat(level*1.1f),.55f);
  float &s=smooth[who];s+=(level-s)*(testing?1:1-std::exp(-dt/(level>s?34.f:170.f)));
 }
 for(int i=0;i<count;i++){
  float tall[2],taper=.24f+.76f*std::pow(sinf(3.14159f*(i+.5f)/count),.7f);
  for(int who=0;who<2;who++){
   // Each bar wanders on its own, so the shape is never a plain copy of the loudness.
   double t=(testing||ui.reduce?1250:now)/(118.+(i*37%5)*9)+i*.37+who*5.1;unsigned k=unsigned(t);float f=float(t-k);f=f*f*(3-2*f);
   float wander=chance(k*31+i*977+who*7919)*(1-f)+chance((k+1)*31+i*977+who*7919)*f;
   tall[who]=std::min(17.f,3+20*smooth[who]*taper*(.06f+.94f*wander*wander*(3-2*wander)))*scale;
  }
  float at=x+(i-(count-1)*.5f)*pitch*scale,wide=1.88f*scale;bool mine=tall[1]>tall[0];
  auto bar=[&](float n,DWORD c){box(at-wide/2,y-n/2,wide,n,wide/2,c);};
  if(std::abs(tall[1]-tall[0])>.35f*scale)bar(std::max(tall[0],tall[1]),mine?yourOrange:phoneGreen);
  bar(std::min(tall[0],tall[1]),white);
 }
}
static wstring callTime(){return callClock((nowMs()-ui.call.started)/1000);}
static void smallCall(float w,float h){
 float p=ease(ui.p(Talk),.15f,1)*(1-ease(h,56,80));
 reveal(p,.92f+.08f*p,w/2,h/2,w/2,h/2,[&]{
  handset(19,h/2,14.5f,phoneGreen);
  text(callTime(),30,h/2,76,14.5f,phoneGreen,0,false);
  float mid=w-35;voices(mid,h/2,1);
  if(canvas==root.Get()&&opacity>.99f)wave={true,mid,h/2,1,true};
 });
}
static void circleButton(Action act,float x,float y,DWORD fill,bool enabled,const std::function<void(DWORD)>& icon,bool on=false){
 bool hot=enabled&&hit(act,x-24,y-24,48,48);
 dot(x,y,21,on?white:fill);if(hot)dot(x,y,21,on?black:white,.14f);
 icon(!enabled?0xff77777c:on?0xff1b1b1f:white);
}
// One slim capsule, like a call on the phone: who, how long, and round buttons. Clicking the name goes to the meeting.
static void callPanel(float w,float h){
 float p=ease(ui.p(CallPane),.22f,1)*ease(h,48,80),k=std::clamp(w/playerW,.6f,1.02f);if(std::abs(k-1)<.002f)k=1;
 reveal(p,k,playerW/2,0,w/2,0,[&]{
  constexpr float y=callTall/2;bool there=ui.call.window||ui.callDemo;
  bool over=there&&hit(Action::CallShow,10,8,196,callTall-16);
  dot(42,y,23,0xff2fbf57);
  box(30,y-7.5f,16.5f,15,4,white);
  ComPtr<ID2D1PathGeometry> geo;ComPtr<ID2D1GeometrySink> sink;
  if(SUCCEEDED(d2->CreatePathGeometry(&geo))&&SUCCEEDED(geo->Open(&sink))){
   sink->BeginFigure(Point2F(48.6f,y-1.6f),D2D1_FIGURE_BEGIN_FILLED);sink->AddLine(Point2F(53.6f,y-5.2f));sink->AddLine(Point2F(53.6f,y+5.2f));sink->AddLine(Point2F(48.6f,y+1.6f));
   sink->EndFigure(D2D1_FIGURE_END_CLOSED);
   if(SUCCEEDED(sink->Close())){canvas->FillGeometry(geo.Get(),brush(white));canvas->DrawGeometry(geo.Get(),brush(white),1.7f,stroke.Get());}
  }
  text(callName(ui.call.app),77,y-11,130,14.5f,over?white:secondary,0,false);
  text(callTime(),77,y+10,130,18.5f,white,0,false);
  bool silent=wasMuted[0]&&!ui.callDemo;
  circleButton(Action::CallSound,playerW-144,y,0xff2f2f33,true,[&](DWORD c){speaker(playerW-144,y,17.5f,100,silent,silent?hangUp:c);},silent);
  circleButton(Action::CallMute,playerW-93,y,0xff2f2f33,ui.call.mic,[&](DWORD c){microphone_(playerW-93,y,18.5f,ui.call.muted?hangUp:c,ui.call.muted);},ui.call.muted);
  circleButton(Action::CallLeave,playerW-42,y,hangUp,there,[&](DWORD){handset(playerW-42,y,23,white,true);});
 });
}
static void transport(float cx,float cy,int direction,bool playing,bool enabled){
 Action act=direction==0?Action::Play:direction<0?Action::Back:Action::Next;
 bool hot=enabled&&hit(act,cx-27,cy-25,54,50);
 if(hot)dot(cx,cy,24,white,.1f);
 auto color=enabled?white:0xff55555a;
 if(!direction&&playing){
  box(cx-10.2f,cy-13,7.4f,26,2.4f,color);
  box(cx+2.8f,cy-13,7.4f,26,2.4f,color);
  return;
 }
 ComPtr<ID2D1PathGeometry> geo;ComPtr<ID2D1GeometrySink> sink;
 if(FAILED(d2->CreatePathGeometry(&geo))||FAILED(geo->Open(&sink)))return;
 sink->SetFillMode(D2D1_FILL_MODE_WINDING);
 float dir=direction<0?-1.f:1.f;
 auto p=[&](float x,float y){return Point2F(cx+x*dir,cy+y);};
 auto curve=[&](float x,float y,float a,float b,float u,float v){sink->AddBezier(BezierSegment(p(x,y),p(a,b),p(u,v)));};
 if(!direction){
  sink->BeginFigure(p(-9.5f,-11.4f),D2D1_FIGURE_BEGIN_FILLED);
  curve(-9.5f,-14,-7.6f,-15,-5.3f,-13.6f);sink->AddLine(p(13.1f,-2.5f));
  curve(15.3f,-1.35f,15.3f,1.35f,13.1f,2.5f);sink->AddLine(p(-5.3f,13.6f));
  curve(-7.6f,15,-9.5f,14,-9.5f,11.4f);sink->EndFigure(D2D1_FIGURE_END_CLOSED);
 }else{
  for(float b:{-13.f,-.4f}){
   sink->BeginFigure(p(b,-8.2f),D2D1_FIGURE_BEGIN_FILLED);
   curve(b,-10,b+1,-10.5f,b+2.4f,-9.6f);sink->AddLine(p(b+13.f,-1.6f));
   curve(b+14.4f,-.6f,b+14.4f,.6f,b+13.f,1.6f);sink->AddLine(p(b+2.4f,9.6f));
   curve(b+1,10.5f,b,10,b,8.2f);sink->EndFigure(D2D1_FIGURE_END_CLOSED);
  }
 }
 if(SUCCEEDED(sink->Close()))canvas->FillGeometry(geo.Get(),brush(color));
}
// The bar thickens under the pointer and stretches when pulled past an end.
static void slider(float x,float y,float w,float n,float h,float pull){
 n=sat(n);h-=std::min(h*.3f,std::abs(pull)*.18f);
 if(pull<0)x+=pull;
 w+=std::abs(pull);
 box(x,y-h/2,w,h,h/2,track);
 if(n<=0)return;
 // The fill is the same rounded bar cut straight at the current value.
 canvas->PushAxisAlignedClip(rect(x,y-h/2-1,w*n,h+2),D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
 box(x,y-h/2,w,h,h/2,white);
 canvas->PopAxisAlignedClip();
}
static void range(float x,float y,float w,float n,Action type,bool enabled){
 if(enabled)hit(type,x-6,y-14,w+12,28);
 bool mine=ui.grabbed==type;
 slider(x,y,w,n,6+(mine?5*std::max(0.f,ui.p(Grab)):0),mine?ui.p(Stretch):0);
}
static void triangle(float x,float y,DWORD c){
 ComPtr<ID2D1PathGeometry> geo;ComPtr<ID2D1GeometrySink> sink;
 if(FAILED(d2->CreatePathGeometry(&geo))||FAILED(geo->Open(&sink)))return;
 sink->BeginFigure(Point2F(x-4,y-4.6f),D2D1_FIGURE_BEGIN_FILLED);
 sink->AddLine(Point2F(x+4,y));sink->AddLine(Point2F(x-4,y+4.6f));sink->EndFigure(D2D1_FIGURE_END_CLOSED);
 if(SUCCEEDED(sink->Close())){canvas->FillGeometry(geo.Get(),brush(c));canvas->DrawGeometry(geo.Get(),brush(c),1.8f,stroke.Get());}
}
// The lyrics are on a black panel, so a black veil that thickens lets them run out softly at both ends.
static void veil(float y,float h,bool down){
 D2D1_GRADIENT_STOP stops[]={{0,ColorF(0u,down?0.f:1.f)},{1,ColorF(0u,down?1.f:0.f)}};
 ComPtr<ID2D1GradientStopCollection> list;ComPtr<ID2D1LinearGradientBrush> fill;
 if(SUCCEEDED(canvas->CreateGradientStopCollection(stops,2,&list))&&SUCCEEDED(canvas->CreateLinearGradientBrush(LinearGradientBrushProperties(Point2F(0,y),Point2F(0,y+h)),list.Get(),&fill)))
  canvas->FillRectangle(rect(0,y,lyricsW,h),fill.Get());
}
constexpr float versesTop=86,versesEnd=206,verse=22,verseRow=27,verseSpan=lyricsW-2*edge;
// Between the island and the lyrics panel the current line does not fade: the same words travel and grow.
static bool flying(){
 if(!ui.linked||!moving({Grow})||ui.line<0||ui.line>=int(ui.lines.size()))return false;
 auto& now=ui.lines[ui.line].text;return !now.empty()&&now==ui.strip&&rowsOf(now,verse,verseSpan)==1;
}
static void flight(){ // Drawn on its own, over everything that fades around it.
 // Down first, then to the left, around the corner of the cover. The place it lands in grows with the panel.
 float g=ui.p(Grow),down=1-(1-g)*(1-g)*(1-g),aside=g*g*g,k=stripType/verse+(1-stripType/verse)*g,room=.5f+.5f*g;
 float x=stripText+(edge*room-stripText)*aside,y=22+((versesTop+verseRow/2)*room-22)*down;
 Matrix3x2F before;canvas->GetTransform(&before);gliding=true;
 canvas->SetTransform(Matrix3x2F::Scale(k,k,Point2F(x,y))*before);
 text(ui.strip,x,y,verseSpan+4,verse);
 canvas->SetTransform(before);gliding=false;
}
// Lyrics Mode is the small island with the line between the cover and the bars. Both are drawn by drawScenes().
static void words(float w,float h){
 float p=ease(ui.p(Readout),.15f,1)*(1-ease(h,56,96));
 gliding=moving({Slide,Readout,Height});
 reveal(p,.96f+.04f*p,stripText,22,stripText,std::min(h/2,22.f),[&]{
  hit(Action::Words,stripText-4,0,w-stripText+4,44);
  if(hit(Action::Note,0,0,stripText-4,44)&&ui.song.available){
   dot(22,22,14,black,.55f);
   if(ui.song.playing){box(17.6f,16.6f,3.2f,10.8f,1.2f,white);box(23.2f,16.6f,3.2f,10.8f,1.2f,white);}else triangle(22.8f,22,white);
  }
  if(flying())return;
  float room=w-stripText-stripTail,t=sat(ui.p(Slide));
  // The old line leaves upward and the new one rises into its place.
  auto line=[&](const wstring& str,float width,float amount,float shift){
   width=std::min(width+4,stripLongest+4);amount*=1-ease(width-room,12,84);
   auto draw=[&]{text(str,stripText,22,width,stripType);};
   if(canvas==root.Get())reveal(amount,1,0,22,0,22+shift,draw);
   else{float outer=opacity;opacity*=amount;draw();opacity=outer;}
  };
  if(t<.6f)line(ui.oldStrip,ui.oldLineWidth,1-ease(t,0,.5f),-16*t);
  line(ui.strip,ui.lineWidth,ease(t,.18f,.95f),16*(1-t));
 });
 gliding=false;
}
// The current line is large and starts at the left edge. The next ones wait below it, smaller and dimmer.
// Each rises and grows into place, so the eye never has to look for it.
static void lyricPane(float w,float h){
 // Coming from the player they appear while the shape turns. Coming from the island they wait for room.
 float p=ease(ui.p(Morph),.22f,.86f)*ease(h,150,225)*ease(w,330,460);
 if(p<.012f)return;
 gliding=moving({LineSlide,Morph,Grow,Height});
 constexpr float top=versesTop,floor=versesEnd,size=verse,row=verseRow,gap=13,small=.78f,span=verseSpan;
 const bool away=flying();
 reveal(p,.97f+.03f*p,edge,top,edge,top,[&]{
  if(ui.lines.empty()){
   float cx=lyricsW/2,mid=(top+floor)/2-4;
   text(ui.notice.empty()?L"Lyrics":ui.notice,edge,mid-19,span,15.5f,white,1);
   bool over=hit(Action::Import,cx-74,mid+3,148,34);
   box(cx-74,mid+3,148,34,17,white,over?.18f:.11f);
   text(L"Choose lyric file",cx-74,mid+20,148,14,white,1);
   return;
  }
  canvas->PushAxisAlignedClip(rect(0,71,lyricsW,floor-71),D2D1_ANTIALIAS_MODE_ALIASED);
  Matrix3x2F before;canvas->GetTransform(&before);
  // Before the first line, dots stand in for it.
  const int count=int(ui.lines.size());float at=float(ui.line)-ui.p(LineSlide);
  auto lineText=[&](int i)->const wstring&{static const wstring dots=L"···";return i<0||ui.lines[i].text.empty()?dots:ui.lines[i].text;};
  struct Place{float y,k,tall;int rows;};
  auto place=[&](int i,float y){
   int rows=std::min(3,rowsOf(lineText(i),size,span));float k=small+(1-small)*(1-sat(std::abs(i-at)));
   return Place{y,k,rows*row*k,rows};
  };
  // Lines can take one row or two, so the way up is measured from the heights, not from a fixed step.
  int first=int(floorf(at));auto lead=place(first,0);float y=top-(at-first)*(lead.tall+gap);
  for(int i=first;i<count&&y<floor;i++){
   if(i<-1)continue;
   auto spot=place(i,y);y+=spot.tall+gap;
   float d=i-at,ink=d<0?1-ease(-d,0,.7f):d<1?1-.5f*d:d<2?.5f-.18f*(d-1):.32f*(1-sat(d-2));
   if(ink<=.005f)continue;
   if(i>=0&&hit(Action::Line,edge-10,spot.y-gap/2,span+20,std::min(floor-spot.y,spot.tall)+gap/2,i))ink=std::max(ink,.85f);
   if(away&&i==ui.line)continue;
   canvas->SetTransform(Matrix3x2F::Scale(spot.k,spot.k,Point2F(edge,spot.y))*before);
   text(lineText(i),edge,spot.y+spot.rows*row/2,span,size,white,0,true,ink,spot.rows>1?spot.rows*row+10:0);
   canvas->SetTransform(before);
  }
  veil(71,12,false);veil(floor-24,24,true);
  canvas->PopAxisAlignedClip();
 });
 gliding=false;
}
// m: 0 in the player, 1 above the lyrics. The text is scaled as a whole: a new font size for every frame would cost time.
static void songLabels(const Music& song,float p,float shift,float m){
 auto at=[&](float a,float b){return a+(b-a)*m;};
 float outer=opacity,x=at(102,84),k=at(1,.92f),room=at(208,292)/k;opacity*=p;
 Matrix3x2F before;canvas->GetTransform(&before);
 auto scaled=[&](float y,const std::function<void()>& draw){canvas->SetTransform(Matrix3x2F::Scale(k,k,Point2F(x,y))*before);draw();canvas->SetTransform(before);};
 float first=at(45,37)+shift,second=at(67,57)+shift;
 scaled(first,[&]{text(song.title.empty()?(song.available?L"Now playing":L"Nothing playing"):song.title,x,first,room,16.5f);});
 auto name=song.artist.empty()?(song.available?L"Windows media":L"Start a song in a music app"):song.artist;
 scaled(second,[&]{
  if(!ui.otherVersion||m<=.5f){text(name,x,second,room,16,secondary,0,false);return;}
  const wchar_t* remark=L"Timed for another version";
  float need=ceilf(measure(remark,13,false))+3,wide=std::min(room-need-10,ceilf(measure(name,16,false))+2);
  text(name,x,second,wide,16,secondary,0,false);
  opacity*=ease(m,.5f,1);text(remark,x+wide+10,second+.5f,need,13,secondary,0,false,.85f);
 });
 opacity=outer;
}
// Drawn with the same line weight as the other controls. The matching symbols in the Windows font are thinner.
static void deviceIcon(Place place,float x,float y,float s,DWORD c){
 float a=s/20,thick=1.75f*a;
 auto frame=[&](float u,float v,float w,float h,float r){border(x+u*a,y+v*a,w*a,h*a,r*a,c,thick);};
 auto bar=[&](float u,float v,float to,float down){line(x+u*a,y+v*a,x+to*a,y+down*a,thick,c);};
 if(place==Place::Headphones){
  arc(x,y+.8f*a,7.6f*a,3.14159f,6.28318f,thick,c);
  for(float side:{-1.f,1.f}){bar(side*7.6f,.8f,side*7.6f,4);box(x+(side*6.4f-2.1f)*a,y+1.2f*a,4.2f*a,7.2f*a,1.7f*a,c);}
 }else if(place==Place::Speaker){
  frame(-5.4f,-8.2f,10.8f,16.4f,2.6f);dot(x,y-3.9f*a,1.35f*a,c);frame(-2.6f,-.4f,5.2f,5.2f,2.6f);
 }else if(place==Place::Display){frame(-8.6f,-7,17.2f,11.8f,2.4f);bar(-4,7.9f,4,7.9f);}
 else if(isLaptop()){frame(-6.8f,-6.4f,13.6f,9.8f,2);bar(-9,6.2f,9,6.2f);}
 else{frame(-8.6f,-7.6f,17.2f,11.4f,2.2f);bar(0,3.8f,0,7.6f);bar(-3.6f,7.6f,3.6f,7.6f);}
}
// The device the sound plays on, centered below the volume where the corners leave room.
static void devices(float y,float across){
 const float middle=across/2;const int n=int(outputs.size());constexpr float size=13.5f,longest=236;
 auto now=currentOutput();float t=sat(ui.p(Route)),open=ui.p(Routes),mark=n>1?20.f:0;
 auto span=[&](const Output& o){return 12+16+7+std::min(longest,ceilf(measure(o.name,size,false))+2)+mark+13;};
 float wide=span(now);if(t<.995f){float was=span(outputBefore);wide=was+(wide-was)*t;}
 bool hot=ui.mix&&hit(Action::Output,middle-wide/2,y-16,wide,32);
 if(hot||ui.routes)box(middle-wide/2,y-14,wide,28,14,white,hot?.15f:.1f);
 DWORD c=hot||ui.routes?white:secondary;
 auto label=[&](const Output& o){
  float full=span(o),x=middle-full/2;
  deviceIcon(o.place,x+20,y,16.5f,c);
  text(o.name,x+35,y,full-mark-46,size,c,0,false);
 };
 if(t<.55f){float outer=opacity;opacity*=1-ease(t,0,.5f);label(outputBefore);opacity=outer;}
 if(t>.99f)label(now);
 else if(canvas==root.Get())reveal(ease(t,.25f,1),1,0,0,0,0,[&]{label(now);});
 else{float outer=opacity;opacity*=ease(t,.25f,1);label(now);opacity=outer;}
 // Two arrows swap the two devices. A chevron opens the list and turns over with it.
 float x=middle+wide/2-18;
 if(n==2&&!ui.routes&&outputs[0].online&&outputs[1].online)for(float d:{1.f,-1.f}){
  float tip=x+4.6f*d,at=y-2.9f*d;line(x-4.6f*d,at,tip,at,1.4f,c);line(tip,at,tip-2.3f*d,at-2.2f,1.4f,c);line(tip,at,tip-2.3f*d,at+2.2f,1.4f,c);
 }
 else if(n>1){float bend=2.2f*(1-2*sat(open));line(x-4.2f,y-bend,x,y+bend,1.6f,c);line(x,y+bend,x+4.2f,y-bend,1.6f,c);}
 float shown=ease(open,.25f,1);if(shown<.01f)return;
 float outer=opacity,first=y+14+8+deviceLine/2;opacity*=shown;
 if(n<2)text(n?L"Pair or plug in another device to switch":L"Connect a device to hear sound",30,first,across-60,13.5f,secondary,1,false);
 else for(int i=0;i<n;i++){
  auto& o=outputs[i];float at=first+i*deviceLine;
  bool over=ui.routes&&hit(Action::Device,24,at-deviceLine/2,across-48,deviceLine,i);
  if(over)box(24,at-16,across-48,32,11,white,.12f);
  DWORD ink=o.current||over?white:secondary;
  // A paired device that is away says so, and what a click will do about it.
  const wchar_t* note=o.online?L"":o.id==connectingOutput?L"Connecting…":over?L"Connect":o.id==failedOutput?L"Not reachable":L"Not connected";
  float side=*note?ceilf(measure(note,12.5f,false))+4:20;
  if(!o.online&&!over&&o.id!=connectingOutput)ink=0xff7c7c83;
  deviceIcon(o.place,47,at,17.5f,ink);text(o.name,68,at,across-68-50-side,14.5f,ink,0,o.current);
  text(note,across-40-side,at,side,12.5f,o.id==failedOutput&&!over?orange:ink,2,false);
  if(o.current){float x=across-46;line(x-5,at+.4f,x-1.6f,at+3.8f,1.8f,white);line(x-1.6f,at+3.8f,x+5,at-3.8f,1.8f,white);}
 }
 opacity=outer;
}
// The bubble turns the player into the lyrics panel. Nothing disappears on the way: the song shrinks into a slim
// header, the playback buttons fly up beside it, the seek bar sinks to the lower edge, and the lyrics fill the middle.
static void player(float w,float h){
 float p=ease(ui.p(Player),.22f,1)*ease(h,64,150),g=ui.p(Grow),m=ui.p(Morph),in=sat(m);
 float across=playerW+(lyricsW-playerW)*m;
 auto at=[&](float a,float b){return a+(b-a)*m;};
 // The finished layout is scaled up with the shape instead of being uncovered by it.
 float k=std::clamp(.5f+.5f*g,.5f,1.02f);if(std::abs(k-1)<.002f)k=1;
 reveal(p,k,0,0,0,0,[&]{
  lyricPane(w,h); // Below the controls, which pass over it on their way.
  gliding=moving({Morph,Grow,Track});
  const auto& song=ui.song;
  float t=sat(ui.p(Track));
  if(t<.55f){auto was=ui.past;was.available=true;songLabels(was,1-ease(t,0,.5f),-5*t,m);}
  if(t>.99f)songLabels(song,1,0,m);
  else if(canvas==root.Get())reveal(ease(t,.25f,1),1,0,0,0,6*(1-t),[&]{songLabels(song,1,0,m);});
  else songLabels(song,ease(t,.25f,1),6*(1-t),m);
  float progress=float(ui.position());
  if(ui.down.action==Action::Seek)progress=float(song.duration)*sat((ui.mouseX-ui.down.x-6)/(ui.down.w-12));
  bool timed=song.duration>0;
  float bar=at(114,lyricsH-32),cy=at(158,lyricsH-32);
  // Sideways they are quicker than down, so the clock clears the bubble and the pin.
  float ahead=1-(1-m)*(1-m);auto aside=[&](float a,float b){return a+(b-a)*ahead;};
  float from=aside(76,158),to=across-aside(76,126);
  // The buttons and the seek bar change places. It dims while they pass over it.
  float x=at(playerW/2,lyricsW-94),y=at(158,46),step=at(70,54),lit=opacity;opacity*=.3f+.7f*ease(std::abs(y-bar),12,38);
  text(timed?clockLabel(progress):L"–:––",aside(edge+2,110),bar,44,12.5f,secondary,0,false);
  text(timed?L"−"+clockLabel(song.duration-progress):L"–:––",across-aside(edge+46,120),bar,44,12.5f,secondary,2,false);
  range(from,bar,to-from,timed?float(progress/song.duration):0,Action::Seek,timed);
  opacity=lit;
  bool hovering=hit(Action::Pin,24,cy-22,44,44,1);
  DWORD quote=hovering?white:blend(secondary,white,in);
  dot(46,cy,20,white,hovering?.15f:.1f*in);
  border(36.5f,cy-8.4f,19,14.4f,4,quote,1.8f);
  line(40.5f,cy+9.8f,44.3f,cy+6.2f,1.85f,quote);
  for(float x:{43.2f,49.f}){
   box(x-1.5f,cy-3.8f,3,3.4f,.7f,quote);line(x+.8f,cy-1.2f,x-.6f,cy+1.4f,1.7f,quote);
  }
  transport(x-step,y,-1,false,song.available);transport(x,y,0,song.playing,song.available);transport(x+step,y,1,false,song.available);
  float up=ease(in,.6f,1);
  if(up>.01f){float outer=opacity;opacity*=up;iconButton(Action::Pin,0xe718,88,cy,14,32,ui.pinned?white:secondary,ui.pinned);opacity=outer;}
  bool silent=wasMuted[0]||volume<=0;
  bool over=hit(Action::Audio,across-68,cy-22,44,44);
  if(over||ui.mix)dot(across-46,cy,20,white,over?.15f:.1f);
  speaker(across-46,cy,19,ui.p(Level),silent,over||ui.mix?white:secondary);
  float mix=ease(ui.p(Mix),.25f,1);
  if(mix>.01f){
   float outer=opacity,vy=cy+45;opacity*=mix;
   if(hit(Action::Quiet,32,vy-15,30,30))dot(47,vy,14,white,.14f);
   speaker(47,vy,14,0,true,wasMuted[0]?white:secondary);
   range(74,vy,across-148,wasMuted[0]?0.f:ui.p(Level)/100,Action::Sound,true);
   if(hit(Action::Loud,across-62,vy-15,30,30))dot(across-47,vy,14,white,.14f);
   speaker(across-47,vy,15,100,false,secondary);
   devices(vy+45,across);
   opacity=outer;
  }
 });
 gliding=false;
}
static void files(float w,float h){
 float p=ease(ui.p(Files),.22f,1)*ease(h,64,150),k=std::clamp(w/filesW,.55f,1.02f);if(std::abs(k-1)<.002f)k=1;
 reveal(p,k,filesW/2,0,w/2,0,[&]{
  if(dragOver){
   box(20,20,filesW-40,164,24,0xff101a30);border(20,20,filesW-40,164,24,0xff75baff,1.5f);
   tray(filesW/2,86,44,0xff9cc9ff);text(L"Drop on Shelf",40,136,filesW-80,16,white,1);
   return;
  }
  text(L"Shelf",edge+4,37,120,16);
  if(shelf.size()>4){
   iconButton(Action::PageLeft,0xe76b,filesW-78,37,12,28,shelfFirst?white:secondary);
   iconButton(Action::PageRight,0xe76c,filesW-44,37,12,28,shelfFirst+4<shelf.size()?white:secondary);
  }
  size_t n=std::min<size_t>(4,shelf.size());
  for(size_t i=0;i<n&&shelfFirst+i<shelf.size();i++){
   float x=edge+i*102;int index=int(shelfFirst+i);auto& item=shelf[index];
   bool hot=hit(Action::File,x,66,94,108,index);
   if(hot)box(x,66,94,108,18,white,.09f);
   if(item.icon)image(item.icon,x+21,80,52,7,false);
   else glyph(0xe8a5,x+47,106,34);
   text(item.name,x+8,152,78,12.5f,white,1);
   if(hot||active(Action::Remove,index)){
    hit(Action::Remove,x+62,66,32,32,index);
    dot(x+79,81,10,0xff4a4a50);glyph(0xe711,x+79,81,9);
   }
  }
  float x=edge+n*102,width=filesW-edge-x,cx=x+width/2;
  if(hit(Action::Add,x,66,width,108))box(x,66,width,108,18,white,.09f);
  border(x,66,width,108,18,white,1,.2f);
  glyph(0xe710,cx,107,19,white);
  text(n?L"Add files":L"Drop files here or click to add",x+10,137,width-20,13.5f,secondary,1);
 });
}
// "cove", written as one pen line. Original lettering: a start point and cubic curves, baseline at 0,
// small letters 41 units tall. Drawn with round ends and a light slant.
struct Pen{D2D1_POINT_2F from,a,b,to;float begin,length,steps[17];}; // One curve and its arc length at 16 steps.
static const std::vector<Pen>& lettering(){
 static const float curves[][6]={
  36.5f,-37.f,30.f,-41.5f,22.f,-41.5f,9.f,-41.5f,1.f,-31.f,1.f,-19.f,
  1.f,-7.5f,8.5f,0.f,20.f,0.f,37.f,0.f,57.7f,-21.52f,70.65f,-35.43f,
  73.86f,-38.88f,78.2f,-41.f,83.f,-41.f,93.f,-41.f,101.f,-31.8f,101.f,-20.5f,
  101.f,-9.2f,93.f,0.f,83.f,0.f,73.f,0.f,65.f,-9.2f,65.f,-20.5f,
  65.f,-31.8f,73.f,-41.f,83.f,-41.f,92.f,-41.f,95.f,-34.f,103.f,-34.f,
  109.f,-34.f,109.f,-41.f,115.f,-41.f,123.f,-41.f,121.f,-28.f,123.f,-17.f,
  124.5f,-7.f,126.f,0.f,131.f,0.f,138.f,0.f,145.f,-17.f,148.f,-29.f,
  150.f,-37.f,150.f,-42.f,154.f,-42.f,159.f,-42.f,156.f,-33.f,162.f,-28.f,
  166.f,-25.f,171.f,-24.f,177.f,-24.f,189.f,-24.f,198.f,-28.f,198.f,-34.5f,
  198.f,-39.f,193.f,-41.5f,188.f,-41.5f,177.f,-41.5f,169.f,-31.f,169.f,-19.f,
  169.f,-7.5f,177.f,0.f,189.f,0.f,204.f,0.f,217.f,-10.f,227.f,-24.f
 };
 static std::vector<Pen> line;if(!line.empty())return line;
 auto slanted=[](float x,float y){return Point2F(x-y*.2f,y);};
 auto pen=slanted(37,-29);float total=0;
 for(auto& c:curves){
  Pen n{pen,slanted(c[0],c[1]),slanted(c[2],c[3]),slanted(c[4],c[5]),total,0,{}};auto last=pen;
  for(int k=1;k<=16;k++){
   float t=k/16.f,u=1-t,a=u*u*u,b=3*u*u*t,d=3*u*t*t,e=t*t*t;
   auto q=Point2F(a*n.from.x+b*n.a.x+d*n.b.x+e*n.to.x,a*n.from.y+b*n.a.y+d*n.b.y+e*n.to.y);
   n.length+=hypotf(q.x-last.x,q.y-last.y);n.steps[k]=n.length;last=q;
  }
  total+=n.length;pen=n.to;line.push_back(n);
 }
 return line;
}
// A steady hand: the pen gets up to speed quickly, keeps it, and eases off at the last stroke.
static float penProgress(float u){
 constexpr float up=.07f,down=.24f,top=1/(1-up/2-down/2);u=sat(u);
 if(u<up)return top*u*u/(2*up);
 if(u<1-down)return top*(u-up/2);
 float left=1-u;return 1-top*left*left/(2*down);
}
// The first part of the word, from 0 to 1. Returns where the pen is.
static D2D1_POINT_2F signature(float cx,float cy,float part,float shown){
 constexpr float scale=.94f;
 auto& line=lettering();float reach=(line.back().begin+line.back().length)*part;
 float ox=cx-118*scale,oy=cy+21*scale;auto tip=Point2F(ox+line[0].from.x*scale,oy+line[0].from.y*scale);
 if(reach<=0)return tip;
 ComPtr<ID2D1PathGeometry> geo;ComPtr<ID2D1GeometrySink> sink;
 if(FAILED(d2->CreatePathGeometry(&geo))||FAILED(geo->Open(&sink)))return tip;
 auto place=[&](D2D1_POINT_2F p){return Point2F(ox+p.x*scale,oy+p.y*scale);};
 auto between=[](D2D1_POINT_2F p,D2D1_POINT_2F q,float t){return Point2F(p.x+(q.x-p.x)*t,p.y+(q.y-p.y)*t);};
 sink->BeginFigure(place(line[0].from),D2D1_FIGURE_BEGIN_HOLLOW);
 for(auto& c:line){
  float left=reach-c.begin;if(left<=.01f)break;
  if(left>=c.length){tip=place(c.to);sink->AddBezier(BezierSegment(place(c.a),place(c.b),tip));continue;}
  // The pen is somewhere on this curve: split it exactly there.
  int k=1;while(k<16&&c.steps[k]<left)k++;
  float t=(k-1+(left-c.steps[k-1])/std::max(.001f,c.steps[k]-c.steps[k-1]))/16;
  auto p1=between(c.from,c.a,t),m=between(c.a,c.b,t),p2=between(c.b,c.to,t),q1=between(p1,m,t),q2=between(m,p2,t);
  tip=place(between(q1,q2,t));sink->AddBezier(BezierSegment(place(p1),place(q1),tip));break;
 }
 sink->EndFigure(D2D1_FIGURE_END_OPEN);
 if(SUCCEEDED(sink->Close())&&shown>.004f)canvas->DrawGeometry(geo.Get(),brush(white,shown),7.9f*scale,stroke.Get());
 return tip;
}
void greeting(float cx,float cy,float t){
 float shown=ui.reduce?ease(t,.2f,.6f):1;shown*=1-ease(t,float(restUntil),float(fadedAt));
 signature(cx,cy,ui.reduce?1:penProgress((t-float(penDown))/float(penTime)),shown);
}
// Light that travels with the pen.
static void glow(D2D1_POINT_2F at,float r,DWORD c,float alpha){
 if(alpha*opacity<.004f)return;
 auto tone=[&](float a){return ColorF(c&0xffffff,a*alpha*opacity);};
 D2D1_GRADIENT_STOP stops[]={{0,tone(1)},{.35f,tone(.42f)},{.7f,tone(.09f)},{1,tone(0)}};
 ComPtr<ID2D1GradientStopCollection> list;ComPtr<ID2D1RadialGradientBrush> fill;
 if(SUCCEEDED(canvas->CreateGradientStopCollection(stops,4,&list))&&SUCCEEDED(canvas->CreateRadialGradientBrush(RadialGradientBrushProperties(at,Point2F(0,0),r,r),list.Get(),&fill)))
  canvas->FillEllipse(Ellipse(at,r,r),fill.Get());
}
// The word fills with ink while Cove is being installed. t is the install clock, in seconds.
void installing(float cx,float cy,float t,float shown,float label){
 float outer=opacity,part=penProgress((t-float(inkFrom))/float(inkTime)),done=ease(t,float(tickFrom),float(tickFrom)+.3f);
 opacity=outer*shown;
 // The finished word takes one small breath.
 float breath=ui.reduce?0:ease(t,float(tickFrom)-.1f,float(tickFrom)+.12f)*(1-ease(t,float(tickFrom)+.12f,float(tickFrom)+.62f)),k=1+.035f*breath;
 Matrix3x2F before;canvas->GetTransform(&before);canvas->SetTransform(Matrix3x2F::Scale(k,k,Point2F(cx,cy))*before);
 if(!ui.reduce)glow(signature(cx,cy,part,0),44,0xff8f8bff,.62f*ease(t,float(inkFrom),float(inkFrom)+.35f)*(1-done));
 signature(cx,cy,part,1);canvas->SetTransform(before);
 float y=cy+59;
 auto name=ui.copy?L"Updating Cove":L"Installing Cove",end=ui.copy?L"Updated":L"Installed";
 float leave=1-ease(done,0,.5f),come=ease(done,.4f,1);
 opacity=outer*label*leave;if(leave>.01f)text(name,cx-120,y,240,14.5f,secondary,1,false);
 opacity=outer*label*come;
 if(come>.01f){
  float wide=ceilf(measure(end,14.5f))+2,x=cx-(wide+20)/2,drawn=ease(t,float(tickFrom)+.12f,float(tickFrom)+.42f);
  float first=sat(drawn/.35f),second=sat((drawn-.35f)/.65f);
  if(first>0)line(x,y+.6f,x+4.2f*first,y+.6f+4.2f*first,2.3f,green);
  if(second>0)line(x+4.2f,y+4.8f,x+4.2f+8.2f*second,y+4.8f-9.6f*second,2.3f,green);
  text(end,x+20,y,wide+4,14.5f,white);
 }
 opacity=outer;
}
// w and k are the current pill width and content scale, for text that follows the moving edges.
static void eventContent(const View& v,float p,float h,float w,float k){
 float y=h/2,wide=float(v.width),end=wide-alertEnd,outer=opacity;
 if(v.style==Hello){greeting(wide/2,helloWord-wordShift*ui.p(Dock),float((nowMs()-ui.eventTime)*.001*ui.speed()));return;}
 // The label settles first, the value a moment later.
 float second=outer*ease(p,.22f,1);
 if(v.style==Song){
  // The cover is not drawn here: it stays on screen from the small island. See drawScenes().
  float left=wide/2+(labelStart(v)-w/2)/k,right=wide/2+(w/2-alertEnd)/k;
  text(v.title,left,y,v.lead,alertText);
  opacity=second;if(v.trail>0)text(v.value,right-v.trail,y,v.trail,alertText,accent(),2);
  opacity=outer;return;
 }
 if(v.meter>=0){
  float n=v.audio?ui.p(Level):ui.p(Light);
  if(v.audio)speaker(alertIcon+1,y,17.5f,n,n<.5f,white);else sun(alertIcon,y,18.5f,n,white);
  text(v.title,alertLabel,y,v.lead,alertText);
  opacity=second;slider(end-108,y,108,n/100,7,v.audio?ui.p(Stretch):0);opacity=outer;return;
 }
 DWORD tint=v.style==Battery?v.tint:white;
 if(v.glyph==0xe778)handset(alertIcon,y,17,hangUp,true);
 else if(v.glyph==0xe995||v.glyph==0xe74f)speaker(alertIcon+1,y,17.5f,100,v.glyph==0xe74f,tint);
 else glyph(v.style==Accessory&&v.audio?0xe7f6:v.glyph,alertIcon,y,17,tint);
 text(v.title,alertLabel,y,v.lead,alertText);
 opacity=second;
 if(v.percent>=0&&v.percent<=100){
  float x=end-27,pc=v.percent*.01f;
  if(!ui.reduce&&!testing)pc*=1-powf(1-sat(float((nowMs()-ui.eventTime)*ui.speed()/960.)),3.f);
  text(std::to_wstring(v.percent)+L"%",x-68,y,60,alertText,white,2);
  border(x,y-6,24,12,3.8f,white,1.1f,.55f);
  box(x+2,y-4,std::max(2.f,pc*20),8,2.1f,v.style==Accessory?(v.percent<=20?red:done):v.tint);
  box(x+25.4f,y-2.1f,1.7f,4.2f,.85f,white,.55f);
 }else if(v.style!=Battery&&!v.value.empty())text(v.value,end-v.trail,y,v.trail,alertText,v.tint,2);
 opacity=outer;
}
static void eventPanel(const View& v,float amount,float w,float h){
 bool hello=v.style==Hello;
 float p=ease(amount,.12f,1)*(hello?ease(h,54,94):1-ease(h,60,110));
 if(v.style==Song)p*=ease(w/float(v.width),.7f,.95f);
 float tall=hello?helloTall:v.meter>=0?42.f:44.f,k=hello?std::clamp(h/tall,.6f,1.03f):.9f+.1f*p;if(std::abs(k-1)<.002f)k=1;
 reveal(p,k,v.width*.5f,tall/2,w/2,h/2,[&]{eventContent(v,p,tall,w,k);});
}
// The Shelf badge pulls away from the pill like a drop: joined by a neck that thins, then lets go.
void drawBadge(float w,float distance){
 float x=w-19,t=distance/48.f;
 dot(x+distance,19,19,black);
 float neck=17*(1-ease(t,.42f,1.f));
 if(neck>.3f&&distance>2){
  ComPtr<ID2D1PathGeometry> geo;ComPtr<ID2D1GeometrySink> sink;
  if(SUCCEEDED(d2->CreatePathGeometry(&geo))&&SUCCEEDED(geo->Open(&sink))){
   float reach=std::min(11.f,distance*.5f),lip=sqrtf(361-reach*reach),mid=x+distance/2,pull=2*neck-lip;
   sink->BeginFigure(Point2F(x+reach,19-lip),D2D1_FIGURE_BEGIN_FILLED);
   sink->AddQuadraticBezier(QuadraticBezierSegment(Point2F(mid,19-pull),Point2F(x+distance-reach,19-lip)));
   sink->AddLine(Point2F(x+distance-reach,19+lip));
   sink->AddQuadraticBezier(QuadraticBezierSegment(Point2F(mid,19+pull),Point2F(x+reach,19+lip)));
   sink->EndFigure(D2D1_FIGURE_END_CLOSED);
   if(SUCCEEDED(sink->Close())&&neck>.6f)canvas->FillGeometry(geo.Get(),brush(black));
  }
 }
 reveal(ease(t,.5f,.98f),1,0,0,0,0,[&]{
  tray(x+distance,14.5f,16,white,2);text(std::to_wstring(shelf.size()),x+distance-12,28,24,9.5f,secondary,1);
 });
 if(t>.8f)hit(Action::ShowShelf,w-38+distance,0,38,38);
}
// A gear with eight teeth.
static void gear(float x,float y,float s,DWORD c){
 float a=s/20;canvas->DrawEllipse(Ellipse(Point2F(x,y),4.7f*a,4.7f*a),brush(c),2.7f*a);
 for(int i=0;i<8;i++){float u=cosf(i*.785398f),v=sinf(i*.785398f);line(x+u*6*a,y+v*6*a,x+u*7.7f*a,y+v*7.7f*a,2.7f*a,c);}
}
// Call, Music, Shelf and Settings, on glass beside the open panel. The highlight slides between them.
void drawTabs(float w,float h){
 float p=ease(ui.p(Tabs),.3f,1);if(p<.012f||ui.changing()){hideGlass();return;}
 struct Tab_{int id;const wchar_t* name;float icon,at=0,width=0;};
 std::vector<Tab_> tabs;if(ui.inCall())tabs.push_back({2,L"Call",14});
 tabs.push_back({0,L"Music",10});tabs.push_back({1,L"Shelf",16});tabs.push_back({3,L"Settings",15});
 auto count=std::to_wstring(shelf.size());bool filled=!shelf.empty();
 float chip=filled?std::max(19.f,measure(count,11)+11):0,full=3;
 for(auto& t:tabs){t.at=full;t.width=15+t.icon+8+measure(t.name,13.5f)+(t.id==1&&filled?8+chip+8:16);full+=t.width;}
 full+=3;
 float cx=w/2,top=ui.low?-tabGap-tabH+(1-p)*16:h+tabGap-(1-p)*16,k=.9f+.1f*p;
 bool glass=glassReady();
 float s=ui.scale,ox=panelAt.x,oy=panelAt.y;
 tabsAt={ox+(cx-full*k/2)*s,oy+(top+tabH*(1-k)/2)*s,full*k*s,tabH*k*s,p};
 float left=cx-full/2,last=float(tabs.size()-1),spot=std::clamp(ui.p(Tab),-.04f,last+.04f);
 int here=std::clamp(int(floorf(spot)),0,int(tabs.size())-2);float part=spot-here;
 auto &from=tabs[here],&to=tabs[here+1];
 // Labels are registered in panel coordinates, so clicks land where they are seen.
 bool over[4]{};for(auto& t:tabs)over[t.id]=hit(Action::Switch,left+t.at,top-2,t.width,tabH+4,t.id);
 int open=ui.page()?3:ui.files?1:ui.callPane()?2:0;
 reveal(p,k,full/2,tabH/2,cx,top+tabH/2,[&]{
  box(0,0,full,tabH,tabH/2,glass?0xff120c1e:0xff1c1a22,glass?.66f:.97f);
  border(.5f,.5f,full-1,tabH-1,tabH/2-.5f,white,1,.16f);
  box(from.at+(to.at-from.at)*part,3,from.width+(to.width-from.width)*part,tabH-6,tabH/2-3,white,.2f);
  float y=tabH/2;
  for(auto& t:tabs){
   DWORD c=open==t.id||over[t.id]?white:0xffc9c6d2;float x=t.at+15;
   if(t.id==2)handset(x+7,y,14.5f,phoneGreen);
   if(t.id==1)tray(x+8,y,16.5f,c,2);
   if(t.id==3)gear(x+7,y,16,c);
   if(t.id==0)triangle(x+5,y,c);
   text(t.name,x+t.icon+8,y,measure(t.name,13.5f)+3,13.5f,c);
   if(t.id==1&&filled){float at=t.at+t.width-8-chip;box(at,y-9.5f,chip,19,9.5f,black,.38f);text(count,at,y,chip,11,white,1);}
  }
 });
}
void drawScenes(float w,float h,float){
 if(!ui.changing()){
  if(ui.big())hit(Action::Empty,0,0,w,h);
  else if(!ui.reading())hit(Action::Live,0,0,w,h);
 }
 float a=sat(ui.p(Artwork)),g=ui.p(Grow),lift=ui.p(Lift),read=sat(ui.p(Readout)),m=ui.p(Morph);
 // The cover never leaves: it rests in the island, turns round beside a lyric, and grows into the open player.
 // During the song pop-up it holds its place and grows a little, while the bars make way.
 float song=current.style==Song?sat(ui.p(Alert)):0;
 float side=22+(38-16*m)*g+3*lift+4*song+6*read,left=14+12*g-6*read,top=8+(18-2*m)*g+lift*.5f+song;
 float settle=.86f+.14f*a;
 reveal(a,settle,w/2,h/2,w/2,h/2,[&]{record(left,top,side,side*(.27f-.03f*g+.23f*read));});
 // Above the lyrics the playback buttons take the place of the bars.
 reveal(a*(1-ease(song,0,.55f))*(1-ease(m*g,0,.4f)),settle,w/2,h/2,w/2,h/2,[&]{
  float mid=std::min(w-28-12*g-2*read,playerW-40+600*(1-sat(g))),y=top+side/2;
  // On the small island the bars turn into the Shelf tray under the pointer. Open, the switcher does that job.
  bool resting=!ui.big()&&!ui.reading(),hover=resting&&std::abs(ui.mouseX-mid)<23&&std::abs(ui.mouseY-y)<22;
  if(hover||(!ui.song.available&&g<.5f&&!ui.reading()))tray(mid,y,18,hover?white:secondary);
  else{
   waveform(mid,y,.86f+.2f*g);
   if(canvas==root.Get()&&opacity>.99f)wave={true,mid,y,.86f+.2f*g};
  }
  if(resting&&!ui.changing())hit(Action::Switch,w-50,0,50,h,1);
 });
 player(w,h);files(w,h);words(w,h);if(flying())flight();smallCall(w,h);callPanel(w,h);drawPages(w,h);
 eventPanel(ui.before,ui.p(Old),w,h);
 // The setup page keeps the word that the greeting has just written.
 if(!(ui.sheet==Sheet::Setup&&current.style==Hello&&!ui.alert))eventPanel(current,ui.p(Alert),w,h);
}
}
