#include "../win32/input_index.h"
#include <iostream>
int main(){
 InputIndex x;
 x.add_alias(L"bang82",L"bawngf",L"bằng");x.add_alias(L"bang8",L"bawng",L"băng");x.add_alias(L"bang2",L"bangf",L"bàng");x.add_alias(L"bang",L"bang",L"bang");x.add_alias(L"huu74",L"huwux",L"hữu");
 x.add_syllable(L"bang",L"bàng");x.add_syllable(L"bangz",L"bang");
 if(x.key(L"bang82",0)!=L"bawngf"||x.key(L"bawngf",1)!=L"bawngf"||x.key(L"BẰNG",2)!=L"bawngf"||x.key(L"bằng",0)!=L"bawngf")return 1;
 if(x.reading(L"bang82",0)!=L"bằng"||x.reading(L"BẰNG",2)!=L"BẰNG"||!x.accepts_digit(L"bang",L'8')||!x.accepts_digit(L"bang8",L'2')||!x.accepts_digit(L"nam bang8",L'2'))return 1;
 std::unordered_map<W,std::vector<W>> dict{{L"bang",{L"邦"}},{L"bawngf",{L"朋"}},{L"bangf",{L"彭"}}};x.build_broad(dict);
 if(x.broad[L"bang"].size()!=3||vi_fold(L"BẰNG")!=L"bang"||vi_fold(L"HỮU")!=L"huu")return 1;
 std::cout<<"PASS VNI/Telex/Unicode and broad candidate index\n";
}
