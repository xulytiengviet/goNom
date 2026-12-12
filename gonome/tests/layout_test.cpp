#include "../win32/layout.h"
#include <cassert>
#include <iostream>
int main(){
 for(int w:{600,720,820,1080})for(int h:{420,520,620,800})for(int cols:{3,4,6,12})for(bool expanded:{false,true}){
  auto x=plan_layout(w,h,cols,expanded);
  assert(x.cols>=1&&x.cols<=cols&&x.rows>=1&&x.rows<=5);
  assert(x.gridY+x.gridH<x.editorY&&x.editorY+x.editorH<x.footerY&&x.footerY+72<=h);
 }
 std::cout<<"PASS responsive layout geometry 128 cases\n";
}
