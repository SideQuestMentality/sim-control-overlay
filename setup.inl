// Copyright (C) 2026 SideQuestMentality
// SPDX-License-Identifier: GPL-2.0-or-later
// Dashboard-only assignment editor. OBS and standalone outputs continue to
// render assignments until the draft is saved.
bool App::canSaveSetup() {
    if (transfer || assigning!=2 || detectingPanel>=0 || !pendingValid()) return false;
    for (int hand=0; hand<2; ++hand) {
        if (pending[hand].empty() || pending[hand]==assignments[hand]) continue;
        const auto* d=lookup(pending[hand]);
        if (!d || !d->ready) return false;
    }
    return true;
}

void App::requestTransfer(int hand,unsigned source) {
    const auto* from=identify(source);
    const auto* to=lookup(pending[hand]);
    if (!from || _wcsicmp(from->path.c_str(),pending[1-hand].c_str()) ||
        (!pending[hand].empty() && (!to || !to->ready))) {
        notice=L"Controller unavailable. Check the connection or clear the destination.";
        return;
    }
    transfer=Transfer{hand,source,to?to->number:0};
    notice.clear();
}

void App::finishTransfer(bool accept) {
    if (!transfer) return;
    const auto t=*transfer;
    transfer.reset();
    if (accept) {
        const auto* from=identify(t.source);
        const auto* to=identify(t.destination);
        if (from && !_wcsicmp(from->path.c_str(),pending[1-t.hand].c_str()) &&
            (t.destination ? to && !_wcsicmp(to->path.c_str(),pending[t.hand].c_str()) : pending[t.hand].empty()))
            std::swap(pending[0],pending[1]);
        else notice=L"Controller changed. Check the connection and try again.";
    }
    dirty=true;
}

void App::setupInput() {
    if (assigning!=2) return;
    if (!editingPanels) {
        // The sequential wizard has captured both devices. Review this draft.
        editingPanels=true;
        beforeQuick.reset();
        hoverPanel=-1;
    }
    if (detected) {
        if (detected->conflict) requestTransfer(detected->hand,detected->number);
        else notice.clear();
        detected.reset();
    }
}

void App::selectDevice(int hand,unsigned number) {
    if (transfer || !editingPanels || detectingPanel>=0 || hand<0 || hand>1) return;
    const auto* device=identify(number);
    if (number && !device) notice=L"Controller unavailable. Check its connection and try again.";
    else if (!stagePanel(hand,device ? device->path : L""))
        requestTransfer(hand,number);
    else notice.clear();
    dirty=true;
}

void App::chooseDevice(int hand) {
    // Keep a snapshot while the native menu runs its own message loop.
    // Resolve the chosen session number again in case of a hotplug.
    const auto choices=setupDevices;
    HMENU menu=CreatePopupMenu();
    if (!menu) return;
    auto* current=lookup(pending[hand]);
    AppendMenuW(menu,MF_STRING|(pending[hand].empty()?MF_CHECKED:0),1,L"Unassigned");
    for (size_t i=0;i<choices.size();++i) {
        const auto& choice=choices[i];
        std::wstring escaped;
        for (auto c:choice.label) {
            if (c==L'&') escaped+=L'&';
            escaped+=c;
        }
        AppendMenuW(menu,MF_STRING|(current && current->number==choice.number?MF_CHECKED:0),
                    i+2,escaped.c_str());
    }
    POINT pt{LONG(dashboard.dx+(16+hand*474)*dashboard.scale),LONG(dashboard.dy+546*dashboard.scale)};
    ClientToScreen(mainWindow,&pt);
    const UINT id=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY,pt.x,pt.y,0,mainWindow,nullptr);
    DestroyMenu(menu);
    if (id && id<=choices.size()+1) selectDevice(hand,id==1 ? 0 : choices[id-2].number);
}

