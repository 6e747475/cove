// Cove's product film. The island is always the real interface: the app's own code draws it for every frame,
// here onto a surface that a virtual camera films in 3D. Each frame is the average of many exposures with a
// moving lens, which gives true motion blur, depth of field and smooth edges.
#include "kit.hpp"
#include <d3d11.h>
#include <d3dcompiler.h>
#include <functional>
#include <future>
#include <fstream>
namespace gfx{extern ComPtr<IDWriteFactory6> dw6;extern ComPtr<IDWriteFontCollection2> inter;extern D2D1_POINT_2F penTip;}
namespace {
int outW=1920,outH=1080,exposures=24;bool upright=false,twice=false;double stills=0; // upright: 9:16. twice: rendered at double size, then halved.
FILE* note_=nullptr;
constexpr double length_=54;double now=0;

// ---- Curves ----------------------------------------------------------------------------------------------
float unit(double t,double a,double b){return float(std::clamp((t-a)/(b-a),0.,1.));}
float smooth(double t,double a,double b){float x=unit(t,a,b);return x*x*x*(x*(6*x-15)+10);}
float quickOut(double t,double a,double b){float x=unit(t,a,b);return x>=1?1:1-std::pow(2.f,-10*x);}   // Arrives fast, settles long.
float quickIn(double t,double a,double b){float x=unit(t,a,b);return x*x*x*x;}
float blend_(float a,float b,float x){return a+(b-a)*x;}

// ---- A small 3D engine -------------------------------------------------------------------------------------
struct M4{float m[4][4]{};};
M4 mul(const M4& a,const M4& b){M4 r;for(int i=0;i<4;i++)for(int j=0;j<4;j++)for(int k=0;k<4;k++)r.m[i][j]+=a.m[i][k]*b.m[k][j];return r;}
M4 same(){M4 r;for(int i=0;i<4;i++)r.m[i][i]=1;return r;}
M4 move(float x,float y,float z){auto r=same();r.m[3][0]=x;r.m[3][1]=y;r.m[3][2]=z;return r;}
M4 size_(float x,float y){auto r=same();r.m[0][0]=x;r.m[1][1]=y;return r;}
M4 turn(int axis,float degrees){auto r=same();float c=cosf(degrees*.0174533f),s=sinf(degrees*.0174533f);int a=(axis+1)%3,b=(axis+2)%3;r.m[a][a]=c;r.m[b][b]=c;r.m[a][b]=s;r.m[b][a]=-s;return r;}
struct Camera{float x=0,y=0,z=0,view=300,yaw=0,pitch=0,roll=0,fov=26,aperture=0,focus=0;}; // view: how many units fit in the height, at the subject.
struct Tex{ComPtr<ID3D11Texture2D> t;ComPtr<ID3D11ShaderResourceView> v;UINT w=0,h=0;float units=1,exact=0;};
enum Kind{Picture,Slab,Shade,Letters,Flare,Kinds};
struct Item{Kind kind=Picture;const Tex* tex=nullptr;float x=0,y=0,z=0,w=0,h=0,rx=0,ry=0,rz=0,alpha=1,gain=1;DWORD tint=0xffffffff;float soft=0,p[4]{},u1=1,v1=1;bool still=false;}; // still: placed on the screen, in pixels of a 720p frame, not in the scene.
struct Look{DWORD c[4]{0,0,0,0};float level=1,spot=0,flash=0,black=0,bloom=.20f,vignette=.30f;};
struct Shotlist{Camera cam;Look look;std::vector<Item> items;};

ComPtr<ID3D11Device> dev;ComPtr<ID3D11DeviceContext> ctx;
ComPtr<ID3D11VertexShader> quadVS,fullVS;ComPtr<ID3D11PixelShader> itemPS[Kinds],addPS,backPS,brightPS,finishPS;
ComPtr<ID3D11Buffer> constants;ComPtr<ID3D11SamplerState> border_,clamp_;ComPtr<ID3D11BlendState> over_,plus_;ComPtr<ID3D11RasterizerState> flat_;
struct Target{ComPtr<ID3D11Texture2D> t;ComPtr<ID3D11RenderTargetView> r;ComPtr<ID3D11ShaderResourceView> s;UINT w=0,h=0;} once,sum_,bright_,out_;
ComPtr<ID3D11Texture2D> reads[2];
struct Constants{M4 m;float tint[4],uv[4],p[4],q[4],c[4][4];};
const char* shaders=R"(
cbuffer C:register(b0){row_major float4x4 m;float4 tint,uv,p,q;float4 c[4];}
Texture2D t0:register(t0);Texture2D t1:register(t1);Texture2D t2:register(t2);SamplerState edge:register(s0);SamplerState hold:register(s1);
struct V{float4 at:SV_Position;float2 uv:TEXCOORD0;float2 k:TEXCOORD1;};
V quad(uint i:SV_VertexID){V o;float2 k=float2(i&1,i>>1);o.at=mul(float4(k-.5,0,1),m);o.uv=k*uv.xy+uv.zw;o.k=k;return o;}
V full(uint i:SV_VertexID){V o;float2 k=float2((i<<1)&2,i&2);o.at=float4(k*float2(2,-2)+float2(-1,1),0,1);o.uv=k;o.k=k;return o;}
float4 picture(V i):SV_Target{float4 s=t0.Sample(edge,i.uv);return float4(s.rgb*tint.rgb*q.x,s.a)*tint.a;}
float4 letters(V i):SV_Target{float a=t0.Sample(edge,i.uv).a*tint.a;float3 col=tint.rgb;
 if(p.w>0){float s=i.k.x+i.k.y*.12-p.x;col+=p.w*exp(-s*s*90);}return float4(col*a*q.x,a);}
// The black body of the island gets the light of a studio: a bevel along its edge and a soft reflection that travels.
float4 slab(V i):SV_Target{
 float4 s=t0.Sample(edge,i.uv);float2 d=p.xy;float l=q.y;
 float a=t0.SampleLevel(edge,i.uv,l).a,r=t0.SampleLevel(edge,i.uv+float2(d.x,0),l).a,b=t0.SampleLevel(edge,i.uv+float2(0,d.y),l).a,e=t0.SampleLevel(edge,i.uv-float2(d.x,0),l).a,f=t0.SampleLevel(edge,i.uv-float2(0,d.y),l).a;
 float2 n=float2(e-r,f-b);float rim=saturate(length(n)*1.1);float lit=saturate(dot(normalize(n+1e-5),normalize(float2(-.45,-1)))*.6+.4);
 float dark=saturate(1-dot(s.rgb,float3(.3,.6,.1))*6);
 float sweep=i.k.x*.9+i.k.y*.35-p.z;float sheen=exp(-sweep*sweep*14)*.012+exp(-sweep*sweep*110)*.020;
 s.rgb=s.rgb*q.x+(pow(rim,2.2)*lit*.26*p.w+sheen*p.w)*dark*s.a;return s*tint.a;}
float4 shade(V i):SV_Target{ // A blurred copy of the outline: a shadow, or with q.z a glow.
 float sum=0;for(int k=0;k<20;k++){float r=sqrt((k+.5)/20),g=k*2.39996;sum+=t0.SampleLevel(edge,i.uv+float2(cos(g),sin(g))*r*p.xy,q.y).a;}
 sum*=tint.a/20;return float4(tint.rgb*sum*q.x,sum*(1-q.z));}
float4 flare(V i):SV_Target{float2 d=(i.k-.5)*2;float r=length(d);float v=exp(-r*r*p.x)*(1-smoothstep(.7,1,r))+p.y*exp(-abs(d.y)*60)*saturate(1-abs(d.x))*saturate(1-abs(d.x));return float4(tint.rgb*v*tint.a*q.x,0);}
float4 add(V i):SV_Target{return t0.SampleLevel(hold,i.uv,0)*tint.a;}
// Slowly folding color, like light through silk.
float4 back(V i):SV_Target{
 float2 s=q.x>0?(i.uv.yx-.5)*float2(16./9,1):(i.uv-.5)*float2(16./9,1),o=s;float T=p.x;
 s+=.16*float2(sin(o.y*2.7+T*.55),cos(o.x*2.1-T*.42));s+=.07*float2(sin(s.y*5.3-T*.8+1),cos(s.x*4.7+T*.66));
 float2 a[4]={float2(-.72,-.36),float2(.70,-.30),float2(.42,.52),float2(-.50,.46)};float3 col=0;float w=0;
 for(int k=0;k<4;k++){float2 g=a[k]+.22*float2(cos(T*(.31+.07*k)+k*1.7),sin(T*(.27+.06*k)+k*2.3));float d=dot(s-g,s-g),h=exp(-d*3.1);col+=c[k].rgb*h;w+=h;}
 col/=w;float2 e=o-float2(0,p.w);col*=lerp(1,exp(-dot(e,e)*float2(3.2,3.2).x),p.z);return float4(col*p.y,1);}
float4 bright(V i):SV_Target{float3 s=t0.SampleLevel(hold,i.uv,1).rgb;float m_=max(s.r,max(s.g,s.b));return float4(s*saturate((m_-.62)/.5),1);}
float rnd(float2 v){return frac(sin(dot(v,float2(12.9898,78.233)))*43758.5453);}
float4 finish(V i):SV_Target{
 float4 s=t0.SampleLevel(hold,i.uv,0);float3 col=s.rgb+(1-saturate(s.a))*t1.SampleLevel(hold,i.uv,0).rgb,glow=0;
 [loop]for(int l=1;l<7;l++){float2 d=pow(2,l-uv.x)*p.zw;float3 g=0;for(int x=-1;x<2;x++)for(int y=-1;y<2;y++)g+=t2.SampleLevel(hold,i.uv+float2(x,y)*d,l-uv.x).rgb*(x?1:2)*(y?1:2)/16;glow+=g*(l<4?.22:.13);}
 col+=glow*p.x;float2 e=(i.uv-.5)*float2(1.15,1);col*=1-p.y*smoothstep(.18,.95,dot(e,e)*2.1);
 col=lerp(col,.8+.2*(1-exp(-(col-.8)/.2)),step(.8,col));col=lerp(col,1,q.x)*(1-q.y);
 float n=rnd(i.uv*q.z+q.w)+rnd(i.uv*q.z*1.31-q.w)-1;float lum=dot(col,float3(.3,.6,.1));col=max(0,col+uv.y*n*(.0016+.010*sqrt(saturate(lum))*(1-lum*.7)));return float4(col,1);}
)";
bool fail(const char* what,HRESULT hr){if(FAILED(hr)){fprintf(note_,"%s failed: %08lx\n",what,hr);fflush(note_);return true;}return false;}
Target target(UINT w,UINT h,DXGI_FORMAT f,bool mips){
 Target o;o.w=w;o.h=h;D3D11_TEXTURE2D_DESC d{w,h,mips?0u:1u,1,f,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE,0,mips?UINT(D3D11_RESOURCE_MISC_GENERATE_MIPS):0u};
 fail("target",dev->CreateTexture2D(&d,nullptr,&o.t));dev->CreateRenderTargetView(o.t.Get(),nullptr,&o.r);dev->CreateShaderResourceView(o.t.Get(),nullptr,&o.s);return o;
}
Target scene_;
bool startEngine(){
 D3D_FEATURE_LEVEL want=D3D_FEATURE_LEVEL_11_0;
 if(FAILED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,&want,1,D3D11_SDK_VERSION,&dev,nullptr,&ctx))&&fail("device",D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,&want,1,D3D11_SDK_VERSION,&dev,nullptr,&ctx)))return false;
 auto build=[&](const char* name,const char* model){ComPtr<ID3DBlob> code,says;HRESULT hr=D3DCompile(shaders,strlen(shaders),"film",nullptr,nullptr,name,model,D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&code,&says);if(FAILED(hr))fprintf(note_,"%s: %s\n",name,says?(char*)says->GetBufferPointer():"?");return code;};
 auto vs=[&](const char* n,ComPtr<ID3D11VertexShader>& o){auto b=build(n,"vs_5_0");return b&&SUCCEEDED(dev->CreateVertexShader(b->GetBufferPointer(),b->GetBufferSize(),nullptr,&o));};
 auto ps=[&](const char* n,ComPtr<ID3D11PixelShader>& o){auto b=build(n,"ps_5_0");return b&&SUCCEEDED(dev->CreatePixelShader(b->GetBufferPointer(),b->GetBufferSize(),nullptr,&o));};
 if(!vs("quad",quadVS)||!vs("full",fullVS)||!ps("picture",itemPS[Picture])||!ps("slab",itemPS[Slab])||!ps("shade",itemPS[Shade])||!ps("letters",itemPS[Letters])||!ps("flare",itemPS[Flare])||!ps("add",addPS)||!ps("back",backPS)||!ps("bright",brightPS)||!ps("finish",finishPS))return false;
 D3D11_BUFFER_DESC b{sizeof(Constants),D3D11_USAGE_DEFAULT,D3D11_BIND_CONSTANT_BUFFER,0,0,0};dev->CreateBuffer(&b,nullptr,&constants);
 D3D11_SAMPLER_DESC s{};s.Filter=D3D11_FILTER_ANISOTROPIC;s.AddressU=s.AddressV=s.AddressW=D3D11_TEXTURE_ADDRESS_BORDER;s.MaxAnisotropy=16;s.MaxLOD=D3D11_FLOAT32_MAX;s.ComparisonFunc=D3D11_COMPARISON_NEVER;dev->CreateSamplerState(&s,&border_);
 s.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;s.AddressU=s.AddressV=s.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;dev->CreateSamplerState(&s,&clamp_);
 D3D11_BLEND_DESC m{};auto& t=m.RenderTarget[0];t={TRUE,D3D11_BLEND_ONE,D3D11_BLEND_INV_SRC_ALPHA,D3D11_BLEND_OP_ADD,D3D11_BLEND_ONE,D3D11_BLEND_INV_SRC_ALPHA,D3D11_BLEND_OP_ADD,D3D11_COLOR_WRITE_ENABLE_ALL};dev->CreateBlendState(&m,&over_);t.DestBlend=t.DestBlendAlpha=D3D11_BLEND_ONE;dev->CreateBlendState(&m,&plus_);
 D3D11_RASTERIZER_DESC r{};r.FillMode=D3D11_FILL_SOLID;r.CullMode=D3D11_CULL_NONE;r.DepthClipEnable=TRUE;dev->CreateRasterizerState(&r,&flat_);
 auto hdr=DXGI_FORMAT_R16G16B16A16_FLOAT;once=target(outW,outH,hdr,false);sum_=target(outW,outH,hdr,true);scene_=target(outW,outH,hdr,false);bright_=target(outW/2,outH/2,hdr,true);out_=target(outW,outH,DXGI_FORMAT_B8G8R8A8_UNORM_SRGB,false);
 D3D11_TEXTURE2D_DESC d;out_.t->GetDesc(&d);d.Usage=D3D11_USAGE_STAGING;d.BindFlags=0;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;d.MiscFlags=0;for(auto& x:reads)dev->CreateTexture2D(&d,nullptr,&x);
 ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);ctx->RSSetState(flat_.Get());
 ctx->VSSetConstantBuffers(0,1,constants.GetAddressOf());ctx->PSSetConstantBuffers(0,1,constants.GetAddressOf());ID3D11SamplerState* both[]={border_.Get(),clamp_.Get()};ctx->PSSetSamplers(0,2,both);return true;
}
void upload(Tex& o,const void* bits_,UINT stride,UINT w,UINT h){
 if(!o.t||o.w!=w||o.h!=h){
  o.t.Reset();o.v.Reset();o.w=w;o.h=h;D3D11_TEXTURE2D_DESC d{w,h,0,1,DXGI_FORMAT_B8G8R8A8_UNORM_SRGB,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE,0,D3D11_RESOURCE_MISC_GENERATE_MIPS};
  if(fail("texture",dev->CreateTexture2D(&d,nullptr,&o.t)))return;dev->CreateShaderResourceView(o.t.Get(),nullptr,&o.v);
 }
 ctx->UpdateSubresource(o.t.Get(),0,nullptr,bits_,stride,0);ctx->GenerateMips(o.v.Get());
}
float linear(DWORD c,int shift){float v=(c>>shift&255)/255.f;return v<=.04045f?v/12.92f:std::pow((v+.055f)/1.055f,2.4f);}
void use(const Target& t){ID3D11ShaderResourceView* none[3]{};ctx->PSSetShaderResources(0,3,none);ctx->OMSetRenderTargets(1,t.r.GetAddressOf(),nullptr);D3D11_VIEWPORT v{0,0,float(t.w),float(t.h),0,1};ctx->RSSetViewports(1,&v);}
void pass(const Target& to,ID3D11PixelShader* ps,const Constants& k,std::initializer_list<ID3D11ShaderResourceView*> in,ID3D11BlendState* mix_=nullptr){
 use(to);UINT n=0;for(auto* v:in)ctx->PSSetShaderResources(n++,1,&v);ctx->OMSetBlendState(mix_,nullptr,~0u);ctx->UpdateSubresource(constants.Get(),0,nullptr,&k,0,0);ctx->VSSetShader(fullVS.Get(),nullptr,0);ctx->PSSetShader(ps,nullptr,0);ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);ctx->Draw(3,0);
}
void film_(const std::function<void(double,Shotlist&)>& direct,double t){
 Shotlist base;direct(t,base);Constants k{};auto& L=base.look;
 for(int i=0;i<4;i++)for(int j=0;j<3;j++)k.c[i][j]=linear(L.c[i],16-8*j);
 k.p[0]=float(t);k.p[1]=L.level;k.p[2]=L.spot;k.q[0]=upright;pass(scene_,backPS.Get(),k,{});
 float zero[4]{};ctx->ClearRenderTargetView(sum_.r.Get(),zero);
 auto halton=[](int i,int b){float f=1,r=0;for(;i;i/=b){f/=b;r+=f*(i%b);}return r;};
 for(int i=0;i<exposures;i++){
  float at=((i*7)%exposures+.5f)/exposures*.6f/fps,r=sqrtf((i+.5f)/exposures),g=i*2.39996f;Shotlist s;direct(t+at,s);auto& c=s.cam;
  float dist=c.view/(2*tanf(c.fov*.00872665f)),zf=dist+c.focus,dx=cosf(g)*r*c.aperture,dy=sinf(g)*r*c.aperture;
  auto view=mul(mul(mul(move(-c.x,-c.y,-c.z),turn(1,c.yaw)),turn(0,c.pitch)),mul(turn(2,c.roll),move(0,0,dist)));
  M4 lens=same();lens.m[2][0]=dx/zf;lens.m[3][0]=-dx;lens.m[2][1]=dy/zf;lens.m[3][1]=-dy;
  M4 proj;float f=1/tanf(c.fov*.00872665f),n=dist*.02f,far_=dist*30;proj.m[0][0]=f*outH/outW;proj.m[1][1]=-f;proj.m[2][2]=far_/(far_-n);proj.m[2][3]=1;proj.m[3][2]=-n*far_/(far_-n);
  proj.m[2][0]=(halton(i+1,2)-.5f)*2/outW;proj.m[2][1]=(halton(i+1,3)-.5f)*2/outH;auto all=mul(mul(view,lens),proj);
  float flatAt=(upright?1280:720)/(2*tanf(.226893f)),zoom=1/tanf(.226893f);M4 glass=same();glass.m[0][0]=zoom*outH/outW;glass.m[1][1]=-zoom;glass.m[2][2]=1.02f;glass.m[2][3]=1;glass.m[3][2]=-flatAt*.02f;glass.m[3][3]=0;
  glass.m[2][0]=proj.m[2][0];glass.m[2][1]=proj.m[2][1];auto screen=mul(move(0,0,flatAt),glass);
  use(once);ctx->ClearRenderTargetView(once.r.Get(),zero);ctx->OMSetBlendState(over_.Get(),nullptr,~0u);ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);ctx->VSSetShader(quadVS.Get(),nullptr,0);
  for(auto& o:s.items){
   if(o.alpha<.003f||(o.kind!=Flare&&(!o.tex||!o.tex->v)))continue;Constants q{};
   float sx=cosf(g+.8f)*r*o.soft,sy=sinf(g+.8f)*r*o.soft; // A soft object is simply smeared over a disc, one exposure at a time.
   q.m=mul(mul(mul(mul(mul(size_(o.w,o.h),turn(2,o.rz)),turn(0,o.rx)),turn(1,o.ry)),move(o.x+sx,o.y+sy,o.z)),o.still?screen:all);
   for(int j=0;j<3;j++)q.tint[j]=linear(o.tint,16-8*j);
   q.tint[3]=o.alpha;q.uv[0]=q.uv[1]=1;memcpy(q.p,o.p,16);q.q[0]=o.gain;
   if(o.kind==Shade){float grow=o.p[2];q.uv[0]=1+2*grow/(o.w-2*grow);q.uv[1]=1+2*grow/(o.h-2*grow);q.uv[2]=-grow/(o.w-2*grow);q.uv[3]=-grow/(o.h-2*grow);q.q[1]=o.p[3];q.q[2]=o.u1;}
   if(o.kind==Slab)q.q[1]=o.u1;
   ctx->UpdateSubresource(constants.Get(),0,nullptr,&q,0,0);ctx->PSSetShader(itemPS[o.kind].Get(),nullptr,0);if(o.tex)ctx->PSSetShaderResources(0,1,o.tex->v.GetAddressOf());ctx->Draw(4,0);
  }
  Constants w{};w.tint[3]=1.f/exposures;pass(sum_,addPS.Get(),w,{once.s.Get()},plus_.Get());
 }
 ctx->OMSetRenderTargets(0,nullptr,nullptr);ctx->GenerateMips(sum_.s.Get());Constants w{};pass(bright_,brightPS.Get(),w,{sum_.s.Get()});ctx->OMSetRenderTargets(0,nullptr,nullptr);ctx->GenerateMips(bright_.s.Get());
 w.p[0]=L.bloom;w.p[1]=L.vignette;w.p[2]=1.f/bright_.w;w.p[3]=1.f/bright_.h;w.q[0]=L.flash;w.q[1]=L.black;w.q[2]=float(std::min(outW,outH))*.37f;w.uv[0]=std::log2(2160.f/std::min(outW,outH));w.uv[1]=std::min(outW,outH)/2160.f; // Glow and grain look the same at every size.
  w.q[3]=float(std::fmod(t*7.31,13.));pass(out_,finishPS.Get(),w,{sum_.s.Get(),scene_.s.Get(),bright_.s.Get()});
}

