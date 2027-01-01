// The film itself, at 120 beats a minute: a bar is two seconds, a beat is half a second.
double fromStill=0,toStill=999;
constexpr DWORD ice=0xffffffff,night=0xff0b0b10;
struct Mood{DWORD c[4];};
constexpr Mood dawn{{0x5b4bd6,0xff8a6a,0xffb877,0x9a5be6}},rose{{0xff3d77,0xff8a3c,0x8a2be8,0xff5f9e}},sea{{0x00b7c2,0x1467ff,0x0b2f9a,0x36e0c8}},
 violet{{0x5b35ff,0x9a4dff,0x2a1aa8,0xc06bff}},paper{{0xffffff,0xdfe6f7,0xf2f0fb,0xd3def5}},leaf{{0x10b981,0x7be04a,0x046b57,0x35d08f}},
 amber{{0xffa31a,0xff5a1f,0xd42a10,0xffcf4a}},sky{{0xdcecff,0xa9ccff,0xf4f8ff,0x86b4ff}},moss{{0x0c7a43,0x21c066,0x063d2c,0x5fe08a}},ink{{0x141430,0x1d1a45,0x0c0c1c,0x261c50}};
void wear(Look& l,const Mood& a,float level=1){for(int i=0;i<4;i++)l.c[i]=a.c[i];l.level=level;}
void wear(Look& l,const Mood& a,const Mood& b,float x,float level){for(int i=0;i<4;i++)l.c[i]=blend(a.c[i],b.c[i],sat(x))&0xffffff;l.level=level;}
float fit(const wstring& s,float most,float view,float weight=700){return std::min(most,.80f*view*16/9/wide_(s,1,weight));}

