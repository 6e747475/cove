#include "platform.hpp"
#include <winhttp.h>
#include <windows.data.json.h>
#include <fstream>
#include <sstream>
#include <cwctype>
#include <map>

namespace {
bool stamp(const wstring& raw,double& n){
 auto colon=raw.find(L':');if(colon==0||colon>4)return false;
 auto minute=raw.substr(0,colon),sec=raw.substr(colon+1);
 if(sec.empty()||sec.size()>8||minute.find_first_not_of(L"0123456789")!=wstring::npos)return false;
 auto point=sec.find_first_of(L".,:");
 if(point!=wstring::npos)sec[point]=L'.';
 if(!iswdigit(sec.front())||sec.find_first_not_of(L"0123456789.")!=wstring::npos||std::count(sec.begin(),sec.end(),L'.')>1)return false;
 double s=wcstod(sec.c_str(),nullptr);if(s>=60)return false;
 n=wcstol(minute.c_str(),nullptr,10)*60+s;return true;
}
wstring stripTiming(const wstring& text){
 wstring out;
 for(size_t i=0;i<text.size();i++){
  if(text[i]==L'<'){
   auto end=text.find('>',i+1);double t;
   if(end!=wstring::npos&&stamp(text.substr(i+1,end-i-1),t)){i=end;continue;}
  }
  if(text[i]>=32||text[i]==L'\t')out+=text[i];
 }
 return trim(out.substr(0,640));
}
}
Lines parseLRC(const wstring& raw){
 Lines out;std::wistringstream input(raw);wstring row;double offset=0;
 while(std::getline(input,row)&&out.size()<12000){
  row=trim(row);size_t k=0;std::vector<double> times;
  while(k<row.size()&&row[k]==L'['&&times.size()<40){
   size_t end=row.find(']',k+1);if(end==wstring::npos)break;
   auto tag=row.substr(k+1,end-k-1);double t;
   if(stamp(tag,t))times.push_back(t);
   else if(tag.rfind(L"offset:",0)==0)offset=wcstol(tag.c_str()+7,nullptr,10)/1000.;
   else if(!times.empty())break;
   k=end+1;
  }
  if(times.empty())continue;
  auto text=stripTiming(row.substr(k));
  for(double t:times)out.push_back({t,text});
 }
 std::stable_sort(out.begin(),out.end(),[](const Line& a,const Line& b){return a.at<b.at;});
 Lines normalized;
 for(auto& line:out){
  line.at=std::max(0.,line.at-offset);
  if(!normalized.empty()&&std::abs(line.at-normalized.back().at)<.003){
   if(normalized.back().text.empty())normalized.back().text=line.text;
   continue;
  }
  normalized.push_back(std::move(line));
 }
 return normalized;
}
int lineAt(const Lines& lines,double t){
 auto it=std::upper_bound(lines.begin(),lines.end(),t,[](double x,const Line& y){return x<y.at;});
 return int(it-lines.begin())-1;
}
Lines loadLRC(const fs::path& file){
 std::ifstream stream(file,std::ios::binary|std::ios::ate);
 if(!stream||stream.tellg()<=0||stream.tellg()>1024*1024)return {};
 std::string data(size_t(stream.tellg()),0);stream.seekg(0);if(!stream.read(data.data(),data.size()))return {};
 if(data.size()>2&&data[0]=='\xff'&&data[1]=='\xfe'){
  wstring ws((data.size()-2)/2,0);memcpy(ws.data(),data.data()+2,ws.size()*2);return parseLRC(ws);
 }
 return parseLRC(wide(data));
}
namespace {
using namespace ABI::Windows::Data::Json;
struct Http{
 HINTERNET h;
 ~Http(){if(h)WinHttpCloseHandle(h);}
};
std::atomic_int ticket=0;
std::mutex gate;
std::condition_variable signalWork;
std::thread worker;
bool quitting=false;
struct Job{HWND hwnd{};int serial=0;Music track;};
Job pending;
double after=0;
wstring encode(const wstring& text){
 auto bytes=utf8(text);wstring out;const wchar_t* hex=L"0123456789ABCDEF";
 for(unsigned char b:bytes){
  if((b>='A'&&b<='Z')||(b>='a'&&b<='z')||(b>='0'&&b<='9')||b=='-'||b=='_'||b=='.'||b=='~')out+=wchar_t(b);
  else{out+=L'%';out+=hex[b>>4];out+=hex[b&15];}
 }
 return out;
}
wstring field(IJsonObject* obj,const wchar_t* key){
 HStr name(key),result;if(FAILED(obj->GetNamedString(name.h,&result.h)))return {};
 return result.str();
}
// Linguistic comparison: ignores case beyond ASCII and treats composed and decomposed accents alike.
bool sameText(const wstring& a,const wstring& b){
 return CompareStringEx(LOCALE_NAME_INVARIANT,NORM_IGNORECASE|NORM_IGNOREWIDTH,a.data(),int(a.size()),b.data(),int(b.size()),nullptr,nullptr,0)==CSTR_EQUAL;
}
wstring lower(wstring s){if(!s.empty())CharLowerBuffW(s.data(),DWORD(s.size()));return s;}
wstring plainQuotes(wstring s){for(auto& c:s)if(c==0x2019||c==0x2018)c=L'\'';return trim(s);}
wstring leadArtist(const wstring& raw){
 auto s=plainQuotes(raw),low=lower(s);size_t end=s.size();
 for(auto mark:{L",",L";",L" & ",L" feat. ",L" feat ",L" ft. ",L" ft ",L" x ",L" và "})end=std::min(end,low.find(mark));
 auto first=trim(s.substr(0,end));return first.empty()?s:first;
}
// Players and lyric sites order and shorten artist lists differently. One name in common is enough.
bool shareArtist(const wstring& one,const wstring& two){
 auto names=[](const wstring& raw){
  std::vector<wstring> list;auto s=plainQuotes(raw);
  while(!s.empty()){
   auto low=lower(s);size_t at=wstring::npos,skip=0;
   for(wstring mark:{L",",L";",L" & ",L" feat. ",L" feat ",L" ft. ",L" ft ",L" x ",L" và "})if(auto k=low.find(mark);k<at){at=k;skip=mark.size();}
   auto name=trim(s.substr(0,at));if(!name.empty())list.push_back(name);
   s=at==wstring::npos?L"":s.substr(at+skip);
  }
  return list;
 };
 auto theirs=names(two);
 for(auto& a:names(one))for(auto& b:theirs)if(sameText(a,b))return true;
 return false;
}
// Only discard complete, recognized suffixes. In particular, a credit can itself contain a version.
bool versionWords(wstring s){
 for(auto& c:s)if(!iswalnum(c))c=L' ';
 std::wistringstream words(lower(s));wstring word;
 while(words>>word)for(auto tag:{L"live",L"remix",L"mix",L"acoustic",L"sped",L"spedup",L"karaoke",
     L"instrumental",L"cover",L"covers",L"slowed",L"edit",L"unplugged",L"reverb",L"version",L"demo",L"duet"})
  if(word==tag)return true;
 return false;
}
struct TrackName{
 wstring title,artist;
 bool duet=false,video=false,vevo=false;
};
std::vector<wstring> wordsOf(wstring s){
 s=lower(s);if(auto mv=s.find(L"m/v");mv!=wstring::npos)s.erase(mv+1,1);
 for(auto& c:s)if(!iswalnum(c))c=L' ';
 std::wistringstream in(s);std::vector<wstring> out;wstring word;while(in>>word)out.push_back(word);return out;
}
// "feat. X", without swallowing a version that hides in the same words.
bool featuring(const wstring& part){
 auto s=trim(lower(part));
 for(wstring intro:{L"feat.",L"feat ",L"featuring ",L"ft.",L"ft ",L"with "})
  if(s.starts_with(intro)&&s.size()>intro.size()&&!versionWords(s))return true;
 return false;
}
bool credit(const wstring& part,TrackName& name){
 auto s=trim(lower(part));
 if(s==L"duet"||s==L"duet version"||s==L"song ca"){name.duet=true;return true;}
 for(auto label:{L"bonus track",L"mono",L"stereo",L"mono version",L"stereo version"})if(s==label)return true;
 auto words=wordsOf(part);if(words.empty())return false;
 // A label counts only when every word in it belongs to that kind of label. "Remastered Live" and
 // "Remasterpiece" are not remasters, and "Video Games" is not a video.
 auto only=[&](std::initializer_list<const wchar_t*> allowed,bool years){
  return std::all_of(words.begin(),words.end(),[&](const wstring& w){
   return std::any_of(allowed.begin(),allowed.end(),[&](auto a){return w==a;})||(years&&w.size()==4&&w.find_first_not_of(L"0123456789")==wstring::npos);});
 };
 auto has=[&](std::initializer_list<const wchar_t*> any){
  return std::any_of(words.begin(),words.end(),[&](const wstring& w){return std::any_of(any.begin(),any.end(),[&](auto a){return w==a;});});
 };
 if(has({L"remaster",L"remastered"})&&only({L"remaster",L"remastered",L"version",L"digital",L"digitally",L"mono",L"stereo"},true))return true;
 if(has({L"official",L"video",L"audio",L"mv",L"visualizer",L"lyric",L"lyrics",L"hd",L"4k"})&&
    only({L"official",L"music",L"video",L"audio",L"mv",L"visualizer",L"lyric",L"lyrics",L"hd",L"hq",L"uhd",L"4k",L"full"},false)){
  if(has({L"official",L"video",L"audio",L"mv",L"visualizer",L"lyric",L"lyrics"}))name.video=true;
  return true;
 }
 return featuring(part);
}
wstring joined(wstring s){std::erase(s,L' ');return s;}
TrackName trackName(const wstring& title,const wstring& artist,bool player){
 TrackName n{plainQuotes(title),plainQuotes(artist)};
 auto& s=n.title;
 if(player)for(size_t i=1;i+1<s.size();i++)if((s[i]==L'|'||s[i]==0xff5c)&&s[i-1]==L' '&&s[i+1]==L' ')s[i]=L'-';
 for(size_t i=1;i+1<s.size();i++)if((s[i]==L'–'||s[i]==L'—')&&s[i-1]==L' '&&s[i+1]==L' ')s[i]=L'-';
 // Guests in brackets can stand anywhere, for example before "- Live".
 for(size_t open=0;(open=s.find_first_of(L"([",open))!=wstring::npos;){
  auto close=s.find(s[open]==L'('?L')':L']',open);if(close==wstring::npos)break;
  auto inside=s.substr(open+1,close-open-1);
  if(open&&inside.find_first_of(L"([")==wstring::npos&&featuring(inside)){
   s.erase(open,close-open+1);while(open&&open<s.size()&&s[open]==L' '&&s[open-1]==L' ')s.erase(open,1);
  }else open=close;
 }
 s=trim(s);
 for(bool again=true;again&&!s.empty();){
  again=false;
  bool bracket=s.back()==L')'||s.back()==L']';
  auto at=bracket?s.find_last_of(s.back()==L')'?L'(':L'['):s.rfind(L" - ");
  if(at&&at!=wstring::npos){
   auto label=bracket?s.substr(at+1,s.size()-at-2):s.substr(at+3);
   if(label.find_first_of(L"()[]")==wstring::npos&&credit(label,n)){s=trim(s.substr(0,at));again=true;continue;}
  }
  // "Song ft. X" without brackets, at the very end only.
  auto low=lower(s);
  for(wstring intro:{L" feat. ",L" feat ",L" ft. ",L" ft ",L" featuring "})
   if(auto k=low.rfind(intro);k&&k!=wstring::npos&&featuring(s.substr(k+1))&&s.find(L" - ",k)==wstring::npos&&s.find_first_of(L"()[]",k)==wstring::npos){
    s=trim(s.substr(0,k));again=true;break;
   }
 }
 // "Artist - Topic" and "ArtistVEVO" are channel conventions, not general artist aliases.
 auto channel=lower(n.artist);
 bool topic=channel.size()>8&&channel.ends_with(L" - topic");
 if(topic)n.artist=trim(n.artist.substr(0,n.artist.size()-8));
 else if(n.artist.size()>4&&n.artist.ends_with(L"VEVO")){
  n.artist=trim(n.artist.substr(0,n.artist.size()-4));n.vevo=true;
 }else if(player&&channel.size()>9&&channel.ends_with(L" official"))n.artist=trim(n.artist.substr(0,n.artist.size()-9));
 // Only player metadata may substitute an uploader for the artist. Never override a conflicting
 // catalog artist, or mistake "Song - Live" for a song called "Live" by an artist called "Song".
 auto dash=s.find(L" - ");
 if(dash!=wstring::npos){
  auto by=trim(s.substr(0,dash)),song=trim(s.substr(dash+3));
  bool corroborated=sameText(by,n.artist)||(n.vevo&&sameText(joined(by),joined(n.artist)));
  bool upload=player&&n.video&&!topic&&!n.vevo&&!versionWords(n.artist)&&!versionWords(by)&&!versionWords(song);
  // "Song - Artist" is just as common on an artist's own channel.
  bool reversed=player&&!corroborated&&!by.empty()&&sameText(song,n.artist);
  if(reversed)s=by;
  else if(!by.empty()&&!song.empty()&&(corroborated||upload)){
   n.artist=by;s=song;n.vevo=false;
  }
 }
 return n;
}
bool sameArtist(const TrackName& a,const TrackName& b){
 return shareArtist(a.artist,b.artist)||((a.vevo||b.vevo)&&sameText(joined(a.artist),joined(b.artist)));
}
// The site often holds several timings of one song, and some are made up. A real one is confirmed by
// others that were made separately and still agree. Exact copies of one upload count once.
struct Timing{Lines lines;double off=0,score=0;bool alternate=false;int votes=0;};
double agreement(const Lines& a,const Lines& b){
 int close=0,all=0;
 for(auto& line:a){
  if(line.text.empty())continue;
  auto it=std::lower_bound(b.begin(),b.end(),line.at,[](const Line& x,double t){return x.at<t;});double gap=99;
  if(it!=b.end())gap=it->at-line.at;
  if(it!=b.begin())gap=std::min(gap,line.at-std::prev(it)->at);
  ++all;close+=gap<=.8;
 }
 return all?double(close)/all:0;
}
bool copies(const Lines& a,const Lines& b){
 if(a.size()!=b.size())return false;
 for(size_t i=0;i<a.size();i++)if(std::abs(a[i].at-b[i].at)>.03)return false;
 return true;
}
Timing* mostTrusted(std::vector<Timing>& all){
 if(all.empty())return nullptr;
 // Only recordings of about the same length may vouch for each other.
 double nearest=all[0].off;for(auto& t:all)nearest=std::min(nearest,t.off);
 std::vector<Timing*> pool;for(auto& t:all)if(t.off<=nearest+2.5)pool.push_back(&t);
 int most=0;
 for(auto t:pool){
  std::vector<const Lines*> separate{&t->lines};
  for(auto other:pool)if(other!=t&&std::none_of(separate.begin(),separate.end(),[&](auto x){return copies(*x,other->lines);})&&
    std::min(agreement(t->lines,other->lines),agreement(other->lines,t->lines))>=.6)separate.push_back(&other->lines);
  t->votes=int(separate.size());most=std::max(most,t->votes);
 }
 Timing* best=nullptr;
 for(auto t:pool)if(t->votes*10>=most*6&&(!best||t->score<best->score))best=t;
 return best;
}
Lines decode(const wstring& text,const Music& m,bool* otherVersion=nullptr,bool* valid=nullptr){
 ComPtr<IJsonValueStatics> parser;ComPtr<IJsonValue> root;ComPtr<IJsonArray> list;
 ComPtr<ABI::Windows::Foundation::Collections::IVector<IJsonValue*>> items;UINT size=0;
 HStr cls(L"Windows.Data.Json.JsonValue"),body(text);
 if(FAILED(RoGetActivationFactory(cls.h,__uuidof(IJsonValueStatics),reinterpret_cast<void**>(parser.GetAddressOf())))||
    FAILED(parser->Parse(body.h,&root))||!root||FAILED(root->GetArray(&list))||!list||
    FAILED(list.As(&items))||FAILED(items->get_Size(&size)))return {};
 if(valid)*valid=true;
 auto wanted=trackName(m.title,m.artist,true);
 std::vector<Timing> found;HStr duration(L"duration"),instrumental(L"instrumental");
 for(UINT i=0;i<size;++i){
  ComPtr<IJsonObject> record;if(FAILED(list->GetObjectAt(i,&record))||!record)continue;
  boolean backing=false;if(SUCCEEDED(record->GetNamedBoolean(instrumental.h,&backing))&&backing)continue;
  double length=0;record->GetNamedNumber(duration.h,&length);
  if(length<0||(m.duration>0&&length==0))continue;
  auto title=field(record.Get(),L"trackName"),artist=field(record.Get(),L"artistName");
  if(title.empty()||artist.empty()||title.size()+artist.size()>700)continue;
  auto listed=trackName(title,artist,false);
  bool exact=sameText(plainQuotes(title),plainQuotes(m.title))&&sameText(plainQuotes(artist),plainQuotes(m.artist));
  if(!exact&&(!sameText(listed.title,wanted.title)||!sameArtist(listed,wanted)))continue;
  bool alternate=listed.duet!=wanted.duet;
  if(alternate&&!found.empty()&&!found.front().alternate)continue;
  bool timed=m.duration>0&&length>0;double diff=timed?std::abs(length-m.duration):0;
  // Releases of one song often differ by a few seconds of silence. Accept those when nothing closer
  // exists, as long as the lyrics end before this recording does.
  if(diff>10)continue;
  bool otherCut=diff>3||alternate;
  double off=diff;if(!exact)diff+=timed?1:2;
  auto album=field(record.Get(),L"albumName");
  if(!m.album.empty()&&!sameText(album,m.album))diff+=1;
  auto set=parseLRC(field(record.Get(),L"syncedLyrics"));
  if(std::none_of(set.begin(),set.end(),[](const Line& l){return !l.text.empty();})||
     (otherCut&&m.duration>0&&set.back().at>m.duration+1))continue;
  // Don't let a pile of solo timings outvote a duet (or vice versa).
  if(!alternate&&!found.empty()&&found.front().alternate)found.clear();
  found.push_back({std::move(set),off,diff,alternate});
  // Scan the whole response. Bound the cost of comparing timings, not the search rank.
  if(found.size()>64)found.erase(std::max_element(found.begin(),found.end(),[](const Timing& a,const Timing& b){
   return a.off!=b.off?a.off<b.off:a.score<b.score;
  }));
 }
 auto best=mostTrusted(found);if(!best)return {};
 if(otherVersion)*otherVersion=best->off>3||best->alternate;
 return std::move(best->lines);
}
// Cache replies, not decisions. A late duration, another artist or a different cut must be scored again.
constexpr size_t replyLimit=3*1024*1024;
struct ReplyCache{
 struct Entry{wstring path;std::string json;double expires;};
 std::deque<Entry> recent;
 const std::string* get(const wstring& path){
  while(!recent.empty()&&recent.front().expires<=nowMs())recent.pop_front();
  for(auto& e:recent)if(e.path==path)return &e.json;
  return nullptr;
 }
 void put(const wstring& path,std::string json){
  size_t bytes=json.size();
  for(auto& e:recent)bytes+=e.json.size();
  while(!recent.empty()&&(recent.size()>=8||bytes>replyLimit)){
   bytes-=recent.front().json.size();recent.pop_front();
  }
  if(bytes<=replyLimit)recent.push_back({path,std::move(json),nowMs()+600000});
 }
};
// The worker alone calls WinHTTP. A ticket change wakes it even while a send, response or read
// is pending. Closing that asynchronous request cancels it; callbacks can outlive the worker.
HANDLE waiting=nullptr; // borrowed under gate
void wakeWorker(){
 if(waiting)SetEvent(waiting);
 signalWork.notify_one();
}
struct Transfer{
 HANDLE ready=CreateEventW(nullptr,FALSE,FALSE,nullptr);
 char buffer[8192];
 DWORD status=0,count=0;
 ~Transfer(){if(ready)CloseHandle(ready);}
 static void CALLBACK complete(HINTERNET,DWORD_PTR context,DWORD code,void*,DWORD length){
  auto p=reinterpret_cast<Transfer*>(context);if(!p)return;
  if(code==WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING){delete p;return;}
  p->status=code;p->count=length;SetEvent(p->ready);
 }
 bool wait(int serial,DWORD expected){
  {std::lock_guard l(gate);if(ticket!=serial)return false;waiting=ready;}
  auto result=WaitForSingleObject(ready,INFINITE);
  std::lock_guard l(gate);waiting=nullptr;
  return ticket==serial&&result==WAIT_OBJECT_0&&status==expected;
 }
};
struct Client{
 Http session{},host{};
 // 0: answered, 1: no answer, 2: asked to slow down.
 int operator()(int serial,const wstring& path,std::string& json){
  if(!host.h){
   session.h=WinHttpOpen(L"Cove/0.1 (Windows desktop, personal use)",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,nullptr,nullptr,WINHTTP_FLAG_ASYNC);
   if(!session.h||!WinHttpSetTimeouts(session.h,2500,3000,3000,4000))return 1;
   host.h=WinHttpConnect(session.h,L"lrclib.net",INTERNET_DEFAULT_HTTPS_PORT,0);
   if(!host.h)return 1;
  }
  Http request{WinHttpOpenRequest(host.h,L"GET",path.c_str(),nullptr,nullptr,nullptr,WINHTTP_FLAG_SECURE|WINHTTP_FLAG_ESCAPE_DISABLE)};
  DWORD flags=WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_COOKIES;
  if(!request.h||!WinHttpSetOption(request.h,WINHTTP_OPTION_DISABLE_FEATURE,&flags,sizeof(flags)))return 1;
  auto state=std::make_unique<Transfer>();auto context=reinterpret_cast<DWORD_PTR>(state.get());
  if(!state->ready||!WinHttpSetOption(request.h,WINHTTP_OPTION_CONTEXT_VALUE,&context,sizeof(context))||
     WinHttpSetStatusCallback(request.h,Transfer::complete,WINHTTP_CALLBACK_FLAG_ALL_COMPLETIONS|WINHTTP_CALLBACK_FLAG_HANDLES,0)==WINHTTP_INVALID_STATUS_CALLBACK)return 1;
  auto p=state.release(); // HANDLE_CLOSING releases the buffer after the last callback.
  if(ticket!=serial||!WinHttpSendRequest(request.h,L"Accept: application/json\r\n",DWORD(-1),nullptr,0,0,context)||
     !p->wait(serial,WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE)||!WinHttpReceiveResponse(request.h,nullptr)||
     !p->wait(serial,WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE))return 1;
  DWORD status=0,len=sizeof(status);
  WinHttpQueryHeaders(request.h,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&status,&len,nullptr);
  if(status==429){
   DWORD wait=60;len=sizeof(wait);
   WinHttpQueryHeaders(request.h,WINHTTP_QUERY_RETRY_AFTER|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&wait,&len,nullptr);
   after=nowMs()+1000.*std::max(DWORD(60),wait);return 2;
  }
  if(status!=200)return 1;
  while(ticket==serial){
   if(!WinHttpReadData(request.h,p->buffer,sizeof p->buffer,nullptr)||!p->wait(serial,WINHTTP_CALLBACK_STATUS_READ_COMPLETE))return 1;
   if(!p->count)return 0;
   if(json.size()+p->count>replyLimit)return 1;
   json.append(p->buffer,p->count);
  }
  return 1;
 }
};
Lyrics query(const Job& j,ReplyCache& cache,auto&& ask){
 auto& m=j.track;
 Lyrics out{m.key(),L"Lyrics unavailable",{}};
 if(m.title.empty()||m.artist.empty()||m.title.size()+m.artist.size()>700){out.notice=L"Drop a timed .lrc file";return out;}
 // First by title and lead artist. If that finds nothing usable, by title alone: the artist is still
 // compared here, but no longer has to be spelled or ordered the way the site has it.
 auto name=trackName(m.title,m.artist,true);
 auto title=L"/api/search?track_name="+encode(name.title);
 for(auto& path:{title+L"&artist_name="+encode(leadArtist(name.artist)),title}){
  if(ticket!=j.serial)return out;
  auto cached=cache.get(path);std::string json;
  if(!cached){
   int answer=nowMs()<after?2:ask(j.serial,path,json);
   if(answer==2){out.notice=L"LRCLIB busy · Try later";return out;}
   if(answer||ticket!=j.serial)return out;
  }
  bool valid=false;
  out.lines=decode(wide(cached?*cached:json),m,&out.otherVersion,&valid);
  if(!valid)return out;
  if(!cached)cache.put(path,std::move(json));
  if(!out.lines.empty()){out.notice.clear();return out;}
 }
 out.noMatch=true;out.notice=L"No match · Drop an .lrc";return out;
}
void work(){
 auto hr=RoInitialize(RO_INIT_MULTITHREADED);
 ReplyCache cache;
 while(true){
  Job j;
  {
   std::unique_lock l(gate);
   signalWork.wait(l,[]{return quitting||pending.serial;});
   if(quitting)break;
   j=std::move(pending);pending={};
   if(signalWork.wait_for(l,std::chrono::milliseconds(480),[&]{return quitting||ticket!=j.serial;}))continue;
  }
  auto result=std::make_unique<Lyrics>(query(j,cache,Client{}));
  if(ticket==j.serial&&PostMessageW(j.hwnd,LYRIC_CHANGE,0,(LPARAM)result.get()))result.release();
 }
 if(SUCCEEDED(hr))RoUninitialize();
}
}
// Which .lrc belongs to which song, so a file only has to be chosen once.
namespace {
std::map<wstring,wstring> chosen;
bool chosenLoaded=false;
wstring songId(const Music& m){
 auto s=lower(trim(m.artist)+L" \x2013 "+trim(m.title));
 for(auto& c:s)if(c==L'\t'||c==L'\r'||c==L'\n')c=L' ';
 return s;
}
void loadChosen(){
 if(chosenLoaded)return;
 chosenLoaded=true;if(dataPath.empty())return;
 std::ifstream f(dataPath/L"lyrics.txt",std::ios::binary);std::string row;
 while(chosen.size()<2000&&std::getline(f,row)){
  auto tab=row.find('\t');if(tab==std::string::npos||row.size()>140000)continue;
  chosen[wide(row.substr(0,tab))]=trim(wide(row.substr(tab+1)));
 }
}
void saveChosen(){
 if(dataPath.empty())return;
 auto file=dataPath/L"lyrics.txt",tmp=dataPath/L"lyrics.tmp";
 if(chosen.empty()){DeleteFileW(file.c_str());return;}
 std::ofstream f(tmp,std::ios::binary|std::ios::trunc);
 for(auto& [song,path]:chosen)f<<utf8(song)<<'\t'<<utf8(path)<<'\n';
 f.close();if(f)MoveFileExW(tmp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING);
}
}
void rememberLRC(const Music& m,const wstring& path){
 if(m.title.empty()||path.empty()||path.find_first_of(L"\t\r\n")!=wstring::npos)return;
 loadChosen();auto& slot=chosen[songId(m)];if(slot==path)return;
 slot=path;saveChosen();
}
wstring recallLRC(const Music& m){
 if(m.title.empty())return {};
 loadChosen();auto it=chosen.find(songId(m));return it==chosen.end()?wstring{}:it->second;
}
void forgetLRC(const Music& m){loadChosen();if(chosen.erase(songId(m)))saveChosen();}
void requestLyrics(HWND hwnd,const Music& m){
 std::lock_guard l(gate);
 if(!worker.joinable())worker=std::thread(work);
 pending={hwnd,++ticket,m};wakeWorker();
}
void cancelLyrics(){std::lock_guard l(gate);++ticket;pending={};wakeWorker();}
void stopLyrics(){
 {std::lock_guard l(gate);quitting=true;++ticket;wakeWorker();}
 if(worker.joinable())worker.join();
}
bool testLyrics(){
 auto lines=parseLRC(L"[offset:100]\n[00:01.00][00:03.50]Cove test\n[00:02.55]Bên kia\n[00:04.120]<00:04.120>Last\n[00:05.00]\n");
 if(lines.size()!=5||lineAt(lines,.89)!=-1||lineAt(lines,2.51)!=1||lines[1].text!=L"Bên kia"||lines[3].text!=L"Last"||!lines.back().text.empty())return false;
 Music m;m.artist=L"Artist";m.title=L"Example";m.duration=210;
 auto decoded=decode(LR"([{"trackName":"Example","artistName":"Artist","duration":210,"syncedLyrics":"[00:00.20]Local example\n[00:04.01]Test"}])",m);
 auto finds=[&](const wchar_t* title,const wchar_t* artist,const wchar_t* listed,const wchar_t* by,int length=210){
  Music song;song.title=title;song.artist=artist;song.duration=210;
  return !decode(L"[{\"trackName\":\""+wstring(listed)+L"\",\"artistName\":\""+by+L"\",\"duration\":"+std::to_wstring(length)+L",\"syncedLyrics\":\"[00:01.00]x\"}]",song).empty();
 };
 m.title=L"Song";m.duration=210;
 auto pick=decode(LR"([{"trackName":"Song","artistName":"Artist","duration":216,"syncedLyrics":"[00:01.00]far"},{"trackName":"Song","artistName":"Artist","duration":211,"syncedLyrics":"[00:01.00]near"},{"trackName":"Song","artistName":"Artist","duration":203,"syncedLyrics":"[00:01.00]other"}])",m);
 auto late=decode(LR"([{"trackName":"Song","artistName":"Artist","duration":218,"syncedLyrics":"[00:01.00]a\n[03:36.00]after the end"}])",m);
 bool closest=pick.size()==1&&pick[0].text==L"near"&&late.empty();
 // Five copies of one invented timing with the right album lose to three separate ones that agree.
 m.album=L"Right";wstring many=L"[";
 auto listed=[&](const wchar_t* album,double shift,double stretch){
  many+=wstring(many.size()>1?L",":L"")+L"{\"trackName\":\"Song\",\"artistName\":\"Artist\",\"albumName\":\""+album+L"\",\"duration\":212,\"syncedLyrics\":\"";
  for(int i=0;i<12;i++){double at=(10+i*15)*stretch+shift+(i%3)*.1*shift;wchar_t row[64];swprintf_s(row,L"[%02d:%05.2f]line %d\\n",int(at/60),std::fmod(at,60),i);many+=row;}
  many+=L"\"}";
 };
 for(int i=0;i<5;i++)listed(L"Right",0,.7);
 listed(L"Other",.1,1);listed(L"Another",.3,1);listed(L"Third",-.2,1);many+=L"]";
 auto trusted=decode(many,m);m.album.clear();
 bool voted=trusted.size()==12&&trusted.back().at>170;
 // New matches must work in search paths as well as in the catalog filter.
 auto browser=trackName(L"Blue Sky – Song (feat. J) [Official Music Video]",L"Record Label",true);
 if(browser.title!=L"Song"||browser.artist!=L"Blue Sky"||
    !finds(L"Blue Sky - Song (Official Music Video)",L"Label",L"Song",L"Blue Sky")||
    !finds(L"Song",L"Blue Sky - Topic",L"Song",L"Blue Sky")||
    !finds(L"Song [Official Audio]",L"BlueSkyVEVO",L"Song",L"Blue Sky")||
    finds(L"A - Song",L"Label",L"Song",L"A")||finds(L"A - Song (Official Video)",L"Karaoke",L"Song",L"A")||
    finds(L"A - Song (Official Video)",L"B - Topic",L"Song",L"A")||
    finds(L"Song",L"A",L"A - Song (Official Video)",L"B")||finds(L"Song",L"A",L"Song",L"A",0))return false;
 for(wstring label:{L"Monochrome",L"Stereotype",L"Duets of Summer",L"Remasterpiece",L"Live",L"Remix",
                     L"Acoustic",L"Sped up",L"Karaoke",L"Instrumental"}){
  auto cut=L"Song ("+label+L")";
  if(finds(cut.c_str(),L"A",L"Song",L"A")||finds(L"Song",L"A",cut.c_str(),L"A"))return false;
 }
 if(finds(L"Song (feat. B - Live)",L"A",L"Song",L"A")||finds(L"Song",L"A",L"Song - Remastered Remix",L"A"))return false;
 constexpr auto one=LR"([{"trackName":"Song","artistName":"Artist","duration":210,"syncedLyrics":"[00:10]first"}])";
 bool flagged=false;m.title=L"Song - Duet";
 if(decode(one,m,&flagged).empty()||!flagged)return false;
 m.title=L"Song";wstring page=L"[";
 for(int i=0;i<20;++i)page+=LR"({"trackName":"Song","artistName":"Artist","duration":216,"syncedLyrics":"[00:01]far"},)";
 auto deep=decode(page+wstring(one).substr(1),m,&flagged);
 if(deep.empty()||deep.front().at!=10||flagged||
    !decode(LR"([{"trackName":"Song","artistName":"Artist","duration":210,"instrumental":true,"syncedLyrics":"[00:10]x"}])",m).empty()||
    !decode(LR"([{"trackName":"Song","artistName":"Artist","duration":210,"syncedLyrics":"[00:10]"}])",m).empty())return false;
 ReplyCache cache;Job sample{nullptr,ticket.load(),m};int calls=0;
 auto fake=[&](int,const wstring&,std::string& json){++calls;json=utf8(one);return 0;};
 if(query(sample,cache,fake).lines.empty()||query(sample,cache,fake).lines.empty()||calls!=1)return false;
 sample.track.duration=240;
 auto miss=query(sample,cache,fake);
 if(!miss.lines.empty()||!miss.replaces(deep)||Lyrics{}.replaces(deep)||calls!=2)return false;
 Transfer stale;
 if(stale.wait(sample.serial-1,WINHTTP_CALLBACK_STATUS_READ_COMPLETE))return false;
 bool matching=voted&&finds(L"Chắc Là Đây",L"An Miên",L"Chắc là đây",L"AN MIÊN")&&finds(L"Bên kia",L"A",L"Be\u0302n kia",L"A")&&
  finds(L"Song - Remastered 2011",L"A",L"Song",L"A")&&finds(L"Song (feat. B)",L"A, B",L"Song",L"A")&&
  finds(L"Don\u2019t",L"A",L"Don't",L"A")&&finds(L"Song - Duet",L"A",L"Song",L"A",216)&&finds(L"Song",L"B, A",L"Song",L"A")&&finds(L"Song",L"A",L"Song",L"C feat. A")&&
  !finds(L"Song",L"A",L"Song",L"B & C")&&!finds(L"Song - Live",L"A",L"Song",L"A")&&!finds(L"Song",L"A",L"Song",L"A",240)&&finds(L"Song",L"A",L"Song",L"A",216)&&closest&&
  !finds(L"Ma",L"A",L"Mà",L"A");
 return matching&&decoded.size()==2&&encode(L"Bên kia")==L"B%C3%AAn%20kia";
}
