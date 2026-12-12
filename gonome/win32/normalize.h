#pragma once
#include <string>
using W=std::wstring;
static W lower(W s){for(auto& c:s)if(c>=L'A'&&c<=L'Z')c+=32;return s;}
static W normalized(W s){
 s=lower(s);
 while(!s.empty()&&s.back()==L' ')s.pop_back();
 for(size_t p=0;(p=s.find(L"uwow",p))!=W::npos;)s.replace(p,4,L"uow");
 W out,part;auto add=[&](){if(!part.empty()&&part.back()==L'z')part.pop_back();out+=part;part.clear();};
 for(auto c:s){if(c==L' '||c==L'\''){add();out+=L' ';}else part+=c;}add();return out;
}
