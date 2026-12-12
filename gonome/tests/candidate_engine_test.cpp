#include "../win32/candidate_engine.h"
#include <fstream>
#include <iostream>
#include <locale>
#include <codecvt>
#include <set>
#include <cassert>
static W wide(const std::string& s){return std::wstring_convert<std::codecvt_utf8<wchar_t>>{}.from_bytes(s);}
template<class Fn>void rows(const char* path,Fn fn){
 std::ifstream f(path);if(!f)throw std::runtime_error("Missing input");std::string l;
 while(std::getline(f,l)){if(l.empty()||l[0]=='#')continue;if(l.back()=='\r')l.pop_back();auto a=l.find('\t'),b=a==std::string::npos?a:l.find('\t',a+1);if(b==std::string::npos)continue;fn(wide(l.substr(0,a)),wide(l.substr(a+1,b-a-1)),wide(l.substr(b+1)));}
}
static void verify_pages(size_t total,size_t cap){
 auto p=page_span(total,cap,0);size_t visited=0;
 for(size_t i=0;i<p.pages;++i){auto q=page_span(total,cap,i);assert(q.begin==visited&&q.index==i&&q.end>q.begin&&q.end<=total);visited=q.end;}
 assert(visited==total);auto last=page_span(total,cap,static_cast<size_t>(-1));assert(last.end==total);
}
int main(int argc,char**argv){
 if(argc!=4)return 2;
 Dictionary d;InputIndex idx;size_t n=0;
 rows(argv[1],[&](W v,W k,W){++n;d[normalized(k)].push_back(v);});
 rows(argv[2],[&](W a,W k,W r){idx.add_alias(a,k,r);});
 rows(argv[3],[&](W a,W r,W){idx.add_syllable(a,r);});
 idx.build_broad(d);
 size_t exactCases=0,broadCases=0,maximum=0;W maxKey;
 for(const auto& [key,values]:d){
  if(key.find(L' ')!=W::npos)continue;
  W r=idx.canonicalReading.count(key)?idx.canonicalReading.at(key):key;
  auto result=collect_single(d,idx,key,key,r,false);std::set<W> got;for(const auto& c:result)got.insert(c.value);
  for(const auto& v:values)assert(got.count(v));
  assert(got.size()==result.size());++exactCases;
  for(size_t cap:{1,9,12,24,60})verify_pages(result.size(),cap);
 }
 for(const auto& [reading,keys]:idx.broad){
  auto result=collect_single(d,idx,reading,idx.key(reading,2),reading,true);
  std::set<W> got;for(const auto& c:result)got.insert(c.value);
  for(const auto& k:keys)for(const auto& v:d.at(k))assert(got.count(v));
  assert(got.size()==result.size());++broadCases;
  if(result.size()>maximum){maximum=result.size();maxKey=reading;}
  for(size_t cap:{1,9,12,24,60})verify_pages(result.size(),cap);
 }
 for(const auto& [reading,keys]:idx.exactReadings){
  auto result=collect_single(d,idx,reading,idx.key(reading,2),reading,false);std::set<W> got;for(const auto& c:result)got.insert(c.value);
  for(const auto& k:keys)for(const auto& v:d.at(k))assert(got.count(v));
 }
 // Artificial stress corpus: no global cap and no loss at 60+ pages.
 Dictionary stress;InputIndex ix;ix.add_alias(L"test",L"test",L"test");
 for(int i=0;i<10001;++i)stress[L"test"].push_back(L"字"+std::to_wstring(i));
 ix.build_broad(stress);auto large=collect_single(stress,ix,L"test",L"test",L"test",true);
 assert(large.size()==10001);for(size_t cap:{1,9,12,24,60})verify_pages(large.size(),cap);
 std::cout<<"PASS rows="<<n<<" exact_keys="<<exactCases<<" broad_readings="<<broadCases<<" exact_readings="<<idx.exactReadings.size()<<" maximum_broad="<<maximum<<" max_key="<<std::string(maxKey.begin(),maxKey.end())<<" synthetic=10001\n";
}
