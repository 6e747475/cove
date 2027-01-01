#include "platform.hpp"
#include <shlwapi.h>
#include <wincodec.h>
#include <fstream>

std::vector<ShelfItem> shelf;
size_t shelfFirst=0;
bool dragOver=false;
static bool draggingOut=false;
extern bool rememberShelf;
namespace {
FORMATETC filesFormat(){return {CF_HDROP,nullptr,DVASPECT_CONTENT,-1,TYMED_HGLOBAL};}
HGLOBAL fileList(const wstring& path){
 const size_t bytes=sizeof(DROPFILES)+(path.size()+2)*sizeof(wchar_t);
 HGLOBAL data=GlobalAlloc(GHND,bytes);
 if(!data)return nullptr;
 auto header=(DROPFILES*)GlobalLock(data);
 if(!header){GlobalFree(data);return nullptr;}
 header->pFiles=sizeof(DROPFILES);header->fWide=TRUE;
 memcpy(header+1,path.c_str(),path.size()*sizeof(wchar_t));
 GlobalUnlock(data);return data;
}
struct Payload final:IDataObject{
 LONG refs=1;wstring file;
 explicit Payload(wstring path):file(std::move(path)){}
 HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid,void** p) override{
  if(!p)return E_POINTER;
  *p=(iid==IID_IUnknown||iid==IID_IDataObject)?this:nullptr;if(!*p)return E_NOINTERFACE;AddRef();return S_OK;
 }
 ULONG STDMETHODCALLTYPE AddRef()override{return InterlockedIncrement(&refs);}
 ULONG STDMETHODCALLTYPE Release()override{auto n=InterlockedDecrement(&refs);if(!n)delete this;return n;}
 HRESULT STDMETHODCALLTYPE GetData(FORMATETC* fmt,STGMEDIUM* out)override{
  if(!out)return E_POINTER;
  auto hr=QueryGetData(fmt);if(FAILED(hr))return hr;
  *out={};out->tymed=TYMED_HGLOBAL;out->hGlobal=fileList(file);
  return out->hGlobal?S_OK:E_OUTOFMEMORY;
 }
 HRESULT STDMETHODCALLTYPE QueryGetData(FORMATETC* fmt)override{
  return fmt&&fmt->cfFormat==CF_HDROP&&(fmt->tymed&TYMED_HGLOBAL)&&fmt->dwAspect==DVASPECT_CONTENT?S_OK:DV_E_FORMATETC;
 }
 HRESULT STDMETHODCALLTYPE GetDataHere(FORMATETC*,STGMEDIUM*)override{return E_NOTIMPL;}
 HRESULT STDMETHODCALLTYPE GetCanonicalFormatEtc(FORMATETC*,FORMATETC* out)override{if(out)out->ptd=nullptr;return E_NOTIMPL;}
 HRESULT STDMETHODCALLTYPE SetData(FORMATETC*,STGMEDIUM*,BOOL)override{return E_NOTIMPL;}
 HRESULT STDMETHODCALLTYPE EnumFormatEtc(DWORD dir,IEnumFORMATETC** e)override{
  if(dir!=DATADIR_GET)return E_NOTIMPL;
  auto fmt=filesFormat();return SHCreateStdEnumFmtEtc(1,&fmt,e);
 }
 HRESULT STDMETHODCALLTYPE DAdvise(FORMATETC*,DWORD,IAdviseSink*,DWORD*)override{return OLE_E_ADVISENOTSUPPORTED;}
 HRESULT STDMETHODCALLTYPE DUnadvise(DWORD)override{return OLE_E_ADVISENOTSUPPORTED;}
 HRESULT STDMETHODCALLTYPE EnumDAdvise(IEnumSTATDATA**)override{return OLE_E_ADVISENOTSUPPORTED;}
};
std::vector<wstring> paths(IDataObject* obj){
 std::vector<wstring> result;STGMEDIUM medium{};auto fmt=filesFormat();
 if(!obj||FAILED(obj->GetData(&fmt,&medium)))return result;
 if(medium.tymed==TYMED_HGLOBAL&&medium.hGlobal){
  HDROP drop=reinterpret_cast<HDROP>(medium.hGlobal);
  UINT n=std::min(64u,DragQueryFileW(drop,UINT(-1),nullptr,0));
  for(UINT i=0;i<n;i++){
   UINT size=DragQueryFileW(drop,i,nullptr,0);
   if(!size||size>32767)continue;
   wstring file(size+1,0);DragQueryFileW(drop,i,file.data(),size+1);file.resize(size);result.push_back(file);
  }
 }
 ReleaseStgMedium(&medium);return result;
}
struct DropReceiver final:IDropTarget{
 bool valid=false;
 HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid,void** p)override{
  if(!p)return E_POINTER;*p=(iid==IID_IUnknown||iid==IID_IDropTarget)?this:nullptr;
  if(!*p)return E_NOINTERFACE;AddRef();return S_OK;
 }
 ULONG STDMETHODCALLTYPE AddRef()override{return 2;}
 ULONG STDMETHODCALLTYPE Release()override{return 1;}
 HRESULT STDMETHODCALLTYPE DragEnter(IDataObject* obj,DWORD flags,POINTL pt,DWORD* effect)override{
  auto fmt=filesFormat();valid=!draggingOut&&obj&&SUCCEEDED(obj->QueryGetData(&fmt))&&(*effect&DROPEFFECT_COPY);
  if(valid)dropHint(true);
  return DragOver(flags,pt,effect);
 }
 HRESULT STDMETHODCALLTYPE DragOver(DWORD,POINTL,DWORD* effect)override{
  *effect=valid?(*effect&DROPEFFECT_COPY):0;return S_OK;
 }
 HRESULT STDMETHODCALLTYPE DragLeave()override{valid=false;dropHint(false);return S_OK;}
 HRESULT STDMETHODCALLTYPE Drop(IDataObject* obj,DWORD,POINTL,DWORD* effect)override{
  auto files=valid?paths(obj):std::vector<wstring>{};valid=false;dropHint(false);
  *effect=files.empty()?DROPEFFECT_NONE:DROPEFFECT_COPY;
  if(!files.empty())shelfAdd(files,true);
  return S_OK;
 }
 } receiver;
}

