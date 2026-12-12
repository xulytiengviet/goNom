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
static HWND input,output,list,mode,status,expandButton,broadButton,readingButton,hint;static HFONT hana;static WNDPROC oldInput;
static IDWriteFontFace* renderFace=nullptr;
static HANDLE privateFont=nullptr;static size_t rowCount=0;static std::unordered_set<UINT32> required;
#include "input_index.h"
static void collect(W s){
 for(size_t i=0;i<s.size();++i){UINT32 c=s[i];if(c>=0xd800&&c<=0xdbff&&i+1<s.size()){UINT32 lo=s[++i];if(lo<0xdc00||lo>0xdfff)throw std::runtime_error("Invalid UTF16");c=0x10000+((c-0xd800)<<10)+(lo-0xdc00);}
 if((c>=0xfe00&&c<=0xfe0f)||(c>=0xe0100&&c<=0xe01ef))continue;required.insert(c);}
}
static std::unordered_map<W,std::vector<W>> dict;
static std::unordered_map<W,W> aliases,readings,telexAlias;
static std::unordered_map<W,std::unordered_set<W>> spellings;
static std::vector<std::pair<W,W>> originalRows;
static InputIndex indexer;
static std::vector<W> candidates,candidateReadings;static size_t page=0,cursor=0;static bool selectMode=false,expanded=false;static WNDPROC oldList;
static size_t gridCols=12;
static size_t page_size(){return expanded?gridCols*5:12;}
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
 rows(102,[](W a,W b,W c){aliases[a]=normalized(b);readings[normalized(b)]=c;indexer.add_alias(a,b,c);});
 rows(103,[](W a,W b,W){auto k=normalized(a);spellings[k].insert(b);if(!readings.count(k))readings.emplace(k,b);indexer.add_syllable(a,b);});
 indexer.build_broad(dict);
 // Reuse only unambiguous syllable spellings, never collapse distinct tone readings.
 std::unordered_map<W,std::vector<W>> byReading;
 for(const auto& x:dict){auto it=readings.find(x.first);if(it!=readings.end())byReading[it->second].push_back(x.first);}
 for(const auto& x:spellings){if(x.second.size()!=1||dict.count(x.first))continue;auto it=byReading.find(*x.second.begin());if(it!=byReading.end()&&it->second.size()==1)telexAlias[x.first]=it->second[0];}
 (void)read_checked(105);(void)read_checked(106);

}
static W text(HWND h){int n=GetWindowTextLengthW(h);W s(static_cast<size_t>(n)+1,L'\0');GetWindowTextW(h,s.data(),n+1);s.resize(n);return s;}
static int input_mode(){return static_cast<int>(SendMessageW(mode,CB_GETCURSEL,0,0));}
static bool vni(){return input_mode()==0;}
static W nfc(W s){
 if(s.empty())return s;
 int n=NormalizeString(NormalizationC,s.data(),static_cast<int>(s.size()),nullptr,0);
 if(n<=0)return s;W out(n,L'\0');n=NormalizeString(NormalizationC,s.data(),static_cast<int>(s.size()),out.data(),n);
 if(n<=0)return s;out.resize(n);return out;
}
static W token_key(W s,int m){auto k=indexer.key(nfc(s),m);auto it=telexAlias.find(k);return it==telexAlias.end()?k:it->second;}
static W lookup_code(W s,bool useVni){return token_key(s,useVni?0:1);}
static W reading(W s){std::vector<W> v;for(auto& token:words(nfc(s)))v.push_back(indexer.reading(token,input_mode()));return join_words(v);}
static bool checked(HWND h){return SendMessageW(h,BM_GETCHECK,0,0)==BST_CHECKED;}
static void add_candidates(const W& key,const W& r,std::unordered_set<W>& seen){
 auto it=dict.find(key);if(it==dict.end())return;
 for(const auto& c:it->second)if(seen.insert(c).second){candidates.push_back(c);candidateReadings.push_back(r);}
}
static void search_input(W raw){
 candidates.clear();candidateReadings.clear();auto tokens=words(nfc(raw));if(tokens.empty())return;
 std::vector<W> keys,rs;for(auto& t:tokens){keys.push_back(token_key(t,input_mode()));rs.push_back(indexer.reading(t,input_mode()));}
 std::unordered_set<W> seen;
 add_candidates(join_words(keys),join_words(rs),seen);
 if(tokens.size()==1){
  W plain=vi_lower(tokens[0]);
  if(checked(broadButton)&&ascii_letters(plain)&&vi_fold(rs[0])==plain){
   auto i=indexer.broad.find(plain);if(i!=indexer.broad.end())for(auto& k:i->second){auto q=indexer.canonicalReading.find(k);add_candidates(k,q==indexer.canonicalReading.end()?plain:q->second,seen);}
  }
 }else if(tokens.size()<=4){
  std::vector<W> combos{L""};for(const auto& k:keys){
   auto it=dict.find(k);if(it==dict.end()){combos.clear();break;}
   std::vector<W> next;for(const auto& p:combos){for(const auto& ch:it->second){next.push_back(p+ch);if(next.size()>=240)break;}if(next.size()>=240)break;}combos.swap(next);
  }
  for(auto& ch:combos)if(seen.insert(ch).second){candidates.push_back(ch);candidateReadings.push_back(join_words(rs));}
 }
}
static size_t glyph_count(const W& s){
 size_t n=0;for(size_t i=0;i<s.size();++i){unsigned c=s[i];if(c>=0xd800&&c<=0xdbff&&i+1<s.size()){unsigned lo=s[++i];c=0x10000+((c-0xd800)<<10)+(lo-0xdc00);}if((c>=0xfe00&&c<=0xfe0f)||(c>=0xe0100&&c<=0xe01ef))continue;++n;}return n;
}
static void layout_grid(){
 size_t longest=1;for(const auto& ch:candidates)longest=std::max(longest,glyph_count(ch));
 gridCols=longest<=1?12:longest<=2?6:longest<=4?4:3;
 int rows=expanded?5:static_cast<int>((12+gridCols-1)/gridCols);
 int height=rows*44+5;
 MoveWindow(list,16,116,650,height,TRUE);
 int y=116+height+10;MoveWindow(output,16,y,650,565-y,TRUE);
}
static void refresh(bool reset=true){
 if(reset){page=0;cursor=0;selectMode=false;search_input(text(input));}
 layout_grid();
 auto ps=page_size();size_t start=page*ps;
 if(start>=candidates.size()&&page){page=0;start=0;}
 SendMessageW(list,LB_RESETCONTENT,0,0);
 size_t count=start<candidates.size()?std::min(ps,candidates.size()-start):0;
 for(size_t i=0;i<(count+gridCols-1)/gridCols;++i)SendMessageW(list,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(L""));
 if(count){cursor=std::min(cursor,count-1);SendMessageW(list,LB_SETCURSEL,cursor/gridCols,0);}else cursor=0;
 W label=L"Âm: "+reading(text(input))+L" | "+std::to_wstring(candidates.size())+L" ứng viên | "+std::to_wstring(page+1)+L"/"+std::to_wstring(std::max<size_t>(1,(candidates.size()+ps-1)/ps))+(selectMode?L" | Chọn số":L"");
 if(words(text(input)).size()>1)label+=L" | Từ điển + ghép âm";
 if(!text(input).empty()&&candidates.empty())label+=L" | Không có mục từ";
 SetWindowTextW(status,label.c_str());InvalidateRect(list,nullptr,TRUE);
}
static void toggle_expanded(bool on){
 expanded=on;page=0;cursor=0;SetWindowTextW(expandButton,on?L"Thu gọn":L"Mở rộng");
 refresh(false);
}
static void page_move(int delta){if(delta<0){if(page)--page;}else if((page+1)*page_size()<candidates.size())++page;cursor=0;refresh(false);}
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
static void choose(size_t i){size_t at=page*page_size()+i;if(at<candidates.size())append(candidates[at]);}
static LRESULT CALLBACK grid_proc(HWND h,UINT m,WPARAM w,LPARAM l){
 if(m==WM_LBUTTONDOWN){
  POINT p{static_cast<short>(LOWORD(l)),static_cast<short>(HIWORD(l))};RECT rc{};GetClientRect(h,&rc);
  auto hit=SendMessageW(h,LB_ITEMFROMPOINT,0,l);if(!HIWORD(hit)&&rc.right>0&&p.x>=0&&p.x<rc.right){
   size_t col=std::min<size_t>(gridCols-1,static_cast<size_t>(p.x)*gridCols/rc.right);choose(static_cast<size_t>(LOWORD(hit))*gridCols+col);return 0;}
 }
 return CallWindowProcW(oldList,h,m,w,l);
}
static LRESULT CALLBACK input_proc(HWND h,UINT m,WPARAM w,LPARAM l){
 if(m==WM_GETDLGCODE)return CallWindowProcW(oldInput,h,m,w,l)|DLGC_WANTALLKEYS;
 if(m==WM_KEYDOWN){
  if(w==VK_TAB){selectMode=!selectMode;refresh(false);return 0;}
  if(w==VK_LEFT){page_move(-1);return 0;}
  if(w==VK_RIGHT){page_move(1);return 0;}
  if(w==VK_PRIOR||w==VK_NEXT){if(!expanded)toggle_expanded(true);else page_move(w==VK_PRIOR?-1:1);return 0;}
  if(w==VK_UP||w==VK_DOWN){
   if(!expanded){toggle_expanded(true);return 0;}
   size_t start=page*page_size(),count=start<candidates.size()?std::min(page_size(),candidates.size()-start):0;
   if(count){if(w==VK_UP)cursor=cursor>=gridCols?cursor-gridCols:0;else cursor=std::min(count-1,cursor+gridCols);refresh(false);}return 0;
  }
  if(w==VK_ESCAPE){SetWindowTextW(h,L"");return 0;}
 }
 if(m==WM_CHAR){
  if(w==L'\t')return 0;
  if(w==L'\r'){append(reading(text(h)));return 0;}
  if(w==L' '){W s=text(h);if(!s.empty()&&s.back()!=L' '){s+=L' ';SetWindowTextW(h,s.c_str());SendMessageW(h,EM_SETSEL,s.size(),s.size());}return 0;}
  if(w==L'+'||w==L'-'){page_move(w==L'+'?1:-1);return 0;}
  if(w>=L'1'&&w<=L'9'&&!candidates.empty()){
   if(!vni()||selectMode||!indexer.accepts_digit(text(h),static_cast<wchar_t>(w))){choose(static_cast<size_t>(w-L'1'));return 0;}
  }
 }
 return CallWindowProcW(oldInput,h,m,w,l);
}
static HWND control(HWND h,const wchar_t* cls,const wchar_t* caption,DWORD style,int x,int y,int width,int height,int id){
 return CreateWindowExW(0,cls,caption,WS_CHILD|WS_VISIBLE|style,x,y,width,height,h,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
}
static LRESULT CALLBACK wnd(HWND h,UINT m,WPARAM w,LPARAM l){
 switch(m){
 case WM_MEASUREITEM:{auto* mi=reinterpret_cast<MEASUREITEMSTRUCT*>(l);if(mi->CtlID==3){mi->itemHeight=44;return TRUE;}break;}
 case WM_DRAWITEM:{
  auto* di=reinterpret_cast<DRAWITEMSTRUCT*>(l);if(di->CtlID==3&&di->itemID!=UINT(-1)){
   RECT rc=di->rcItem;FillRect(di->hDC,&rc,GetSysColorBrush(COLOR_WINDOW));SetBkMode(di->hDC,TRANSPARENT);
   for(size_t col=0;col<gridCols;++col){
    size_t pos=di->itemID*gridCols+col,idx=page*page_size()+pos;if(idx>=candidates.size())break;
    RECT cell=rc;cell.left=rc.left+(rc.right-rc.left)*static_cast<int>(col)/static_cast<int>(gridCols);cell.right=rc.left+(rc.right-rc.left)*static_cast<int>(col+1)/static_cast<int>(gridCols);
    bool active=pos==cursor;FillRect(di->hDC,&cell,GetSysColorBrush(active?COLOR_HIGHLIGHT:COLOR_WINDOW));
    SetTextColor(di->hDC,GetSysColor(active?COLOR_HIGHLIGHTTEXT:COLOR_WINDOWTEXT));
    int saved=SaveDC(di->hDC);IntersectClipRect(di->hDC,cell.left,cell.top,cell.right,cell.bottom);
    SelectObject(di->hDC,GetStockObject(DEFAULT_GUI_FONT));W num=std::to_wstring(pos+1);TextOutW(di->hDC,cell.left+2,cell.top,num.c_str(),static_cast<int>(num.size()));
    SelectObject(di->hDC,hana);
    if(!draw_candidate(di->hDC,candidates[idx],cell.left+17,cell.top+1))TextOutW(di->hDC,cell.left+17,cell.top,L"?",1);
    SelectObject(di->hDC,GetStockObject(DEFAULT_GUI_FONT));
    if(checked(readingButton)){W rr=candidateReadings[idx];TextOutW(di->hDC,cell.left+2,cell.top+25,rr.c_str(),static_cast<int>(rr.size()));}
    RestoreDC(di->hDC,saved);
   }return TRUE;
  }break;}
 case WM_CREATE:{
  mode=control(h,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,16,12,225,160,1);SendMessageW(mode,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"VNI tích hợp"));SendMessageW(mode,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"Telex tích hợp"));SendMessageW(mode,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"Unicode từ UniKey/EVKey"));SendMessageW(mode,CB_SETCURSEL,0,0);
  hint=control(h,L"STATIC",L"VNI tích hợp: UniKey/EVKey chuyển ABC.",0,250,16,416,24,0);
  input=control(h,L"EDIT",L"",WS_BORDER|ES_AUTOHSCROLL|WS_TABSTOP,16,48,650,30,2);SendMessageW(input,EM_SETLIMITTEXT,64,0);
  list=control(h,L"LISTBOX",L"",WS_BORDER|LBS_NOINTEGRALHEIGHT|LBS_NOTIFY|LBS_OWNERDRAWFIXED|LBS_HASSTRINGS,16,116,650,49,3);
  status=control(h,L"STATIC",L"",0,16,86,650,24,0);
  output=control(h,L"EDIT",L"",WS_BORDER|ES_MULTILINE|ES_AUTOVSCROLL|WS_VSCROLL|WS_TABSTOP,16,175,650,390,4);
  expandButton=control(h,L"BUTTON",L"Mở rộng",BS_PUSHBUTTON,16,610,110,28,9);
  broadButton=control(h,L"BUTTON",L"Gợi ý rộng",BS_AUTOCHECKBOX,138,610,130,28,10);SendMessageW(broadButton,BM_SETCHECK,BST_CHECKED,0);
  readingButton=control(h,L"BUTTON",L"Hiện âm tra cứu",BS_AUTOCHECKBOX,280,610,180,28,11);SendMessageW(readingButton,BM_SETCHECK,BST_CHECKED,0);
  control(h,L"BUTTON",L"Chọn dòng",BS_PUSHBUTTON,16,576,115,30,5);
  control(h,L"BUTTON",L"Kiểm tra dữ liệu",BS_PUSHBUTTON,144,576,145,30,6);
  control(h,L"BUTTON",L"Giấy phép font",BS_PUSHBUTTON,300,576,150,30,7);
  control(h,L"BUTTON",L"Sao chép hết",BS_PUSHBUTTON,465,576,190,30,8);
  // Verified memory font loaded before window creation.
  SendMessageW(list,WM_SETFONT,reinterpret_cast<WPARAM>(hana),TRUE);SendMessageW(output,WM_SETFONT,reinterpret_cast<WPARAM>(hana),TRUE);
  oldList=reinterpret_cast<WNDPROC>(SetWindowLongPtrW(list,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(grid_proc)));
  oldInput=reinterpret_cast<WNDPROC>(SetWindowLongPtrW(input,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(input_proc)));SetFocus(input);refresh();return 0;}
 case WM_COMMAND:{
  auto id=LOWORD(w),event=HIWORD(w);
  if((id==2&&event==EN_CHANGE)||(id==1&&event==CBN_SELCHANGE)||id==10)refresh();
  if(id==1&&event==CBN_SELCHANGE)SetWindowTextW(hint,input_mode()==2?L"UniKey/EVKey: bật VNI hoặc Telex; nhận Unicode.":L"Bộ gõ tích hợp: UniKey/EVKey chuyển ABC.");
  if(id==5)choose(cursor);
  if(id==9)toggle_expanded(!expanded);
  if(id==11)InvalidateRect(list,nullptr,TRUE);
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
  auto h=CreateWindowW(wc.lpszClassName,L"goNom Unicode Portable — Hán Nôm",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,CW_USEDEFAULT,CW_USEDEFAULT,704,710,nullptr,nullptr,inst,nullptr);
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
   if(candidates.size()<24||SendMessageW(list,LB_GETCOUNT,0,0)!=static_cast<LRESULT>((12+gridCols-1)/gridCols))return 1;
   SendMessageW(input,WM_KEYDOWN,VK_RIGHT,0);if(page!=1||SendMessageW(list,LB_GETCOUNT,0,0)!=static_cast<LRESULT>((12+gridCols-1)/gridCols))return 1;
   SendMessageW(input,WM_KEYDOWN,VK_LEFT,0);if(page!=0)return 1;
   toggle_expanded(true);if(SendMessageW(list,LB_GETCOUNT,0,0)<2)return 1;toggle_expanded(false);
   SendMessageW(broadButton,BM_SETCHECK,BST_UNCHECKED,0);
   SendMessageW(mode,CB_SETCURSEL,0,0);SetWindowTextW(input,L"bang");SendMessageW(input,EM_SETSEL,4,4);SendMessageW(input,WM_CHAR,L'8',0);SendMessageW(input,WM_CHAR,L'2',0);
   if(text(input)!=L"bang82"||reading(text(input))!=L"bằng"||candidates.empty())return 1;
   auto exact=candidates;SendMessageW(mode,CB_SETCURSEL,1,0);SetWindowTextW(input,L"bawngf");refresh();if(candidates!=exact)return 1;
   SendMessageW(mode,CB_SETCURSEL,2,0);SetWindowTextW(input,L"bằng");refresh();if(candidates!=exact)return 1;
   SetWindowTextW(input,L"bằng hữu");refresh();if(candidates.empty()||gridCols>6)return 1;
   SendMessageW(broadButton,BM_SETCHECK,BST_CHECKED,0);SetWindowTextW(input,L"bang");refresh();if(candidates.size()<=12)return 1;
   HDC dc=CreateCompatibleDC(nullptr);HBITMAP bitmap=CreateBitmap(512,64,1,32,nullptr);if(!dc||!bitmap)return 1;auto oldBitmap=SelectObject(dc,bitmap);auto old=SelectObject(dc,hana);bool rendered=true;for(const auto& item:variants){W s;for(unsigned c:{item.base,item.selector}){if(c<=0xffff)s+=static_cast<wchar_t>(c);else{c-=0x10000;s+=static_cast<wchar_t>(0xd800+(c>>10));s+=static_cast<wchar_t>(0xdc00+(c&1023));}}rendered=draw_candidate(dc,s,0,0)&&rendered;}SelectObject(dc,old);SelectObject(dc,oldBitmap);DeleteObject(bitmap);DeleteDC(dc);if(!rendered)return 1;
   DestroyWindow(h);return 0;
  }
  ShowWindow(h,show);UpdateWindow(h);MSG msg;while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}return 0;
 }catch(...){if(!test)MessageBoxW(nullptr,L"Không thể xác minh dữ liệu hoặc font nhúng goNom.",L"goNom Portable",MB_OK|MB_ICONERROR);return 1;}
}
