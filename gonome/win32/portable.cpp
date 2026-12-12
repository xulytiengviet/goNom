// SPDX-License-Identifier: MIT
// Standalone Unicode editor, no global keyboard hook or IME registration.
#include <windows.h>
#include <bcrypt.h>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <unordered_map>
#include <algorithm>
#include <stdexcept>
#include "payload.h"
#include "restricted_test.h"
namespace fs=std::filesystem;
using W=std::wstring;
static HWND input,output,list,mode,status;static HFONT hana;static WNDPROC oldInput;
static std::unordered_map<W,std::vector<W>> dict;
static std::unordered_map<W,W> aliases,readings;
static std::vector<W> candidates;static size_t page=0;static bool selectMode=false;
static W widen(const std::string& s){
 if(s.empty())return {};
 int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),nullptr,0);
 if(!n)throw std::runtime_error("Invalid UTF8");
 W w(n,L'\0');MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),w.data(),n);return w;
}
static std::string read_checked(const fs::path& root,const wchar_t* name){
 const char* expected=nullptr;for(auto& x:payload)if(W(x.path)==name)expected=x.sha;
 if(!expected)throw std::runtime_error("Unlisted file");
 auto p=root/name;auto n=fs::file_size(p);
 if(n>8*1024*1024)throw std::runtime_error("Oversized file");
 std::ifstream f(p,std::ios::binary);std::string s(static_cast<size_t>(n),'\0');
 if(!f.read(s.data(),static_cast<std::streamsize>(s.size())))throw std::runtime_error("Read failed");
 BCRYPT_ALG_HANDLE alg=nullptr;
 if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)throw std::runtime_error("Hash unavailable");
 unsigned char out[32];auto rc=BCryptHash(alg,nullptr,0,reinterpret_cast<PUCHAR>(s.data()),static_cast<ULONG>(s.size()),out,32);BCryptCloseAlgorithmProvider(alg,0);
 if(rc<0)throw std::runtime_error("Hash failed");
 std::string hash;for(auto c:out){hash+="0123456789abcdef"[c>>4];hash+="0123456789abcdef"[c&15];}
 if(hash!=expected)throw std::runtime_error("Payload changed");
 return s;
}
static void load(const fs::path& p){
 auto rows=[&](const wchar_t* name,auto fn){
  std::istringstream stream(read_checked(p,name));std::string line;
  while(std::getline(stream,line)){
   if(!line.empty()&&line.back()=='\r')line.pop_back();
   if(line.empty()||line[0]=='#')continue;
   auto a=line.find('\t'),b=line.find('\t',a==std::string::npos?a:a+1);
   if(a==std::string::npos||b==std::string::npos)continue;
   fn(widen(line.substr(0,a)),widen(line.substr(a+1,b-a-1)),widen(line.substr(b+1)));
  }
 };
 rows(L"hannom-telex.dict.yaml",[](W a,W b,W){if(!a.empty()&&!b.empty()){auto& v=dict[b];if(std::find(v.begin(),v.end(),a)==v.end())v.push_back(a);}});
 rows(L"lua/gonome-vni.tsv",[](W a,W b,W c){aliases[a]=b;readings[b]=c;});
 rows(L"lua/hannom-telex-syllables.tsv",[](W a,W b,W){if(!readings.count(a))readings.emplace(a,b);});
}
static W text(HWND h){int n=GetWindowTextLengthW(h);W s(static_cast<size_t>(n)+1,L'\0');GetWindowTextW(h,s.data(),n+1);s.resize(n);return s;}
static W lower(W s){for(auto& c:s)if(c>=L'A'&&c<=L'Z')c+=32;return s;}
static bool vni(){return SendMessageW(mode,CB_GETCURSEL,0,0)==0;}
static W code(W s){s=lower(s);if(vni()){auto it=aliases.find(s);if(it!=aliases.end())return it->second;}return s;}
static W reading(W s){auto k=code(s);auto it=readings.find(k);if(it!=readings.end())return it->second;return s;}
static void refresh(bool reset=true){
 if(reset){page=0;selectMode=false;candidates.clear();auto it=dict.find(code(text(input)));if(it!=dict.end())candidates=it->second;}
 SendMessageW(list,LB_RESETCONTENT,0,0);
 W r=reading(text(input));size_t start=page*12;
 for(size_t i=start;i<std::min(start+12,candidates.size());++i){
  W line=std::to_wstring(i-start+1)+L". "+candidates[i]+L"   "+r;SendMessageW(list,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(line.c_str()));
 }
 if(start<candidates.size())SendMessageW(list,LB_SETCURSEL,0,0);
 W label=L"Âm: "+r+L" | "+std::to_wstring(candidates.size())+L" ứng viên | Trang "+std::to_wstring(page+1)+(selectMode?L" | Chọn số":L"");
 SetWindowTextW(status,label.c_str());
}
static void append(W s){SendMessageW(output,EM_SETSEL,-1,-1);SendMessageW(output,EM_REPLACESEL,TRUE,reinterpret_cast<LPARAM>(s.c_str()));SetWindowTextW(input,L"");SetFocus(input);}
static void choose(size_t i){size_t at=page*12+i;if(at<candidates.size())append(candidates[at]);}
static LRESULT CALLBACK input_proc(HWND h,UINT m,WPARAM w,LPARAM l){
 if(m==WM_GETDLGCODE)return CallWindowProcW(oldInput,h,m,w,l)|DLGC_WANTALLKEYS;
 if(m==WM_KEYDOWN){
  if(w==VK_TAB&&vni()){selectMode=!selectMode;refresh(false);return 0;}
  if(w==VK_LEFT||w==VK_PRIOR){if(page)--page;refresh(false);return 0;}
  if(w==VK_RIGHT||w==VK_NEXT){if((page+1)*12<candidates.size())++page;refresh(false);return 0;}
  if(w==VK_UP||w==VK_DOWN){auto i=SendMessageW(list,LB_GETCURSEL,0,0);auto n=SendMessageW(list,LB_GETCOUNT,0,0);if(n>0)SendMessageW(list,LB_SETCURSEL,std::clamp<LRESULT>(i+(w==VK_UP?-1:1),0,n-1),0);return 0;}
  if(w==VK_ESCAPE){SetWindowTextW(h,L"");return 0;}
 }
 if(m==WM_CHAR){
  if(w==L'\t')return 0;
  if(w==L'\r'){append(reading(text(h)));return 0;}
  if(w==L' '){append(reading(text(h))+L" ");return 0;}
  if(w==L'+'||w==L'-'){if(w==L'+'&&(page+1)*12<candidates.size())++page;else if(w==L'-'&&page)--page;refresh(false);return 0;}
  if(w>=L'1'&&w<=L'9'&&!candidates.empty()){
   W next=lower(text(h))+static_cast<wchar_t>(w);
   if(!vni()||selectMode||!aliases.count(next)){choose(static_cast<size_t>(w-L'1'));return 0;}
  }
 }
 return CallWindowProcW(oldInput,h,m,w,l);
}
static HWND control(HWND h,const wchar_t* cls,const wchar_t* caption,DWORD style,int x,int y,int width,int height,int id){
 return CreateWindowExW(0,cls,caption,WS_CHILD|WS_VISIBLE|style,x,y,width,height,h,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
}
static LRESULT CALLBACK wnd(HWND h,UINT m,WPARAM w,LPARAM l){
 switch(m){
 case WM_CREATE:{
  mode=control(h,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,16,12,150,140,1);SendMessageW(mode,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"VNI"));SendMessageW(mode,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"Telex"));SendMessageW(mode,CB_SETCURSEL,0,0);
  control(h,L"STATIC",L"Tắt UniKey/EVKey hoặc chuyển ABC trước khi nhập.",0,180,16,490,24,0);
  input=control(h,L"EDIT",L"",WS_BORDER|ES_AUTOHSCROLL|WS_TABSTOP,16,48,650,30,2);SendMessageW(input,EM_SETLIMITTEXT,64,0);
  list=control(h,L"LISTBOX",L"",WS_BORDER|WS_VSCROLL|LBS_NOTIFY,16,116,650,310,3);
  status=control(h,L"STATIC",L"",0,16,86,650,24,0);
  output=control(h,L"EDIT",L"",WS_BORDER|ES_MULTILINE|ES_AUTOVSCROLL|WS_VSCROLL|WS_TABSTOP,16,436,650,130,4);
  control(h,L"BUTTON",L"Chọn dòng",BS_PUSHBUTTON,16,576,115,30,5);
  control(h,L"BUTTON",L"Font Hana Pro",BS_PUSHBUTTON,144,576,145,30,6);
  control(h,L"BUTTON",L"Font Hana KaiTi",BS_PUSHBUTTON,300,576,150,30,7);
  control(h,L"BUTTON",L"Sao chép hết",BS_PUSHBUTTON,465,576,190,30,8);
  hana=CreateFontW(-22,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Hana Pro");
  SendMessageW(list,WM_SETFONT,reinterpret_cast<WPARAM>(hana),TRUE);SendMessageW(output,WM_SETFONT,reinterpret_cast<WPARAM>(hana),TRUE);
  oldInput=reinterpret_cast<WNDPROC>(SetWindowLongPtrW(input,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(input_proc)));SetFocus(input);refresh();return 0;}
 case WM_COMMAND:{
  auto id=LOWORD(w),event=HIWORD(w);
  if((id==2&&event==EN_CHANGE)||(id==1&&event==CBN_SELCHANGE))refresh();
  if((id==3&&event==LBN_DBLCLK)||id==5){auto i=SendMessageW(list,LB_GETCURSEL,0,0);if(i>=0)choose(static_cast<size_t>(i));}
  if(id==6||id==7){static HFONT editor=nullptr;auto f=CreateFontW(-22,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,id==6?L"Hana Pro":L"Hana KaiTi");if(f){SendMessageW(output,WM_SETFONT,reinterpret_cast<WPARAM>(f),TRUE);if(editor)DeleteObject(editor);editor=f;}}
  if(id==8){SendMessageW(output,EM_SETSEL,0,-1);SendMessageW(output,WM_COPY,0,0);}
  return 0;}
 case WM_DESTROY:if(hana)DeleteObject(hana);PostQuitMessage(0);return 0;
 }
 return DefWindowProcW(h,m,w,l);
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,PWSTR cmd,int show){
 bool test=W(cmd)==L"--self-test";
 try{
  W path(32768,L'\0');DWORD n=GetModuleFileNameW(nullptr,path.data(),static_cast<DWORD>(path.size()));if(!n||n>=path.size())return 1;path.resize(n);auto p=fs::path(path).parent_path()/L"payload";
  if(test){RestrictedTest restricted;load(p);return dict.count(L"cuar")&&aliases.count(L"tieng61")?0:1;}
  load(p);
  WNDCLASSW wc{};wc.lpfnWndProc=wnd;wc.hInstance=inst;wc.lpszClassName=L"goNomPortable";wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_WINDOW+1);RegisterClassW(&wc);
  auto h=CreateWindowW(wc.lpszClassName,L"goNom Unicode Portable — Hán Nôm",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,CW_USEDEFAULT,CW_USEDEFAULT,704,660,nullptr,nullptr,inst,nullptr);
  if(!h)return 1;ShowWindow(h,show);UpdateWindow(h);MSG msg;while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}return 0;
 }catch(...){if(!test)MessageBoxW(nullptr,L"Không thể xác minh dữ liệu goNom.",L"goNom Portable",MB_OK|MB_ICONERROR);return 1;}
}
