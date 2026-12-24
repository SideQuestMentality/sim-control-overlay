// Copyright (C) 2026 SideQuestMentality
// SPDX-License-Identifier: GPL-2.0-or-later
#include "timing.inl"

// Only a fresh transition from the selected physical device can complete a listen.
struct MappingEditor {
    App& app;
    HWND window{};
    unsigned session = 0;
    int hand = 0;
    unsigned input = 1;

    Device* device() { return app.lookup(app.assignments[hand]); }
    static std::wstring name(unsigned id) {
        constexpr const wchar_t* points[]{L"Up",L"Up-right",L"Right",L"Down-right",
                                          L"Down",L"Down-left",L"Left",L"Up-left"};
        return id <= 128 ? L"Button "+std::to_wstring(id) : std::wstring(L"POV ")+points[id-129];
    }
    void prompt(const std::wstring& text) {
        SetDlgItemTextW(window,602,text.c_str());
        InvalidateRect(GetDlgItem(window,602),nullptr,FALSE);
    }
    void stop() {
        app.listenWindow = nullptr;
        app.listenDevice = 0;
        SetDlgItemTextW(window,605,L"Press to bind");
    }
    #include "mapping-table.inl"

    void timing() {
        const int mode=combo(607);
        enable(613,mode==0);
        enable(611,mode==3 || (mode==0 && !checked(613)));
        display(612,mode==3?L"Pulse length (ms)":L"After release (ms)");
        display(613,L"Use default ("+millis(app.timing.effective(hand))+L")");
        if(mode==0 && checked(613)) SetDlgItemInt(window,611,app.timing.effective(hand),FALSE);
        if(mode==3 && !GetDlgItemInt(window,611,nullptr,FALSE)) SetDlgItemInt(window,611,500,FALSE);
    }
    void select(unsigned id) {
        stop();
        auto* d = device();
        if (!d || d->number != session || !id || id >= d->bindings.size()) return;
        input = id;
        const auto& b = d->bindings[id];
        SendDlgItemMessageW(window,604,CB_SETCURSEL,id%layerSize-1,0);
        SendDlgItemMessageW(window,609,CB_SETCURSEL,b.modifier,0);
        SendDlgItemMessageW(window,610,CB_SETCURSEL,b.icon,0);
        CheckDlgButton(window,613,!b.duration && !d->instant[id] ? BST_CHECKED : BST_UNCHECKED);
        SetDlgItemInt(window,611,b.duration,FALSE);
        SetDlgItemTextW(window,606,b.label.data());
        SendDlgItemMessageW(window,607,CB_SETCURSEL,b.mode,0);
        EnableWindow(GetDlgItem(window,608),b.label[0] || b.mode || b.duration || d->instant[id]);
        timing();
        prompt(name(id%layerSize)+L" selected. Enter an action label and click Save mapping.");
    }
    void refresh() {
        stop();
        auto* d = device();
        session = d && d->ready ? d->number : 0;
        enable(603,session!=0);
        if(session) {
            bool saved=false;
            for(unsigned i=1;i<d->bindings.size();++i) {
                const auto& b=d->bindings[i];
                if(b.label[0] || b.mode || b.duration || d->instant[i]) {saved=true;break;}
            }
            if(!saved) CheckDlgButton(window,627,BST_CHECKED);
        }
        rebuild({input});
        if (!session) {
            display(606,L"");
            prompt(L"Connect the assigned device or choose the other side.");
            return;
        }
        prompt(L"Choose an input or click Press to bind. Save mapping updates OBS.");
    }
    void save(bool remove) {
        stop();
        auto* d = device();
        if (!session || !d || d->number != session) { refresh(); return; }
        if(selectedRows().size()>1) return;
        Binding b{};
        const unsigned physical = input%layerSize;
        unsigned index = input;
        if (!remove) {
            b.modifier = static_cast<unsigned short>(SendDlgItemMessageW(window,609,CB_GETCURSEL,0,0));
            if (b.modifier == physical) {
                prompt(L"Choose a different button as the modifier.");
                return;
            }
            index = physical+(b.modifier ? layerSize : 0);
            b.icon = static_cast<unsigned short>(SendDlgItemMessageW(window,610,CB_GETCURSEL,0,0));
            b.mode = static_cast<unsigned short>(SendDlgItemMessageW(window,607,CB_GETCURSEL,0,0));
            if ((b.mode==0 && !checked(613)) || b.mode==3) {
                BOOL ok{};
                const UINT duration = GetDlgItemInt(window,611,&ok,FALSE);
                if (!ok || duration>10000 || (b.mode==3 && duration<50)) {
                    prompt(L"Enter up to 10000 ms. Timed pulses need at least 50 ms.");
                    return;
                }
                b.duration = static_cast<unsigned short>(duration);
            }
            if (b.mode != 2) {
                GetDlgItemTextW(window,606,b.label.data(),17);
                if (b.icon && wcslen(b.label.data())>14) {
                    prompt(L"Use up to 14 characters with an icon, or choose None.");
                    return;
                }
                if (std::wstring(b.label.data()).find_first_not_of(L" \t") == std::wstring::npos) {
                    prompt(L"Enter a label first. Use Remove to restore the default display.");
                    return;
                }
            }
        }
        Bindings copy = d->bindings;
        if (!remove && index != input && (copy[index].label[0] || copy[index].mode) &&
            MessageBoxW(window,L"Replace the existing mapping in this slot? Each input has one normal and one modified action.",
                        L"Mapping",MB_YESNO|MB_DEFBUTTON2) != IDYES) return;
        copy[index] = b;
        TimingEdit edit(app);
        auto& change=edit.updates[hand];
        change.stage(*d);
        change.bindings=copy;
        change.instant[index]=!remove && !b.mode && !checked(613) && !b.duration;
        if(!edit.commit()) {prompt(L"Could not save to this profile. Check folder permissions.");return;}
        d->actions[index]={};
        input=remove ? physical : index;
        refresh();
        prompt(std::wstring(sides[hand])+L"   /   "+name(physical)+(remove ? L" restored." : L" saved. Try it now."));
    }
    INT_PTR handle(UINT msg, WPARAM w, LPARAM l) {
        if (msg == WM_INITDIALOG) {
            auto add = [&](int id,const std::wstring& text) {
                SendDlgItemMessageW(window,id,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(text.c_str()));
            };
            for (int i=0;i<2;++i) {
                add(600,std::wstring(sides[i])+L"   /   "+app.controllerName(i));
            }
            SetDlgItemTextW(window,601,(L"Profile   /   "+app.profile).c_str());
            for (unsigned i=1;i<=136;++i) add(604,name(i));
            for (auto text : {L"While pressed",L"Toggle on each press",L"Hide input",L"Timed pulse"}) add(607,text);
            add(609,L"None");
            for (unsigned i=1;i<=128;++i) add(609,name(i));
            for (auto text : {L"None",L"Dot",L"Triangle",L"Diamond",L"Star",L"Arrow"}) add(610,text);
            SendDlgItemMessageW(window,611,EM_SETLIMITTEXT,5,0);
            SendDlgItemMessageW(window,606,EM_SETLIMITTEXT,16,0);
            hand=app.preferredHand();
            SendDlgItemMessageW(window,600,CB_SETCURSEL,hand,0);
            for(auto s:{L"Both sticks",L"Left only",L"Right only",L"Global only"}) add(620,s);
            for(auto s:{L"Instant  /  0",L"Short  /  250",L"Standard  /  500",L"Extended  /  1000",L"Tutorial  /  2000",L"Custom"}) {
                add(621,s);add(630,s);
            }
            initTable();
            app.mappingWindow = window;
            refresh();
            return TRUE;
        }
        if(msg==WM_NOTIFY && w==603) return tableNotification(reinterpret_cast<NMHDR*>(l));
        if(msg==WM_APP+4) {
            if(pendingSelection) {pendingSelection=false;selectionState(selectedRows());}
            return TRUE;
        }
        if (msg == WM_APP+3) {
            auto* d = device();
            if ((d && d->ready ? d->number : 0) != session) refresh();
            return TRUE;
        }
        if (msg == WM_DRAWITEM && w == 602) {
            drawPrompt(*reinterpret_cast<DRAWITEMSTRUCT*>(l),hand ? gold : cyan,base);
            return TRUE;
        }
        if (msg == WM_APP+2) {
            if (app.listenWindow == window && session == unsigned(l) && !app.listenDevice) {
                choose(unsigned(w));
                SetFocus(GetDlgItem(window,606));
                SendDlgItemMessageW(window,606,EM_SETSEL,0,-1);
            }
            return TRUE;
        }
        if (msg == WM_CLOSE || (msg == WM_COMMAND && LOWORD(w)==IDCANCEL)) {
            stop();
            EndDialog(window,IDCANCEL);
            return TRUE;
        }
        if (msg != WM_COMMAND) return dialogBackground(msg,w);
        int id = LOWORD(w);
        if(populating) return FALSE;
        if(id==IDOK && !l) {
            const int focus=GetDlgCtrlID(GetFocus());
            if(focus==626 || focus==603) return TRUE;
            if(focus==622) id=624;
            if(focus==631) id=632;
        }
        if(id==620 && HIWORD(w)==CBN_SELCHANGE) {
            showDefaults();
            prompt(combo(620)==3 ? L"Global only updates inherited defaults and keeps both side overrides." :
                combo(620)==0?L"Both sticks replaces left and right defaults. Custom delays stay unless cleared.":
                L"Apply sets a side default. Use global returns this side to the shared value.");
        } else if((id==621 || id==630) && HIWORD(w)==CBN_SELCHANGE) {
            const unsigned index=unsigned(combo(id));
            if(index<std::size(presets)) SetDlgItemInt(window,id+1,presets[index],FALSE);
            else {SetFocus(GetDlgItem(window,id+1));SendDlgItemMessageW(window,id+1,EM_SETSEL,0,-1);}
        } else if((id==622 || id==631) && HIWORD(w)==EN_CHANGE) {
            presetFor(id-1,GetDlgItemInt(window,id,nullptr,FALSE));
        } else if(id==624 || id==625) applyDefault(id==625);
        else if(id==632 || id==633) applySelected(id==633);
        else if(id==626 && HIWORD(w)==EN_CHANGE) rebuild();
        else if(id==627) rebuild();
        else if(id==613) timing();
        else if (id == 600 && HIWORD(w)==CBN_SELCHANGE) {
            hand = int(SendDlgItemMessageW(window,600,CB_GETCURSEL,0,0));
            populating=true;display(626,L"");populating=false;
            input = 1;
            refresh();
        } else if (id == 604 && HIWORD(w)==CBN_SELCHANGE) {
            choose(unsigned(combo(604))+1);
        } else if (id == 607 && HIWORD(w)==CBN_SELCHANGE) {
            timing();
        } else if (id == 609 && HIWORD(w)==CBN_SELCHANGE) {
            prompt(L"One modified action per input. Hold the modifier before pressing the input. The original action is kept.");
        } else if (id == 605) {
            if (app.listenWindow) choose(input);
            else if (session) {
                app.listenWindow = window;
                app.listenDevice = session;
                SetDlgItemTextW(window,605,L"Stop listening");
                prompt(std::wstring(L"Listening on ")+sides[hand]+L" only. Press a button or move the POV now.");
            }
        } else if (id == IDOK || id == 608) save(id == 608);
        else return FALSE;
        return TRUE;
    }
    static INT_PTR CALLBACK proc(HWND dialog, UINT msg, WPARAM w, LPARAM l) {
        if (msg == WM_INITDIALOG) SetWindowLongPtrW(dialog,DWLP_USER,l);
        auto* editor = reinterpret_cast<MappingEditor*>(GetWindowLongPtrW(dialog,DWLP_USER));
        if (!editor) return FALSE;
        editor->window = dialog;
        return editor->handle(msg,w,l);
    }
};

void App::mapping() {
    if (animating()) stopPreview();
    MappingEditor editor{*this};
    DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(104),mainWindow,
                    MappingEditor::proc,reinterpret_cast<LPARAM>(&editor));
    mappingWindow = listenWindow = nullptr;
    listenDevice = 0;
}