void App::setupClick(float x,float y) {
    hoverPanel=-1;
    if (transfer) {
        if (y>=24 && y<=68) {
            if (x>=642 && x<=750) finishTransfer(false);
            if (x>=762 && x<=944) finishTransfer(true);
        }
        return;
    }
    if (offerDemo() && x>=620 && x<=778 && y>=22 && y<=64) { command(Preview); return; }
    const int hand=x>=490;
    const float u=x-16-hand*474;
    const bool row=y>=502 && y<=546 && u>=0 && u<=454;
    if (detectingPanel>=0) {
        if (row && hand==detectingPanel) command(Cancel);
        return;
    }
    if (x>=790 && x<=944 && y>=22 && y<=64) { command(Retry); return; }
    if (y>=584 && y<=630) {
        if (x>=16 && x<=138) command(Cancel);
        else if (x>=410 && x<=550) command(Swap);
        else if (x>=740 && x<=944) command(Save);
        return;
    }
    const bool plus=(u-227)*(u-227)+(y-249)*(y-249)<=52*52;
    const auto* device=lookup(pending[hand]);
    if ((row && u>=270 && u<=364) || (plus && (!device || !device->ready))) {
        notice.clear();
        beginDetection(hand);
        dirty=true;
    } else if (row && u<262) chooseDevice(hand);
    else if (row && u>=372 && !pending[hand].empty()) selectDevice(hand,0);
}

void App::setupHover(int hand) {
    if (hoverPanel==hand) return;
    hoverPanel=hand;
    if (hand>=0) {
        TRACKMOUSEEVENT track{sizeof(track),TME_LEAVE,mainWindow,0};
        TrackMouseEvent(&track);
    }
    InvalidateRect(mainWindow,nullptr,FALSE);
}

void App::drawSetupName(Canvas& g,int hand,const wchar_t* label,bool disabled) {
    auto& cache=setupLabels[hand];
    const float x=29.f+hand*474;
    if (cache.name!=label) {
        cache={};
        cache.name=label;
        ComPtr<IDWriteTextFormat> font;
        ComPtr<IDWriteInlineObject> ellipsis;
        DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER,0,0};
        DWRITE_TEXT_METRICS metrics{};
        if (SUCCEEDED(writer->CreateTextFormat(L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT_SEMI_BOLD,
            DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,16,L"en-us",&font)) &&
            SUCCEEDED(font->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP)) &&
            SUCCEEDED(writer->CreateTextLayout(label,UINT32(cache.name.size()),font.Get(),216,26,&cache.layout)) &&
            SUCCEEDED(cache.layout->GetMetrics(&metrics)) && metrics.width>216 &&
            SUCCEEDED(writer->CreateEllipsisTrimmingSign(font.Get(),&ellipsis))) {
            cache.truncated=true;
            cache.layout->SetTrimming(&trim,ellipsis.Get());
        }
    }
    if (cache.layout)
        g.target->DrawTextLayout(Point2F(x,513),cache.layout.Get(),g.ink(disabled?muted:paper),D2D1_DRAW_TEXT_OPTIONS_CLIP);
    else g.label(writer.Get(),cache.name,x,513,216,16,disabled?muted:paper);
}

