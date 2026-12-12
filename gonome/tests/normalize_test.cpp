// SPDX-License-Identifier: MIT
#include "../win32/normalize.h"
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <string>
static W ascii(const std::string& s){return W(s.begin(),s.end());}
int main(int argc,char**argv){
 if(argc!=3)return 2;
 std::ifstream f(argv[1]),a(argv[2]);if(!f||!a)return 2;
 std::map<W,std::set<std::string>> dict;
 std::string l;size_t rows=0,z=0,aliases=0,hit=0;
 while(std::getline(f,l)){
  auto p=l.find('\t'),q=p==std::string::npos?p:l.find('\t',p+1);
  if(l.empty()||l[0]=='#'||q==std::string::npos)continue;
  W k=ascii(l.substr(p+1,q-p-1));auto n=normalized(k);++rows;if(k!=n)++z;dict[n].insert(l.substr(0,p));
  if(normalized(n)!=n)return 1;
 }
 auto has=[&](W k,std::string v){auto i=dict.find(normalized(k));return i!=dict.end()&&i->second.count(v);};
 if(rows!=33142||!has(L"noom","喃")||!has(L"nam","南")||!has(L"tooi","碎")||!has(L"hans","漢")||!has(L"noomz","喃")||!has(L"NAMZ","南")||dict[L"phi"].size()<24)return 1;
 if(normalized(L"uwowngz")!=L"uowng"||normalized(L"namz noomz")!=L"nam noom"||normalized(L"hans")!=L"hans")return 1;
 while(std::getline(a,l)){if(l.empty()||l[0]=='#')continue;auto p=l.find('\t'),q=l.find('\t',p+1);if(q==std::string::npos)return 1;++aliases;if(dict.count(normalized(ascii(l.substr(p+1,q-p-1)))))++hit;}
 std::cout<<"PASS normalized dictionary rows="<<rows<<" changed_keys="<<z<<" VNI aliases="<<aliases<<" matched="<<hit<<"\n";
}
