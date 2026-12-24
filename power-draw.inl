// Copyright (C) 2026 SideQuestMentality
// SPDX-License-Identifier: GPL-2.0-or-later
// Same 454 x 388 panel in the dashboard, Window Capture and native OBS.
inline void drawPower(IDWriteFactory* writer, Canvas& g, const Reading& data,
                      float x,float y,float bottom,const Appearance& style,Theme theme) {
    const auto& view=powerViews[data.model];
    const Color ink=style.accent, text=style.text, line=style.lines;
    const bool square=theme==NightVector;
    const float radius=square ? 0.f : 5.f;
    const float width=view.axes>view.levers ? 247.f : 418.f;
    const float pitch=width/view.levers;
    const float top=y+98, end=bottom-38;
    const float knob=std::min(pitch-19,50.f*style.marker/100.f);
    for(unsigned i=0;i<view.levers;++i) {
        const float cx=x+18+pitch*(i+.5f);
        const auto value=data.axes[i];
        const float pos=end-(end-top)*value.value_or(0);
        g.label(writer,view.labels[i],cx-pitch/2,y+57,pitch,14,text,true);
        const float bar=std::min(14.f,pitch*.15f);
        g.plate(cx-bar/2,top-5,bar,end-top+10,radius,line,.27f);
        // Major ticks every 25%, minor ticks every 5%.
        for(int k=0;k<=20;++k) {
            const float yy=top+(end-top)*k/20.f;
            const float len=k%5 ? 4.f : 10.f;
            const float gap=bar/2+4;
            g.line(cx-gap-len,yy,cx-gap,yy,line,k%5 ? 1.f : 1.6f);
            g.line(cx+gap,yy,cx+gap+len,yy,line,k%5 ? 1.f : 1.6f);
        }
        if(value) {
            if(end>pos) g.box(cx-bar/2+2,pos,bar-4,end-pos+2,ink,2);
            g.box(cx-knob/2-2,pos-10,knob+4,20,base,radius);
            g.box(cx-knob/2,pos-8,knob,16,ink,radius);
            g.line(cx-knob*.26f,pos,cx+knob*.26f,pos,base,1.6f);
        }
        const auto label=value ? std::to_wstring(int(*value*100+.5f))+L"%" : L"--";
        g.label(writer,label,cx-pitch/2,end+13,pitch,18,ink,true);
    }
    if(view.axes==view.levers) return;
    const float ax=x+284;
    g.line(ax-12,y+63,ax-12,bottom-5,line,1);
    const auto start=view.levers;
    g.label(writer,L"MINI",ax,y+58,145,14,text,true);
    const float cx=ax+72,cy=y+123;
    g.dot(cx,cy,miniRadius,line,2);
    g.line(cx-29,cy,cx+29,cy,line);
    g.line(cx,cy-29,cx,cy+29,line);
    if(data.axes[start] && data.axes[start+1]) {
        const auto p=miniOffset(*data.axes[start],*data.axes[start+1]);
        g.dot(cx+p.x,cy+p.y,6*style.marker/100.f,ink);
    }
    if(data.model==1) {
        g.label(writer,L"MINI X",ax,y+186,72,13,text,true);
        g.label(writer,L"MINI Y",ax+73,y+186,72,13,text,true);
        for(unsigned i=0;i<2;++i) {
            auto v=data.axes[start+i];
            g.label(writer,v ? std::to_wstring(int(*v*100+.5f))+L"%" : L"--",
                    ax+73*i,y+211,72,17,ink,true);
        }
    } else {
        for(unsigned i=3;i<5;++i) {
            float yp=y+167+(i-3)*41;
            g.label(writer,view.labels[i],ax+3,yp,140,13,text);
            g.box(ax+3,yp+23,139,5,line,2);
            if(data.axes[i]) g.box(ax+3,yp+23,139 * *data.axes[i],5,ink,2);
        }
        constexpr const wchar_t* compass[]{L"N",L"NE",L"E",L"SE",L"S",L"SW",L"W",L"NW"};
        g.label(writer,L"POV",ax+3,y+251,60,14,text);
        g.label(writer,data.hat>=0 && data.hat<8 ? compass[data.hat] : L"--",ax+85,y+251,60,14,ink,true);
    }
}