double penAt(double t){
 if(t<4.8)return std::clamp(penDown+(t-.7)/2.8*penTime,.001,double(restUntil));
 if(t>45.9)return std::clamp(penDown+(t-46.05)/1.2*penTime,.001,double(restUntil));
 return 0;
}
double pace(double t){return t>39.9&&t<46?1.4:1;}
double detail(double){return 1.12;}
Tex low_;
void prepare(){
 const int W=upright?1080 : ::W,H=upright?1920 : ::H;if(upright){stage.open(W,H);paintScenery(W,H,.5625f,1205);}else paintScenery(); // A display standing on its side has a taller piece of the bay.
 for(int bottom=0;bottom<2;bottom++){
  memcpy(stage.px,scenery.data(),scenery.size()*4);constexpr float s=1.5f;
  stage.draw([&]{
   float top=bottom?H-48*s:0;canvas->FillRectangle(rect(0,top,W,48*s),brush(0xff1e1c3c,.42f));canvas->FillRectangle(rect(0,bottom?top:48*s-1,W,1),brush(white,.14f));
   int i=0;for(DWORD c:{0xff8fb2ff,0xffffbd74,0xff7edba6,0xffff8fa6,0xffcbaaff}){if(upright&&i>2)break;float x=(16+i++*42)*s;box(x,top+10*s,28*s,28*s,8*s,c,.94f);box(x,top+10*s,28*s,14*s,8*s,white,.13f);}
   text(L"10:24",W-88*s,top+24*s,72*s,13.5f*s,white,2,false,.94f);
  });
  for(int y=0;y<H;y++)for(int x=0;x<W;x++){ // Rounded like a display.
   float r=26,dx=std::max({r-x-.5f,x+.5f-(W-r),0.f}),dy=std::max({r-y-.5f,y+.5f-(H-r),0.f}),a=sat(r+.5f-hypotf(dx,dy));if(a>=1)continue;auto& p=stage.px[y*W+x];
   p=DWORD(a*255)<<24|DWORD((p>>16&255)*a)<<16|DWORD((p>>8&255)*a)<<8|DWORD((p&255)*a);
  }
  upload(bottom?low_:wall_,stage.px,W*4,W,H);
 }
 for(int i=0;i<3;i++){auto p=sheetOfPaper(i);upload(papers[i],p->data.data(),p->width*4,p->width,p->height);}
 // Where the pen is, followed the way a camera operator would: a little late, and never jerky.
 D2D1_POINT_2F raw[720];for(int i=0;i<720;i++){ink_.draw([&]{greeting(0,0,float(penAt(i/60.)));});raw[i]=penTip;if(i/60.>4.6)raw[i]=raw[i-1];}
 float x=raw[42].x,y=raw[42].y,X=x,Y=y;for(int i=0;i<720;i++){x+=(raw[i].x-x)*.13f;y+=(raw[i].y-y)*.10f;X+=(x-X)*.13f;Y+=(y-Y)*.10f;tips[i]={X,Y};}
 for(int i=0;i<720;i++)nib[i]=raw[i];
}
void newSong(){
 Music song;song.source=L"Film";song.title=L"Low Tide Lanterns";song.artist=L"Mira Vale";song.art=otherCover();song.available=song.playing=song.seekable=true;song.duration=204;song.position=12;song.timestamp=nowMs();
 ui.playingDemo=false;loadTrack(std::move(song));ui.playingDemo=true;
}
void songAt(double p){ui.song.position=p;ui.song.timestamp=nowMs();}
void calm(){ // Back to the small island, at once.
 if(ui.alert)dismissEvent(true);ui.alert=ui.expanded=ui.files=ui.mix=ui.routes=ui.lyrics=ui.pinned=ui.split=ui.callOpen=ui.peek=false;ui.sheet=Sheet::None;dragOver=false;applyLine(true);plan(true);
}
struct Cue{double at;std::function<void()> act;};
void cue(double t){
 static size_t next=0;static const std::vector<Cue> cues={
  {3.0,[]{ui.needsSetup=false;greet();}},{5.75,[]{dismissEvent();}},
  {8.90,[]{expand(false);}},{10.0,[]{pressMedia(Control::Toggle);}},{10.5,[]{pressMedia(Control::Toggle);}},{11.0,[]{newSong();}},
  {12.85,[]{grab(Action::Seek);}},{13.70,[]{grab(Action::None);}},
  {14.5,[]{calm();ui.pinned=true;ui.lyrics=true;songAt(100);
    ui.lines={{99,L"Lanterns on the water"},{101.5,L"Drifting out of sight"},{102.5,L"Hold the quiet with me"},{103.5,L"Till the tide is light"},{104.5,L"Every little ember"},{106.5,L"Finds another shore"}};ui.line=-1;applyLine(true);plan(true);}},
  {17.95,[]{ui.pinned=false;expand(false);ui.lyrics=true;plan();}},
  {20.6,[]{calm();volume=30;}},{21.98,[]{bluetooth(true,L"My earbuds",82,true);}},{22.98,[]{power(1,64);}},
  {24.6,[]{calm();}},{24.88,[]{expand(false);ui.mix=true;setExampleOutputs(-4);outputs[1].name=L"My earbuds";plan();}},{25.45,[]{ui.routes=true;plan();}},{26.40,[]{chooseOutput(1);}},{27.20,[]{outputDone(true,outputAttempt());}},
  {28.5,[]{calm();}},{28.92,[]{dropHint(true);}},
  {30.42,[]{dragOver=false;shelfAdd({L"C:\\Film\\Trip plan.pdf",L"C:\\Film\\Sunset.jpg",L"C:\\Film\\Notes.txt"});for(size_t i=0;i<shelf.size()&&i<3;i++)shelf[i].icon=sheetOfPaper(int(i));resetImages();}},{31.35,[]{collapse();}},
  {32.6,[]{shelf.clear();calm();ui.callDemo=true;CallState s;s.app=CallApp::Meet;s.started=nowMs()-126600;s.mic=true;setCall(s);plan(true);}},{34.25,[]{expand(false);}},{35.0,[]{ui.call.muted=true;}},
  {35.95,[]{ui.callDemo=false;setCall({});dismissEvent(true);calm();}},
  {39.0,[]{dock(true);}},{39.98,[]{ui.low=false;auto& d=ui.motion[Dock];d.goal=0;d.snap();calm();}},
  {40.0,[]{View v;v.title=ui.song.title;v.value=ui.song.artist;v.style=Song;show(std::move(v));}},{40.5,[]{dismissEvent(true);expand(false);}},{41.0,[]{ui.lyrics=true;plan();}},{41.5,[]{ui.pinned=true;collapse();}},
  {42.0,[]{ui.pinned=ui.lyrics=false;applyLine(true);level(true,72,40);}},{42.5,[]{bluetooth(true,L"My earbuds",82,true);}},{43.0,[]{dismissEvent(true);setExampleOutputs(4);outputs[1].name=L"My earbuds";expand(false);ui.mix=ui.routes=true;plan();}},
  {43.5,[]{shelfAdd({L"C:\\Film\\Trip plan.pdf",L"C:\\Film\\Sunset.jpg",L"C:\\Film\\Notes.txt"});for(size_t i=0;i<shelf.size()&&i<3;i++)shelf[i].icon=sheetOfPaper(int(i));resetImages();}},
  {44.0,[]{ui.expanded=ui.files=false;ui.callDemo=true;CallState s;s.app=CallApp::Meet;s.started=nowMs()-131000;s.mic=true;setCall(s);}},{44.45,[]{shelf.clear();}},{44.5,[]{expand(false);}},
  {45.0,[]{ui.callOpen=false;ui.callDemo=false;ui.call.app=CallApp::None;ui.starts=true;openSheet(Sheet::Settings);ui.starts=true;ui.knob[OptStart].goal=1;ui.knob[OptStart].snap();}},{45.5,[]{collapse();}},{46.1,[]{calm();}},
 };
 while(next<cues.size()&&cues[next].at<=t+1e-9)cues[next++].act();
 if(ui.alert&&current.style==Hello&&t<5.7)ui.eventTime=nowMs()-2600; // The word is already written and stays.
 if(t>12.9&&t<13.7){float e=smooth(t,12.9,13.65);songAt(14+118*e);}
 for(int i=0;i<7;i++){double at=21.02+i*.085;if(std::abs(t-at)<.5/fps){float was=volume;volume+=6;level(true,volume,was);}}
}
const wchar_t* flashes[12]={L"Songs",L"Music",L"Lyrics",L"Lyrics",L"Volume",L"Battery",L"Speakers",L"Files",L"Calls",L"Calls",L"Yours",L""};
void standing(double t,Shotlist& s);
void direct(double t,Shotlist& s){
 if(upright){standing(t,s);return;}
 auto& c=s.cam;auto& L=s.look;float tall=ui.p(Height);
 if(t<8){                                                                                      // It writes its name, and becomes the island.
  float back=smooth(t,2.75,4.45),rise=smooth(t,4.45,5.5),fall=smooth(t,5.7,6.5),dive=quickIn(t,7.35,7.95);auto tip=tips[std::clamp(int(t*60),0,719)];
  wear(L,ink,dawn,rise,blend_(.55f*smooth(t,.2,2.2),1.0f,rise));L.spot=blend_(1,.42f,rise);L.bloom=blend_(.62f,.22f,rise);
  c.x=blend_(tip.x,0,back);c.y=blend_(blend_(tip.y,0,back),-7,fall);c.view=blend_(blend_(56,262,back)*(1-.05f*float(t-4.4)*float(t>4.4)),7,dive);c.y=blend_(c.y,-26,dive);c.yaw=blend_(-24,0,back);c.pitch=blend_(11,0,back);c.roll=blend_(-3,0,back);c.aperture=blend_(7,0,back);
  if(t<4.75){Item w;w.kind=Letters;w.tex=&word_;w.w=240;w.h=80;w.alpha=smooth(t,.3,.8)*(1-unit(t,4.6,4.75));w.gain=1.12f;w.p[0]=float((t-3.5)*1.1-.15);w.p[3]=1.1f;s.items.push_back(w);
   float lit=unit(t,.45,.8)*(1-smooth(t,3.3,3.9));auto n=nib[std::clamp(int(t*60),0,719)];s.items.push_back(flare(n.x,n.y,-1,64,0xff8ea2ff,1.15f*lit,7));s.items.push_back(flare(n.x,n.y,-1,20,0xffffffff,1.5f*lit,9));}
  if(t>4.45)island(s,0,blend_(-72,-45,fall),0,0xffffb27a,.55f*rise*(1-fall*.5f),.5f*rise,float((t-4.6)*.7-.2),unit(t,4.45,4.6));
  title(s,t,6.2,7.28,L"This is Cove.",0,35,46,ice,700,0,float((t-6.4)*1.3));
  L.black=std::max(1-unit(t,0,.25),unit(t,7.88,7.95));return;
 }
 auto hero=[&](float x,float y,float view,float yaw,float pitch){c.x=x;c.y=y;c.view=view;c.yaw=yaw;c.pitch=pitch;};
 auto card=[&](double at,const wchar_t* line,DWORD tint,float size=120){ // One thought, full size.
  c.view=300*(1-.03f*float(t-at));title(s,t,at,at+.80,line,0,0,fit(line,size,300),tint);L.flash=.22f*(1-quickOut(t,at,at+.3));
 };
 if(t<14){                                                                                     // Music.
  wear(L,rose);
  if(t<9.02){card(8,L"It plays.",ice,150);return;}
  if(t<11.5){float in=quickOut(t,9.0,10.6),drift=float(t-9.0);hero(0,112,blend_(420,300,in)-drift*5,blend_(-46,-17,in)+drift*3.4f,blend_(16,7,in));island(s,0,0,0,0xffff6f91,.35f,.6f,float((t-9.1)*.55-.1));return;}
  if(t<12.75){float u=unit(t,11.5,12.75);hero(152,56,blend_(50,41,u),blend_(34,17,u),-7);c.aperture=5;island(s,0,0,0,0xff48d7c4,.3f,.5f,blend_(.2f,1.1f,u));return;}
  float u=unit(t,12.75,14),e=smooth(t,12.9,13.65);hero(blend_(-104,34,e),108,blend_(98,86,u),blend_(-32,-19,u),9);c.aperture=5;island(s,0,0,0,0xff48d7c4,.3f,.5f,blend_(0,.9f,u));return;
 }
 if(t<20){                                                                                     // Lyrics.
  wear(L,sea);
  if(t<15){card(14,L"It sings along.",ice);return;}
  if(t<18){float u=unit(t,15,18),in=quickOut(t,15,16);hero(0,23,blend_(330,232,in)-u*16,blend_(28,12,in)-u*20,blend_(10,4,in));c.aperture=6;
   const double at[]={14.6,16,17,18};const wchar_t* lines[]={L"Lanterns on the water",L"Drifting out of sight",L"Hold the quiet with me"};
   for(int i=0;i<3;i++){float a=quickOut(t,at[i],at[i]+.7)*(1-unit(t,at[i+1]-.05,at[i+1]+.22));auto o=letters(type(lines[i]),float(110-(t-at[i])*46),i==1?-62.f:88.f,190,104,ice,.42f*a);o.soft=7*(1-a);s.items.push_back(o);}
   island(s,0,0,0,0xff3fe0d0,.4f,.55f,blend_(-.1f,1.1f,u));return;}
  float u=unit(t,18,20),in=quickOut(t,18,19.2);hero(blend_(60,196,in)+u*14,108,blend_(400,262,in)-u*22,blend_(44,24,in)-u*9,8);c.aperture=5;c.focus=-20;island(s,0,0,0,0xff3fe0d0,.35f,.6f,blend_(.2f,1.2f,u));return;
 }
 if(t<24){                                                                                     // Alerts: a new world for each.
  if(t<21){wear(L,violet);card(20,L"It keeps you posted.",ice);return;}
  int k=std::min(2,int(t-21));double a=21+k;float in=quickOut(t,a,a+.75),u=float(t-a);const Mood* worlds[]={&violet,&paper,&leaf};wear(L,*worlds[k]);const float yaw[]={-20,18,-14},pitch[]={6,-9,11};
  hero(0,21,blend_(300,226,in)-u*10,yaw[k]*(1.5f-.75f*in)+u*4,pitch[k]);island(s,0,0,0,0xffffffff,k==1?0:.22f,k==1?.42f:.6f,blend_(-.1f,1.0f,unit(t,a,a+1)));L.flash=.12f*(1-quickOut(t,a,a+.25));return;
 }
 if(t<28){                                                                                     // Speakers.
  wear(L,amber);
  if(t<25){card(24,L"It follows your sound.",ice);return;}
  if(t<26.25){float in=quickOut(t,25,26.1);hero(0,tall*.5f+14,tall*1.16f+96,blend_(44,19,in)-float(t-25)*3,blend_(12,6,in));island(s,0,0,0,0xffffc24a,.35f,.6f,float((t-25)*.7));return;}
  if(t<27.3){float u=unit(t,26.25,27.3);hero(blend_(-2,8,u),318,blend_(212,186,u),blend_(-24,-11,u),7);c.aperture=5;island(s,0,0,0,0xffffc24a,.3f,.5f,blend_(.1f,1.1f,u));return;}
  float in=quickOut(t,27.3,28);hero(0,tall*.5f+14,blend_(300,tall*1.16f+90,in),blend_(-24,-9,in),5);island(s,0,0,0,0xffffc24a,.35f,.6f,float((t-27.3)*1.2));return;
 }
 if(t<32){                                                                                     // Files, out of thin air.
  wear(L,sky);
  if(t<29){card(28,L"It holds on to things.",night);return;}
  float in=quickOut(t,29,30.2),out=smooth(t,31.2,31.95);hero(0,blend_(112,19,out),blend_(blend_(450,352,in)-float(t-29)*7,190,out),blend_(blend_(34,12,in)-float(t-29)*9,0,out),blend_(blend_(17,8,in),2,out));island(s,0,0,0,0,0,.5f,float((t-29)*.5-.1));
  for(int i=0;i<3;i++){double land=30.0+i*.16;float e=1-std::pow(1-unit(t,land-.95,land),3.2f),gone=unit(t,30.42,30.52);if(t<land-.95||gone>=1)continue;
   const float sx[]={-330,120,390},sy[]={330,430,250},sr[]={-62,38,71};Item p;p.tex=&papers[i];p.x=blend_(sx[i],-209+102.f*i,e);p.y=blend_(sy[i],106,e)-60*sinf(3.14159f*e);p.z=blend_(-560,-5,e);p.w=p.h=52;p.rz=sr[i]*(1-e);p.ry=(1-e)*80*(i-1.f);p.rx=(1-e)*-50;p.alpha=1-gone;
   Item q=p;q.kind=Shade;float grow=16;q.w+=2*grow;q.h+=2*grow;q.y+=8;q.z=-3;q.p[0]=q.p[1]=.16f;q.p[2]=grow;q.p[3]=5;q.u1=0;q.tint=0xff000000;q.alpha=.55f*e*(1-gone);s.items.push_back(q);s.items.push_back(p);}
  return;
 }
 if(t<36){                                                                                     // Calls.
  wear(L,moss);
  if(t<33){card(32,L"It takes calls.",ice,140);return;}
  if(t<34.2){float u=unit(t,33,34.2);hero(blend_(70,84,u),19,blend_(74,58,u),blend_(30,13,u),-6);c.aperture=5;island(s,0,0,0,0xff62f08c,.35f,.5f,blend_(.2f,1.1f,u));return;}
  float in=quickOut(t,34.2,35.1);hero(0,60,blend_(350,276,in)-float(t-34.2)*7,blend_(-34,-13,in)+float(t-34.2)*4,blend_(12,5,in));island(s,0,0,0,0xff62f08c,.4f,.6f,float((t-34.2)*.6));return;
 }
 if(t<40){                                                                                     // The empty middle of the taskbar.
  wear(L,ink,.7f);L.spot=.8f;L.bloom=.26f;
  if(t<37.15){const wchar_t* line=L"It lives where nothing else does.";c.view=300-6*float(t-36);title(s,t,36.02,36.95,line,0,0,fit(line,80,300),ice,700,0,float((t-36.3)*1.5));return;}
  float out=smooth(t,37.1,38.45),low=ui.p(Dock);hero(0,blend_(16,355,out),blend_(70,840,out)-float(t-38)*6*float(t>38),blend_(-26,0,out),blend_(16,0,out));c.aperture=blend_(3,0,out);
  s.items.push_back(flare(0,355,60,2300,0xff4b46b8,.55f*out,3.2f));
  for(int k=0;k<2;k++){Item w;w.tex=k?&low_:&wall_;w.y=355;w.w=1280;w.h=720;w.z=1+(k?0:.4f);w.alpha=k?ease(low,.15f,.85f):1;s.items.push_back(w);}
  island(s,0,0,0,0,0,.5f,float((t-37)*.5));
  title(s,t,38.25,38.92,L"Top.",0,340,250,ice);title(s,t,39.02,39.78,L"Or bottom.",0,340,210,ice);
  L.black=1-unit(t,37.15,37.3);if(t>39.86){L.flash=unit(t,39.86,40)*.6f;}return;
 }
 if(t<46){                                                                                     // Everything, once more, on every beat.
  int k=std::min(11,int((t-40)*2));double a=40+k*.5;float in=quickOut(t,a,a+.34),u=float(t-a)*2;const Mood* worlds[]={&rose,&rose,&sea,&sea,&violet,&leaf,&amber,&sky,&moss,&moss,&violet,&ink};wear(L,*worlds[k]);bool light=k==7;
  float view=std::max({286.f,tall*1.30f+40,ui.p(Width)*.635f});bool big=tall>150&&tall<330;float room=ease(tall,120,190)*(1-ease(tall,300,360));view*=1+.13f*room;hero(0,tall*.5f+(ui.big()?14:0)-34*room,view*(1.07f-.07f*in),(k%2?7.f:-7.f)*(1-.45f*u),4);
  if(*flashes[k]){float size=std::min(300.f,.98f*(view+70)*16/9/wide_(flashes[k],1));auto o=letters(type(flashes[k]),0,big?-size*.05f:c.y,120,size*(1.10f-.10f*in),light?night:ice,.97f*unit(t,a,a+.05));o.soft=5*(1-in);s.items.push_back(o);}
  island(s,0,0,0,0,0,.8f,u*1.1f-.1f);L.flash=.16f*(1-in);if(k==11){L.black=quickIn(t,45.5,45.96);c.view*=1-.75f*quickIn(t,45.5,46);}return;
 }
 // One word, one line, one address.
 wear(L,ink,.8f*smooth(t,46,47.4));L.spot=1;L.bloom=.34f;float slow=float(t-46);c.view=322-slow*2.6f;c.y=14;c.pitch=2*(1-smooth(t,46,50));
 {Item w;w.kind=Letters;w.tex=&word_;w.w=240*1.12f;w.h=80*1.12f;w.y=-22;w.gain=1.08f;w.p[0]=float((t-48.3)*1.0);w.p[3]=1.5f;s.items.push_back(w);}
 title(s,t,47.45,99,L"One small island.",0,50,31,ice,600);
 {float a=smooth(t,48.9,49.6),b=smooth(t,49.15,49.85);s.items.push_back(letters(type(L"For Windows",500),0,92+4*(1-a),0,12.5f,0xffa7a7b6,a));s.items.push_back(letters(type(L"github.com/6e747475/cove",600),0,111+4*(1-b),0,14.5f,ice,b));}
 L.black=smooth(t,52.7,53.8);L.flash=.42f*(1-quickOut(t,46,46.28));
}
