// "Start with Windows": one entry in the current user's Run list. No service, task or administrator rights.
#include "app.hpp"

static const wchar_t* runList=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
// Windows keeps the switch from Task Manager and Settings here. An odd first byte means turned off.
static const wchar_t* approvals=L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";

wstring ownPath(){
 wstring path(32768,0);DWORD size=GetModuleFileNameW(nullptr,path.data(),DWORD(path.size()));
 path.resize(size<path.size()?size:0);return path;
}
static wstring entry(const wchar_t* name){
 wchar_t text[33000]{};DWORD size=sizeof text;
 return RegGetValueW(HKEY_CURRENT_USER,runList,name,RRF_RT_REG_SZ,nullptr,text,&size)==ERROR_SUCCESS?text:L"";
}
bool startsWithWindows(const wchar_t* name){
 if(entry(name).empty())return false;
 BYTE state[16]{};DWORD size=sizeof state;
 bool known=RegGetValueW(HKEY_CURRENT_USER,approvals,name,RRF_RT_REG_BINARY,nullptr,state,&size)==ERROR_SUCCESS;
 return !known||!(state[0]&1);
}
wstring startupProgram(const wchar_t* name){
 auto now=entry(name);if(now.size()<3||now[0]!=L'"')return {};
 return now.substr(1,now.find(L'"',1)-1);
}
bool startWithWindows(bool on,const wchar_t* name,const wstring& program){
 if(!on){
  auto result=RegDeleteKeyValueW(HKEY_CURRENT_USER,runList,name);
  return result==ERROR_SUCCESS||result==ERROR_FILE_NOT_FOUND;
 }
 auto path=program.empty()?ownPath():program;if(path.empty())return false;
 auto command=L"\""+path+L"\" --startup";
 // Turning it on here also undoes an earlier "off" in Task Manager. The person just asked for it.
 RegDeleteKeyValueW(HKEY_CURRENT_USER,approvals,name);
 return RegSetKeyValueW(HKEY_CURRENT_USER,runList,name,REG_SZ,command.c_str(),DWORD((command.size()+1)*sizeof(wchar_t)))==ERROR_SUCCESS&&startsWithWindows(name);
}
// Cove also runs without being installed. If its folder was moved, point the entry at the copy that is running now.
void refreshStartup(){
 auto old=startupProgram(),path=ownPath();
 if(old.empty()||path.empty()||!_wcsicmp(old.c_str(),path.c_str())||GetFileAttributesW(old.c_str())!=INVALID_FILE_ATTRIBUTES)return;
 auto command=L"\""+path+L"\" --startup";
 RegSetKeyValueW(HKEY_CURRENT_USER,runList,L"Cove",REG_SZ,command.c_str(),DWORD((command.size()+1)*sizeof(wchar_t)));
}
