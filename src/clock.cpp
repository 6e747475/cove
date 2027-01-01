// Frame pacing. A small thread waits for the compositor and asks the UI thread for one frame
// per refresh while something moves. It sleeps on a condition variable the rest of the time.
#include "app.hpp"
#include <dwmapi.h>

bool frameTimer=false;
namespace {
std::thread pacer;
std::mutex gate;
std::condition_variable wake;
bool running=false,quitting=false;
std::atomic_bool posted=false;
using WaitClock=DWORD(WINAPI*)(UINT,const HANDLE*,DWORD);
using BoostClock=HRESULT(WINAPI*)(BOOL);
void pace(){
 // Windows 11 exposes the compositor clock. DwmFlush is the older equivalent.
 auto dcomp=LoadLibraryExW(L"dcomp.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
 auto wait=dcomp?reinterpret_cast<WaitClock>(reinterpret_cast<void*>(GetProcAddress(dcomp,"DCompositionWaitForCompositorClock"))):nullptr;
 auto boost=dcomp?reinterpret_cast<BoostClock>(reinterpret_cast<void*>(GetProcAddress(dcomp,"DCompositionBoostCompositorClock"))):nullptr;
 bool boosted=false;
 while(true){
  {
   std::unique_lock l(gate);
   if(!running&&boosted){boosted=false;boost(FALSE);}
   wake.wait(l,[]{return running||quitting;});
   if(quitting)break;
  }
  if(boost&&!boosted)boosted=SUCCEEDED(boost(TRUE));
  double before=nowMs();
  if(wait)wait(0,nullptr,50);else DwmFlush();
  if(nowMs()-before<1)Sleep(7); // The display is off or the clock is unavailable.
  if(!posted.exchange(true))PostMessageW(window,FRAME,0,0);
 }
 if(boosted)boost(FALSE);
 if(dcomp)FreeLibrary(dcomp);
}
}
void armFrame(){
 if(frameTimer||testing)return;
 ui.last=nowMs();frameTimer=true;
 std::lock_guard l(gate);
 if(!pacer.joinable())pacer=std::thread(pace);
 running=true;wake.notify_one();
}
void stopFrames(){
 frameTimer=false;std::lock_guard l(gate);running=false;
}
void frameDone(){posted=false;}
void stopClock(){
 {std::lock_guard l(gate);running=false;quitting=true;wake.notify_one();}
 if(pacer.joinable())pacer.join();
}
