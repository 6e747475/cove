// Installing and removing Cove for the current user. The program is a single file, so installing is a copy
// in the user's own programs folder, a Start menu shortcut and an entry in Windows' list of installed apps.
#include "app.hpp"
#include <objbase.h>
#include <fstream>

static const wchar_t* appList=L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\";
static const wchar_t* program=L"Cove.exe";
static const wchar_t* licence=L"Inter-license.txt";

static fs::path known(REFKNOWNFOLDERID id,DWORD flags=0){
 PWSTR s=nullptr;fs::path path;if(SUCCEEDED(SHGetKnownFolderPath(id,flags,nullptr,&s)))path=s;
 CoTaskMemFree(s);return path;
}
Site usualSite(){
 auto programs=known(FOLDERID_UserProgramFiles,KF_FLAG_CREATE);
 return {programs.empty()?programs:programs/L"Cove",known(FOLDERID_Programs),L"Cove",L"Cove"};
}
static bool samePath(const fs::path& a,const fs::path& b){return !a.empty()&&!b.empty()&&!_wcsicmp(a.c_str(),b.c_str());}
bool runningInstalled(){static const bool home=samePath(ownPath(),usualSite().folder/program);return home;}
bool installedCopy(){std::error_code ec;auto site=usualSite();return !site.folder.empty()&&fs::exists(site.folder/program,ec);}
// Every build carries the moment it was linked. That tells two copies apart even when the version is the same.
static DWORD builtAt(const fs::path& path){
 std::ifstream file(path,std::ios::binary);IMAGE_DOS_HEADER dos{};DWORD mark=0;IMAGE_FILE_HEADER header{};
 if(!file.read(reinterpret_cast<char*>(&dos),sizeof dos)||dos.e_magic!=IMAGE_DOS_SIGNATURE||!file.seekg(dos.e_lfanew)||
    !file.read(reinterpret_cast<char*>(&mark),sizeof mark)||mark!=IMAGE_NT_SIGNATURE||!file.read(reinterpret_cast<char*>(&header),sizeof header))return 0;
 return header.TimeDateStamp;
}
bool newerBuild(const wstring& mine,const wstring& other){
 if(mine.empty()||other.empty()||samePath(mine,other))return false;
 auto a=builtAt(mine),b=builtAt(other);return a&&b&&a>b;
}
bool newerThanInstalled(){return installedCopy()&&newerBuild(ownPath(),(usualSite().folder/program).wstring());}

