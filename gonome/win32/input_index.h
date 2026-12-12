#pragma once
#include "normalize.h"
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <algorithm>
#include <sstream>

static W vi_lower(W s){
 const W upper=L"ÀÁẢÃẠĂẰẮẲẴẶÂẦẤẨẪẬĐÈÉẺẼẸÊỀẾỂỄỆÌÍỈĨỊÒÓỎÕỌÔỒỐỔỖỘƠỜỚỞỠỢÙÚỦŨỤƯỪỨỬỮỰỲÝỶỸỴ";
 const W lowerCase=L"àáảãạăằắẳẵặâầấẩẫậđèéẻẽẹêềếểễệìíỉĩịòóỏõọôồốổỗộơờớởỡợùúủũụưừứửữựỳýỷỹỵ";
 s=lower(s);for(auto& c:s){auto i=upper.find(c);if(i!=W::npos)c=lowerCase[i];}return s;
}
static W vi_fold(W s){
 s=vi_lower(s);
 const W groups[]={L"aàáảãạăằắẳẵặâầấẩẫậ",L"eèéẻẽẹêềếểễệ",L"iìíỉĩị",L"oòóỏõọôồốổỗộơờớởỡợ",L"uùúủũụưừứửữự",L"yỳýỷỹỵ",L"dđ"};
 for(auto& c:s)for(const auto& group:groups)if(group.find(c)!=W::npos){c=group[0];break;}return s;
}
static std::vector<W> words(const W& s){std::wistringstream in(s);std::vector<W> out;W t;while(in>>t)out.push_back(t);return out;}
static W join_words(const std::vector<W>& v){W out;for(const auto& t:v){if(!out.empty())out+=L' ';out+=t;}return out;}
static bool ascii_letters(const W& s){return !s.empty()&&std::all_of(s.begin(),s.end(),[](wchar_t c){return c>=L'a'&&c<=L'z';});}
struct InputIndex{
 std::unordered_map<W,W> vni,rawReading,canonicalReading,unicode;
 std::unordered_set<W> prefixes;
 std::unordered_map<W,std::vector<W>> broad;
 void add_alias(W raw,W key,W reading){
  raw=vi_lower(raw);key=normalized(key);reading=vi_lower(reading);
  vni[raw]=key;rawReading[raw]=reading;canonicalReading[key]=reading;
  unicode[reading]=key;
  for(size_t i=1;i<=raw.size();++i)prefixes.insert(raw.substr(0,i));
 }
 void add_syllable(W raw,W reading){
  raw=vi_lower(raw);reading=vi_lower(reading);W key=normalized(raw);
  if(!rawReading.count(raw))rawReading[raw]=reading;
  if(!canonicalReading.count(key)||(!raw.empty()&&raw.back()==L'z'))canonicalReading[key]=reading;
  if(!unicode.count(reading))unicode[reading]=key;
 }
 W key(W raw,int mode)const{
  raw=vi_lower(raw);auto u=unicode.find(raw);
  bool nonAscii=std::any_of(raw.begin(),raw.end(),[](wchar_t c){return c>127;});
  if((mode==2||nonAscii)&&u!=unicode.end())return u->second;
  if(mode==0){auto i=vni.find(raw);if(i!=vni.end())return i->second;}
  if(mode==2&&nonAscii)return {};
  return normalized(raw);
 }
 W reading(W raw,int mode)const{
  W lowerRaw=vi_lower(raw);auto u=unicode.find(lowerRaw);
  bool nonAscii=std::any_of(lowerRaw.begin(),lowerRaw.end(),[](wchar_t c){return c>127;});
  if((mode==2||nonAscii)&&u!=unicode.end())return raw;
  if(mode==0){auto a=rawReading.find(lowerRaw);if(vni.count(lowerRaw)&&a!=rawReading.end())return a->second;}
  auto i=canonicalReading.find(key(raw,mode));return i==canonicalReading.end()?raw:i->second;
 }
 bool accepts_digit(const W& raw,wchar_t digit)const{
  auto tokens=words(vi_lower(raw));W last=(raw.empty()||raw.back()==L' '||tokens.empty())?W():tokens.back();
  return !last.empty()&&prefixes.count(last+digit)!=0;
 }
 void build_broad(const std::unordered_map<W,std::vector<W>>& dict){
  for(const auto& x:dict){auto i=canonicalReading.find(x.first);if(i!=canonicalReading.end()&&ascii_letters(vi_fold(i->second)))broad[vi_fold(i->second)].push_back(x.first);}
  for(auto& x:broad){std::sort(x.second.begin(),x.second.end());x.second.erase(std::unique(x.second.begin(),x.second.end()),x.second.end());}
 }
};
