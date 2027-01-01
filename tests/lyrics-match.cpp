// Offline only. Include the implementation so the same decoder and private helpers run here and in Cove.
#include "../src/lyrics.cpp"
fs::path dataPath;

int main(){
 if(FAILED(RoInitialize(RO_INIT_MULTITHREADED)))return 2;
 int total=0,failed=0;
 auto check=[&](const char* name,bool ok){
  ++total;if(!ok){++failed;printf("FAIL %s\n",name);}
 };
 // Small, invented LRCLIB responses. Check the selected timing and the version flag, not just presence.
 constexpr auto studio=LR"json([{"trackName":"Signal","artistName":"Blue Sky","duration":210,"syncedLyrics":"[00:10]first\n[03:15]last"}])json";
 constexpr auto duet=LR"json([{"trackName":"Signal (Duet)","artistName":"Blue Sky","duration":210,"syncedLyrics":"[00:12]two"}])json";
 auto match=[&](const char* name,const wchar_t* title,const wchar_t* artist,const wstring& json,
                int at=-1,bool alternate=false,double duration=210){
  Music m;m.title=title;m.artist=artist;m.duration=duration;
  bool flag=false;auto lines=decode(json,m,&flag);
  check(name,at<0?lines.empty():!lines.empty()&&lines.front().at==at&&flag==alternate);
 };
 match("exact",L"Signal",L"Blue Sky",studio,10);
 match("official-channel",L"Blue Sky - Signal (Official Music Video)",L"Orchard Records",studio,10);
 match("topic",L"Signal",L"Blue Sky - Topic",studio,10);
 match("vevo",L"Signal [Official Video]",L"BlueSkyVEVO",studio,10);
 match("artist-prefix",L"Blue Sky - Signal",L"Blue Sky",studio,10);
 match("lyrics-channel",L"Blue Sky – Signal [Lyric Video]",L"Orchard Records",studio,10);
 match("full-prefix",L"Blue Sky — Signal (feat. J) [Official Audio]",L"Blue Sky - Topic",studio,10);
 match("audio",L"Signal (Official Audio)",L"Blue Sky",studio,10);
 match("catalog-video",L"Signal",L"Blue Sky",LR"json([{"trackName":"Signal (Official Video)","artistName":"Blue Sky","duration":210,"syncedLyrics":"[00:10]first"}])json",10);
 match("hyphen-name",L"Moon-Ray - Tín hiệu (Official MV)",L"Clips",LR"json([{"trackName":"Tín hiệu","artistName":"Moon-Ray","duration":210,"syncedLyrics":"[00:10]first"}])json",10);
 match("artist-order",L"Signal (feat. Sea)",L"Sea, Blue Sky",studio,10);
 match("channel-no-evidence",L"Blue Sky - Signal",L"Green Park",studio);
 match("channel-not-artist",L"Green Park - Signal (Official Audio)",L"Blue Sky",studio);
 match("catalog-artist-conflict",L"Signal",L"Blue Sky",LR"json([{"trackName":"Blue Sky - Signal (Official Video)","artistName":"Wrong","duration":210,"syncedLyrics":"[00:10]first"}])json");
 match("channel-cover",L"Blue Sky - Signal (Official Video)",L"Karaoke Covers",studio);
 match("conflicting-topic",L"Blue Sky - Signal (Official Video)",L"Green Park - Topic",studio);
 match("conflicting-vevo",L"Blue Sky - Signal (Official Video)",L"GreenParkVEVO",studio);
 match("dash-is-version",L"Beacon - Live [Official Audio]",L"Green Park",LR"json([{"trackName":"Live","artistName":"Beacon","duration":210,"syncedLyrics":"[00:10]first"}])json");
 match("real-live",L"Blue Sky - Signal (Live) [Official Video]",L"Blue Sky",LR"json([{"trackName":"Signal (Live)","artistName":"Blue Sky","duration":210,"syncedLyrics":"[00:10]first"}])json",10);
 match("cover",L"Blue Sky - Signal (Cover) [Official Video]",L"Blue Sky",studio);
 match("unrelated-channel",L"Signal (Official Audio)",L"OceanVEVO",studio);
 match("wrong-track",L"Signals",L"Blue Sky",studio);
 match("wrong-artist",L"Signal",L"Sky",studio);
 match("mono-word",L"Signal (Monochrome)",L"Blue Sky",studio);
 match("stereo-word",L"Signal [Stereotype]",L"Blue Sky",studio);
 match("duet-word",L"Signal (Duets of Summer)",L"Blue Sky",studio);
 match("remaster-word",L"Signal (Remasterpiece)",L"Blue Sky",studio);
 match("mono",L"Signal (Mono)",L"Blue Sky",studio,10);
 match("remaster",L"Signal - Remastered 2009",L"Blue Sky",studio,10);
 match("year-remaster",L"Signal (2011 Remaster)",L"Blue Sky",studio,10);
 match("bonus",L"Signal [Bonus Track]",L"Blue Sky",studio,10);
 for(auto title:{L"Signal - 2011 Remastered Version",L"Signal - Remastered Version",L"Signal (2004 Digital Remaster)",L"Signal - Mono / Remastered",
   L"Signal ft. Sea",L"Signal (feat. Sea) - Remastered",L"Blue Sky - Signal (Official HD Video)",L"Blue Sky - Signal [Official Video] [4K]",
   L"Blue Sky - Signal (Audio)",L"Blue Sky - Signal ft. Sea (M/V)",L"Blue Sky | SIGNAL | OFFICIAL MUSIC VIDEO",L"Signal - Blue Sky | Official MV"})
  match(utf8(title).c_str(),title,L"Blue Sky",studio,10);
 match("official-suffix",L"Signal - Blue Sky | Official MV",L"Blue Sky Official",studio,10);
 constexpr auto live=LR"json([{"trackName":"Signal - Live","artistName":"Blue Sky","duration":210,"syncedLyrics":"[00:10]first"}])json";
 match("guest-before-live",L"Signal (feat. Sea) - Live",L"Blue Sky",live,10);
 match("guest-live-not-studio",L"Signal (feat. Sea) - Live",L"Blue Sky",studio);
 match("remastered-live",L"Signal (Live) - Remastered 2011",L"Blue Sky",studio);
 match("remaster-hides-live",L"Signal (Remastered Live)",L"Blue Sky",studio);
 match("video-word",L"Signal (Video Games)",L"Blue Sky",studio);
 match("pipe-wrong-artist",L"Green Park | Signal | Official MV",L"Green Park Official",studio);
 match("pipe-cover",L"Signal | Blue Sky | Cover",L"Green Park",studio);
 match("duet-same-length",L"Signal - Duet",L"Blue Sky",studio,10,true);
 match("solo-same-length",L"Signal",L"Blue Sky",duet,12,true);
 match("duet-both",L"Signal - Song ca",L"Blue Sky",duet,12);
 match("duet-fallback-unknown",L"Signal - Duet",L"Blue Sky",studio,10,true,0);
 match("duet-too-late",L"Signal - Duet",L"Blue Sky",LR"json([{"trackName":"Signal","artistName":"Blue Sky","duration":210,"syncedLyrics":"[03:35]after"}])json");
 match("duet-preferred",L"Signal - Duet",L"Blue Sky",LR"json([{"trackName":"Signal","artistName":"Blue Sky","duration":210,"syncedLyrics":"[00:05]one"},{"trackName":"Signal (Duet)","artistName":"Blue Sky","duration":210,"syncedLyrics":"[00:07]two"}])json",7);
 match("known-duration",L"Signal",L"Blue Sky",studio,10,true,204);
 match("unknown-duration",L"Signal",L"Blue Sky",studio,10,false,0);
 match("too-far",L"Signal",L"Blue Sky",studio,-1,false,195);
 match("missing-catalog-duration",L"Signal",L"Blue Sky",LR"json([{"trackName":"Signal","artistName":"Blue Sky","syncedLyrics":"[00:10]first"}])json");
 match("negative-catalog-duration",L"Signal",L"Blue Sky",LR"json([{"trackName":"Signal","artistName":"Blue Sky","duration":-210,"syncedLyrics":"[00:10]first"}])json");
 match("late-end",L"Signal",L"Blue Sky",LR"json([{"trackName":"Signal","artistName":"Blue Sky","duration":216,"syncedLyrics":"[03:35]after"}])json");
 match("accent",L"Tín hiệu",L"Blue Sky",LR"json([{"trackName":"Tin hieu","artistName":"Blue Sky","duration":210,"syncedLyrics":"[00:10]first"}])json");
 match("unicode",L"Bên kia",L"AN MIÊN",LR"json([{"trackName":"Be\u0302n kia","artistName":"An Miên","duration":210,"syncedLyrics":"[00:10]first"}])json",10);
 match("no-translation",L"Signal",L"Blue Sky",LR"json([{"trackName":"Tín hiệu","artistName":"Blue Sky","duration":210,"syncedLyrics":"[00:10]first"}])json");
 match("artist-accent",L"Signal",L"Mà",LR"json([{"trackName":"Signal","artistName":"Ma","duration":210,"syncedLyrics":"[00:10]first"}])json");
 match("plain-only",L"Signal",L"Blue Sky",LR"json([{"trackName":"Signal","artistName":"Blue Sky","duration":210,"plainLyrics":"untimed"}])json");
 match("instrumental-flag",L"Signal",L"Blue Sky",LR"json([{"trackName":"Signal","artistName":"Blue Sky","duration":210,"instrumental":true,"syncedLyrics":"[00:10]first"}])json");
 match("blank-lines",L"Signal",L"Blue Sky",LR"json([{"trackName":"Signal","artistName":"Blue Sky","duration":210,"syncedLyrics":"[00:10]\n[00:12]"}])json");
 match("malformed-neighbor",L"Signal",L"Blue Sky",L"[null,"+wstring(studio).substr(1),10);
 match("bad-json",L"Signal",L"Blue Sky",L"{{");
 match("no-results",L"Signal",L"Blue Sky",L"[]");
 for(wstring version:{L"Live",L"Remix",L"Acoustic",L"Sped up",L"Karaoke",L"Instrumental"}){
  auto title=L"Signal ("+version+L")";
  match("version-as-original",title.c_str(),L"Blue Sky",studio);
  match("original-as-version",L"Signal",L"Blue Sky",L"[{\"trackName\":\""+title+LR"json(","artistName":"Blue Sky","duration":210,"syncedLyrics":"[00:10]first"}])json");
  match("version-in-credit",(L"Signal (feat. Sea "+version+L")").c_str(),L"Blue Sky",studio);
  match("version-in-remaster",(L"Signal (Remastered "+version+L")").c_str(),L"Blue Sky",studio);
  match("catalog-credit-version",L"Signal",L"Blue Sky",L"[{\"trackName\":\"Signal (feat. Sea - "+version+LR"json()","artistName":"Blue Sky","duration":210,"syncedLyrics":"[00:10]first"}])json");
  match("catalog-remaster-version",L"Signal",L"Blue Sky",L"[{\"trackName\":\"Signal (Remastered "+version+LR"json()","artistName":"Blue Sky","duration":210,"syncedLyrics":"[00:10]first"}])json");
  match("version-in-video",(L"Blue Sky - Signal ("+version+L") [Official Audio]").c_str(),L"Blue Sky",studio);
 }
 wstring page=L"[";
 for(int i=0;i<20;i++)page+=LR"json({"trackName":"Signal","artistName":"Blue Sky","duration":216,"syncedLyrics":"[00:01]far"},)json";
 page+=wstring(studio).substr(1);
 match("rank-21",L"Signal",L"Blue Sky",page,10);
 wstring deep=L"[";
 for(int i=0;i<4;++i)deep+=page.substr(1,page.rfind(L",{"));
 match("rank-81",L"Signal",L"Blue Sky",deep+wstring(studio).substr(1),10);
 check("built-in",testLyrics());
 printf("offline=%d/%d\n",total-failed,total);

 // No live site in this test. Capture requests in memory and supply only the fixtures above.
 int comparisons=total,missed=failed;
 ReplyCache cache;Job job{nullptr,ticket.load(),{}};
 auto& m=job.track;m.title=L"Blue Sky - Signal (Official Music Video)";m.artist=L"Label";m.album=L"Local";m.duration=210;
 std::vector<wstring> paths;
 auto fake=[&](int,const wstring& path,std::string& json){
  paths.push_back(path);json=paths.size()==1?"[]":utf8(studio);return 0;
 };
 auto first=query(job,cache,fake);
 check("search",!first.lines.empty()&&first.key==m.key()&&paths==std::vector<wstring>{
  L"/api/search?track_name=Signal&artist_name=Blue%20Sky",L"/api/search?track_name=Signal"});
 check("replay",!query(job,cache,fake).lines.empty()&&paths.size()==2);
 m.duration=204;
 check("rescore-duration",query(job,cache,fake).otherVersion&&paths.size()==2);
 m.duration=190;
 auto corrected=query(job,cache,fake);
 check("reject-wrong-duration",corrected.lines.empty()&&paths.size()==2);
 check("clear-invalidated-lines",corrected.replaces(first.lines));
 m.title=L"Signal";m.artist=L"Other";m.duration=210;
 check("title-cache-rechecks-artist",query(job,cache,fake).lines.empty()&&paths.size()==3);
 m.title=L"Another";int calls=0;
 auto busy=[&](int,const wstring&,std::string&){++calls;return 2;};
 auto limited=query(job,cache,busy);
 check("no-fallback-on-429",limited.lines.empty()&&calls==1);
 check("transient-error-keeps-lines",!limited.replaces(first.lines));
 after=nowMs()+60000;
 check("cooldown",query(job,cache,busy).lines.empty()&&calls==1);
 after=0;
 auto malformed=[&](int,const wstring&,std::string& json){++calls;json="[bad]";return 0;};
 query(job,cache,malformed);query(job,cache,malformed);
 check("bad-reply-not-cached",calls==3);
 for(int i=0;i<12;i++)cache.put(std::to_wstring(i),"[]");
 check("entry-limit",cache.recent.size()==8&&!cache.get(L"0")&&cache.get(L"11"));
 cache.recent.front().expires=0;
 check("expiry",!cache.get(L"4"));
 cache.put(L"big",std::string(replyLimit,' '));cache.put(L"new","[]");
 check("memory-limit",!cache.get(L"big")&&cache.get(L"new"));
 auto stale=[&](int,const wstring&,std::string& json){++calls;json=utf8(studio);cancelLyrics();return 0;};
 check("stale-reply",query(job,cache,stale).lines.empty()&&calls==4&&cache.recent.size()==1);
 check("stale-request",query(job,cache,fake).lines.empty()&&paths.size()==3);

 // Wait for a pending operation, then interrupt it without completing the simulated read.
 Transfer transfer;bool completed=false;int serial=ticket.load();
 std::thread blocked([&]{completed=transfer.wait(serial,WINHTTP_CALLBACK_STATUS_READ_COMPLETE);});
 bool active=false;
 for(int i=0;i<1000&&!active;++i){
  {std::lock_guard l(gate);active=waiting==transfer.ready;}
  if(!active)Sleep(1);
 }
 cancelLyrics();blocked.join();
 check("cancel-during-read",active&&!completed&&!waiting);
 printf("request_checks=%d/%d\n",total-comparisons-(failed-missed),total-comparisons);
 RoUninitialize();return failed!=0;
}
