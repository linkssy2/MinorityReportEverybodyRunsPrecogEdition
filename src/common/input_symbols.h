#pragma once
#include <imgui.h>
#include <algorithm>
#include <cstring>
#include "core/input.h"
namespace menu_skin {
inline const char* FaceLabel(input::Family family,unsigned button) {
    static const char* xbox[]={"A","B","X","Y"};
    static const char* playstation[]={"Cross","Circle","Square","Triangle"};
    static const char* nintendo[]={"B","A","Y","X"};
    return button<4?(family==input::Family::PlayStation?playstation:family==input::Family::Switch?nintendo:xbox)[button]:"?";
}
// Native-style circular button faces and blue/silver rims, drawn at output resolution.
inline void ControllerSymbol(ImDrawList* draw,ImFont* font,input::Family family,unsigned button,ImVec2 min,ImVec2 max,unsigned alpha=255) {
    if(!font || button>3)return;
    const float r=std::min(max.x-min.x,max.y-min.y)*.43f;
    if(r<=0)return;
    const ImVec2 c{(min.x+max.x)*.5f,(min.y+max.y)*.5f};
    const float line=std::max(1.f,r*.09f),d=r*.48f;
    draw->AddCircleFilled({c.x+line,c.y+line},r,IM_COL32(0,0,0,alpha));
    draw->AddCircleFilled(c,r,IM_COL32(25,43,61,alpha));
    draw->AddCircle(c,r,IM_COL32(173,210,239,alpha),32,line);
    draw->AddCircle(c,r-line*2,IM_COL32(74,105,132,alpha),32,line*.7f);
    ImU32 ink=IM_COL32(238,247,255,alpha);
    if(family==input::Family::PlayStation) {
        if(button==0){ink=IM_COL32(130,190,255,alpha);draw->AddLine({c.x-d,c.y-d},{c.x+d,c.y+d},ink,line*1.5f);draw->AddLine({c.x+d,c.y-d},{c.x-d,c.y+d},ink,line*1.5f);}
        if(button==1)draw->AddCircle(c,d,IM_COL32(255,130,140,alpha),24,line*1.5f);
        if(button==2)draw->AddRect({c.x-d,c.y-d},{c.x+d,c.y+d},IM_COL32(240,156,221,alpha),0,0,line*1.5f);
        if(button==3)draw->AddTriangle({c.x,c.y-d*1.2f},{c.x-d*1.1f,c.y+d},{c.x+d*1.1f,c.y+d},IM_COL32(130,230,185,alpha),line*1.5f);
    } else {
        const char* label=FaceLabel(family,button);const float size=r*1.4f;
        if(family==input::Family::Xbox){const ImU32 colors[]={IM_COL32(120,236,110,alpha),IM_COL32(255,100,100,alpha),IM_COL32(115,180,255,alpha),IM_COL32(250,235,90,alpha)};ink=colors[button];}
        const auto extent=font->CalcTextSizeA(size,10000,0,label);
        draw->AddText(font,size,{c.x-extent.x*.5f,c.y-extent.y*.5f},ink,label);
    }
}
// Resolution-independent input badges use the same blue-white palette as the native shell.
inline void InputSymbol(ImDrawList* draw,ImFont* font,const char* label,ImVec2 min,ImVec2 max,unsigned alpha=255) {
    const float h=max.y-min.y,w=max.x-min.x;
    if(!font||h<=0||w<=0)return;
    const bool mouse=!std::strcmp(label,"LMB")||!std::strcmp(label,"RMB")||!std::strcmp(label,"MMB")||!std::strcmp(label,"M4")||!std::strcmp(label,"M5")||!std::strncmp(label,"Wheel",5);
    const float bw=std::min(w*.94f,h*(mouse?.60f:1.65f)),bh=h*.80f;
    const ImVec2 a{(min.x+max.x-bw)*.5f,min.y+h*.1f},b{a.x+bw,a.y+bh};
    const auto border=IM_COL32(163,205,239,alpha),ink=IM_COL32(235,247,255,alpha),fill=IM_COL32(12,31,48,alpha*220/255);
    const float line=std::max(1.f,h*.035f),radius=mouse?bw*.40f:bh*.12f;
    draw->AddRectFilled(a,b,fill,radius);draw->AddRect(a,b,border,radius,0,line);
    if(mouse) {
        const float mid=(a.x+b.x)*.5f,split=a.y+bh*.43f;
        if(!std::strcmp(label,"LMB"))draw->AddRectFilled({a.x+line,a.y+line},{mid-line,split},border,radius*.35f);
        if(!std::strcmp(label,"RMB"))draw->AddRectFilled({mid+line,a.y+line},{b.x-line,split},border,radius*.35f);
        draw->AddLine({a.x,split},{b.x,split},border,line);
        draw->AddLine({mid,a.y+line},{mid,split},border,line);
        draw->AddRectFilled({mid-line,a.y+bh*.16f},{mid+line,a.y+bh*.34f},ink,line);
        if(!std::strcmp(label,"MMB"))draw->AddCircleFilled({mid,a.y+bh*.25f},line*2,ink);
        if(!std::strncmp(label,"Wheel",5)) {
            const bool up=std::strstr(label,"up");const float cy=a.y+bh*.66f,d=bh*.13f;
            draw->AddTriangleFilled({mid,cy+(up?-d:d)},{mid-d,cy+(up?d:-d)},{mid+d,cy+(up?d:-d)},ink);
        }
        if(label[0]=='M'&&(label[1]=='4'||label[1]=='5'))draw->AddText(font,bh*.42f,{a.x+bw*.35f,a.y+bh*.48f},ink,label+1);
        return;
    }
    const float cx=(a.x+b.x)*.5f,cy=(a.y+b.y)*.5f,d=bh*.23f;
    int direction=!std::strcmp(label,"Left")?1:!std::strcmp(label,"Right")?2:!std::strcmp(label,"Up")?3:!std::strcmp(label,"Down")?4:0;
    if(direction){
        ImVec2 tip{cx,cy},p{cx,cy},q{cx,cy};
        if(direction<=2){const float sign=direction==1?-1.f:1.f;tip.x+=sign*d;p.x-=sign*d;q.x-=sign*d;p.y-=d;q.y+=d;}
        else {const float sign=direction==3?-1.f:1.f;tip.y+=sign*d;p.y-=sign*d;q.y-=sign*d;p.x-=d;q.x+=d;}
        draw->AddTriangleFilled(tip,p,q,ink);
    } else if(!std::strcmp(label,"Enter")) {
        draw->AddLine({cx+d,cy-d},{cx+d,cy},ink,line);draw->AddLine({cx+d,cy},{cx-d,cy},ink,line);
        draw->AddLine({cx-d,cy},{cx-d*.4f,cy-d*.6f},ink,line);draw->AddLine({cx-d,cy},{cx-d*.4f,cy+d*.6f},ink,line);
    } else if(!std::strcmp(label,"Space")) {
        draw->AddLine({a.x+bw*.2f,cy},{a.x+bw*.2f,cy+d*.5f},ink,line);
        draw->AddLine({a.x+bw*.2f,cy+d*.5f},{b.x-bw*.2f,cy+d*.5f},ink,line);
        draw->AddLine({b.x-bw*.2f,cy+d*.5f},{b.x-bw*.2f,cy},ink,line);
    } else {
        const auto size=font->CalcTextSizeA(21,10000,0,label);
        const float px=std::min(bh*.65f,21*bw*.84f/std::max(1.f,size.x));
        const auto extent=font->CalcTextSizeA(px,10000,0,label);
        draw->AddText(font,px,{cx-extent.x*.5f,cy-extent.y*.5f},ink,label);
    }
}
}
