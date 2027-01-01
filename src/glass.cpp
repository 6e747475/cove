// Real glass behind the Music and Shelf switcher. Windows blurs whatever is behind this window and
// clips it to a smooth pill. The switcher itself is drawn by the main window on top.
// MinGW lacks these interfaces. Declarations follow Windows metadata order up to the last one used.
#include "app.hpp"
#include <array>
#include <dwmapi.h>
#include <dispatcherqueue.h>

// These must not be in an unnamed namespace. The compiler would then assume that nothing implements
// them and drop every call.
namespace composition {
#define HR virtual HRESULT STDMETHODCALLTYPE
#define SKIP(name) HR name()=0
struct V2{float x,y;};
struct V3{float x,y,z;};
struct Clip:IInspectable{};
struct Brush:IInspectable{};
struct Visual:IInspectable{
 SKIP(getAnchor);SKIP(putAnchor);SKIP(getBack);SKIP(putBack);SKIP(getBorder);SKIP(putBorder);SKIP(getCenter);SKIP(putCenter);
 SKIP(getClip);HR clip(IInspectable*)=0;SKIP(getComposite);SKIP(putComposite);SKIP(getVisible);SKIP(putVisible);
 SKIP(getOffset);HR offset(V3)=0;SKIP(getOpacity);HR opacity(float)=0;SKIP(getOrientation);SKIP(putOrientation);SKIP(getParent);
 SKIP(getAngle);SKIP(putAngle);SKIP(getDegrees);SKIP(putDegrees);SKIP(getAxis);SKIP(putAxis);SKIP(getScale);SKIP(putScale);
 SKIP(getSize);HR size(V2)=0;
};
struct Sprite:IInspectable{SKIP(getBrush);HR brush(IInspectable*)=0;};
struct Target:IInspectable{SKIP(getRoot);HR root(IInspectable*)=0;};
struct Rounded:IInspectable{
 SKIP(getBottom);HR bottom(float)=0;SKIP(getBL);HR bottomLeft(V2)=0;SKIP(getBR);HR bottomRight(V2)=0;SKIP(getLeft);HR left(float)=0;
 SKIP(getRight);HR right(float)=0;SKIP(getTop);HR top(float)=0;SKIP(getTL);HR topLeft(V2)=0;SKIP(getTR);HR topRight(V2)=0;
};
struct Compositor:IInspectable{
 SKIP(a1);SKIP(a2);SKIP(a3);SKIP(a4);SKIP(a5);SKIP(a6);SKIP(a7);SKIP(a8);SKIP(a9);SKIP(a10);SKIP(a11);SKIP(a12);SKIP(a13);SKIP(a14);SKIP(a15);SKIP(a16);
 HR sprite(IInspectable**)=0;
};
struct Compositor3:IInspectable{HR hostBackdrop(IInspectable**)=0;};
struct Compositor7:IInspectable{SKIP(queue);SKIP(info);HR rectangleClip(Rounded**)=0;};
struct Desktop:IUnknown{HR target(HWND,BOOL,IInspectable**)=0;SKIP(ensure);};
#undef SKIP
#undef HR
}
namespace {
using namespace composition;
constexpr GUID idVisual={0x117e202d,0xa859,0x4c89,{0x87,0x3b,0xc2,0xaa,0x56,0x67,0x88,0xe3}},
 idSprite={0x08e05581,0x1ad1,0x4f97,{0x97,0x57,0x40,0x2d,0x76,0xe4,0x23,0x3b}},
 idTarget={0xa1bea8ba,0xd726,0x4663,{0x81,0x29,0x6b,0x5e,0x79,0x27,0xff,0xa6}},
 idCompositor={0xb403ca50,0x7f8c,0x4e83,{0x98,0x5f,0xcc,0x45,0x06,0x00,0x36,0xd8}},
 idCompositor3={0xc9dd8ef0,0x6eb1,0x4e3c,{0xa6,0x58,0x67,0x5d,0x9c,0x64,0xd4,0xab}},
 idCompositor7={0xd3483fad,0x9a12,0x53ba,{0xbf,0xc8,0x88,0xb7,0xff,0x79,0x77,0xc6}},
 idDesktop={0x29e691fa,0x4567,0x4dca,{0xb3,0x19,0xd0,0xf2,0x07,0xeb,0x68,0x07}};
HWND pane=nullptr;
ComPtr<IUnknown> queue;
ComPtr<IInspectable> engine,target,backdrop;
ComPtr<Visual> visual;
ComPtr<Rounded> shape;
bool ready=false,allowed=true;
template<class T> HRESULT as(IInspectable* from,const GUID& id,ComPtr<T>& to){
 return from?from->QueryInterface(id,reinterpret_cast<void**>(to.ReleaseAndGetAddressOf())):E_POINTER;
}
bool build(){
 auto library=LoadLibraryExW(L"CoreMessaging.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
 using Make=HRESULT(WINAPI*)(DispatcherQueueOptions,IUnknown**);
 auto make=library?reinterpret_cast<Make>(reinterpret_cast<void*>(GetProcAddress(library,"CreateDispatcherQueueController"))):nullptr;
 if(!make||FAILED(make({sizeof(DispatcherQueueOptions),DQTYPE_THREAD_CURRENT,DQTAT_COM_NONE},&queue)))return false;
 HStr name(L"Windows.UI.Composition.Compositor");
 if(FAILED(RoActivateInstance(name.h,&engine)))return false;
 ComPtr<Compositor> base;ComPtr<Compositor3> third;ComPtr<Compositor7> seventh;ComPtr<Desktop> desktop;
 ComPtr<Target> root;ComPtr<IInspectable> made;ComPtr<Sprite> sprite;
 if(FAILED(as(engine.Get(),idCompositor,base))||FAILED(as(engine.Get(),idCompositor3,third))||FAILED(as(engine.Get(),idCompositor7,seventh))||
    FAILED(as(engine.Get(),idDesktop,desktop)))return false;
 BOOL on=TRUE;if(FAILED(DwmSetWindowAttribute(pane,17/*DWMWA_USE_HOSTBACKDROPBRUSH*/,&on,sizeof on)))return false;
 return SUCCEEDED(desktop->target(pane,TRUE,&target))&&SUCCEEDED(as(target.Get(),idTarget,root))&&
  SUCCEEDED(base->sprite(&made))&&SUCCEEDED(as(made.Get(),idVisual,visual))&&SUCCEEDED(as(made.Get(),idSprite,sprite))&&
  SUCCEEDED(third->hostBackdrop(&backdrop))&&SUCCEEDED(sprite->brush(backdrop.Get()))&&
  SUCCEEDED(seventh->rectangleClip(&shape))&&SUCCEEDED(visual->clip(shape.Get()))&&SUCCEEDED(root->root(visual.Get()));
}
}
// Windows' "Transparency effects" switch turns the blur off system-wide.
void checkGlass(){
 DWORD on=1,size=sizeof on;
 RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",L"EnableTransparency",RRF_RT_REG_DWORD,nullptr,&on,&size);
 allowed=on!=0;if(!allowed)hideGlass();
}
bool glassReady(){return ready&&allowed;}
void startGlass(){
 WNDCLASSW wc{};wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"CoveGlass";wc.lpfnWndProc=DefWindowProcW;RegisterClassW(&wc);
 pane=CreateWindowExW(WS_EX_NOREDIRECTIONBITMAP|WS_EX_TRANSPARENT|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TOPMOST,wc.lpszClassName,L"",WS_POPUP,0,0,1,1,nullptr,nullptr,wc.hInstance,nullptr);
 ready=pane&&build();checkGlass();
}
void placeGlass(float x,float y,float w,float h,float opacity){
 if(!glassReady()||opacity<.01f||w<2||h<2){hideGlass();return;}
 // The window sits on whole pixels. The pill inside it keeps the exact position.
 static std::array<float,5> placed{};std::array<float,5> now{x,y,w,h,opacity};
 if(now==placed&&IsWindowVisible(pane))return;
 placed=now;
 int left=int(floorf(x)),top=int(floorf(y)),right=int(ceilf(x+w)),bottom=int(ceilf(y+h));float r=h/2;
 visual->size({w,h});visual->offset({x-left,y-top,0});visual->opacity(std::min(1.f,opacity));
 shape->left(0);shape->top(0);shape->right(w);shape->bottom(h);
 shape->topLeft({r,r});shape->topRight({r,r});shape->bottomLeft({r,r});shape->bottomRight({r,r});
 SetWindowPos(pane,window,left,top,right-left,bottom-top,SWP_NOACTIVATE|SWP_NOREDRAW|(IsWindowVisible(pane)?0:SWP_SHOWWINDOW));
}
void hideGlass(){if(pane&&IsWindowVisible(pane))ShowWindow(pane,SW_HIDE);}
void stopGlass(){
 ready=false;shape.Reset();visual.Reset();backdrop.Reset();target.Reset();engine.Reset();
 if(pane)DestroyWindow(pane);
 pane=nullptr;queue.Reset();
}
