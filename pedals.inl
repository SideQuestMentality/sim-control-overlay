// Copyright (C) 2026 SideQuestMentality
// SPDX-License-Identifier: GPL-2.0-or-later
// Coordinates are local to a panel, regardless of combined or split output.
inline void drawPedals(IDWriteFactory* writer, Canvas& g, const Reading& data,
                       float x,float y,float bottom,const Appearance& style,Theme theme) {
    const auto accent=style.accent, rule=style.lines, text=style.text;
    const bool brakes=powerViews[data.model].axes==3;
    const float corner=theme==NightVector ? 0.f : 8.f;
    const float size=style.marker*.01f;
    const float mid=x+227;
    const float rail=brakes ? bottom-21 : (y+70+bottom)*.5f+16;
    const auto steering=data.axes[0];
    const float turn=steering ? *steering*2-1 : 0;
    const int pct=int(std::round(turn*100));
    if(brakes) {
        const float top=y+92, height=rail-top-68;
        for(int i=0;i<2;++i) {
            const float center=mid+(i?100:-100);
            const auto brake=data.axes[i+1];
            const float fill=height*brake.value_or(0);
            g.label(writer,i?L"RIGHT BRAKE":L"LEFT BRAKE",center-85,y+58,170,15,text,true);
            // The pair of tread surfaces fill from the heel toward the toe.
            const float left=center-61;
            g.plate(left,top,122,height,corner,rule,.16f);
            g.target->DrawRoundedRectangle(RoundedRect(RectF(left,top,left+122,top+height),corner,corner),
                                           g.ink(rule),1.5f*g.strokeScale);
            const float step=(height-12)/10;
            for(int j=0;j<10;++j) {
                const float edge=top+height-6-j*step;
                const float lit=std::clamp(fill/height*10-j,0.f,1.f);
                g.plate(left+8,edge-step+1,106,step-2,1,rule,.32f);
                if(lit>0) g.box(left+8,edge-1-(step-2)*lit,106,(step-2)*lit,accent,1);
            }
            if(brake) {
                const float pos=top+height-6-(height-12)*(*brake);
                g.dot(center+(i?72:-72),pos,4*size,accent);
            }
            const auto label=brake ? std::to_wstring(int(*brake*100+.5f))+L"%" : L"--";
            g.label(writer,label,center-75,top+height+4,150,20,accent,true);
        }
    }
    const float extent=174;
    const float pos=mid+extent*turn;
    const auto amount=!steering ? std::wstring(L"--") : !pct ? L"0%" :
        (pct<0 ? L"L  " : L"R  ")+std::to_wstring(std::abs(pct))+L"%";
    g.label(writer,L"RUDDER    /    "+amount,mid-140,rail-36,280,16,text,true);
    g.label(writer,L"L",x+12,rail-12,26,16,text,true);
    g.label(writer,L"R",x+416,rail-12,26,16,text,true);
    g.line(mid-extent,rail,mid+extent,rail,rule,2);
    for(int i=-10;i<=10;++i) {
        const float cx=mid+i*extent/10;
        const float h=i%5==0?8.f:4.f;
        g.line(cx,rail-h,cx,rail+h,rule,i==0?2.f:1.f);
    }
    if(steering) {
        g.line(mid,rail,pos,rail,accent,4);
        g.dot(pos,rail,8*size,base);
        g.dot(pos,rail,6*size,accent);
    }
}
