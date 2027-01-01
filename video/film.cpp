// Makes Cove's demo video. The island in every frame is the real one: the app's own code draws it, its
// buttons are pressed with real clicks, and only the clock is replaced, so each frame lands exactly on time.
// Songs, files and devices are invented. Nothing on the desktop is recorded, and no setting is changed.
#include "kit.hpp"
namespace {
constexpr double bar=60/108.*4; // Every scene starts on a bar of the music.
constexpr double bars=30;
bool sheet=false;int frame=0;FILE* log_=nullptr;

// ---- Picture -------------------------------------------------------------------------------------------
void shade(float left,float top,float w,float h,float s,float strength){
 if(strength<.01f)return;
 int m=int(34*s),drop=int(9*s),pw=int(w),ph=int(h),x0=int(left)-m,y0=int(top)-m+drop;float r=std::min({h*.5f,w*.5f,42*s}),hx=pw*.5f-r,hy=ph*.5f-r,reach=float(m),inner=reach*.45f;
 for(int y=std::max(0,y0);y<std::min(H,y0+ph+2*m);y++){
  float dy=std::abs(y-y0+.5f-(ph+2*m)*.5f)-hy;auto row=stage.px+size_t(y)*W;
  for(int x=std::max(0,x0);x<std::min(W,x0+pw+2*m);x++){
   float dx=std::abs(x-x0+.5f-(pw+2*m)*.5f)-hx,d=dx>0&&dy>0?sqrtf(dx*dx+dy*dy)-r:std::max(dx,dy)-r,t=sat((reach-d)/(reach+inner));if(t<=0)continue;
   int k=256-int(t*t*t*.5f*strength*256);DWORD p=row[x];row[x]=0xff000000|((p&0xff00ff)*k>>8&0xff00ff)|((p&0xff00)*k>>8&0xff00);
  }
 }
}
void island(){
 int left=pixelBounds.left,top=pixelBounds.top;
 for(int y=0;y<int(pxH);y++){
  int Y=top+y;if(Y<0||Y>=H)continue;auto from=reinterpret_cast<DWORD*>(bits)+size_t(y)*capW,to=stage.px+size_t(Y)*W;
  for(int x=0;x<int(pxW);x++){
   int X=left+x;if(X<0||X>=W)continue;DWORD s=from[x],a=s>>24;if(!a)continue;if(a==255){to[X]=s;continue;}
   DWORD d=to[X],k=256-a-(a>>7);to[X]=0xff000000|std::min<DWORD>(255,(s>>16&255)+((d>>16&255)*k>>8))<<16|std::min<DWORD>(255,(s>>8&255)+((d>>8&255)*k>>8))<<8|std::min<DWORD>(255,(s&255)+((d&255)*k>>8));
  }
 }
}

// ---- Things in the frame -------------------------------------------------------------------------------
double now(){return frame/double(fps);}
struct Caption{wstring title,note;double from,to;float y;};
std::vector<Caption> captions;
void say(const wstring& title,const wstring& note,double seconds,float y=806){
 double begin=now();if(!captions.empty()&&captions.back().to>begin-.1){captions.back().to=std::min(captions.back().to,begin+.3);begin+=.22;}
 captions.push_back({title,note,begin,now()+seconds,y});
}
Spring lens;
struct Pointer{double x=1180,y=1180,fx=0,fy=0,tx=0,ty=0,from=0,to=0;Spring shown,press;} hand;
struct Carried{ImagePtr icon;float dx,dy,turn;};
std::vector<Carried> carried;
Spring dim;double cardAt=-1;
void drawPointer(){
 float a=float(hand.shown.x);if(a<.01f)return;
 float k=1.95f*(1-.13f*float(hand.press.x)),x=float(hand.x),y=float(hand.y);
 for(auto& c:carried){canvas->SetTransform(Matrix3x2F::Rotation(c.turn,Point2F(x+c.dx,y+c.dy)));image(c.icon,x+c.dx-62,y+c.dy-62,124,0,false);}
 canvas->SetTransform(Matrix3x2F::Scale(k,k)*Matrix3x2F::Translation(x,y));
 ComPtr<ID2D1PathGeometry> geo;ComPtr<ID2D1GeometrySink> sink;d2->CreatePathGeometry(&geo);geo->Open(&sink);
 sink->BeginFigure(Point2F(0,0),D2D1_FIGURE_BEGIN_FILLED);
 for(auto p:{Point2F(0,17.4f),Point2F(4.1f,13.6f),Point2F(6.9f,19.9f),Point2F(9.7f,18.7f),Point2F(6.95f,12.5f),Point2F(12.4f,12.3f)})sink->AddLine(p);
 sink->EndFigure(D2D1_FIGURE_END_CLOSED);sink->Close();
 canvas->SetTransform(Matrix3x2F::Scale(k,k)*Matrix3x2F::Translation(x,y+3));canvas->DrawGeometry(geo.Get(),brush(black,.16f*a),4,stroke.Get());
 canvas->SetTransform(Matrix3x2F::Scale(k,k)*Matrix3x2F::Translation(x,y));
 canvas->DrawGeometry(geo.Get(),brush(0xff17171b,a),2.6f,stroke.Get());canvas->FillGeometry(geo.Get(),brush(white,a));
 canvas->SetTransform(Matrix3x2F::Identity());
}
// A plain stand-in for the taskbar, so it is clear where Cove sits. No real icons or names.
void taskbar(float s){
 for(int low=0;low<2;low++){
  float a=float(low?ui.p(Dock):1-ui.p(Dock));a=ease(a,.35f,.95f);if(a<.01f)continue;
  float h=48*s,top=low?H-h:0;canvas->FillRectangle(rect(0,top,W,h),brush(0xff1e1c3c,.34f*a));canvas->FillRectangle(rect(0,low?top:h-1,W,1),brush(white,.13f*a));
  int i=0;for(DWORD c:{0xff8fb2ff,0xffffbd74,0xff7edba6,0xffcbaaff}){float x=(16+i++*42)*s;box(x,top+10*s,28*s,28*s,8*s,c,.92f*a);box(x,top+10*s,28*s,14*s,8*s,white,.13f*a);}
  text(L"10:24",W-88*s,top+24*s,72*s,13.5f*s,white,2,false,.92f*a);
 }
}
void compose(){
 float s=float(lens.x),t=float(now());memcpy(stage.px,scenery.data(),scenery.size()*4);
 stage.draw([&]{
  for(int i=0;i<16;i++){ // Glints on the water.
   float y=horizon+16+i*i*1.35f,phase=t*(.7f+.05f*i)+i*2.4f,a=std::max(0.f,sinf(phase));float w=(14+4.f*i)*(.5f+.5f*a),x=sunX+sinf(i*4.7f)*(10+3.4f*i);
   canvas->FillEllipse(Ellipse(Point2F(x,y),w,1.1f+.12f*i),brush(0xffffe6c4,.38f*a));
  }
  taskbar(s);
 });
 float w=ui.p(Width)*s,h=ui.p(Height)*s;shade(panelAt.x,panelAt.y,w,h,s,ease(ui.p(Height),44,120));island();
 stage.draw([&]{
  for(auto& c:captions){
   float in=ease(t,float(c.from),float(c.from)+.55f),out=1-ease(t,float(c.to)-.35f,float(c.to)),a=in*out;if(a<.01f)continue;
   float y=c.y+16*(1-in)-8*(1-out);
   for(int k=0;k<2;k++){DWORD color=k?white:0xff17153a;float o=k?1.f:.38f,dy=k?0.f:3.f;
    text(c.title,120,y+dy,W-240,74,color,1,true,a*o,104);text(c.note,120,y+76+dy,W-240,33,color,1,false,a*o*(k?.86f:1));}
  }
  drawPointer();
  float d=float(dim.x);if(d>.004f)canvas->FillRectangle(rect(0,0,W,H),brush(0xff131230,d));
  if(cardAt>=0){
   float e=t-float(cardAt);canvas->SetTransform(Matrix3x2F::Scale(2.7f,2.7f)*Matrix3x2F::Translation(W/2,392));greeting(0,0,std::min(e,float(restUntil)));canvas->SetTransform(Matrix3x2F::Identity());
   float a=ease(e,2.0f,2.7f),b=ease(e,2.5f,3.2f);
   text(L"Music, lyrics, files and calls in one small island.",160,566+14*(1-a),W-320,38,white,1,false,a*.92f);
   text(L"For Windows",160,742+14*(1-b),W-320,27,white,1,true,b*.62f);text(L"github.com/6e747475/cove",160,796+14*(1-b),W-320,38,white,1,true,b);
  }
  float begin=1-ease(t,0,.9f),end=ease(t,float(bars*bar)-1.0f,float(bars*bar)-.1f);if(begin+end>.004f)canvas->FillRectangle(rect(0,0,W,H),brush(black,begin+end));
 });
}

// ---- Music: a small original piece, made from sine tones, for this video ---------------------------------
std::vector<short> music(){
 constexpr int rate=48000;size_t n=size_t(bars*bar*rate);std::vector<float> l(n+rate*4),r(n+rate*4),wetL(l.size()),wetR(l.size());
 auto hz=[](int note){return 440*std::pow(2,(note-69)/12.);};
 struct Chord{int bass;int notes[4];};
 const Chord loop[4]={{38,{62,65,69,76}},{34,{62,65,70,77}},{41,{60,65,69,76}},{36,{62,64,67,74}}}; // Dm9, Bbmaj7, Fmaj7, Cadd9
 const double beat=bar/4;
 auto tone=[&](double at,double length,double f,double gain,double pan,double attack,double decay,double bright,double wet){
  size_t a=size_t(at*rate),count=size_t((length+.02)*rate);
  for(size_t i=0;i<count&&a+i<l.size();i++){
   double t=i/double(rate),env=std::min(1.,t/attack)*(decay>0?std::exp(-t/decay):1)*std::clamp((length-t)/std::min(.6,length*.4),0.,1.);
   double x=6.283185307*f*t,v=std::sin(x)+bright*(.42*std::sin(2*x)*std::exp(-t*2)+.16*std::sin(3*x)*std::exp(-t*5)+.07*std::sin(5.01*x)*std::exp(-t*9));v*=env*gain;
   l[a+i]+=float(v*(1-pan)*.9);r[a+i]+=float(v*(1+pan)*.9);wetL[a+i]+=float(v*wet*(1-pan*.5));wetR[a+i]+=float(v*wet*(1+pan*.5));
  }
 };
 std::mt19937 dice(11);std::uniform_real_distribution<double> any(-1,1);
 for(int b=0;b<int(bars);b++){
  auto& c=loop[b%4];double at=b*bar;bool last=b>=int(bars)-2,open=b<3,rest=b>=25&&b<27;
  if(last&&b>int(bars)-2)break;
  double hold=last?bar*2:bar*1.12;auto& chord=last?loop[2]:c;
  for(int k=0;k<4;k++)for(double detune:{-.0016,.0019})tone(at,hold,hz(chord.notes[k])*(1+detune),.021,k*.24-.36+detune*60,.5,0,.18,.9);   // pad
  tone(at,hold,hz(chord.bass),open?.05:.085,0,.04,last?2.4:1.7,.35,.1);                                                              // bass
  if(last){for(int k=0;k<4;k++)tone(at+k*.09,bar*1.8,hz(chord.notes[k]+12),.05,k*.3-.45,.004,1.5,.6,.9);continue;}
  static const int walk[8]={0,2,1,3,2,1,3,2};
  for(int i=0;i<8;i++){ // plucked eighths, thinner at the start and in the quiet passage
   if((open||rest)&&i%2)continue;
   int note=chord.notes[walk[(i+b*3)%8]]+12;tone(at+i*beat/2+any(dice)*.004,1.1,hz(note),(i%4?.03:.042)*(open?.8:1),any(dice)*.45,.003,.32,.75,.75);
  }
  if(!open&&!rest)for(int i=0;i<4;i++){ // a soft kick, and a brushed shaker once things are moving
   size_t a=size_t((at+i*beat)*rate);double phase=0;
   for(size_t k=0;k<size_t(.26*rate);k++){double t=k/double(rate);phase+=6.283185307*(46+74*std::exp(-t*34))/rate;float v=float(std::sin(phase)*std::exp(-t*15)*.17*(i%2?.62:1));l[a+k]+=v;r[a+k]+=v;}
   if(b>=6)for(int e=0;e<2;e++){size_t s=size_t((at+(i+e*.5)*beat)*rate);double low=0;for(size_t k=0;k<size_t(.07*rate);k++){double t=k/double(rate),x=any(dice);low+=(x-low)*.35;float v=float((x-low)*std::exp(-t*62)*std::min(1.,t*400)*(e?.026:.013));l[s+k]+=v*.8f;r[s+k]+=v*1.15f;}}
  }
 }
 // A small room: four combs and two all-passes per side.
 auto room=[&](std::vector<float>& in,std::vector<float>& out,int shift){
  std::vector<float> sum(in.size());
  for(int d:{1557,1617,1491,1422}){d=int((d+shift)*1.9);std::vector<float> line_(d);float low=0;size_t p=0;for(size_t i=0;i<in.size();i++){float y=line_[p];low+=(y-low)*.55f;line_[p]=in[i]+low*.80f;sum[i]+=y*.25f;p=(p+1)%d;}}
  for(int d:{225,556}){d+=shift;std::vector<float> line_(d);size_t p=0;for(auto& v:sum){float y=line_[p]-.5f*v;line_[p]=v+.5f*y;v=y;p=(p+1)%d;}}
  for(size_t i=0;i<in.size();i++)out[i]+=sum[i]*.55f;
 };
 room(wetL,l,0);room(wetR,r,23);
 float top=0;for(size_t i=0;i<n;i++)top=std::max({top,std::abs(l[i]),std::abs(r[i])});float gain=.62f/std::max(.01f,top);
 std::vector<short> out(n*2);
 for(size_t i=0;i<n;i++){double t=i/double(rate),fade=std::min(1.,t/.8)*std::clamp((bars*bar-t)/2.2,0.,1.);
  auto fit=[&](float v){return short(std::tanh(v*gain*1.15)*fade*32000);};out[i*2]=fit(l[i]);out[i*2+1]=fit(r[i]);}
 return out;
}

Movie full,compact_;
std::vector<short> track_;

// ---- Time ------------------------------------------------------------------------------------------------
void place(){ui.scale=float(lens.x);ui.x=W/2.f;ui.y=5*ui.scale;ui.floor=H-5*ui.scale;}
void tick(){
 double dt=1./fps;filmClock+=1000*dt;lens.step(dt);hand.shown.step(dt);hand.press.step(dt);dim.step(dt);
 if(now()<hand.to){double u=std::clamp((now()-hand.from)/(hand.to-hand.from),0.,1.);u=u*u*u*(u*(6*u-15)+10);hand.x=hand.fx+(hand.tx-hand.fx)*u;hand.y=hand.fy+(hand.ty-hand.fy)*u;}else if(hand.to>0){hand.x=hand.tx;hand.y=hand.ty;}
 for(auto& q:ui.motion)q.step(dt);
 for(auto& q:ui.knob)q.step(dt);
 applyLine();place();
 bool seen=hand.shown.x>.5;ui.mouseX=seen?float(hand.x-panelAt.x)/ui.scale:-1;ui.mouseY=seen?float(hand.y-panelAt.y)/ui.scale:-1;
 if(!ui.expanded&&!ui.alert&&!ui.reading()){bool over=seen&&hitTest(ui.mouseX,ui.mouseY).action!=Action::None;if(over!=ui.peek&&!ui.pressed){ui.peek=over;plan();}}
 ui.hot=hitTest(ui.mouseX,ui.mouseY);render();
 bool wanted=!sheet||frame%24==0;
 if(wanted)compose();
 if(sheet&&wanted){wchar_t name[40];swprintf_s(name,L"shots/%05d.bmp",frame);if(auto f=_wfopen(name,L"wb")){BITMAPFILEHEADER top{0x4d42,DWORD(54+W*H*4),0,0,54};BITMAPINFOHEADER info{sizeof(info),W,-H,1,32,BI_RGB,0,0,0,0,0};fwrite(&top,14,1,f);fwrite(&info,40,1,f);fwrite(stage.px,4,W*H,f);fclose(f);}}
 if(!sheet){
  // Both files are written on their own threads while the next frame is already being drawn.
  static std::vector<DWORD> copy(W*H),little(1280*720);static std::future<void> jobs[2];
  for(auto& j:jobs)if(j.valid())j.get();
  copy.assign(stage.px,stage.px+W*H);int index=frame;
  auto sound=[index](Movie& m){size_t at=size_t(index)*800;if((at+800)*2<=track_.size())m.put(m.audio,3200,LONGLONG(at)*10000000/48000,166667,[&](BYTE* out){memcpy(out,track_.data()+at*2,3200);});};
  jobs[0]=std::async(std::launch::async,[=]{full.picture(copy.data(),index);sound(full);});
  jobs[1]=std::async(std::launch::async,[=]{
   for(int y=0;y<720;y++)for(int x=0;x<1280;x++){ // 3 to 2, each new pixel averaged from the four around its center.
    int X=std::min((x*3+1)/2,W-2),Y=std::min((y*3+1)/2,H-2);auto p=copy.data()+Y*W+X;DWORD a=p[0],b=p[1],c=p[W],d=p[W+1];
    DWORD rb=(((a&0xff00ff)+(b&0xff00ff)+(c&0xff00ff)+(d&0xff00ff)+0x20002)>>2)&0xff00ff,g=(((a>>8&255)+(b>>8&255)+(c>>8&255)+(d>>8&255)+2)>>2)<<8;little[y*1280+x]=0xff000000|rb|g;
   }
   compact_.picture(little.data(),index);sound(compact_);
  });
  if(frame==int(std::lround(bars*bar*fps))-1)for(auto& j:jobs)j.get();
 }
 frame++;
}
void go(double seconds){int until=int(std::lround((now()+seconds)*fps));while(frame<until)tick();}
void toBar(double n){int until=int(std::lround(n*bar*fps));if(frame>until&&log_)fprintf(log_,"late for bar %.1f by %.2f s\n",n,(frame-until)/double(fps));while(frame<until)tick();}
void moveTo(double x,double y,double seconds){hand.fx=hand.x;hand.fy=hand.y;hand.tx=x;hand.ty=y;hand.from=now();hand.to=now()+seconds;}
void show_(bool on){hand.shown.set(on,14,1);}
void press(){ // What a mouse button does, through the app's own message handling.
 hand.press.set(1,40,1);go(.09);LPARAM at=MAKELPARAM(int((ui.mouseX+pad)*ui.scale),int((ui.mouseY+pad+ui.above)*ui.scale));
 SendMessageW(window,WM_LBUTTONDOWN,MK_LBUTTON,at);place();go(.05);SendMessageW(window,WM_LBUTTONUP,0,at);place();hand.press.set(0,22,.8);
}
bool aim(Action a,int index,double seconds){
 for(auto it=ui.hits.rbegin();it!=ui.hits.rend();++it)if(it->action==a&&it->index==index){moveTo(panelAt.x+(it->x+it->w*(a==Action::Device?.6f:.5f))*ui.scale,panelAt.y+(it->y+it->h/2)*ui.scale,seconds);return true;}
 if(log_)fprintf(log_,"%.2f s: nothing to click for action %d:%d\n",now(),int(a),index);return false;
}
void click(Action a,int index=-1,double seconds=.55){if(aim(a,index,seconds)){go(seconds+.05);press();}}
void away(){moveTo(1330,930,.7);}

// ---- Invented things ---------------------------------------------------------------------------------------
void nextSong(){
 Music song;song.source=L"Film";song.title=L"Low Tide Lanterns";song.artist=L"Mira Vale";song.art=otherCover();song.available=song.playing=song.seekable=true;song.duration=204;song.position=0;song.timestamp=nowMs();
 ui.playingDemo=false;loadTrack(std::move(song));ui.playingDemo=true;
 ui.lines={{6,L"Lanterns on the water"},{9.6,L"Drifting out of sight"},{12.2,L"Hold the quiet with me"},{14.8,L"Till the tide is light"},{17.4,L"Every little ember"},{20,L"Finds another shore"},{22.6,L"I will still remember"},{25.2,L"What the evening's for"}};ui.line=-1;applyLine(true);
}
void story(){
 // 1. It writes its name.
 go(.7);greet();go(3.0);say(L"Meet Cove",L"A small island at the edge of your screen",3.6);go(greetingEnds-3.0);dismissEvent();go(.35);lens.set(2,4.2,1);toBar(3);
 // 2. The player.
 show_(true);moveTo(995,300,.01);go(.02);moveTo(960-70,54,.8);go(.85);press();say(L"Your music, always close",L"Works with the player you already use",5.0);go(1.0);
 click(Action::Play,-1,.6);go(.75);press();go(.45);click(Action::Seek,-1,.55);go(.7);away();go(.7);collapse();toBar(6);
 // 3. A new song.
 show_(false);lens.set(2.5,6,1);go(.12);nextSong();say(L"New song? It says hello",L"Cover, title and artist, then it steps aside",3.9);go(3.6);dismissEvent();toBar(8);
 // 4. Lyrics.
 lens.set(1.9,5,1);ui.song.position=11.4;ui.song.timestamp=nowMs();ui.line=-1;applyLine(true);show_(true);moveTo(1100,330,.01);go(.02);moveTo(890,52,.6);go(.65);press();go(.55);
 click(Action::Pin,1,.5);say(L"Lyrics, right on time",L"Synced line by line",4.0);away();go(3.55);click(Action::Pin,-1,.65);lens.set(2.6,5,1);say(L"Or just the line you're on",L"Lyrics Mode keeps it in the island",5.0);away();go(.7);show_(false);toBar(13);
 // 5. Small news.
 ui.pinned=ui.lyrics=false;applyLine(true);plan();lens.set(2.5,5,1);go(.25);volume=36;say(L"The little things, done nicely",L"Volume, battery, Bluetooth and more",6.0);
 for(int i=0;i<7;i++){float was=volume;volume+=4;level(true,volume,was);place();go(.13);}go(.95);dismissEvent();go(.38);
 bluetooth(true,L"My earbuds",82,true);go(1.75);dismissEvent();go(.38);power(1,64);go(1.6);dismissEvent();toBar(16);
 // 6. Where it plays.
 lens.set(1.62,5,1);setExampleOutputs(-4);outputs[1].name=L"My earbuds";show_(true);moveTo(1120,330,.01);go(.02);moveTo(900,46,.55);go(.6);press();go(.5);
 click(Action::Audio,-1,.45);say(L"Choose where it plays",L"Even earbuds that aren't connected yet",5.0,900);go(.42);click(Action::Output,-1,.4);go(.5);click(Action::Device,1,.45);go(1.15);outputDone(true,outputAttempt());moveTo(1420,860,.7);go(.95);collapse();toBar(19);
 // 7. The Shelf.
 lens.set(1.9,5,1);ImagePtr papers[]={sheetOfPaper(0),sheetOfPaper(1),sheetOfPaper(2)};
 hand.x=1500;hand.y=980;carried={{papers[2],70,62,9},{papers[1],34,44,-4},{papers[0],0,30,-13}};moveTo(1500,980,.01);say(L"Park files on the Shelf",L"Drop them now, drag them out later",5.5);go(.1);moveTo(1010,250,1.05);go(.75);
 dropHint(true);place();go(.85);carried.clear();dragOver=false;shelfAdd({L"C:\\Film\\Trip plan.pdf",L"C:\\Film\\Sunset.jpg",L"C:\\Film\\Notes.txt"});for(size_t i=0;i<shelf.size()&&i<3;i++)shelf[i].icon=papers[i];resetImages();place();away();go(1.75);collapse();go(.9);toBar(21.5);
 // 8. Calls.
 shelf.clear();ui.split=false;ui.callDemo=true;show_(false);{CallState s;s.app=CallApp::Meet;s.started=nowMs()-128000;s.mic=true;setCall(s);}
 lens.set(2.3,5,1);say(L"Calls stay within reach",L"For Zoom and Google Meet",5.7);go(2.2);show_(true);moveTo(1150,360,.01);go(.02);moveTo(960,56,.6);go(.65);press();go(.85);click(Action::CallMute,-1,.55);go(1.3);away();go(.5);collapse();go(.15);
 ui.callDemo=false;setCall({});dismissEvent(true);plan();toBar(24.5);
 // 9. Top or bottom.
 lens.set(1.75,5,1);moveTo(900,46,.5);go(.55);press();go(.45);click(Action::Switch,3,.4);go(.35);say(L"Top or bottom",L"It fits wherever your taskbar is",3.9,232);captions.back().from+=.75;click(Action::Option,OptLow*16+1,.45);go(1.75);show_(false);go(.35);collapse();toBar(27);
 // 10. Name and address.
 dim.set(.84,5,1);go(.55);cardAt=now();toBar(bars);
}
}
void film(){
 sheet=GetEnvironmentVariableW(L"COVE_SHEET",nullptr,0)>0;log_=_wfopen(L"film.log",L"w");
 ui.past={};ui.song={};setExampleTrack();filmTrack();ui.pinned=ui.expanded=ui.files=ui.lyrics=ui.mix=ui.split=ui.alert=ui.reduce=ui.callOpen=ui.low=false;ui.sheet=ui.shown=Sheet::None;shelf.clear();ui.clipUntil=0;volume=36;wasMuted[0]=wasMuted[1]=false;
 stage.open(W,H);paintScenery();lens.x=lens.goal=2.7;place();applyLine(true);plan(true);
 if(!sheet){track_=music();if(auto f=_wfopen(L"music.raw",L"wb")){fwrite(track_.data(),2,track_.size(),f);fclose(f);}MFStartup(MF_VERSION);full.open(L"cove-demo.mp4",W,H,9000000);compact_.open(L"cove-demo-small.mp4",1280,720,900000);fprintf(log_,"encoders ready: %d %d\n",full.ok,compact_.ok);}
 story();
 if(!sheet){bool a=full.close(),b=compact_.close();fprintf(log_,"written: %d %d\n",a,b);MFShutdown();}
 fprintf(log_,"%d frames, %.2f s\n",frame,now());fclose(log_);
}