// ---- What the camera films -----------------------------------------------------------------------------------
Tex island_,word_,wall_,papers[3];std::map<wstring,Tex> type_;Stage ink_;constexpr int wordW=3360,wordH=1120;constexpr float wordScale=14;
// Big type, set tight. The size on screen is chosen where it is used.
const Tex& type(const wstring& s,float weight=700){
 auto& o=type_[s+wchar_t(int(weight))];if(o.v)return o;constexpr float px=360;
 ComPtr<IDWriteTextFormat3> f;DWRITE_FONT_AXIS_VALUE axes[]={{DWRITE_FONT_AXIS_TAG_WEIGHT,weight},{DWRITE_FONT_AXIS_TAG_OPTICAL_SIZE,32}};dw6->CreateTextFormat(L"Inter",inter.Get(),axes,2,px,L"en-US",&f);f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
 ComPtr<IDWriteTextLayout> l;dw->CreateTextLayout(s.c_str(),UINT32(s.size()),f.Get(),20000,px*1.4f,&l);ComPtr<IDWriteTextLayout1> tight;if(SUCCEEDED(l.As(&tight)))tight->SetCharacterSpacing(0,-px*(weight>600?.024f:.012f),0,{0,UINT32(s.size())});
 DWRITE_TEXT_METRICS m{};l->GetMetrics(&m);int w=(int(m.width)+63+80)&~63,h=int(px*1.4f);Stage st;st.open(w,h);std::fill(st.px,st.px+size_t(w)*h,0);
 st.draw([&]{canvas->DrawTextLayout(Point2F((w-m.width)/2,0),l.Get(),brush(white));});upload(o,st.px,w*4,w,h);DeleteObject(GetCurrentObject(st.dc,OBJ_BITMAP));DeleteDC(st.dc);o.units=1/px;o.exact=m.width;return o; // Units per pixel at size 1.
}
D2D1_POINT_2F tips[720],nib[720];
void drawWord(double pen){std::fill(ink_.px,ink_.px+size_t(wordW)*wordH,0);ink_.draw([&]{canvas->SetTransform(Matrix3x2F::Scale(wordScale,wordScale)*Matrix3x2F::Translation(wordW/2.f,wordH/2.f));greeting(0,0,float(pen));canvas->SetTransform(Matrix3x2F::Identity());});}
Item letters(const Tex& t,float x,float y,float z,float size,DWORD tint,float alpha=1){Item o;o.kind=Letters;o.tex=&t;o.x=x;o.y=y;o.z=z;o.w=t.w*t.units*size;o.h=t.h*t.units*size;o.tint=tint;o.alpha=alpha;return o;}
float wide_(const wstring& s,float size,float weight=700){auto& t=type(s,weight);return t.exact*t.units*size;}
// One line of type, word by word: each word comes from in front of the lens, lands and later leaves through it.
void title(Shotlist& s,double t,double from,double until,const wstring& line,float x,float y,float size,DWORD tint,float weight=700,float z=0,float sweep=-9){
 if(t<from-.02||t>until+.3)return;std::vector<wstring> words;for(size_t i=0,j;i<line.size();i=j+1){j=std::min(line.find(L' ',i),line.size());words.push_back(line.substr(i,j-i));}
 float gap=size*.225f,total=-gap;for(auto& w:words)total+=wide_(w,size,weight)+gap;
 float left=x-total/2;int n=0;for(auto& w:words){float wide=wide_(w,size,weight);double a=from+n*.055;float in=quickOut(t,a,a+.62),out=quickIn(t,until+n*.02,until+.26+n*.02);
  auto o=letters(type(w,weight),left+wide/2,y+size*.10f*(1-in),z-size*1.5f*(1-in)-size*3.4f*out,size,tint,unit(t,a,a+.10)*(1-unit(t,until+.12+n*.02,until+.26+n*.02)));o.soft=size*.09f*(1-in)+size*.10f*out;
  if(sweep>-5){o.p[0]=sweep-n*.35f;o.p[3]=1.4f;}
  s.items.push_back(o);left+=wide+gap;n++;}
}
float uiScale=5,screenTall=720;
// The island in the scene: shadow, colored light behind it, then the surface itself. (x,y) is where its top center goes.
void island(Shotlist& s,float x,float y,float z=0,DWORD glow=0,float glowing=0,float shadow=.55f,float sweep=.5f,float alpha=1,float studio=1){
 float k=1/uiScale,w=pxW*k,h=pxH*k,cx=x+(pixelBounds.left-ui.x)*k+w/2,cy=y+(pixelBounds.top-ui.y)*k+h/2,tall=ui.p(Height);
 auto cast=[&](float grow,float dy,float r,DWORD tint,float a,bool light,float back){Item o;o.kind=Shade;o.tex=&island_;o.x=cx;o.y=cy+dy;o.z=z+back;o.w=w+2*grow;o.h=h+2*grow;o.tint=tint;o.alpha=a*alpha;o.p[0]=r/w;o.p[1]=r/h;o.p[2]=grow;o.p[3]=std::max(0.f,std::log2(r*uiScale*.32f));o.u1=light;s.items.push_back(o);};
 if(glowing>.01f)cast(150,6,120,glow,glowing,true,14);
 if(shadow>.01f){float r=std::clamp(tall*.26f,14.f,46.f);cast(r*2.2f,r*.85f,r*1.7f,0xff000000,shadow*.8f,false,8);cast(r,r*.22f,r*.45f,0xff000000,shadow*.6f,false,4);}
 Item o;o.kind=Slab;o.tex=&island_;o.x=cx;o.y=cy;o.z=z;o.w=w;o.h=h;o.alpha=alpha;float e=3.2f;o.p[0]=e/w;o.p[1]=e/h;o.p[2]=sweep;o.p[3]=studio;o.u1=std::max(0.f,std::log2(e*uiScale*.55f));s.items.push_back(o);
}
Item flare(float x,float y,float z,float size,DWORD tint,float gain,float tight=9,float streak=0){Item o;o.kind=Flare;o.x=x;o.y=y;o.z=z;o.w=o.h=size;o.tint=tint;o.gain=gain;o.p[0]=tight;o.p[1]=streak;return o;}
#include "shots.hpp"
#include "upright.hpp"

