// Shared by the two films: drawing surface, scenery, invented covers and papers, and the video file.
#pragma once
#include "src/paint.hpp"
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>
#include <random>
#include <future>
double filmClock=100000;
namespace gfx{extern BYTE* bits;extern UINT capW,capH,pxW,pxH;}
void level(bool,float,float);
void bluetooth(bool,wstring,int,bool);
void power(DWORD,DWORD);
int outputAttempt();
using namespace gfx;
namespace {
constexpr int W=1920,H=1080,fps=60;
struct Stage{
 HDC dc=nullptr;DWORD* px=nullptr;ComPtr<ID2D1DCRenderTarget> rt;ComPtr<ID2D1SolidColorBrush> brush_;
 void open(int w,int h){
  dc=CreateCompatibleDC(nullptr);BITMAPINFO b{};b.bmiHeader={sizeof(BITMAPINFOHEADER),w,-h,1,32,BI_RGB,0,0,0,0,0};
  SelectObject(dc,CreateDIBSection(dc,&b,DIB_RGB_COLORS,reinterpret_cast<void**>(&px),nullptr,0));
  auto props=RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED),96,96);
  d2->CreateDCRenderTarget(&props,&rt);RECT all{0,0,w,h};rt->BindDC(dc,&all);rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
  rt->CreateSolidColorBrush(ColorF(0u),&brush_);
 }
 // Lends the app's own drawing functions to this picture.
 template<class F> void draw(F f){
  auto was=canvas;canvas=rt.Get();std::swap(ink,brush_);float o=opacity;opacity=1;
  rt->BeginDraw();rt->SetTransform(Matrix3x2F::Identity());f();rt->EndDraw();GdiFlush();
  opacity=o;std::swap(ink,brush_);canvas=was;
 }
} stage;
// The song that plays when a film starts. Invented, like everything else on the island.
void filmTrack(){
 ui.song.title=L"Across the Bay";ui.song.artist=L"Nora Quill";
 ui.lines={{0,L"Evening on the rooftops"},{72,L"The last boat leaves the pier"},{84,L"I can still hear the water"},{90,L"Leave a light in the window"},{96,L"Till the blue comes back"},{102,L"Wind along the harbor"}};applyLine(true);
}
std::vector<DWORD> scenery;
struct Rgb{float r,g,b;};
Rgb mix(Rgb a,Rgb b,float t){t=sat(t);return {a.r+(b.r-a.r)*t,a.g+(b.g-a.g)*t,a.b+(b.b-a.b)*t};}
Rgb hex(DWORD c){return {float(c>>16&255),float(c>>8&255),float(c&255)};}
Rgb ramp(float t,std::initializer_list<std::pair<float,DWORD>> stops){
 auto a=stops.begin();for(auto b=a+1;b!=stops.end();a=b++)if(t<=b->first)return mix(hex(a->second),hex(b->second),ease(t,a->first,b->first));
 return hex(a->second);
}
constexpr float horizon=648,sunX=1530,sunY=596;
// A bay at dusk: two headlands around still water. A little noise keeps the soft gradients from banding.
// Any part of it can be painted at any size: step is the bay's units per pixel, from its left edge at start.
void paintScenery(int wide=W,int high=H,float step=1,float start=0){
 scenery.resize(size_t(wide)*high);std::mt19937 dice(7);std::uniform_real_distribution<float> noise(-.75f,.75f);
 for(int y=0;y<high;y++)for(int x=0;x<wide;x++){
  float X=start+x*step,Y=y*step,d=hypotf(X-sunX,(Y-sunY)*1.08f);Rgb c;
  if(Y<horizon){
   c=ramp(Y/horizon,{{0,0x4a4f9e},{.42f,0x8a6fb6},{.76f,0xe58f98},{1,0xffc793}});
   c=mix(c,hex(0xffd9a0),.55f*expf(-d*d/(330*330.f)));c=mix(c,hex(0xfff1cf),.95f*(1-ease(d,62,68)));
  }else{
   float t=(Y-horizon)/(H-horizon);c=ramp(t,{{0,0xd9899a},{.18f,0x8d6aa6},{.55f,0x44428a},{1,0x272858}});
   float wave=sinf(Y*.55f+3*sinf(X*.011f))*.5f+.5f,width=26+150*t;float band=expf(-(X-sunX)*(X-sunX)/(width*width));
   c=mix(c,hex(0xffd3a2),band*(.62f-.5f*t)*(.45f+.55f*wave));
  }
  auto land=[&](float top,DWORD near_,DWORD low){float a=ease(Y,top-1,top+1)*(1-ease(Y,horizon+1,horizon+4));if(a>0)c=mix(c,mix(hex(near_),hex(low),(Y-top)/130),a);};
  land(horizon-138*expf(-powf((X-1930)/250,2))-7*sinf(X*.021f)*expf(-powf((X-1880)/200,2)),0x9a6f9f,0xb98099);
  land(horizon-235*expf(-powf((X-60)/400,2))-70*expf(-powf((X-420)/170,2))-9*sinf(X*.017f)*expf(-powf((X-160)/380,2)),0x5b4b8c,0x7d5c93);
  float n=noise(dice);auto cut=[&](float v){return DWORD(std::clamp(v+n+.5f,0.f,255.f));};
  scenery[size_t(y)*wide+x]=0xff000000|cut(c.r)<<16|cut(c.g)<<8|cut(c.b);
 }
}
// ---- File: H.264 and AAC with the encoders that come with Windows ----------------------------------------
struct Movie{
 ComPtr<IMFSinkWriter> writer;DWORD video=0,audio=0;int w=0,h=0;bool ok=false;
 void open(const wchar_t* path,int width,int height,UINT rate){
  w=width;h=height;ComPtr<IMFAttributes> how;MFCreateAttributes(&how,2);how->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS,FALSE);how->SetUINT32(MF_SINK_WRITER_DISABLE_THROTTLING,TRUE);
  if(FAILED(MFCreateSinkWriterFromURL(path,nullptr,how.Get(),&writer)))return;
  auto look=[&](IMFMediaType* m){m->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Video);MFSetAttributeSize(m,MF_MT_FRAME_SIZE,w,h);MFSetAttributeRatio(m,MF_MT_FRAME_RATE,fps,1);MFSetAttributeRatio(m,MF_MT_PIXEL_ASPECT_RATIO,1,1);m->SetUINT32(MF_MT_INTERLACE_MODE,MFVideoInterlace_Progressive);
   m->SetUINT32(MF_MT_YUV_MATRIX,MFVideoTransferMatrix_BT709);m->SetUINT32(MF_MT_VIDEO_PRIMARIES,MFVideoPrimaries_BT709);m->SetUINT32(MF_MT_TRANSFER_FUNCTION,MFVideoTransFunc_709);m->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE,MFNominalRange_16_235);};
  ComPtr<IMFMediaType> a,b,c,d;MFCreateMediaType(&a);look(a.Get());a->SetGUID(MF_MT_SUBTYPE,MFVideoFormat_H264);a->SetUINT32(MF_MT_AVG_BITRATE,rate);a->SetUINT32(MF_MT_MPEG2_PROFILE,100);
  MFCreateMediaType(&b);look(b.Get());b->SetGUID(MF_MT_SUBTYPE,MFVideoFormat_NV12);
  auto sound=[](IMFMediaType* m,const GUID& kind){m->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Audio);m->SetGUID(MF_MT_SUBTYPE,kind);m->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE,16);m->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND,48000);m->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS,2);};
  MFCreateMediaType(&c);sound(c.Get(),MFAudioFormat_AAC);c->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND,24000);
  MFCreateMediaType(&d);sound(d.Get(),MFAudioFormat_PCM);d->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT,4);d->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND,192000);
  ok=SUCCEEDED(writer->AddStream(a.Get(),&video))&&SUCCEEDED(writer->AddStream(c.Get(),&audio))&&SUCCEEDED(writer->SetInputMediaType(video,b.Get(),nullptr))&&SUCCEEDED(writer->SetInputMediaType(audio,d.Get(),nullptr))&&SUCCEEDED(writer->BeginWriting());
 }
 template<class F> void put(DWORD stream,DWORD bytes,LONGLONG at,LONGLONG length,F fill){
  if(!ok)return;ComPtr<IMFMediaBuffer> buffer;ComPtr<IMFSample> sample;BYTE* data=nullptr;
  if(FAILED(MFCreateMemoryBuffer(bytes,&buffer))||FAILED(buffer->Lock(&data,nullptr,nullptr))){ok=false;return;}
  fill(data);buffer->Unlock();buffer->SetCurrentLength(bytes);MFCreateSample(&sample);sample->AddBuffer(buffer.Get());sample->SetSampleTime(at);sample->SetSampleDuration(length);
  ok=SUCCEEDED(writer->WriteSample(stream,sample.Get()));
 }
 void picture(const DWORD* p,int index){
  put(video,DWORD(w*h*3/2),LONGLONG(index)*10000000/fps,10000000/fps,[&](BYTE* out){
   BYTE* uv=out+w*h;
   for(int y=0;y<h;y+=2)for(int x=0;x<w;x+=2){
    int R=0,G=0,B=0;for(int k=0;k<4;k++){DWORD c=p[(y+k/2)*w+x+k%2];int r=c>>16&255,g=c>>8&255,b=c&255;R+=r;G+=g;B+=b;out[(y+k/2)*w+x+k%2]=BYTE((r*11966+g*40254+b*4064+16*65536+32768)>>16);}
    uv[y/2*w+x]=BYTE((-R*1649-G*5547+B*7196+(128<<16)+32768)>>16);uv[y/2*w+x+1]=BYTE((R*7196-G*6535-B*660+(128<<16)+32768)>>16);
   }
  });
 }
 bool close(){return ok&&SUCCEEDED(writer->Finalize());}
};
ImagePtr otherCover(){
 auto p=std::make_shared<Pixels>();constexpr int n=288;p->width=p->height=n;p->data.resize(n*n*4);
 for(int y=0;y<n;y++)for(int x=0;x<n;x++){
  float u=(x+.5f)/n,v=(y+.5f)/n;Rgb c=ramp(v,{{0,0x0e3b4d},{.55f,0x1f8a8c},{1,0x0c2a3a}});
  for(auto [cx,cy,r]:{std::array{.32f,.36f,.10f},std::array{.64f,.26f,.075f},std::array{.55f,.54f,.13f}}){float d=hypotf(u-cx,(v-cy)*.86f);c=mix(c,hex(0xffb65c),.75f*expf(-d*d/(r*r*3.2f)));c=mix(c,hex(0xffe9b8),1-ease(d,r*.62f,r*.70f));}
  if(v>.72f){float w=sinf(v*95+5*sinf(u*9))*.5f+.5f;c=mix(c,hex(0xffc777),.34f*w*(1-ease(std::abs(u-.52f),.05f,.36f)));}
  auto at=&p->data[(y*n+x)*4];at[0]=BYTE(c.b);at[1]=BYTE(c.g);at[2]=BYTE(c.r);at[3]=255;
 }
 colorCover(*p);return p;
}
ImagePtr sheetOfPaper(int kind){ // 0: document, 1: picture, 2: notes
 Stage small_;small_.open(480,480);std::fill(small_.px,small_.px+480*480,0);
 small_.draw([&]{canvas->SetTransform(Matrix3x2F::Scale(3,3));
  box(30,10,100,140,14,0xfff6f6f9);
  if(kind==1){box(42,26,76,76,8,0xff8fb8ff);dot(98,46,9,0xfffff0c0);ComPtr<ID2D1PathGeometry> g;ComPtr<ID2D1GeometrySink> s;d2->CreatePathGeometry(&g);g->Open(&s);s->BeginFigure(Point2F(42,96),D2D1_FIGURE_BEGIN_FILLED);for(auto p:{Point2F(66,64),Point2F(84,84),Point2F(96,72),Point2F(118,96),Point2F(118,102),Point2F(42,102)})s->AddLine(p);s->EndFigure(D2D1_FIGURE_END_CLOSED);s->Close();canvas->FillGeometry(g.Get(),brush(0xff4f6fb8));box(46,116,68,7,3.5f,0xffc9c9d2);box(46,130,42,7,3.5f,0xffc9c9d2);}
  else{if(kind==0)box(30,92,100,34,0,0xffff6b61);for(int i=0;i<(kind?7:4);i++)box(46,30+i*15.f,i%3==2?44.f:68.f,7,3.5f,0xffc4c4ce);}
 });
 auto p=std::make_shared<Pixels>();p->width=p->height=480;p->data.resize(480*480*4);memcpy(p->data.data(),small_.px,p->data.size());DeleteDC(small_.dc);return p;
}
}
