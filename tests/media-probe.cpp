#include "../src/platform.hpp"
#include <iostream>
// No transport commands are sent to other applications during this check.
int main(int argc,char**){
 auto w=CreateWindowW(L"STATIC",L"Cove media check",0,0,0,10,10,HWND_MESSAGE,nullptr,nullptr,nullptr);
 if(!w)return 2;
 bool synthetic=argc>1;
 startMedia(w,false);
 double end=nowMs()+(synthetic?12000:5000);
 int rc=3;
 int sent=0,failures=0;
 while(nowMs()<end){
  MSG msg;
  while(PeekMessage(&msg,nullptr,0,0,PM_REMOVE)){
   if(msg.message==MEDIA_CHANGE){
    std::unique_ptr<Music> m((Music*)msg.lParam);
    bool fixture=m->title==L"Cove SMTC fixture"&&m->artist==L"Cove self-test";
    printf("Manager HRESULT=%08lx session=%d fixture=%d artwork=%d seek=%d playing=%d\n",m->error,m->available,fixture,!!m->art,m->seekable,m->playing);
    if(!synthetic){rc=FAILED(m->error)?4:0;end=0;break;}
    if(fixture){
     if(!m->playing||m->duration!=210||m->position<83||m->position>125){rc=5;end=0;break;}
     if(sent==0&&!m->art){printf("No artwork provided by the session.\n");}
     Control buttons[]={Control::Toggle,Control::Next,Control::Previous};
     if(sent==3){rc=failures?6:0;end=0;break;}
     sendControl(buttons[sent++],0,m->key());
    }
   }
   if(msg.message==MEDIA_FAILURE){++failures;printf("Transport declined %lld\n",(long long)msg.lParam);}
   TranslateMessage(&msg);DispatchMessage(&msg);
  }
  Sleep(15);
 }
 stopMedia();DestroyWindow(w);
 if(synthetic)printf("Transport requests=%d declined=%d\n",sent,failures);
 return rc;
}
