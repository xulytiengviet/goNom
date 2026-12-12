#pragma once
#include <algorithm>
// Logical pixels; scale once at window boundary. Keep editor usable and footer visible.
struct Layout {int pad, width, gridY, gridH, editorY, editorH, footerY, rows, cols, rowH;};
inline Layout plan_layout(int w,int h,int desiredCols,bool expanded){
 int pad=12,width=std::max(1,w-2*pad),gridY=112,footerY=h-76,rowH=50;
 int cols=std::max(1,std::min(desiredCols,width/58));
 int wanted=expanded?5:(12+cols-1)/cols;
 int maxRows=std::max(1,(footerY-gridY-100)/rowH);
 int rows=std::min(wanted,maxRows),gridH=rows*rowH+2,editorY=gridY+gridH+8;
 return {pad,width,gridY,gridH,editorY,std::max(1,footerY-editorY-8),footerY,rows,cols,rowH};
}