static bool copyBytes(const fs::path& from,const fs::path& to){
 // The contents only. A "downloaded from the internet" mark belongs to the downloaded file.
 std::error_code ec;auto size=fs::file_size(from,ec);if(ec)return false;
 {std::ifstream in(from,std::ios::binary);std::ofstream out(to,std::ios::binary|std::ios::trunc);
  if(!in||!out||!(out<<in.rdbuf())||!out.flush())return false;}
 return fs::file_size(to,ec)==size&&!ec;
}
static bool shortcut(const fs::path& link,const fs::path& target){
 ComPtr<IShellLinkW> shell;ComPtr<IPersistFile> file;
 return SUCCEEDED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&shell)))&&
  SUCCEEDED(shell->SetPath(target.c_str()))&&SUCCEEDED(shell->SetWorkingDirectory(target.parent_path().c_str()))&&
  SUCCEEDED(shell->SetDescription(L"Music, lyrics and a Shelf at the edge of the screen"))&&
  SUCCEEDED(shell.As(&file))&&SUCCEEDED(file->Save(link.c_str(),TRUE));
}
static bool listApp(const Site& site){
 HKEY key=nullptr;auto exe=(site.folder/program).wstring();SYSTEMTIME now{};GetLocalTime(&now);
 if(RegCreateKeyExW(HKEY_CURRENT_USER,(appList+site.key).c_str(),0,nullptr,0,KEY_SET_VALUE,nullptr,&key,nullptr)!=ERROR_SUCCESS)return false;
 bool ok=true;
 auto text=[&](const wchar_t* name,const wstring& value){ok=RegSetValueExW(key,name,0,REG_SZ,reinterpret_cast<const BYTE*>(value.c_str()),DWORD((value.size()+1)*sizeof(wchar_t)))==ERROR_SUCCESS&&ok;};
 auto number=[&](const wchar_t* name,DWORD value){ok=RegSetValueExW(key,name,0,REG_DWORD,reinterpret_cast<const BYTE*>(&value),sizeof value)==ERROR_SUCCESS&&ok;};
 wchar_t date[16];swprintf_s(date,L"%04d%02d%02d",now.wYear,now.wMonth,now.wDay);std::error_code ec;
 text(L"DisplayName",L"Cove");text(L"DisplayVersion",wide(COVE_VERSION));text(L"Publisher",L"Cove");text(L"DisplayIcon",exe);
 text(L"InstallLocation",site.folder.wstring());text(L"InstallDate",date);
 text(L"UninstallString",L"\""+exe+L"\" --uninstall");text(L"QuietUninstallString",L"\""+exe+L"\" --uninstall --quiet");
 number(L"NoModify",1);number(L"NoRepair",1);number(L"EstimatedSize",DWORD(fs::file_size(site.folder/program,ec)/1024));
 RegCloseKey(key);return ok;
}
bool installCove(const Site& site){
 if(site.folder.empty()||site.menu.empty())return false;
 auto own=fs::path(ownPath()),target=site.folder/program,fresh=site.folder/L"Cove.new";std::error_code ec;
 fs::create_directories(site.folder,ec);if(ec)return false;
 if(!samePath(own,target)){
  // Complete the copy first, then swap it in, so an interrupted update leaves the old version working.
  bool ok=copyBytes(own,fresh);
  for(int i=0;ok&&!MoveFileExW(fresh.c_str(),target.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);i++){if(i>=20)ok=false;Sleep(100);}
  if(!ok){DeleteFileW(fresh.c_str());return false;}
 }
 if(auto found=FindResourceW(nullptr,MAKEINTRESOURCEW(103),RT_RCDATA))if(auto held=LoadResource(nullptr,found)){
  std::ofstream out(site.folder/licence,std::ios::binary|std::ios::trunc);
  out.write(static_cast<const char*>(LockResource(held)),SizeofResource(nullptr,found));
 }
 return listApp(site)&&shortcut(site.menu/L"Cove.lnk",target);
}
// announced: this copy has already said that Cove is installed, so the new one starts quietly.
bool launchInstalled(bool announced){
 auto folder=usualSite().folder;auto exe=(folder/program).wstring(),line=L"\""+exe+(announced?L"\" --continued":L"\" --installed");
 STARTUPINFOW start{};start.cb=sizeof start;PROCESS_INFORMATION made{};
 if(!CreateProcessW(exe.c_str(),line.data(),nullptr,nullptr,FALSE,0,nullptr,folder.c_str(),&start,&made))return false;
 CloseHandle(made.hThread);CloseHandle(made.hProcess);return true;
}
// A running program cannot delete itself. A hidden command waits for it to close, then removes exactly the
// two files Cove put there and the folder, which only goes if nothing else is in it.
static bool deleteAfterExit(const fs::path& folder){
 wchar_t system[MAX_PATH]=L"";if(!GetSystemDirectoryW(system,MAX_PATH))return false;
 wstring shell=wstring(system)+L"\\cmd.exe",line=L"\""+shell+L"\" /d /q /c (for /l %i in (1,1,60) do @if exist \"%COVE_OLD%\\Cove.exe\" "
  L"(del /f /q \"%COVE_OLD%\\Cove.exe\" 2>nul & if exist \"%COVE_OLD%\\Cove.exe\" ping -n 2 127.0.0.1 >nul)) & "
  L"del /f /q \"%COVE_OLD%\\Inter-license.txt\" 2>nul & rd \"%COVE_OLD%\" 2>nul";
 SetEnvironmentVariableW(L"COVE_OLD",folder.c_str());
 STARTUPINFOW start{};start.cb=sizeof start;PROCESS_INFORMATION made{};
 bool ok=CreateProcessW(shell.c_str(),line.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,system,&start,&made);
 SetEnvironmentVariableW(L"COVE_OLD",nullptr);
 if(ok){CloseHandle(made.hThread);CloseHandle(made.hProcess);}
 return ok;
}
bool uninstallCove(const Site& site,bool data){
 if(site.folder.empty()||_wcsicmp(site.folder.filename().c_str(),L"Cove"))return false;
 auto target=site.folder/program;std::error_code ec;
 // A startup entry for another copy of Cove stays.
 if(samePath(startupProgram(site.run.c_str()),target))startWithWindows(false,site.run.c_str());
 DeleteFileW((site.menu/L"Cove.lnk").c_str());
 RegDeleteKeyW(HKEY_CURRENT_USER,(appList+site.key).c_str());
 if(data&&!dataPath.empty()){
  for(auto name:{L"Cove.ini",L"lyrics.txt",L"shelf.txt"})DeleteFileW((dataPath/name).c_str());
  RemoveDirectoryW(dataPath.c_str());
 }
 if(samePath(ownPath(),target))return deleteAfterExit(site.folder);
 bool gone=DeleteFileW(target.c_str())||GetLastError()==ERROR_FILE_NOT_FOUND||GetLastError()==ERROR_PATH_NOT_FOUND;
 DeleteFileW((site.folder/licence).c_str());RemoveDirectoryW(site.folder.c_str());
 return gone;
}
// A complete round trip under test names, in a temporary folder. The real entries are never touched.
bool testInstall(){
 wchar_t temp[MAX_PATH]=L"";if(!GetTempPathW(MAX_PATH,temp))return false;
 auto root=fs::path(temp)/(L"Cove check "+std::to_wstring(GetCurrentProcessId())+L" & co");std::error_code ec;fs::create_directories(root,ec);
 Site site{root/L"Cove",root,L"Cove.Check",L"Cove.Check"};auto exe=site.folder/program;
 bool fresh=installCove(site),again=installCove(site); // Installing over an existing copy is an update.
 bool files=fs::file_size(exe,ec)==fs::file_size(ownPath(),ec)&&fs::file_size(site.folder/licence,ec)>1000&&!fs::exists(site.folder/L"Cove.new",ec);
 bool stamps=builtAt(exe)&&builtAt(exe)==builtAt(ownPath())&&!newerBuild(ownPath(),exe.wstring())&&!newerBuild(L"",exe.wstring());
 wchar_t text[1024]=L"";DWORD size=sizeof text;auto key=appList+site.key;
 bool listed=RegGetValueW(HKEY_CURRENT_USER,key.c_str(),L"UninstallString",RRF_RT_REG_SZ,nullptr,text,&size)==ERROR_SUCCESS&&text==L"\""+exe.wstring()+L"\" --uninstall";
 bool points=false;
 {ComPtr<IShellLinkW> shell;ComPtr<IPersistFile> file;wchar_t to[MAX_PATH]=L"";
  points=SUCCEEDED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&shell)))&&SUCCEEDED(shell.As(&file))&&
   SUCCEEDED(file->Load((root/L"Cove.lnk").c_str(),STGM_READ))&&SUCCEEDED(shell->GetPath(to,MAX_PATH,nullptr,0))&&fs::equivalent(to,exe,ec);}
 bool starts=startWithWindows(true,L"Cove.Check",exe.wstring())&&samePath(startupProgram(L"Cove.Check"),exe);
 {std::ofstream(site.folder/L"mine.txt")<<"kept";} // A file Cove did not put there survives, and so does its folder.
 bool removed=uninstallCove(site,false)&&!fs::exists(exe,ec)&&!fs::exists(root/L"Cove.lnk",ec)&&fs::exists(site.folder/L"mine.txt",ec)&&
  startupProgram(L"Cove.Check").empty()&&RegGetValueW(HKEY_CURRENT_USER,key.c_str(),L"DisplayName",RRF_RT_REG_SZ,nullptr,nullptr,&size)!=ERROR_SUCCESS;
 startWithWindows(true,L"Cove.Check",L"C:\\Elsewhere\\Cove.exe");
 bool spared=installCove(site)&&uninstallCove(site,false)&&!startupProgram(L"Cove.Check").empty();
 startWithWindows(false,L"Cove.Check");
 fs::remove(site.folder/L"mine.txt",ec);fs::remove(site.folder,ec);fs::remove(root,ec);
 return fresh&&again&&files&&stamps&&listed&&points&&starts&&removed&&spared&&!fs::exists(root,ec);
}