// ---- Rolling ---------------------------------------------------------------------------------------------------
void surface(float scale){
 uiScale=scale;ui.scale=scale;ui.x=20000;ui.y=0;ui.floor=screenTall*scale-10*scale;ui.mouseX=ui.mouseY=-1;ui.hot={};render();upload(island_,bits,capW*4,pxW,pxH);
}
void roll(){
 std::vector<short> track;if(auto f=_wfopen(L"score.raw",L"rb")){fseek(f,0,SEEK_END);track.resize(ftell(f)/2);fseek(f,0,SEEK_SET);if(fread(track.data(),2,track.size(),f)!=track.size())track.clear();fclose(f);}
 fprintf(note_,"sound: %.2f s\n",track.size()/96000.);
 struct Out{const wchar_t* name;int w,h;UINT rate;Movie file;std::vector<DWORD> px;std::future<void> job;};std::vector<std::unique_ptr<Out>> files;
 if(!stills){
  MFStartup(MF_VERSION);int side=std::min(outW,outH);auto add=[&](const wchar_t* wide,const wchar_t* tall_,int across,UINT rate){auto o=std::make_unique<Out>();o->name=upright?tall_:wide;o->w=across*outW/side;o->h=across*outH/side;o->rate=rate;o->px.resize(size_t(o->w)*o->h);o->file.open(o->name,o->w,o->h,rate);fprintf(note_,"%ls %dx%d: %s\n",o->name,o->w,o->h,o->file.ok?"open":"failed");files.push_back(std::move(o));};
  if(side==2160)add(L"cove-film-4k.mp4",L"cove-film-vertical-4k.mp4",2160,38000000);
  if(side==1080||side==2160)add(L"cove-film.mp4",L"cove-film-vertical.mp4",1080,16000000);
  add(L"cove-film-720p.mp4",L"cove-film-720p-vertical.mp4",720,3300000);
 }
 int total=int(std::min(length_,stills?length_:toStill)*fps);double cpu=0,gpu=0;std::vector<DWORD> hold(size_t(outW)*outH);
 for(int i=0;i<total;i++){
  now=i/double(fps);filmClock+=1000./fps;cue(now);
  double dt=pace(now)/fps;for(auto& q:ui.motion)q.step(dt);for(auto& q:ui.knob)q.step(dt);applyLine();
  if(stills){double k=now/stills;if(std::abs(k-std::round(k))>.5/fps/stills||now<fromStill||now>toStill)continue;}
  LARGE_INTEGER a,b,c,f;QueryPerformanceFrequency(&f);QueryPerformanceCounter(&a);
  Shotlist plan_;direct(now,plan_);surface(std::clamp(float(std::round(outH/plan_.cam.view*detail(now))),3.f,std::max(outH,outW)>2000?20.f:14.f));
  if(double pen=penAt(now);pen>0){drawWord(pen);upload(word_,ink_.px,wordW*4,wordW,wordH);}
  QueryPerformanceCounter(&b);film_(direct,now);ctx->CopyResource(reads[0].Get(),out_.t.Get());D3D11_MAPPED_SUBRESOURCE m{};if(fail("read",ctx->Map(reads[0].Get(),0,D3D11_MAP_READ,0,&m)))return;
  for(auto& o:files)if(o->job.valid())o->job.get();
  for(int y=0;y<outH;y++)memcpy(hold.data()+size_t(y)*outW,static_cast<BYTE*>(m.pData)+size_t(y)*m.RowPitch,outW*4);
  ctx->Unmap(reads[0].Get(),0);QueryPerformanceCounter(&c);cpu+=double(b.QuadPart-a.QuadPart)/f.QuadPart;gpu+=double(c.QuadPart-b.QuadPart)/f.QuadPart;
  if(stills){fprintf(note_,"%.2f s: island %.0f x %.0f, view %.0f\n",now,ui.p(Width),ui.p(Height),plan_.cam.view);wchar_t name[64];swprintf_s(name,L"shots/%05d.bmp",i);if(auto o=_wfopen(name,L"wb")){BITMAPFILEHEADER top{0x4d42,DWORD(54+outW*outH*4),0,0,54};BITMAPINFOHEADER info{sizeof(info),outW,-outH,1,32,BI_RGB,0,0,0,0,0};fwrite(&top,14,1,o);fwrite(&info,40,1,o);fwrite(hold.data(),4,hold.size(),o);fclose(o);}continue;}
  auto sound=[&track,i](Movie& v){size_t at=size_t(i)*800;if((at+800)*2<=track.size())v.put(v.audio,3200,LONGLONG(at)*10000000/48000,166667,[&](BYTE* o){memcpy(o,track.data()+at*2,3200);});};
  for(auto& o:files)o->job=std::async(std::launch::async,[&hold,o=o.get(),i,sound]{
   if(o->w!=outW){double step=outW/(2.*o->w);for(int y=0;y<o->h;y++)for(int x=0;x<o->w;x++){int X=std::min(int((x*2+1)*step)-1,outW-2),Y=std::min(int((y*2+1)*step)-1,outH-2);auto p=hold.data()+size_t(Y)*outW+X;DWORD q=0;for(int s:{0,8,16})q|=((p[0]>>s&255)+(p[1]>>s&255)+(p[outW]>>s&255)+(p[outW+1]>>s&255)+2)/4<<s;o->px[size_t(y)*o->w+x]=0xff000000|q;}}
   o->file.picture(o->w==outW?hold.data():o->px.data(),i);sound(o->file);});
  if(i%300==0){fprintf(note_,"%.0f s\n",now);fflush(note_);}
 }
 for(auto& o:files){if(o->job.valid())o->job.get();fprintf(note_,"%ls: %s\n",o->name,o->file.close()?"written":"FAILED");}
 files.clear();if(!stills)MFShutdown();
 fprintf(note_,"surface %.1f s, camera %.1f s\n",cpu,gpu);
}
}
D2D1_POINT_2F gfx::penTip{};
void film(){
 note_=_wfopen(L"film.log",L"w");wchar_t v[64];auto env=[&](const wchar_t* n,double other){return GetEnvironmentVariableW(n,v,64)?_wtof(v):other;};
 stills=env(L"COVE_STILLS",0);fromStill=env(L"COVE_FROM",0);toStill=env(L"COVE_TO",999);outH=int(env(L"COVE_TALL",1080));upright=env(L"COVE_UPRIGHT",0)>0;twice=outH==720&&!stills;if(twice)outH*=2;outW=outH*16/9;if(upright){std::swap(outW,outH);screenTall=1280;}exposures=int(env(L"COVE_EXPOSURES",24));
 ui.past={};ui.song={};setExampleTrack();filmTrack();ui.pinned=ui.expanded=ui.files=ui.lyrics=ui.mix=ui.split=ui.alert=ui.reduce=ui.callOpen=ui.low=false;ui.sheet=ui.shown=Sheet::None;shelf.clear();ui.clipUntil=0;volume=36;wasMuted[0]=wasMuted[1]=false;
 stage.open(W,H);ink_.open(wordW,wordH);ui.scale=1;applyLine(true);plan(true);
 if(startEngine()){prepare();roll();}
 fclose(note_);
}
