// The same film for a phone, 9:16. The timing, light and colors are shared with shots.hpp; the framing is its own:
// each line lands in the middle, then rises and stays above the island, so the film also reads without sound.
void headline(Shotlist& s,double t,double from,double up,double until,std::initializer_list<const wchar_t*> lines,DWORD tint,float most=172,float to=-385){
 if(t<from-.02||t>until+.4)return;
 float size=most;for(auto l:lines)size=std::min(size,610/wide_(l,1));
 float rise=smooth(t,up-.46,up+.06),k=blend_(1,.68f,rise),middle=(lines.size()-1)/2.f;size_t first=s.items.size();int n=0;
 for(auto l:lines){title(s,t,from+n*.10,until+n*.03,l,0,(n-middle)*size*.98f,size,tint);n++;}
 for(size_t i=first;i<s.items.size();i++){auto& o=s.items[i];o.still=true;o.x*=k;o.y=o.y*k+to*rise;o.z*=4*k;o.w*=k;o.h*=k;o.soft*=k;}
}
void standing(double t,Shotlist& s){
 auto& c=s.cam;auto& L=s.look;float tall=ui.p(Height),wide=ui.p(Width);
 auto frame=[&](float x,float y,float across,float yaw,float pitch,float down=0){c.view=across*16/9;c.x=x;c.y=y-down*c.view;c.yaw=yaw;c.pitch=pitch;}; // across: how much fits in the width. down: lower on the screen.
 auto land=[&](double at){c.view=300;L.flash=.22f*(1-quickOut(t,at,at+.3));};
 if(t<8){                                                                                      // It writes its name, and becomes the island.
  float back=smooth(t,2.75,4.45),rise=smooth(t,4.45,5.5),fall=smooth(t,5.7,6.5),dive=quickIn(t,7.35,7.95);auto tip=tips[std::clamp(int(t*60),0,719)];
  wear(L,ink,dawn,rise,blend_(.55f*smooth(t,.2,2.2),1.0f,rise));L.spot=blend_(1,.42f,rise);L.bloom=blend_(.62f,.22f,rise);
  c.x=blend_(tip.x,0,back);c.y=blend_(tip.y,0,back);c.view=blend_(blend_(92,590,back)*(1-.05f*float(t-4.4)*float(t>4.4)),12,dive);c.y=blend_(c.y,-52,dive);c.yaw=blend_(-24,0,back);c.pitch=blend_(11,0,back);c.roll=blend_(-3,0,back);c.aperture=blend_(7,0,back);
  if(t<4.75){Item w;w.kind=Letters;w.tex=&word_;w.w=240;w.h=80;w.alpha=smooth(t,.3,.8)*(1-unit(t,4.6,4.75));w.gain=1.12f;w.p[0]=float((t-3.5)*1.1-.15);w.p[3]=1.1f;s.items.push_back(w);
   float lit=unit(t,.45,.8)*(1-smooth(t,3.3,3.9));auto n=nib[std::clamp(int(t*60),0,719)];s.items.push_back(flare(n.x,n.y,-1,64,0xff8ea2ff,1.15f*lit,7));s.items.push_back(flare(n.x,n.y,-1,20,0xffffffff,1.5f*lit,9));}
  if(t>4.45)island(s,0,blend_(-72,-74,fall),0,0xffffb27a,.55f*rise*(1-fall*.5f),.5f*rise,float((t-4.6)*.7-.2),unit(t,4.45,4.6));
  title(s,t,6.2,7.28,L"This is",0,18,72,ice,700,0,float((t-6.4)*1.3));title(s,t,6.3,7.30,L"Cove.",0,88,72,ice,700,0,float((t-6.5)*1.3));
  L.black=std::max(1-unit(t,0,.25),unit(t,7.88,7.95));return;
 }
 if(t<14){                                                                                     // Music.
  wear(L,rose);
  if(t<9){land(8);headline(s,t,8,9,11.2,{L"It plays."},ice);return;}
  if(t<11.5){float in=quickOut(t,9.0,10.6),drift=float(t-9.0);frame(0,tall/2,blend_(620,wide*1.10f,in)-drift*7,blend_(-46,-17,in)+drift*3.4f,blend_(16,7,in),.05f);island(s,0,0,0,0xffff6f91,.35f,.6f,float((t-9.1)*.55-.1));headline(s,t,8,9,11.2,{L"It plays."},ice);return;}
  if(t<12.75){float u=unit(t,11.5,12.75);frame(152,56,blend_(66,54,u),blend_(34,17,u),-7);c.aperture=5;island(s,0,0,0,0xff48d7c4,.3f,.5f,blend_(.2f,1.1f,u));return;}
  float u=unit(t,12.75,14),e=smooth(t,12.9,13.65);frame(blend_(-104,34,e),108,blend_(92,80,u),blend_(-32,-19,u),9);c.aperture=5;island(s,0,0,0,0xff48d7c4,.3f,.5f,blend_(0,.9f,u));return;
 }
 if(t<20){                                                                                     // Lyrics.
  wear(L,sea);
  if(t<15){land(14);headline(s,t,14,15,19.72,{L"It sings",L"along."},ice);return;}
  if(t<18){float u=unit(t,15,18),in=quickOut(t,15,16);frame(0,tall/2,blend_(470,wide*1.12f,in)-u*16,blend_(28,12,in)-u*20,blend_(10,4,in),.03f);c.aperture=3;
   const double at[]={14.6,16,17,18};const std::array<const wchar_t*,3> lines[]={{L"Lanterns",L"on the",L"water"},{L"Drifting",L"out of",L"sight"},{L"Hold the",L"quiet",L"with me"}};
   for(int i=0;i<3;i++)for(int k=0;k<3;k++){double a=at[i]+k*.12;float in_=quickOut(t,a,a+.7)*(1-unit(t,at[i+1]-.05,at[i+1]+.2));auto o=letters(type(lines[i][k]),0,175+k*112.f+34*(1-quickOut(t,a,a+.7)),0,122,ice,.50f*in_);o.still=true;o.soft=9*(1-in_);s.items.push_back(o);}
   island(s,0,0,0,0xff3fe0d0,.4f,.55f,blend_(-.1f,1.1f,u));headline(s,t,14,15,19.72,{L"It sings",L"along."},ice);return;}
  float u=unit(t,18,20),in=quickOut(t,18,19.2);frame(blend_(-178,182,smooth(t,18.55,19.6)),tall/2,blend_(620,415,in)-u*14,blend_(34,-13,smooth(t,18,19.9)),blend_(12,5,in),.06f);island(s,0,0,0,0xff3fe0d0,.35f,.6f,blend_(.2f,1.2f,u));headline(s,t,14,15,19.72,{L"It sings",L"along."},ice);return;
 }
 if(t<24){                                                                                     // Alerts: a new world for each.
  if(t<21){wear(L,violet);land(20);headline(s,t,20,21,23.72,{L"It keeps",L"you posted."},ice,172,-300);return;}
  int k=std::min(2,int(t-21));double a=21+k;float in=quickOut(t,a,a+.75),u=float(t-a);const Mood* worlds[]={&violet,&paper,&leaf};wear(L,*worlds[k]);const float yaw[]={-20,18,-14},pitch[]={6,-9,11};
  frame(0,tall/2,blend_(500,wide*1.12f,in)-u*8,yaw[k]*(1.5f-.75f*in)+u*4,pitch[k],.05f);island(s,0,0,0,0xffffffff,k==1?0:.22f,k==1?.42f:.6f,blend_(-.1f,1.0f,unit(t,a,a+1)));L.flash=.12f*(1-quickOut(t,a,a+.25));headline(s,t,20,21,23.72,{L"It keeps",L"you posted."},k==1?night:ice,172,-300);return;
 }
 if(t<28){                                                                                     // Speakers.
  wear(L,amber);auto say=[&]{headline(s,t,24,25,27.72,{L"It follows",L"your sound."},ice);};
  if(t<25){land(24);say();return;}
  if(t<26.25){float in=quickOut(t,25,26.1);frame(0,tall/2,blend_(640,wide*1.10f,in),blend_(44,19,in)-float(t-25)*3,blend_(12,6,in),.07f);island(s,0,0,0,0xffffc24a,.35f,.6f,float((t-25)*.7));say();return;}
  if(t<27.3){float u=unit(t,26.25,27.3);frame(blend_(-10,8,smooth(t,26.35,27.2)),326,blend_(392,374,u),blend_(-26,6,u),8);c.aperture=5;island(s,0,0,0,0xffffc24a,.3f,.5f,blend_(.1f,1.1f,u));return;}
  float in=quickOut(t,27.3,28);frame(0,tall/2,blend_(300,wide*1.08f,in),blend_(-24,-9,in),5,.07f);island(s,0,0,0,0xffffc24a,.35f,.6f,float((t-27.3)*1.2));say();return;
 }
 if(t<32){                                                                                     // Files, out of thin air.
  wear(L,sky);auto say=[&]{headline(s,t,28,29,31.0,{L"It holds on",L"to things."},night);};
  if(t<29){land(28);say();return;}
  float in=quickOut(t,29,30.2),out=smooth(t,31.2,31.95);frame(0,blend_(112,19,out),blend_(blend_(720,628,in)-float(t-29)*8,280,out),blend_(blend_(34,12,in)-float(t-29)*9,0,out),blend_(blend_(17,8,in),2,out),.05f*(1-out));island(s,0,0,0,0,0,.5f,float((t-29)*.5-.1));
  for(int i=0;i<3;i++){double at=30.0+i*.16;float e=1-std::pow(1-unit(t,at-.95,at),3.2f),gone=unit(t,30.42,30.52);if(t<at-.95||gone>=1)continue;
   const float sx[]={-230,60,280},sy[]={560,700,500},sr[]={-62,38,71};Item p;p.tex=&papers[i];p.x=blend_(sx[i],-209+102.f*i,e);p.y=blend_(sy[i],106,e)-60*sinf(3.14159f*e);p.z=blend_(-760,-5,e);p.w=p.h=52;p.rz=sr[i]*(1-e);p.ry=(1-e)*80*(i-1.f);p.rx=(1-e)*-50;p.alpha=1-gone;
   Item q=p;q.kind=Shade;float grow=16;q.w+=2*grow;q.h+=2*grow;q.y+=8;q.z=-3;q.p[0]=q.p[1]=.16f;q.p[2]=grow;q.p[3]=5;q.u1=0;q.tint=0xff000000;q.alpha=.55f*e*(1-gone);s.items.push_back(q);s.items.push_back(p);}
  say();return;
 }
 if(t<36){                                                                                     // Calls.
  wear(L,moss);auto say=[&]{headline(s,t,32,33,35.72,{L"It takes",L"calls."},ice,172,-320);};
  if(t<33){land(32);say();return;}
  if(t<34.2){float u=unit(t,33,34.2);frame(0,tall/2,blend_(wide*1.3f,wide*1.12f,u),blend_(30,13,u),-6,.03f);island(s,0,0,0,0xff62f08c,.35f,.5f,blend_(.2f,1.1f,u));say();return;}
  float in=quickOut(t,34.2,35.1);frame(0,tall/2,blend_(600,wide*1.10f,in)-float(t-34.2)*7,blend_(-34,-13,in)+float(t-34.2)*4,blend_(12,5,in),.05f);island(s,0,0,0,0xff62f08c,.4f,.6f,float((t-34.2)*.6));say();return;
 }
 if(t<40){                                                                                     // The empty middle of the taskbar.
  wear(L,ink,.7f);L.spot=.8f;L.bloom=.26f;
  if(t<37.15){c.view=1280-26*float(t-36);const wchar_t* lines[]={L"It lives",L"where",L"nothing",L"else does."};for(int i=0;i<4;i++)title(s,t,36.02+i*.07,36.93+i*.02,lines[i],0,(i-1.5f)*132,134,ice,700,0,float((t-36.3)*1.5-i*.12));return;}
  float out=smooth(t,37.1,38.45);const float middle=screenTall/2-5;frame(0,blend_(16,middle,out),blend_(60,806,out)-float(t-38)*5*float(t>38),blend_(-26,0,out),blend_(16,0,out));c.aperture=blend_(3,0,out);
  s.items.push_back(flare(0,middle,60,2700,0xff4b46b8,.55f*out,3.2f));
  for(int k=0;k<2;k++){Item w;w.tex=k?&low_:&wall_;w.y=middle;w.w=720;w.h=screenTall;w.z=1+(k?0:.4f);w.alpha=k?ease(ui.p(Dock),.15f,.85f):1;s.items.push_back(w);}
  island(s,0,0,0,0,0,.5f,float((t-37)*.5));
  title(s,t,38.25,38.92,L"Top.",0,middle+262,230,ice);title(s,t,39.02,39.78,L"Or",0,middle+232,168,ice);title(s,t,39.08,39.80,L"bottom.",0,middle+388,168,ice);
  L.black=1-unit(t,37.15,37.3);if(t>39.86){L.flash=unit(t,39.86,40)*.6f;}return;
 }
 if(t<46){                                                                                     // Everything, once more, on every beat.
  int k=std::min(11,int((t-40)*2));double a=40+k*.5;float in=quickOut(t,a,a+.34),u=float(t-a)*2;const Mood* worlds[]={&rose,&rose,&sea,&sea,&violet,&leaf,&amber,&sky,&moss,&moss,&violet,&ink};wear(L,*worlds[k]);bool light=k==7;
  frame(0,tall/2,std::max(330.f,wide*1.12f)*(1.07f-.07f*in),(k%2?7.f:-7.f)*(1-.45f*u),4);
  if(*flashes[k]){float size=std::min(230.f,636/wide_(flashes[k],1));int rows=int(640/(size*.93f))+1;
   for(int n=-rows;n<=rows;n++){float far_=std::abs(float(n));auto o=letters(type(flashes[k]),0,n*size*.93f+(k%2?-1:1)*(26*u-13),0,size*(1.08f-.08f*in),light?night:ice,(far_==0?.0f:std::max(.10f,.98f-.30f*(far_-1)))*unit(t,a+far_*.02,a+.05+far_*.02));o.still=true;o.soft=9*(1-in);s.items.push_back(o);}}
  island(s,0,0,0,0,0,.8f,u*1.1f-.1f);L.flash=.16f*(1-in);if(k==11){L.black=quickIn(t,45.5,45.96);c.view*=1-.75f*quickIn(t,45.5,46);}return;
 }
 // One word, one line, one address.
 wear(L,ink,.8f*smooth(t,46,47.4));L.spot=1;L.bloom=.34f;c.view=600-float(t-46)*4.6f;c.y=22;c.pitch=2*(1-smooth(t,46,50));
 {Item w;w.kind=Letters;w.tex=&word_;w.w=240*1.16f;w.h=80*1.16f;w.y=-40;w.gain=1.08f;w.p[0]=float((t-48.3)*1.0);w.p[3]=1.5f;s.items.push_back(w);}
 title(s,t,47.45,99,L"One small island.",0,48,33,ice,600);
 {float a=smooth(t,48.9,49.6),b=smooth(t,49.15,49.85);s.items.push_back(letters(type(L"For Windows",500),0,112+4*(1-a),0,15,0xffa7a7b6,a));s.items.push_back(letters(type(L"github.com/6e747475/cove",600),0,136+4*(1-b),0,17.5f,ice,b));}
 L.black=smooth(t,52.7,53.8);L.flash=.42f*(1-quickOut(t,46,46.28));
}
