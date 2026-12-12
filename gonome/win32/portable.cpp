// SPDX-License-Identifier: MIT
// Standalone Unicode editor, no global keyboard hook or IME registration.
#include <windows.h>
#include <bcrypt.h>
#include <dwrite.h>
#include <unordered_set>
#include <cstdint>
#include <memory>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <unordered_map>
#include <algorithm>
#include <stdexcept>
#include "embedded_payload.h"
#include "restricted_test.h"
namespace fs=std::filesystem;
using W=std::wstring;
static HWND input,output,list,mode,status;static HFONT hana;static WNDPROC oldInput;
static IDWriteFontFace* renderFace=nullptr;
static HANDLE privateFont=nullptr;static size_t rowCount=0;static std::unordered_set<UINT32> required;
#include "normalize.h"
static void collect(W s){
 for(size_t i=0;i<s.size();++i){UINT32 c=s[i];if(c>=0xd800&&c<=0xdbff&&i+1<s.size()){UINT32 lo=s[++i];if(lo<0xdc00||lo>0xdfff)throw std::runtime_error("Invalid UTF16");c=0x10000+((c-0xd800)<<10)+(lo-0xdc00);}
 if((c>=0xfe00&&c<=0xfe0f)||(c>=0xe0100&&c<=0xe01ef))continue;required.insert(c);}
}
static std::unordered_map<W,std::vector<W>> dict;
static std::unordered_map<W,W> aliases,readings,telexAlias;
static std::unordered_map<W,std::unordered_set<W>> spellings;
static std::vector<std::pair<W,W>> originalRows;
static std::vector<W> candidates;static size_t page=0;static bool selectMode=false;
static W widen(const std::string& s){
 if(s.empty())return {};
 int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),nullptr,0);
 if(!n)throw std::runtime_error("Invalid UTF8");
 W w(n,L'\0');MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),w.data(),n);return w;
}
static std::string read_checked(int id){
 const char* expected=nullptr;for(auto& x:embedded)if(x.id==id)expected=x.sha;
 if(!expected)throw std::runtime_error("Unlisted resource");
 HRSRC res=FindResourceW(nullptr,MAKEINTRESOURCEW(id),MAKEINTRESOURCEW(10));
 if(!res)throw std::runtime_error("Resource missing");
 HGLOBAL h=LoadResource(nullptr,res);DWORD n=SizeofResource(nullptr,res);auto data=LockResource(h);
 if(!data||!n||n>64*1024*1024)throw std::runtime_error("Invalid resource");
 std::string s(static_cast<const char*>(data),n);
 BCRYPT_ALG_HANDLE alg=nullptr;
 if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)throw std::runtime_error("Hash unavailable");
 unsigned char out[32];auto rc=BCryptHash(alg,nullptr,0,reinterpret_cast<PUCHAR>(s.data()),static_cast<ULONG>(s.size()),out,32);BCryptCloseAlgorithmProvider(alg,0);
 if(rc<0)throw std::runtime_error("Hash failed");
 std::string hash;for(auto c:out){hash+="0123456789abcdef"[c>>4];hash+="0123456789abcdef"[c&15];}
 if(hash!=expected)throw std::runtime_error("Resource hash mismatch");return s;
}
static void load_font(){
 auto bytes=read_checked(104);DWORD n=0;privateFont=AddFontMemResourceEx(bytes.data(),static_cast<DWORD>(bytes.size()),nullptr,&n);
 if(!privateFont||n!=1)throw std::runtime_error("Embedded font load failed");
 hana=CreateFontW(-22,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"goNom Han");
 if(!hana)throw std::runtime_error("Font selection failed");
 HDC dc=CreateCompatibleDC(nullptr);if(!dc)throw std::runtime_error("DC failed");auto old=SelectObject(dc,hana);
 wchar_t family[128]{};GetTextFaceW(dc,128,family);
 bool ok=W(family)==L"goNom Han";
 IDWriteFactory* factory=nullptr;IDWriteGdiInterop* interop=nullptr;IDWriteFontFace* face=nullptr;
 if(ok)ok=SUCCEEDED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),reinterpret_cast<IUnknown**>(&factory)));
 if(ok)ok=SUCCEEDED(factory->GetGdiInterop(&interop));
 if(ok)ok=SUCCEEDED(interop->CreateFontFaceFromHdc(dc,&face));
 if(ok){std::vector<UINT32> cp(required.begin(),required.end());std::vector<UINT16> glyph(cp.size());ok=SUCCEEDED(face->GetGlyphIndices(cp.data(),static_cast<UINT32>(cp.size()),glyph.data()))&&std::all_of(glyph.begin(),glyph.end(),[](UINT16 g){return g!=0;});}
 if(ok&&face){renderFace=face;renderFace->AddRef();}if(face)face->Release();if(interop)interop->Release();if(factory)factory->Release();
 SelectObject(dc,old);DeleteDC(dc);if(!ok)throw std::runtime_error("Font family or glyph audit failed");
}
static void load(){
 auto rows=[&](int id,auto fn){
  std::istringstream stream(read_checked(id));std::string line;
  while(std::getline(stream,line)){
   if(!line.empty()&&line.back()=='\r')line.pop_back();
   if(line.empty()||line[0]=='#')continue;
   auto a=line.find('\t'),b=line.find('\t',a==std::string::npos?a:a+1);
   if(a==std::string::npos||b==std::string::npos)continue;
   fn(widen(line.substr(0,a)),widen(line.substr(a+1,b-a-1)),widen(line.substr(b+1)));
  }
 };
 rows(101,[](W a,W b,W){if(!a.empty()&&!b.empty()){++rowCount;collect(a);originalRows.emplace_back(normalized(b),a);auto& v=dict[normalized(b)];if(std::find(v.begin(),v.end(),a)==v.end())v.push_back(a);}});
 rows(102,[](W a,W b,W c){aliases[a]=normalized(b);readings[normalized(b)]=c;});
 rows(103,[](W a,W b,W){auto k=normalized(a);spellings[k].insert(b);if(!readings.count(k))readings.emplace(k,b);});
 // Reuse only unambiguous syllable spellings, never collapse distinct tone readings.
 std::unordered_map<W,std::vector<W>> byReading;
 for(const auto& x:dict){auto it=readings.find(x.first);if(it!=readings.end())byReading[it->second].push_back(x.first);}
 for(const auto& x:spellings){if(x.second.size()!=1||dict.count(x.first))continue;auto it=byReading.find(*x.second.begin());if(it!=byReading.end()&&it->second.size()==1)telexAlias[x.first]=it->second[0];}
 (void)read_checked(105);(void)read_checked(106);

}
static W text(HWND h){int n=GetWindowTextLengthW(h);W s(static_cast<size_t>(n)+1,L'\0');GetWindowTextW(h,s.data(),n+1);s.resize(n);return s;}
static bool vni(){return SendMessageW(mode,CB_GETCURSEL,0,0)==0;}
static W lookup_code(W s,bool useVni){
 s=lower(s);if(useVni){auto it=aliases.find(s);if(it!=aliases.end())s=it->second;}
 s=normalized(s);auto it=telexAlias.find(s);if(it!=telexAlias.end())return it->second;return s;
}
static W code(W s){return lookup_code(s,vni());}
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
 if(!text(input).empty()&&candidates.empty())label+=L" | Không có mục từ";
 SetWindowTextW(status,label.c_str());
}
// Draw exact glyph indices for Hán-Nôm candidates, including supplementary IVS.
static bool draw_candidate(HDC dc,const W& s,int x,int y){
 if(!renderFace)return false;
 std::vector<UINT16> glyphs;
 for(size_t i=0;i<s.size();++i){
  UINT32 c=s[i];if(c>=0xd800&&c<=0xdbff&&i+1<s.size()){UINT32 lo=s[++i];c=0x10000+((c-0xd800)<<10)+(lo-0xdc00);}
  UINT32 selector=0;
  if(i+2<s.size()&&s[i+1]==0xdb40&&s[i+2]>=0xdd00&&s[i+2]<=0xddef){selector=0x10000+((s[i+1]-0xd800)<<10)+(s[i+2]-0xdc00);i+=2;}
  UINT16 g=0;
  if(selector){for(const auto& item:variants)if(item.base==c&&item.selector==selector)g=static_cast<UINT16>(item.glyph);}
  else if(FAILED(renderFace->GetGlyphIndices(&c,1,&g)))return false;
  if(!g)return false;glyphs.push_back(g);
 }
 return ExtTextOutW(dc,x,y,ETO_GLYPH_INDEX,nullptr,reinterpret_cast<LPCWSTR>(glyphs.data()),static_cast<UINT>(glyphs.size()),nullptr)!=0;
}
static void append(W s){SendMessageW(output,EM_SETSEL,static_cast<WPARAM>(-1),static_cast<LPARAM>(-1));SendMessageW(output,EM_REPLACESEL,TRUE,reinterpret_cast<LPARAM>(s.c_str()));SetWindowTextW(input,L"");SetFocus(input);}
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
 case WM_MEASUREITEM:{auto* mi=reinterpret_cast<MEASUREITEMSTRUCT*>(l);if(mi->CtlID==3){mi->itemHeight=25;return TRUE;}break;}
 case WM_DRAWITEM:{auto* di=reinterpret_cast<DRAWITEMSTRUCT*>(l);if(di->CtlID==3&&di->itemID!=UINT(-1)){auto old=SelectObject(di->hDC,hana);FillRect(di->hDC,&di->rcItem,GetSysColorBrush((di->itemState&ODS_SELECTED)?COLOR_HIGHLIGHT:COLOR_WINDOW));SetBkMode(di->hDC,TRANSPARENT);SetTextColor(di->hDC,GetSysColor((di->itemState&ODS_SELECTED)?COLOR_HIGHLIGHTTEXT:COLOR_WINDOWTEXT));auto i=page*12+di->itemID;if(i<candidates.size()){W line=std::to_wstring(di->itemID+1)+L". "+candidates[i]+L"   "+reading(text(input));if(!draw_candidate(di->hDC,line,di->rcItem.left+3,di->rcItem.top+1))TextOutW(di->hDC,di->rcItem.left+3,di->rcItem.top+1,L"[glyph error]",13);}SelectObject(di->hDC,old);return TRUE;}break;}
 case WM_CREATE:{
  mode=control(h,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,16,12,150,140,1);SendMessageW(mode,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"VNI"));SendMessageW(mode,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"Telex"));SendMessageW(mode,CB_SETCURSEL,0,0);
  control(h,L"STATIC",L"Tắt UniKey/EVKey hoặc chuyển ABC trước khi nhập.",0,180,16,490,24,0);
  input=control(h,L"EDIT",L"",WS_BORDER|ES_AUTOHSCROLL|WS_TABSTOP,16,48,650,30,2);SendMessageW(input,EM_SETLIMITTEXT,64,0);
  list=control(h,L"LISTBOX",L"",WS_BORDER|WS_VSCROLL|LBS_NOTIFY|LBS_OWNERDRAWFIXED|LBS_HASSTRINGS,16,116,650,310,3);
  status=control(h,L"STATIC",L"",0,16,86,650,24,0);
  output=control(h,L"EDIT",L"",WS_BORDER|ES_MULTILINE|ES_AUTOVSCROLL|WS_VSCROLL|WS_TABSTOP,16,436,650,130,4);
  control(h,L"BUTTON",L"Chọn dòng",BS_PUSHBUTTON,16,576,115,30,5);
  control(h,L"BUTTON",L"Kiểm tra dữ liệu",BS_PUSHBUTTON,144,576,145,30,6);
  control(h,L"BUTTON",L"Giấy phép font",BS_PUSHBUTTON,300,576,150,30,7);
  control(h,L"BUTTON",L"Sao chép hết",BS_PUSHBUTTON,465,576,190,30,8);
  // Verified memory font loaded before window creation.
  SendMessageW(list,WM_SETFONT,reinterpret_cast<WPARAM>(hana),TRUE);SendMessageW(output,WM_SETFONT,reinterpret_cast<WPARAM>(hana),TRUE);
  oldInput=reinterpret_cast<WNDPROC>(SetWindowLongPtrW(input,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(input_proc)));SetFocus(input);refresh();return 0;}
 case WM_COMMAND:{
  auto id=LOWORD(w),event=HIWORD(w);
  if((id==2&&event==EN_CHANGE)||(id==1&&event==CBN_SELCHANGE))refresh();
  if((id==3&&event==LBN_DBLCLK)||id==5){auto i=SendMessageW(list,LB_GETCURSEL,0,0);if(i>=0)choose(static_cast<size_t>(i));}
  if(id==6){W msg=L"Từ điển: "+std::to_wstring(rowCount)+L" bản ghi\nGlyph cơ sở: "+std::to_wstring(required.size())+L"\nFont nhúng: goNom Han (Minh Nguyen + Nom Na Tong + Jigmo)";MessageBoxW(h,msg.c_str(),L"goNom Audit",MB_OK);}
  if(id==7){auto license=widen(read_checked(105))+L"\r\n\r\n"+widen(read_checked(106));MessageBoxW(h,license.c_str(),L"goNom — Font attribution",MB_OK);}
  if(id==8){SendMessageW(output,EM_SETSEL,0,-1);SendMessageW(output,WM_COPY,0,0);}
  return 0;}
 case WM_DESTROY:PostQuitMessage(0);return 0;
 }
 return DefWindowProcW(h,m,w,l);
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,PWSTR cmd,int show){
 const bool standard=W(cmd)==L"--standard-user-test";
 const bool test=W(cmd)==L"--self-test"||standard;
 try{
  struct FontCleanup{~FontCleanup(){if(renderFace)renderFace->Release();if(hana)DeleteObject(hana);if(privateFont)RemoveFontMemResourceEx(privateFont);}} cleanup;
  // Run identical input initialization under a restricted impersonation token in CI.
  std::unique_ptr<RestrictedTest> restricted;
  if(test&&!standard)restricted=std::make_unique<RestrictedTest>();
  if(standard)require_standard_user();
  load();load_font();
  if(rowCount!=EXPECTED_ROWS||required.size()!=EXPECTED_BASES)throw std::runtime_error("Data count mismatch");
  if(test){
   for(const auto& row:originalRows){auto it=dict.find(row.first);if(it==dict.end()||std::find(it->second.begin(),it->second.end(),row.second)==it->second.end())throw std::runtime_error("Lost dictionary row");}
   auto has=[](W key,bool v,W expected){auto it=dict.find(lookup_code(key,v));return it!=dict.end()&&std::find(it->second.begin(),it->second.end(),expected)!=it->second.end();};
   if(!has(L"noom",false,L"喃")||!has(L"nom6",true,L"喃")||!has(L"nam",true,L"南")||!has(L"tooi",false,L"碎")||!has(L"hans",false,L"漢")||!has(L"han1",true,L"漢")||!aliases.count(L"tieng61"))throw std::runtime_error("Lookup regression");
  }
  WNDCLASSW wc{};wc.lpfnWndProc=wnd;wc.hInstance=inst;wc.lpszClassName=L"goNomPortable";wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hIcon=LoadIconW(inst,MAKEINTRESOURCEW(1));wc.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_WINDOW+1);RegisterClassW(&wc);
  auto h=CreateWindowW(wc.lpszClassName,L"goNom Unicode Portable — Hán Nôm",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,CW_USEDEFAULT,CW_USEDEFAULT,704,660,nullptr,nullptr,inst,nullptr);
  if(!h)return 1;
  if(test){
   // Hidden real Win32 control smoke test, not a substitute for visual QA.
   SendMessageW(mode,CB_SETCURSEL,1,0);
   SetWindowTextW(input,L"noom");refresh();
   if(SendMessageW(list,LB_GETCOUNT,0,0)<=0||candidates.empty())return 1;
   W first=candidates[0];SendMessageW(input,WM_CHAR,L'1',0);
   if(text(output)!=first)return 1;
   SetWindowTextW(input,L"hans");refresh();SendMessageW(input,WM_CHAR,L'\r',0);
   if(text(output).find(L"hán")==W::npos)return 1;
   SendMessageW(mode,CB_SETCURSEL,0,0);SetWindowTextW(input,L"nom6");refresh();
   if(candidates.empty())return 1;
   SendMessageW(mode,CB_SETCURSEL,1,0);SetWindowTextW(input,L"phi");refresh();
   if(candidates.size()<24||SendMessageW(list,LB_GETCOUNT,0,0)!=12)return 1;
   SendMessageW(input,WM_KEYDOWN,VK_RIGHT,0);if(page!=1||SendMessageW(list,LB_GETCOUNT,0,0)!=12)return 1;
   SendMessageW(input,WM_KEYDOWN,VK_LEFT,0);if(page!=0)return 1;
   HDC dc=CreateCompatibleDC(nullptr);HBITMAP bitmap=CreateBitmap(512,64,1,32,nullptr);if(!dc||!bitmap)return 1;auto oldBitmap=SelectObject(dc,bitmap);auto old=SelectObject(dc,hana);bool rendered=true;for(const auto& item:variants){W s;for(unsigned c:{item.base,item.selector}){if(c<=0xffff)s+=static_cast<wchar_t>(c);else{c-=0x10000;s+=static_cast<wchar_t>(0xd800+(c>>10));s+=static_cast<wchar_t>(0xdc00+(c&1023));}}rendered=draw_candidate(dc,s,0,0)&&rendered;}SelectObject(dc,old);SelectObject(dc,oldBitmap);DeleteObject(bitmap);DeleteDC(dc);if(!rendered)return 1;
   DestroyWindow(h);return 0;
  }
  ShowWindow(h,show);UpdateWindow(h);MSG msg;while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}return 0;
 }catch(...){if(!test)MessageBoxW(nullptr,L"Không thể xác minh dữ liệu hoặc font nhúng goNom.",L"goNom Portable",MB_OK|MB_ICONERROR);return 1;}
}
