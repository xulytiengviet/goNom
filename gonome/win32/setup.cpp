// SPDX-License-Identifier: MIT
// Native Win32 configuration installer. No child processes, network or elevation.
#include <windows.h>
#include <shlobj.h>
#include <bcrypt.h>
#include <filesystem>
#include <vector>
#include <string>
#include <stdexcept>
#include <memory>
#include "payload.h"
#include "restricted_test.h"
namespace fs=std::filesystem;
using Bytes=std::vector<unsigned char>;
struct Handle {
 HANDLE h;
 explicit Handle(HANDLE x):h(x){if(h==INVALID_HANDLE_VALUE)throw std::runtime_error("File open failed");}
 ~Handle(){CloseHandle(h);}
 Handle(const Handle&)=delete;
};
static void check(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
static DWORD attrs(const fs::path& p){return GetFileAttributesW(p.c_str());}
static void safe_path(const fs::path& p,bool missing=false){
 for(fs::path x=p;!x.empty();x=x.parent_path()){
  DWORD a=attrs(x);
  if(a==INVALID_FILE_ATTRIBUTES){
   DWORD e=GetLastError();
   check(missing&&(e==ERROR_FILE_NOT_FOUND||e==ERROR_PATH_NOT_FOUND),"Missing or inaccessible path");
  }else check(!(a&FILE_ATTRIBUTE_REPARSE_POINT),"Reparse point refused");
  if(x==x.root_path())break;
 }
}
static Bytes read_file(const fs::path& p){
 safe_path(p);
 Handle f(CreateFileW(p.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
 BY_HANDLE_FILE_INFORMATION i{};
 check(GetFileInformationByHandle(f.h,&i)&&!(i.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY)),"Invalid payload file");
 LARGE_INTEGER size{};
 check(GetFileSizeEx(f.h,&size)&&size.QuadPart>=0&&size.QuadPart<=8*1024*1024,"File exceeds size limit");
 Bytes b(static_cast<size_t>(size.QuadPart));DWORD n=0;
 check(ReadFile(f.h,b.data(),static_cast<DWORD>(b.size()),&n,nullptr)&&n==b.size(),"Read failed");
 return b;
}
static std::string sha256(const Bytes& b){
 BCRYPT_ALG_HANDLE alg=nullptr;
 check(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)>=0,"SHA256 unavailable");
 struct Alg {BCRYPT_ALG_HANDLE a;~Alg(){BCryptCloseAlgorithmProvider(a,0);}} guard{alg};
 unsigned char digest[32]{};
 check(BCryptHash(alg,nullptr,0,const_cast<PUCHAR>(b.data()),static_cast<ULONG>(b.size()),digest,32)>=0,"Hash failed");
 std::string s; const char* hex="0123456789abcdef";
 for(auto c:digest){s+=hex[c>>4];s+=hex[c&15];}return s;
}
static void write_new(const fs::path& p,const Bytes& b){
 safe_path(p,true);
 Handle f(CreateFileW(p.c_str(),GENERIC_WRITE|DELETE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
 DWORD n=0;
 if(!WriteFile(f.h,b.data(),static_cast<DWORD>(b.size()),&n,nullptr)||n!=b.size()||!FlushFileBuffers(f.h)){
  FILE_DISPOSITION_INFO del{TRUE};SetFileInformationByHandle(f.h,FileDispositionInfo,&del,sizeof(del));throw std::runtime_error("Write failed");
 }
}
static void install(const fs::path& src,const fs::path& dst){
 safe_path(src);safe_path(dst);
 check(attrs(dst)!=INVALID_FILE_ATTRIBUTES&&(attrs(dst)&FILE_ATTRIBUTE_DIRECTORY)!=0,"NomIME must be initialized");
 std::vector<std::pair<fs::path,Bytes>> pending;
 for(const auto& item:payload){
  fs::path rel(item.path);
  auto b=read_file(src/rel);
  check(sha256(b)==item.sha,"Payload checksum mismatch");
  auto p=dst/rel; safe_path(p,true);
  if(attrs(p)!=INVALID_FILE_ATTRIBUTES){
   check(read_file(p)==b,"Existing configuration differs; backup and resolve manually");
  }else pending.emplace_back(p,std::move(b));
 }
 // Preserve an existing default.custom.yaml; never edit a user's YAML automatically.
 auto cfg=dst/L"default.custom.yaml";safe_path(cfg,true);
 if(attrs(cfg)==INVALID_FILE_ATTRIBUTES){
  std::string t="patch:\n  schema_list:\n    - schema: gonome-telex\n    - schema: gonome-vni\n";
  pending.emplace_back(cfg,Bytes(t.begin(),t.end()));
 }
 auto lua=dst/L"lua";safe_path(lua,true);
 bool created_dir=false;std::vector<fs::path> created;created.reserve(pending.size());
 try{
  if(attrs(lua)==INVALID_FILE_ATTRIBUTES){check(CreateDirectoryW(lua.c_str(),nullptr)!=0,"Cannot create lua directory");created_dir=true;}
  for(const auto& item:pending){write_new(item.first,item.second);created.push_back(item.first);}
 }catch(...){
  for(auto it=created.rbegin();it!=created.rend();++it)DeleteFileW(it->c_str());
  if(created_dir)RemoveDirectoryW(lua.c_str());
  throw;
 }
}
static fs::path exe_dir(){
 std::wstring buf(32768,L'\0');
 DWORD n=GetModuleFileNameW(nullptr,buf.data(),static_cast<DWORD>(buf.size()));
 check(n>0&&n<buf.size(),"Executable path unavailable");buf.resize(n);
 return fs::path(buf).parent_path();
}
static fs::path target(){
 PWSTR p=nullptr;check(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData,0,nullptr,&p)),"AppData unavailable");
 std::unique_ptr<wchar_t,decltype(&CoTaskMemFree)> hold(p,CoTaskMemFree);
 return fs::path(p)/L"NomIME";
}
static int self_test(const fs::path& source){
 wchar_t tmp[MAX_PATH],name[MAX_PATH];
 DWORD tn=GetTempPathW(MAX_PATH,tmp);check(tn>0&&tn<MAX_PATH,"Temp path unavailable");
 check(GetTempFileNameW(tmp,L"gnm",0,name)!=0,"Temp file unavailable");
 DeleteFileW(name);check(CreateDirectoryW(name,nullptr)!=0,"Temp dir unavailable");
 fs::path root(name);
 struct Cleanup{fs::path p;~Cleanup(){std::error_code e;fs::remove_all(p,e);}} cleanup{root};
 auto dst=root/L"NomIME";fs::create_directory(dst);
 install(source,dst);install(source,dst);
 auto first=dst/payload[0].path;
 DeleteFileW(first.c_str());write_new(first,Bytes{'x'});
 bool rejected=false;try{install(source,dst);}catch(...){rejected=true;}
 check(rejected&&read_file(first)==Bytes{'x'},"Existing-file protection failed");
 auto tampered=root/L"payload";fs::copy(source,tampered,fs::copy_options::recursive);
 auto changed=tampered/payload[0].path;DeleteFileW(changed.c_str());write_new(changed,Bytes{'x'});
 auto empty=root/L"empty";fs::create_directory(empty);
 rejected=false;try{install(tampered,empty);}catch(...){rejected=true;}
 check(rejected&&fs::is_empty(empty),"Tamper protection failed");
 return 0;
}
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR cmd,int){
 bool test=std::wstring(cmd)==L"--self-test";
 try{
  auto src=exe_dir()/L"payload";
  if(test){RestrictedTest restricted;return self_test(src);}
  auto dst=target();
  std::wstring prompt=L"Cài cấu hình goNom VNI/Telex vào:\n"+dst.wstring()+L"\n\nKhông ghi đè tệp khác nội dung. Không yêu cầu quyền quản trị. Tiếp tục?";
  if(MessageBoxW(nullptr,prompt.c_str(),L"goNom Unicode",MB_YESNO|MB_ICONQUESTION)!=IDYES)return 0;
  install(src,dst);
  MessageBoxW(nullptr,L"Đã sao chép cấu hình. Nếu đã có default.custom.yaml, thêm hai schema gonome-telex và gonome-vni thủ công. Mở NomIME, Redeploy, chọn F4. Chuyển bộ gõ khác về ABC.",L"goNom Unicode",MB_OK|MB_ICONINFORMATION);
  return 0;
 }catch(const std::exception& e){
  if(!test){std::string s=e.what();std::wstring msg(s.begin(),s.end());MessageBoxW(nullptr,msg.c_str(),L"goNom: installation refused",MB_OK|MB_ICONERROR);}
  return 1;
 }
}
