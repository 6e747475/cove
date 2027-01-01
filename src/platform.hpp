#pragma once
#define WINVER 0x0A00
#define _WIN32_WINNT 0x0A00
#define NOMINMAX
#define UNICODE
#define _UNICODE
#include <winsock2.h>
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <wrl/client.h>
#include <roapi.h>
#include <winstring.h>
#include <string>
#include <vector>
#include <algorithm>
#include <memory>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <utility>
#include <mutex>
#include <thread>
#include <condition_variable>
#include <deque>
#include <filesystem>
using Microsoft::WRL::ComPtr;
using std::wstring;
namespace fs=std::filesystem;
using Clock=std::chrono::steady_clock;
inline double nowMs(){return std::chrono::duration<double,std::milli>(Clock::now().time_since_epoch()).count();}
inline wstring trim(wstring s){
 auto a=s.find_first_not_of(L" \t\n\r\ufeff");if(a==wstring::npos)return L"";
 return s.substr(a,s.find_last_not_of(L" \t\n\r")-a+1);
}
inline std::string utf8(const wstring& s){
 int len=WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),nullptr,0,nullptr,nullptr);
 std::string out(len,0);if(len)WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),out.data(),len,nullptr,nullptr);return out;
}
inline wstring wide(const std::string& s){
 int len=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),nullptr,0);
 wstring out(len,0);if(len)MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),out.data(),len);return out;
}
struct HStr{
 HSTRING h=nullptr;
 HStr()=default;
 explicit HStr(const wstring& text){WindowsCreateString(text.c_str(),UINT(text.size()),&h);}
 ~HStr(){WindowsDeleteString(h);}
 HStr(const HStr&)=delete;
 HStr& operator=(const HStr&)=delete;
 wstring str() const{UINT32 n=0;auto data=WindowsGetStringRawBuffer(h,&n);return n?wstring(data,n):L"";}
};
constexpr UINT MEDIA_CHANGE=WM_APP+21,LYRIC_CHANGE=WM_APP+22,MEDIA_FAILURE=WM_APP+23;
struct Pixels;
using ImagePtr=std::shared_ptr<Pixels>;
struct Pixels{
 UINT width=0,height=0;std::vector<BYTE> data;
 DWORD accent=0xffffffff; // One readable color, for text.
 ImagePtr wash;           // The blurred, brightened cover that shows through icons and bars.
};
struct Music {
 wstring source,title,artist,album;
 ImagePtr art;
 double duration=0,position=0,timestamp=0,rate=1;
 bool playing=false,available=false,seekable=false;
 HRESULT error=S_OK;
 double cursor(double t)const{return std::clamp(position+(playing?std::max(0.,t-timestamp)*.001*rate:0.),0.,duration>0?duration:864000.);}
 wstring key()const{return source+L"\n"+artist+L"\n"+title+L"\n"+album;}
};
enum class Control{Refresh,Toggle,Previous,Next,Seek};
void startMedia(HWND,bool prefer);
void mediaRoute(bool prefer);
void sendControl(Control,double pos=0,const wstring& expectedTrack={});
void stopMedia();
ImagePtr readImage(IStream*,UINT);
DWORD coverAccent(const Pixels&);
void colorCover(Pixels&);
ImagePtr exampleCover();
bool testMedia();
struct Line{double at;wstring text;};
using Lines=std::vector<Line>;
struct Lyrics{
 wstring key,notice;Lines lines;bool otherVersion=false,noMatch=false;
 // A corrected duration can disprove a provisional match. A network error can't.
 bool replaces(const Lines& current)const{return current.empty()||!lines.empty()||noMatch;}
};
Lines parseLRC(const wstring&);
Lines loadLRC(const fs::path&);
int lineAt(const Lines&,double);
void requestLyrics(HWND,const Music&);
void stopLyrics();
void cancelLyrics();
bool testLyrics();
void rememberLRC(const Music&,const wstring& path);
wstring recallLRC(const Music&);
void forgetLRC(const Music&);
struct ShelfItem{
 wstring path,name;
 ImagePtr icon;
};
extern std::vector<ShelfItem> shelf;
extern size_t shelfFirst;
extern bool dragOver;
void shelfChanged(bool drop);
void dropHint(bool);
void assignLyrics(const wstring&);
void shelfAdd(const std::vector<wstring>&,bool incoming=false);
void shelfRemove(size_t);
void shelfDrag(size_t);
void browseFiles(HWND,bool lyrics=false);
bool mountShelf(HWND);
void unmountShelf(HWND);
void shelfCopy(size_t);
bool testShelf();
void shelfReveal(size_t);
void shelfPersist();
void loadShelf();
extern fs::path dataPath;
