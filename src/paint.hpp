#pragma once
#include "app.hpp"
#include <d2d1_1.h>
#include <dwrite_3.h>
#include <wincodec.h>
#include <map>
#include <functional>
namespace gfx {
using namespace D2D1;
inline constexpr DWORD white=0xffffffff,secondary=0xffa1a1a8,track=0xff303034,black=0xff000000;
inline float sat(float x){return std::clamp(x,0.f,1.f);}
inline DWORD blend(DWORD a,DWORD b,float t){
 DWORD out=0xff000000;
 for(int s:{0,8,16}){float x=float(a>>s&255),y=float(b>>s&255);out|=DWORD(x+(y-x)*t+.5f)<<s;}
 return out;
}
inline float ease(float x,float lo,float hi){x=sat((x-lo)/(hi-lo));return x*x*(3-2*x);}
inline auto rect(float x,float y,float w,float h){return RectF(x,y,x+w,y+h);}
inline float opacity=1;
// Text normally sits on whole pixels, which keeps it sharp. While it moves it may sit between them, or slow motion ticks.
inline bool gliding=false;
inline bool moving(std::initializer_list<Motion> which){for(auto k:which){auto& q=ui.motion[k];if(q.x!=q.goal||q.v!=0)return true;}return false;}
inline ComPtr<ID2D1Factory1> d2;
inline ComPtr<IDWriteFactory> dw;
inline ComPtr<ID2D1DCRenderTarget> root;
inline ID2D1RenderTarget* canvas=nullptr; // The root target, or an offscreen layer inside reveal().
inline ComPtr<ID2D1SolidColorBrush> ink;
inline ComPtr<ID2D1StrokeStyle> stroke;
// While set, shapes are painted with the cover wash instead of a flat color.
inline ID2D1BitmapBrush* washBrush=nullptr;
inline ID2D1Brush* brush(DWORD c,float alpha=1){
 if(washBrush){washBrush->SetOpacity(sat(alpha*opacity));return washBrush;}
 ink->SetColor(ColorF(c&0xffffff,sat((c>>24)/255.f*alpha*opacity)));return ink.Get();
}
inline void box(float x,float y,float w,float h,float r,DWORD color,float alpha=1){
 if(w<=0||h<=0)return;
 r=std::min({w*.5f,h*.5f,r});
 canvas->FillRoundedRectangle(RoundedRect(rect(x,y,w,h),r,r),brush(color,alpha));
}
inline void border(float x,float y,float w,float h,float r,DWORD c,float thick=1,float alpha=1){
 canvas->DrawRoundedRectangle(RoundedRect(rect(x,y,w,h),r,r),brush(c,alpha),thick);
}
inline void dot(float cx,float cy,float r,DWORD c,float a=1){
 canvas->FillEllipse(Ellipse(Point2F(cx,cy),r,r),brush(c,a));
}
inline void line(float x,float y,float u,float v,float size,DWORD color,float alpha=1){
 canvas->DrawLine(Point2F(x,y),Point2F(u,v),brush(color,alpha),size,stroke.Get());
}
void text(const wstring&,float x,float y,float width,float size,DWORD c=white,
          int align=0,bool semi=true,float alpha=1,float height=0,bool icon=false);
inline void glyph(wchar_t code,float x,float y,float size,DWORD c=white,float a=1){
 if(!code)return;
 text(wstring(1,code),x-size,y,size*2,size,c,1,false,a,size*1.9f,true);
}
bool hit(Action action,float x,float y,float w,float h,int index=-1);
void image(ImagePtr img,float x,float y,float size,float radius,bool cover);
// Draw content that is arriving or leaving. At p=1 it is drawn as is; below that it is blurred and faded.
// Content point (fromX,fromY) lands on (toX,toY), scaled by k.
void reveal(float p,float k,float fromX,float fromY,float toX,float toY,const std::function<void()>& draw);
// Paint whatever draw() draws with the cover's own colors, spread over the given area.
void washed(float x,float y,float w,float h,const std::function<void(DWORD)>& draw);
void drawScenes(float w,float h,float split);
void drawBadge(float width,float distance);
void drawTabs(float w,float h);
void drawPages(float w,float h);
void greeting(float cx,float cy,float t);
void installing(float cx,float cy,float t,float shown,float label);
inline D2D1_POINT_2F panelAt{}; // The panel's top left corner on screen, in pixels.
constexpr float tabGap=10,tabH=37;
struct TabsAt{float x=0,y=0,w=0,h=0,p=0;};
inline TabsAt tabsAt; // Where the glass belongs on screen this frame.
// Where the playing bars were last drawn at rest, so they can be repainted on their own.
struct Wave{bool live=false;float x=0,y=0,scale=1;bool call=false;};
inline Wave wave;
void waveform(float x,float y,float scale);
void voices(float x,float y,float scale);
}
constexpr float pad=6;
extern RECT pixelBounds;
