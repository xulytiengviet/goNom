// SPDX-License-Identifier: GPL-2.0-or-later
// Unicode-only command-line adapter to Pham Kim Long's UniKey engine.
#include "ukengine.h"
#include <iostream>
#include <string>
#include <stdexcept>
#include <cctype>

static std::string compose(const std::string &keys, UkInputMethod method) {
    if (keys.size() > 64) throw std::runtime_error("input too long");
    UkSharedMem ctrl{};
    ctrl.input.init(); ctrl.macStore.init(); ctrl.vietKey = true;
    ctrl.input.setIM(method); ctrl.charsetId = CONV_CHARSET_XUTF8;
    ctrl.options.freeMarking = 1;
    ctrl.options.spellCheckEnabled = 1;
    UkEngine engine;
    engine.setCtrlInfo(&ctrl);
    bool upper = false;
    engine.setCheckKbCaseFunc([&](int *shift,int *caps){*shift=upper; *caps=0;});
    engine.reset();
    std::string result;
    for (unsigned char key : keys) {
        if (key < 32 || key > 126) throw std::runtime_error("ASCII keys only");
        upper = std::isupper(key);
        unsigned char buf[1024]; int n=sizeof(buf), backs=0;
        UkOutputType type=UkCharOutput;
        if (!engine.process(key,backs,buf,n,type)) {result.push_back(char(key)); continue;}
        if (n<0 || n>int(sizeof(buf)) || backs<0 || type!=UkCharOutput)
            throw std::runtime_error("unexpected engine output");
        while (backs--) {
            if (result.empty()) throw std::runtime_error("invalid retraction");
            size_t i=result.size()-1;
            while(i>0 && (static_cast<unsigned char>(result[i])&0xc0)==0x80) --i;
            result.resize(i);
        }
        result.append(reinterpret_cast<char*>(buf),n);
    }
    return result;
}
int main(int argc,char **argv) {
    if(argc!=2 || (std::string(argv[1])!="vni" && std::string(argv[1])!="telex")) return 2;
    SetupUnikeyEngine();
    std::string line;
    while(std::getline(std::cin,line)) {
        if(!line.empty() && line.back()=='\r') line.pop_back();
        try {std::cout << compose(line,std::string(argv[1])=="vni"?UkVni:UkTelex) << '\n';}
        catch(const std::exception &) {std::cout << "!ERROR" << '\n';}
    }
}
