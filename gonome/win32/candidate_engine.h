#pragma once
#include "input_index.h"
#include <limits>
#include <map>
struct Candidate { W value, reading; };
using Dictionary=std::unordered_map<W,std::vector<W>>;
// Exact key first, then all other verified keys for the same reading.
// Broad mode is opt-in, only for a bare ASCII syllable. It never truncates.
inline std::vector<Candidate> collect_single(const Dictionary& dict,const InputIndex& idx,const W& raw,const W& key,const W& reading,bool wide){
 std::vector<Candidate> out;std::unordered_map<W,size_t> seen;
 auto append=[&](const W& k,const W& r){
  auto it=dict.find(k);if(it==dict.end())return;
  for(const auto& v:it->second){auto found=seen.emplace(v,out.size());if(found.second)out.push_back({v,r});}
 };
 append(key,reading);
 auto exact=idx.exactReadings.find(vi_lower(reading));
 if(exact!=idx.exactReadings.end())for(const auto& k:exact->second)append(k,reading);
 W plain=vi_lower(raw);
 if(wide&&ascii_letters(plain)&&vi_fold(reading)==plain){
  auto it=idx.broad.find(plain);if(it!=idx.broad.end())for(const auto& k:it->second){
   W label;auto rr=idx.verifiedReadings.find(k);
   if(rr!=idx.verifiedReadings.end()){
    std::vector<W> labels;for(const auto& r:rr->second)if(vi_fold(r)==plain)labels.push_back(r);
    std::sort(labels.begin(),labels.end());
    for(const auto& r:labels){if(!label.empty())label+=L" / ";label+=r;}
   }
   append(k,label.empty()?plain:label);
  }
 }
 return out;
}
struct PageSpan {
 size_t total=0,capacity=1,index=0,begin=0,end=0,pages=0;
};
inline PageSpan page_span(size_t total,size_t capacity,size_t requested){
 capacity=std::max<size_t>(1,capacity);
 size_t pages=total?1+(total-1)/capacity:0,index=pages?std::min(requested,pages-1):0;
 size_t begin=index*capacity,end=begin+std::min(capacity,total-begin);
 return {total,capacity,index,begin,end,pages};
}