static ImagePtr iconFor(const wstring& path){
 auto ext=fs::path(path).extension().wstring();CharLowerBuffW(ext.data(),DWORD(ext.size()));
 bool local=path.size()>=3&&path[1]==L':'&&GetDriveTypeW(path.substr(0,3).c_str())==DRIVE_FIXED;
 DWORD attr=local?GetFileAttributesW(path.c_str()):FILE_ATTRIBUTE_NORMAL;
 bool directory=attr!=INVALID_FILE_ATTRIBUTES&&(attr&FILE_ATTRIBUTE_DIRECTORY);
 if(local&&!directory&&!(attr&(FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_REPARSE_POINT))&&
    (ext==L".jpg"||ext==L".png"||ext==L".jpeg"||ext==L".bmp"||ext==L".webp")){
  ComPtr<IStream> input;
  if(SUCCEEDED(SHCreateStreamOnFileEx(path.c_str(),STGM_READ|STGM_SHARE_DENY_NONE,0,FALSE,nullptr,&input))){
   auto picture=readImage(input.Get(),108);if(picture)return picture;
  }
 }
 SHFILEINFOW info{};
 if(!SHGetFileInfoW(path.c_str(),directory?FILE_ATTRIBUTE_DIRECTORY:FILE_ATTRIBUTE_NORMAL,&info,sizeof info,
      SHGFI_ICON|SHGFI_LARGEICON|SHGFI_USEFILEATTRIBUTES))return {};
 ComPtr<IWICImagingFactory> f;ComPtr<IWICBitmap> bitmap;ImagePtr output;
 if(SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&f)))&&
    SUCCEEDED(f->CreateBitmapFromHICON(info.hIcon,&bitmap))){
  auto pix=std::make_shared<Pixels>();
  if(SUCCEEDED(bitmap->GetSize(&pix->width,&pix->height))&&pix->width&&pix->height){
   pix->data.resize(pix->width*pix->height*4);
   if(SUCCEEDED(bitmap->CopyPixels(nullptr,pix->width*4,UINT(pix->data.size()),pix->data.data())))output=pix;
  }
 }
 DestroyIcon(info.hIcon);return output;
}
bool mountShelf(HWND window){return SUCCEEDED(RegisterDragDrop(window,&receiver));}
void unmountShelf(HWND window){RevokeDragDrop(window);}
void shelfPersist(){
 if(dataPath.empty())return;
 auto file=dataPath/L"shelf.txt";
 if(!rememberShelf||shelf.empty()){DeleteFileW(file.c_str());return;}
 auto tmp=dataPath/L"shelf.tmp";
 std::ofstream f(tmp,std::ios::binary|std::ios::trunc);
 for(auto& x:shelf)f<<utf8(x.path)<<'\n';
 f.close();if(f)MoveFileExW(tmp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING);
}
static void addItem(const wstring& path){
 if(path.empty()||path.size()>32767||!fs::path(path).is_absolute()||path.find_first_of(L"\r\n")!=wstring::npos)return;
 if(std::any_of(shelf.begin(),shelf.end(),[&](auto& x){return !_wcsicmp(x.path.c_str(),path.c_str());}))return;
 auto name=fs::path(path).filename().wstring();
 if(shelf.size()<64)shelf.push_back({path,name.empty()?path:name,iconFor(path)});
}
void loadShelf(){
 if(!rememberShelf||dataPath.empty())return;
 std::ifstream f(dataPath/L"shelf.txt",std::ios::binary);std::string s;
 while(shelf.size()<64&&std::getline(f,s))if(s.size()<131072)addItem(wide(s));
}
void shelfAdd(const std::vector<wstring>& paths,bool incoming){
 if(incoming&&paths.size()==1&&_wcsicmp(fs::path(paths.front()).extension().c_str(),L".lrc")==0){
  assignLyrics(paths.front());return;
 }
 for(auto& file:paths)addItem(file);
 shelfFirst=shelf.size()>4?shelf.size()-4:0;
 shelfPersist();shelfChanged(true);
}
void shelfRemove(size_t i){
 if(i>=shelf.size())return;
 shelf.erase(shelf.begin()+i);shelfFirst=std::min(shelfFirst,shelf.size()>4?shelf.size()-4:0);
 shelfPersist();shelfChanged(false);
}
extern HWND window;
void shelfDrag(size_t index){
 if(index>=shelf.size())return;
 ComPtr<IDataObject> data;data.Attach(new Payload(shelf[index].path));DWORD effect=0;
 draggingOut=true;SHDoDragDrop(window,data.Get(),nullptr,DROPEFFECT_COPY,&effect);draggingOut=false;
}
void shelfCopy(size_t index){
 if(index>=shelf.size())return;
 HGLOBAL data=fileList(shelf[index].path);
 if(data&&OpenClipboard(window)){
  EmptyClipboard();if(SetClipboardData(CF_HDROP,data))data=nullptr;CloseClipboard();
 }
 if(data)GlobalFree(data);
}
void shelfReveal(size_t i){
 if(i>=shelf.size())return;
 auto pidl=ILCreateFromPathW(shelf[i].path.c_str());
 if(pidl){SHOpenFolderAndSelectItems(pidl,0,nullptr,0);ILFree(pidl);}
}
void browseFiles(HWND parent,bool lyrics){
 ComPtr<IFileOpenDialog> picker;
 if(FAILED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&picker))))return;
 DWORD flags=0;picker->GetOptions(&flags);
 picker->SetOptions(flags|FOS_FORCEFILESYSTEM|FOS_DONTADDTORECENT|(lyrics?0:FOS_ALLOWMULTISELECT));
 COMDLG_FILTERSPEC filter={L"Timed lyrics",L"*.lrc"};
 if(lyrics)picker->SetFileTypes(1,&filter);
 picker->SetTitle(lyrics?L"Choose synced lyrics":L"Add to Cove Shelf");
 if(FAILED(picker->Show(parent)))return;
 ComPtr<IShellItemArray> all;
 if(FAILED(picker->GetResults(&all)))return;
 DWORD count=0;all->GetCount(&count);std::vector<wstring> names;
 for(UINT i=0;i<count&&i<64;i++){
  ComPtr<IShellItem> item;PWSTR name=nullptr;
  if(SUCCEEDED(all->GetItemAt(i,&item))&&SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH,&name))){
   names.emplace_back(name);CoTaskMemFree(name);
  }
 }
 if(lyrics&&!names.empty())assignLyrics(names.front());
 else if(!names.empty())shelfAdd(names);
}
bool testShelf(){
 wstring name=L"C:\\Cove self-test\\Hồ sơ.pdf";
 ComPtr<IDataObject> data;data.Attach(new Payload(name));auto names=paths(data.Get());
 return names.size()==1&&names.front()==name;
}