void App::drawSetup(Canvas& g,ULONGLONG now) {
    auto* w=writer.Get();
    const bool listen=detectingPanel>=0 || transfer.has_value();
    const bool valid=canSaveSetup();
    constexpr Color green=0x6fe2af, disabled=0x73859c, dim=0x1c2c40;
    auto text=[&](const wchar_t* s,float x,float y,float width,int size,Color c,bool mid=false){
        g.label(w,s,x,y,width,size,c,mid);
    };
    auto button=[&](const wchar_t* s,float x,float y,float width,float h,Color bg,Color fg,int size=16) {
        g.box(x,y,width,h,bg,8);
        text(s,x,y+h/2-size*.69f,width,size,fg,true);
    };
    if (transfer) {
        const bool swap=transfer->destination!=0;
        text(swap?L"Swap controllers?":L"Move controller?",22,10,600,28,cyan);
        text(swap?L"Exchange the left and right controller assignments?":
             transfer->hand?L"Move the left controller to the empty right panel?":
                            L"Move the right controller to the empty left panel?",23,54,610,17,paper);
        button(L"Cancel",642,24,108,44,grid,paper);
        button(swap?L"Swap sides":transfer->hand?L"Move to right":L"Move to left",762,24,182,44,cyan,base);
    } else {
    text(L"Controller setup",22,13,550,31,cyan);
    const auto* hint=!listen && !valid ? L"Reconnect the selected controller or clear its assignment." :
        notice.empty() ? L"Assign one or two controllers. Changes appear in OBS when you save." : notice.c_str();
    text(hint,23,62,900,17,muted);
    button(L"Quick Setup",790,22,154,42,listen?dim:grid,listen?disabled:paper);
    if (offerDemo()) button(L"Try Demo   F3",620,22,158,42,grid,paper);
    }
    for(int hand=0;hand<2;hand++) {
        const bool searching=detectingPanel==hand;
        const auto* device=lookup(pending[hand]);
        const bool live=!searching && device && device->ready;
        const bool assigned=!pending[hand].empty();
        const bool offline=assigned && !live && !searching;
        const float x=16.f+474*hand, y=102, cx=x+227;
        const Color accent=hand?gold:cyan;
        const auto reading=live ? readPower(device,livePower[hand],false,hand,now) : Reading{};
        drawStick(w,g,reading,hand,y,false,false,All,false,false,L"",defaults(hand),Classic,true);
        const Color status=live?green:searching?accent:offline?gold:muted;
        g.dot(x+330,y+30,4.5f,status);
        text(live?L"Connected":searching?L"Detecting":offline?L"Disconnected":L"Unassigned",
             x+342,y+19,110,15,status);
        if(!live){
            float cy=249;
            if(searching){
                g.target->DrawRoundedRectangle(RoundedRect(RectF(x+1,y+1,x+453,y+387),16,16),g.ink(accent),2);
                g.dot(cx,cy,52,grid,1.5);
                g.dot(cx,cy,35,hand?0x96754e:0x348981,2);
                g.dot(cx,cy,18,accent,2);
                g.dot(cx,cy,6,accent);
                for(int i=0;i<4;++i){
                    float u=cosf(i*pi/2),v=sinf(i*pi/2);
                    g.line(cx+45*u,cy+45*v,cx+59*u,cy+59*v,accent,2);
                }
                text(L"Waiting for input",x,323,454,24,paper,true);
                text(L"Press a button or move an axis",x,365,454,17,muted,true);
                text(hand?L"on the right controller. Keep the left still.":L"on the left controller. Keep the right still.",x,389,454,17,muted,true);
            } else {
                g.dot(cx,cy,52,base);
                g.dot(cx,cy,52,grid,2);
                g.line(cx-20,cy,cx+20,cy,muted,3);
                g.line(cx,cy-20,cx,cy+20,muted,3);
                text(offline?L"Controller unavailable":L"No controller assigned",x,323,454,23,paper,true);
                text(offline?L"Reconnect it or choose another controller.":L"Choose a device below or use Detect.",x,365,454,17,muted,true);
                text(offline?L"Your saved settings are preserved.":L"You can leave this panel empty.",x,389,454,17,muted,true);
            }
        }
        if(searching){
            button(L"Cancel detection",x,502,454,44,accent,base,17);
        }else{
            g.box(x,502,262,44,listen?dim:grid,8);
            const wchar_t* label=assigned?L"Disconnected":L"Select controller";
            if(live) for(const auto& item:setupDevices)
                if(item.number==device->number) { label=item.label.c_str(); break; }
            drawSetupName(g,hand,label,listen);
            g.line(x+232,521,x+238,527,listen?disabled:accent,2);
            g.line(x+238,527,x+244,521,listen?disabled:accent,2);
            button(L"Detect",x+270,502,94,44,listen?dim:accent,listen?disabled:base);
            button(L"Clear",x+372,502,82,44,listen||!assigned?dim:grid,listen||!assigned?disabled:paper);
        }
    }
    g.line(16,565,944,565,grid);
    button(L"Cancel",16,584,122,46,listen?dim:grid,listen?disabled:paper,17);
    button(L"Swap sides",410,584,140,46,listen?dim:grid,listen?disabled:paper,17);
    button(L"Save assignments",740,584,204,46,valid?cyan:dim,valid?base:disabled,17);
    if (!listen && hoverPanel>=0 && setupLabels[hoverPanel].truncated) {
        g.box(16,637,928,34,panel,6);
        g.caption(w,41,setupLabels[hoverPanel].name.c_str(),28,642,904,16,paper);
    } else text(transfer?L"Esc   Cancel":listen?L"Esc   Cancel detection":L"Esc   Cancel setup       Enter   Save assignments",22,642,900,13,muted);
}
