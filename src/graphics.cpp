#include "paint.hpp"
#include <array>
RECT pixelBounds{};
namespace gfx {
constexpr GUID gaussianBlur={0x1feb6d69,0x2fe6,0x4ac9,{0x8c,0x58,0x1d,0x7f,0x93,0xe7,0xa6,0xa5}};
ComPtr<ID2D1DeviceContext> context;
ComPtr<ID2D1Effect> blur;
struct Veil{ComPtr<ID2D1BitmapRenderTarget> target;UINT w=0,h=0;};
Veil veils[6];
int veilsUsed=0;
Matrix3x2F base;
HWND halo=nullptr;
HDC haloDC;
HBITMAP haloDib,haloOld;
BYTE* haloBits;
int haloW=0,haloH=0;
HDC surface;
HBITMAP dib,original;
BYTE* bits;
UINT capW=0,capH=0,pxW=0,pxH=0;
std::map<int,ComPtr<IDWriteTextFormat>> formats;
std::map<ImagePtr,ComPtr<ID2D1Bitmap>> pictures;
ComPtr<ID2D1Layer> clipLayer,iconLayer;
// SF Pro is used when the person has installed it. Otherwise Inter, which is built into the
// executable, is used. Weight and optical size are set per text style.
ComPtr<IDWriteFactory6> dw6;
ComPtr<IDWriteFontCollection2> inter,installed;
const wchar_t *textFace=nullptr,*displayFace=nullptr;
ComPtr<IDWriteInMemoryFontFileLoader> interFile;
ComPtr<IDWriteTypography> tabular;
// Accepts one variable family, or the older pair of families for text and display sizes.
bool useInstalled(const wchar_t* whole,const wchar_t* small_,const wchar_t* large){
 installed.Reset();textFace=displayFace=nullptr;
 if(!dw6||FAILED(dw6->GetSystemFontCollection(FALSE,DWRITE_FONT_FAMILY_MODEL_TYPOGRAPHIC,&installed)))return false;
 auto has=[&](const wchar_t* name){UINT32 at=0;BOOL found=FALSE;return SUCCEEDED(installed->FindFamilyName(name,&at,&found))&&found;};
 if(has(whole))textFace=displayFace=whole;
 else{
  if(has(small_))textFace=displayFace=small_;
  if(has(large)){displayFace=large;if(!textFace)textFace=large;}
 }
 if(!textFace)installed.Reset();
 formats.clear();return textFace;
}
void loadInter(){
 auto found=FindResourceW(nullptr,MAKEINTRESOURCEW(102),RT_RCDATA);auto held=found?LoadResource(nullptr,found):nullptr;
 auto data=held?LockResource(held):nullptr;
 ComPtr<IDWriteFontFile> file;ComPtr<IDWriteFontSetBuilder2> builder;ComPtr<IDWriteFontSet> set;
 if(!data||!dw6||FAILED(dw6->CreateInMemoryFontFileLoader(&interFile))||FAILED(dw->RegisterFontFileLoader(interFile.Get()))){interFile.Reset();return;}
 // The resource stays mapped for the life of the process, so the font is never copied.
 if(FAILED(interFile->CreateInMemoryFontFileReference(dw.Get(),data,SizeofResource(nullptr,found),interFile.Get(),&file))||
    FAILED(dw6->CreateFontSetBuilder(&builder))||FAILED(static_cast<IDWriteFontSetBuilder1*>(builder.Get())->AddFontFile(file.Get()))||FAILED(builder->CreateFontSet(&set))||
    FAILED(dw6->CreateFontCollectionFromFontSet(set.Get(),DWRITE_FONT_FAMILY_MODEL_TYPOGRAPHIC,&inter)))return;
 UINT32 at=0;BOOL has=FALSE;if(FAILED(inter->FindFamilyName(L"Inter",&at,&has))||!has)inter.Reset();
}
void unloadInter(){
 tabular.Reset();inter.Reset();installed.Reset();textFace=displayFace=nullptr;
 if(interFile&&dw)dw->UnregisterFontFileLoader(interFile.Get());
 interFile.Reset();dw6.Reset();
}
IDWriteTextFormat* style(float size,bool semibold,bool icon=false){
 int key=int(size*10+.5f)*4+(semibold?1:0)+(icon?2:0);
 if(!dw)return nullptr;
 auto& fmt=formats[key];
 if(!fmt){
  ComPtr<IDWriteTextFormat3> made;
  if(!icon&&(installed||inter)){
   DWRITE_FONT_AXIS_VALUE axes[]={{DWRITE_FONT_AXIS_TAG_WEIGHT,semibold?600.f:installed?400.f:450.f},{DWRITE_FONT_AXIS_TAG_OPTICAL_SIZE,std::clamp(size*1.15f,14.f,32.f)}};
   if(SUCCEEDED(dw6->CreateTextFormat(installed?(size>=19?displayFace:textFace):L"Inter",installed?installed.Get():inter.Get(),axes,2,size,L"en-US",&made)))fmt=made;
  }
  if(!fmt&&FAILED(dw->CreateTextFormat(icon?L"Segoe Fluent Icons":L"Segoe UI",nullptr,
     semibold?DWRITE_FONT_WEIGHT_SEMI_BOLD:DWRITE_FONT_WEIGHT_NORMAL,DWRITE_FONT_STYLE_NORMAL,
     DWRITE_FONT_STRETCH_NORMAL,size,L"en-US",&fmt)))return nullptr;
  fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
  fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
  if(!icon){
   DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER,0,0};ComPtr<IDWriteInlineObject> ellipsis;
   if(SUCCEEDED(dw->CreateEllipsisTrimmingSign(fmt.Get(),&ellipsis)))fmt->SetTrimming(&trim,ellipsis.Get());
  }
 }
 return fmt.Get();
}
void text(const wstring& str,float x,float y,float width,float size,DWORD c,int align,bool semi,float alpha,float height,bool icon){
 if(str.empty()||width<1||opacity*alpha<.002f)return;
 auto fmt=style(size,semi,icon);if(!fmt)return;
 auto heightPx=height>0?height:ceilf(size*1.65f);
 fmt->SetTextAlignment(align==1?DWRITE_TEXT_ALIGNMENT_CENTER:align==2?DWRITE_TEXT_ALIGNMENT_TRAILING:DWRITE_TEXT_ALIGNMENT_LEADING);
 bool wrap=!icon&&height>size*2.12f;
 if(wrap)fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);
 auto area=rect(x,y-heightPx*.5f,width,heightPx);
 if(!icon&&str.size()<8&&(iswdigit(str[0])||str[0]==0x2212)){
  // Clocks and percentages use equal-width digits, so they do not shift as they count.
  ComPtr<IDWriteTextLayout> digits;
  if(!tabular&&SUCCEEDED(dw->CreateTypography(&tabular)))tabular->AddFontFeature({DWRITE_FONT_FEATURE_TAG_TABULAR_FIGURES,1});
  if(tabular&&SUCCEEDED(dw->CreateTextLayout(str.data(),UINT32(str.size()),fmt,width,heightPx,&digits))){
   digits->SetTypography(tabular.Get(),{0,UINT32(str.size())});
   canvas->DrawTextLayout(Point2F(area.left,area.top),digits.Get(),brush(c,alpha),gliding?D2D1_DRAW_TEXT_OPTIONS_NO_SNAP:D2D1_DRAW_TEXT_OPTIONS_NONE);return;
  }
 }
 canvas->DrawText(str.data(),UINT32(str.size()),fmt,area,brush(c,alpha),gliding?D2D1_DRAW_TEXT_OPTIONS_CLIP|D2D1_DRAW_TEXT_OPTIONS_NO_SNAP:D2D1_DRAW_TEXT_OPTIONS_CLIP,DWRITE_MEASURING_MODE_NATURAL);
 if(wrap)fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
}
bool hit(Action action,float x,float y,float w,float h,int index){
 ui.hits.push_back({action,index,x,y,w,h});
 return ui.mouseX>=x&&ui.mouseX<x+w&&ui.mouseY>=y&&ui.mouseY<y+h;
}
ID2D1Bitmap* picture(const ImagePtr& img){
 if(!img||!img->width||!img->height)return nullptr;
 if(pictures.size()>12)pictures.clear();
 auto& entry=pictures[img];
 if(!entry){
  auto prop=BitmapProperties(PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED));
  if(FAILED(canvas->CreateBitmap(SizeU(img->width,img->height),img->data.data(),img->width*4,prop,&entry))){pictures.erase(img);return nullptr;}
 }
 return entry.Get();
}
void washed(float x,float y,float w,float h,const std::function<void(DWORD)>& draw){
 float t=sat(ui.p(Cover)),outer=opacity;DWORD flat=accent();
 auto pass=[&](const ImagePtr& art,float amount){
  if(amount<.004f)return;
  opacity=outer*amount;
  auto bitmap=art?picture(art->wash):nullptr;ComPtr<ID2D1BitmapBrush> fill;
  if(bitmap){
   // Map the inner part, so the outermost bars still carry a full color.
   auto n=float(art->wash->width),m=float(art->wash->height);
   auto place=Matrix3x2F::Scale(w/(n-1),h/(m-1))*Matrix3x2F::Translation(x-.5f*w/(n-1),y-.5f*h/(m-1));
   canvas->CreateBitmapBrush(bitmap,BitmapBrushProperties(D2D1_EXTEND_MODE_CLAMP,D2D1_EXTEND_MODE_CLAMP,D2D1_BITMAP_INTERPOLATION_MODE_LINEAR),BrushProperties(1,place),&fill);
  }
  washBrush=fill.Get();draw(flat);washBrush=nullptr;
 };
 if(t<.996f)pass(ui.past.art,1-t*t);
 pass(ui.song.art,t);opacity=outer;
}
void image(ImagePtr img,float x,float y,float size,float radius,bool cover){
 if(size<1||opacity<.002f)return;
 auto bitmap=picture(img);if(!bitmap)return;
 float scale=size/(cover?std::min(img->width,img->height):std::max(img->width,img->height));
 float w=img->width*scale,h=img->height*scale;
 auto bounds=rect(x+(size-w)/2,y+(size-h)/2,w,h);
 ComPtr<ID2D1RoundedRectangleGeometry> mask;
 if(radius>0&&iconLayer&&SUCCEEDED(d2->CreateRoundedRectangleGeometry(RoundedRect(rect(x,y,size,size),radius,radius),&mask))){
  canvas->PushLayer(LayerParameters(InfiniteRect(),mask.Get()),iconLayer.Get());
 }
 canvas->DrawBitmap(bitmap,bounds,opacity,D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
 if(mask)canvas->PopLayer();
}
void clearSurface(){
 if(!surface)return;
 if(original)SelectObject(surface,original);
 if(dib)DeleteObject(dib);
 DeleteDC(surface);surface=nullptr;dib=original=nullptr;bits=nullptr;capW=capH=0;
}
bool bind(UINT w,UINT h){
 if(capW>=w&&capH>=h&&!(w<capW/2&&h<capH/2&&!frameTimer))return true;
 clearSurface();
 capW=(w+63)&~63u;capH=(h+31)&~31u;
 surface=CreateCompatibleDC(nullptr);
 BITMAPINFO bmi{};auto& bi=bmi.bmiHeader;bi.biSize=sizeof bi;bi.biWidth=LONG(capW);bi.biHeight=-LONG(capH);
 bi.biPlanes=1;bi.biBitCount=32;bi.biCompression=BI_RGB;
 dib=CreateDIBSection(surface,&bmi,DIB_RGB_COLORS,(void**)&bits,nullptr,0);
 if(!surface||!dib){clearSurface();return false;}
 original=(HBITMAP)SelectObject(surface,dib);
 RECT box{0,0,LONG(capW),LONG(capH)};
 if(FAILED(root->BindDC(surface,&box))){clearSurface();return false;}
 return true;
}
// Corner radius grows with height: a true pill when small, a generous continuous corner when open.
float corner(float w,float h){
 return std::min({h*.5f,w*.5f,42.f});
}
ComPtr<ID2D1PathGeometry> contour(float w,float h){
 float r=corner(w,h),big=sat((h-92)/60);
 float k=r*(.552285f+.126f*big),a=r-k,b=w-r,c=h-r;
 ComPtr<ID2D1PathGeometry> path;ComPtr<ID2D1GeometrySink> sink;
 if(FAILED(d2->CreatePathGeometry(&path))||FAILED(path->Open(&sink)))return {};
 auto point=[](float x,float y){return Point2F(x,y);};
 auto curve=[&](float x,float y,float u,float v,float endX,float endY){sink->AddBezier(BezierSegment(point(x,y),point(u,v),point(endX,endY)));};
 sink->BeginFigure(point(r,0),D2D1_FIGURE_BEGIN_FILLED);
 sink->AddLine(point(b,0));curve(b+k,0,w,a,w,r);
 sink->AddLine(point(w,c));curve(w,c+k,b+k,h,b,h);
 sink->AddLine(point(r,h));curve(a,h,0,c+k,0,c);
 sink->AddLine(point(0,r));curve(0,a,a,0,r,0);
 sink->EndFigure(D2D1_FIGURE_END_CLOSED);if(FAILED(sink->Close()))return {};
 return path;
}
bool makeTarget(){
 auto props=RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED),96,96);
 if(FAILED(d2->CreateDCRenderTarget(&props,&root)))return false;
 canvas=root.Get();
 canvas->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
 if(SUCCEEDED(root.As(&context))&&SUCCEEDED(context->CreateEffect(gaussianBlur,&blur)))
  blur->SetValue(D2D1_GAUSSIANBLUR_PROP_OPTIMIZATION,UINT32(0));
 return SUCCEEDED(canvas->CreateSolidColorBrush(ColorF(0u),&ink))&&
  SUCCEEDED(canvas->CreateLayer(nullptr,&clipLayer))&&SUCCEEDED(canvas->CreateLayer(nullptr,&iconLayer));
}
void clearHalo(){
 if(!haloDC)return;
 SelectObject(haloDC,haloOld);DeleteObject(haloDib);DeleteDC(haloDC);
 haloDC=nullptr;haloDib=nullptr;haloBits=nullptr;haloW=haloH=0;
}
void discard(){
 for(auto& v:veils)v={};
 pictures.clear();blur.Reset();context.Reset();ink.Reset();clipLayer.Reset();iconLayer.Reset();
 canvas=nullptr;root.Reset();clearSurface();
}
ComPtr<ID2D1BitmapRenderTarget> veil(UINT w,UINT h){
 if(veilsUsed>=int(std::size(veils)))return {};
 auto& v=veils[veilsUsed++];
 if(!v.target||v.w<w||v.h<h||v.w*v.h>w*h*4){
  v={};v.w=(w+63)&~63u;v.h=(h+31)&~31u;
  if(FAILED(root->CreateCompatibleRenderTarget(SizeF(float(v.w),float(v.h)),&v.target))){v={};return {};}
  v.target->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
 }
 return v.target;
}
void reveal(float p,float k,float fromX,float fromY,float toX,float toY,const std::function<void()>& draw){
 p=sat(p);if(p<.012f)return;
 float outer=opacity;Matrix3x2F before;canvas->GetTransform(&before);
 auto place=Matrix3x2F::Translation(-fromX,-fromY)*Matrix3x2F::Scale(k,k)*Matrix3x2F::Translation(toX,toY)*before;
 bool plain=std::abs(k-1)<.0015f&&std::abs(toX-fromX)+std::abs(toY-fromY)<.02f;
 opacity=outer*p;
 ComPtr<ID2D1BitmapRenderTarget> layer;
 if(p<.985f&&!ui.reduce&&blur&&canvas==root.Get()){
  // Blurred content does not need every pixel.
  float sigma=(1-p)*7*ui.scale,q=sigma>2?.5f:1.f;
  layer=veil(UINT(ceilf(pxW*q)),UINT(ceilf(pxH*q)));
  if(layer){
   canvas=layer.Get();layer->BeginDraw();layer->Clear(ColorF(0u,0.f));
   layer->SetTransform(place*Matrix3x2F::Scale(q,q));
   draw();canvas=root.Get();
   ComPtr<ID2D1Bitmap> image;
   if(SUCCEEDED(layer->EndDraw())&&SUCCEEDED(layer->GetBitmap(&image))){
    blur->SetInput(0,image.Get());blur->SetValue(D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION,std::max(.1f,sigma*q));
    canvas->SetTransform(Matrix3x2F::Scale(1/q,1/q));
    context->DrawImage(blur.Get(),Point2F(),D2D1_INTERPOLATION_MODE_LINEAR,D2D1_COMPOSITE_MODE_SOURCE_OVER);
    canvas->SetTransform(before);
   }
  }
 }
 if(!layer){if(!plain)canvas->SetTransform(place);draw();if(!plain)canvas->SetTransform(before);}
 opacity=outer;
}
// A soft shadow behind the open panel. It lives in its own click-through window so the area
// around Cove keeps working normally.
void drawHalo(LONG left,LONG top,float w,float h,float strength){
 if(!halo||strength<.01f){if(halo&&IsWindowVisible(halo))ShowWindow(halo,SW_HIDE);return;}
 // Behind a panel that holds still the shadow stays as it is.
 static std::array<float,6> drawn{};std::array<float,6> now{float(left),float(top),w,h,strength,ui.scale};
 if(haloDC&&now==drawn&&IsWindowVisible(halo))return;
 drawn=now;
 float s=ui.scale;int m=int(ceilf(34*s)),drop=int(9*s);
 int pw=int(ceilf(w*s)),ph=int(ceilf(h*s)),W=pw+m*2,H=ph+m*2;
 if(W>haloW||H>haloH||haloW>W*3){
  clearHalo();haloW=(W+63)&~63;haloH=(H+31)&~31;haloDC=CreateCompatibleDC(nullptr);
  BITMAPINFO info{};auto& bi=info.bmiHeader;bi.biSize=sizeof bi;bi.biWidth=haloW;bi.biHeight=-haloH;bi.biPlanes=1;bi.biBitCount=32;
  haloDib=CreateDIBSection(haloDC,&info,DIB_RGB_COLORS,(void**)&haloBits,nullptr,0);
  if(!haloDC||!haloDib){if(haloDC)DeleteDC(haloDC);haloDC=nullptr;haloW=haloH=0;return;}
  haloOld=(HBITMAP)SelectObject(haloDC,haloDib);
 }
 GdiFlush();
 float r=corner(w,h)*s,hx=pw*.5f-r,hy=ph*.5f-r,reach=float(m),inner=reach*.45f;
 auto pixel=(DWORD*)haloBits;
 // One quadrant is computed and mirrored.
 for(int y=0;y<(H+1)/2;y++){
  float dy=std::abs(y+.5f-H*.5f)-hy;auto row=pixel+size_t(y)*haloW,twin=pixel+size_t(H-1-y)*haloW;
  for(int x=0;x<(W+1)/2;x++){
   float dx=std::abs(x+.5f-W*.5f)-hx,d;
   if(dx>0&&dy>0)d=sqrtf(dx*dx+dy*dy)-r;else d=std::max(dx,dy)-r;
   float t=sat((reach-d)/(reach+inner));
   DWORD v=DWORD(t*t*t*.5f*strength*255+.5f)<<24;
   row[x]=row[W-1-x]=twin[x]=twin[W-1-x]=v;
  }
 }
 POINT at{left-m,top-m+drop},origin{};SIZE size{W,H};BLENDFUNCTION blend{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
 UpdateLayeredWindow(halo,nullptr,&at,&size,haloDC,&origin,0,&blend,ULW_ALPHA);
 if(!IsWindowVisible(halo))SetWindowPos(halo,window,0,0,0,0,SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOSIZE|SWP_SHOWWINDOW);
}
}
using namespace gfx;
bool startGraphics(){
 if(FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,__uuidof(ID2D1Factory1),nullptr,reinterpret_cast<void**>(d2.GetAddressOf()))))return false;
 if(FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),(IUnknown**)dw.GetAddressOf())))return false;
 dw.As(&dw6);loadInter();useInstalled(L"SF Pro",L"SF Pro Text",L"SF Pro Display");
 auto style=StrokeStyleProperties(D2D1_CAP_STYLE_ROUND,D2D1_CAP_STYLE_ROUND,D2D1_CAP_STYLE_ROUND,D2D1_LINE_JOIN_ROUND);
 d2->CreateStrokeStyle(style,nullptr,0,&stroke);
 if(!testing){
  WNDCLASSW wc{};wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"CoveHalo";wc.lpfnWndProc=DefWindowProcW;RegisterClassW(&wc);
  halo=CreateWindowExW(WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TOPMOST,wc.lpszClassName,L"",WS_POPUP,0,0,1,1,nullptr,nullptr,wc.hInstance,nullptr);
  startGlass();
 }
 return makeTarget();
}
void hideHalo(){if(halo&&IsWindowVisible(halo))ShowWindow(halo,SW_HIDE);hideGlass();}
void raiseHalo(){if(halo&&IsWindowVisible(halo))SetWindowPos(halo,window,0,0,0,0,SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOSIZE);}
void stopGraphics(){stopGlass();if(halo)DestroyWindow(halo);halo=nullptr;clearHalo();discard();formats.clear();stroke.Reset();unloadInter();dw.Reset();d2.Reset();}
void resetImages(){pictures.clear();}
float measure(const wstring& msg,float size,bool semi){
 if(msg.empty())return 0;
 auto fmt=style(size,semi);if(!fmt)return 0;
 fmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
 ComPtr<IDWriteTextLayout> layout;
 if(FAILED(dw->CreateTextLayout(msg.data(),UINT32(msg.size()),fmt,20000,200,&layout)))return 0;
 DWRITE_TEXT_METRICS m{};layout->GetMetrics(&m);return m.widthIncludingTrailingWhitespace;
}
int rowsOf(const wstring& msg,float size,float width){
 auto fmt=msg.empty()?nullptr:style(size,true);if(!fmt)return 1;
 ComPtr<IDWriteTextLayout> layout;
 if(FAILED(dw->CreateTextLayout(msg.data(),UINT32(msg.size()),fmt,width,2000,&layout)))return 1;
 layout->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);
 DWRITE_TEXT_METRICS m{};layout->GetMetrics(&m);return std::max(1,int(m.lineCount));
}
Hit hitTest(float x,float y){
 for(auto it=ui.hits.rbegin();it!=ui.hits.rend();++it){
  const Hit& a=*it;
  if(x>=a.x&&x<a.x+a.w&&y>=a.y&&y<a.y+a.h)return a;
 }
 return {};
}
static double drawnAt=0;
// One step of the playing bars. At rest nothing else changes, so only their rectangle is touched.
void renderWave(){
 if(!wave.live||!canvas||!surface||ui.drawing||!IsWindowVisible(window)||(ui.expanded&&nowMs()-drawnAt>200)||
    (wave.call&&int((nowMs()-ui.call.started)/1000)!=int((drawnAt-ui.call.started)/1000))){render();return;}
 float s=ui.scale;float reach=wave.call?24.5f:14.5f;auto area=rect(wave.x-reach*wave.scale,wave.y-10*wave.scale,2*reach*wave.scale,20*wave.scale);
 ui.drawing=true;opacity=1;
 canvas->BeginDraw();canvas->SetTransform(base);
 canvas->PushAxisAlignedClip(area,D2D1_ANTIALIAS_MODE_ALIASED);canvas->Clear(ColorF(0u,1.f));
 if(wave.call)voices(wave.x,wave.y,wave.scale);else waveform(wave.x,wave.y,wave.scale);
 canvas->PopAxisAlignedClip();
 HRESULT hr=canvas->EndDraw();ui.drawing=false;
 if(FAILED(hr)){discard();render();return;}
 GdiFlush();
 RECT dirty{LONG(floorf(area.left*s+base._31))-1,LONG(floorf(area.top*s+base._32))-1,LONG(ceilf(area.right*s+base._31))+1,LONG(ceilf(area.bottom*s+base._32))+1};
 POINT from{};SIZE size{LONG(pxW),LONG(pxH)};BLENDFUNCTION blend{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
 UPDATELAYEREDWINDOWINFO info{};info.cbSize=sizeof info;info.psize=&size;info.hdcSrc=surface;info.pptSrc=&from;info.pblend=&blend;info.dwFlags=ULW_ALPHA;info.prcDirty=&dirty;
 if(!UpdateLayeredWindowIndirect(window,&info))render();
}
void render(){
 if(!window||ui.drawing||ui.first||!d2)return;
 if(!testing&&(locked||ui.hidden||(fullscreen&&!ui.alert))){
  if(IsWindowVisible(window))ShowWindow(window,SW_HIDE);
  hideHalo();return;
 }
 if(!canvas&&!makeTarget())return;
 float w=std::max(70.f,ui.p(Width)),h=std::max(30.f,ui.p(Height));
 float distance=48*std::max(0.f,ui.p(Split))*(1-ease(h,40,63));
 float s=ui.scale,room=ui.p(Tabs)>.01f&&!ui.changing()?tabGap+tabH+2:0;
 ui.above=ui.low?room:0;
 // Small shapes grow from their middle, panels grow away from the edge of the screen.
 float grown=std::max(sat(ui.p(Readout)),sat(ui.p(Alert)+ui.p(Old)))*(1-ease(h,48,84));
 float align=std::clamp((h-38.f)*.5f,0.f,4.f)*grown,docked=std::clamp(ui.p(Dock),0.f,1.f);
 float high=std::max(ui.y-4*s,ui.y-align*s),deep=ui.floor+std::min(4*s,align*s)-h*s;
 float edge=high+(deep-high)*docked-(pad+ui.above)*s,part=0,aside=0;
 // At the bottom the lower edge has to hold still while the height changes, so it is placed between pixels.
 LONG left=0,top=LONG(lround(edge));
 if(docked>0&&frameTimer){top=LONG(floorf(edge));part=edge-top;}
 // The width changes evenly on both sides. In motion the left edge is placed between pixels too, or the content would tick.
 float side=ui.x-(w+distance+pad*2)*s*.5f;
 if(frameTimer){left=LONG(floorf(side));aside=side-left;}
 pxW=UINT(ceilf((w+distance+pad*2)*s+aside));pxH=UINT(ceilf((h+room+pad*2)*s+part));
 if(!bind(pxW,pxH))return;
 ui.drawing=true;ui.hits.clear();veilsUsed=0;wave.live=false;drawnAt=nowMs();
 canvas->BeginDraw();canvas->SetTransform(Matrix3x2F::Identity());canvas->Clear(ColorF(0u,0.f));
 float zoom=1-.04f*ui.p(Click);
 base=Matrix3x2F::Scale(s*zoom,s*zoom)*Matrix3x2F::Translation(s*(pad+w*(1-zoom)*.5f)+aside,s*(pad+ui.above+h*(1-zoom)*.5f)+part);
 canvas->SetTransform(base);
 opacity=1;
 if(distance>.01f)drawBadge(w,distance);
 auto path=contour(w,h);
 if(path){
  canvas->FillGeometry(path.Get(),brush(black));
  canvas->PushLayer(LayerParameters(InfiniteRect(),path.Get()),clipLayer.Get());
  drawScenes(w,h,distance);
  // A hairline keeps the edge legible over dark windows.
  opacity=1;canvas->DrawGeometry(path.Get(),brush(white,.085f*(1-sat(distance/3))),2);
  canvas->PopLayer();
 }
 if(!frameTimer)left=LONG(lround(ui.x-pxW*.5f));
 pixelBounds={left,top,left+LONG(pxW),top+LONG(pxH)};
 panelAt=Point2F(left+pad*s+aside,top+part+(pad+ui.above)*s);
 tabsAt={};opacity=1;canvas->SetTransform(base);drawTabs(w,h);
 HRESULT hr=canvas->EndDraw();
 if(FAILED(hr)){discard();ui.drawing=false;return;}
 GdiFlush();
 POINT pos{left,top},src{0,0};SIZE sz{LONG(pxW),LONG(pxH)};
 BLENDFUNCTION blend{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
 drawHalo(LONG(lround(panelAt.x)),LONG(lround(panelAt.y)),w,h,ease(h,44,120));
 if(!UpdateLayeredWindow(window,nullptr,&pos,&sz,surface,&src,0,&blend,ULW_ALPHA))ui.debug=true;
 if(!testing&&!IsWindowVisible(window))SetWindowPos(window,HWND_TOPMOST,0,0,0,0,SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOSIZE|SWP_SHOWWINDOW);
 placeGlass(tabsAt.x,tabsAt.y,tabsAt.w,tabsAt.h,tabsAt.p);
 ui.drawing=false;
}
bool typeReady(){return !!inter;}
const wchar_t* typeName(){return textFace?textFace:inter?L"Inter":L"Segoe UI";}
// The lookup must find an installed variable family, an installed pair, and nothing when absent.
bool testType(){
 bool variable=useInstalled(L"Segoe UI Variable",L"-",L"-")||useInstalled(L"Segoe UI",L"-",L"-");float a=measure(L"Hồ sơ 2026",17,true);
 bool pair=useInstalled(L"-",L"Segoe UI",L"Arial")&&!wcscmp(textFace,L"Segoe UI")&&!wcscmp(displayFace,L"Arial");
 bool absent=!useInstalled(L"-",L"-",L"-");float b=measure(L"Hồ sơ 2026",17,true);
 useInstalled(L"SF Pro",L"SF Pro Text",L"SF Pro Display");
 return variable&&pair&&absent&&a>10&&b>10&&std::abs(a-b)>.05f;
}
bool snapshot(const fs::path& out){
 if(!bits)return false;
 ComPtr<IWICImagingFactory> f;ComPtr<IWICStream> stream;ComPtr<IWICBitmapEncoder> codec;ComPtr<IWICBitmapFrameEncode> frame;
 if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&f)))||
    FAILED(f->CreateStream(&stream))||FAILED(stream->InitializeFromFilename(out.c_str(),GENERIC_WRITE))||
    FAILED(f->CreateEncoder(GUID_ContainerFormatPng,nullptr,&codec))||FAILED(codec->Initialize(stream.Get(),WICBitmapEncoderNoCache))||
    FAILED(codec->CreateNewFrame(&frame,nullptr))||FAILED(frame->Initialize(nullptr))||FAILED(frame->SetSize(pxW,pxH)))return false;
 auto pixel=GUID_WICPixelFormat32bppBGRA;
 if(FAILED(frame->SetPixelFormat(&pixel)))return false;
 std::vector<BYTE> data(bits,bits+capW*pxH*4);
 for(size_t i=0;i<data.size();i+=4)if(data[i+3]){
  for(int j=0;j<3;++j)data[i+j]=BYTE(std::min(255,int(data[i+j])*255/data[i+3]));
 }
 return SUCCEEDED(frame->WritePixels(pxH,capW*4,UINT(data.size()),data.data()))&&SUCCEEDED(frame->Commit())&&SUCCEEDED(codec->Commit());
}
