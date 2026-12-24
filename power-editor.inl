// Copyright (C) 2026 SideQuestMentality
// SPDX-License-Identifier: GPL-2.0-or-later
struct PowerEditor {
    App& app;
    int hand;
    HWND window{};
    bool pedalMenu=false;
    unsigned session=0;
    unsigned model=0;
    void selectModel(const PowerConfig& config) {
        model=config.model;
        const auto& view=powerViews[model];
        auto* d=app.lookup(app.assignments[hand]);
        session=d ? d->number : 0;
        SendDlgItemMessageW(window,701,CB_SETCURSEL,model,0);
        EnableWindow(GetDlgItem(window,703),model!=0);
        std::wstring title=model ? L"Live input   /   "+app.controllerName(hand) :
            L"Save live to return this panel to the joystick view.";
        SetDlgItemTextW(window,702,title.c_str());
        InvalidateRect(GetDlgItem(window,702),nullptr,FALSE);
        for(unsigned i=0;i<6;++i) {
            HWND box=GetDlgItem(window,720+i);
            SendMessageW(box,CB_RESETCONTENT,0,0);
            bool used=i<view.axes;
            SetDlgItemTextW(window,710+i,used ? view.labels[i] : L"");
            ShowWindow(box,used?SW_SHOW:SW_HIDE);
            ShowWindow(GetDlgItem(window,730+i),used?SW_SHOW:SW_HIDE);
            if(!used) continue;
            CheckDlgButton(window,730+i,(config.invert & (1u<<i)) ? BST_CHECKED : BST_UNCHECKED);
            auto add=[&](const std::wstring& label,unsigned code) {
                auto pos=SendMessageW(box,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(label.c_str()));
                SendMessageW(box,CB_SETITEMDATA,pos,code);
                if(config.channels[i]==code) SendMessageW(box,CB_SETCURSEL,pos,0);
            };
            add(pedals(model) ? std::wstring(L"Auto   /   ")+view.labels[i] : L"Auto   /   axis "+std::to_wstring(i+1),0);
            if(d) for(const auto& c:d->controls) if(leverCandidate(c)) {
                constexpr const wchar_t* names[]{L"X",L"Y",L"Z",L"Rx",L"Ry",L"Rz",L"Slider",L"Dial",L"Wheel"};
                const std::wstring name=c.page==1 && c.usage>=48 && c.usage<=56 ?
                    std::wstring(names[c.usage-48]) : L"Usage "+std::to_wstring(c.usage);
                add(name+L"   /   index "+std::to_wstring(c.index),unsigned(c.index)+1);
            }
            if(SendMessageW(box,CB_GETCURSEL,0,0)==CB_ERR)
                add(L"Unavailable   /   index "+std::to_wstring(config.channels[i]-1),config.channels[i]);
        }
    }
    INT_PTR handle(UINT msg, WPARAM w, LPARAM l) {
        if(msg==WM_INITDIALOG) {
            for(auto side:sides) SendDlgItemMessageW(window,700,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(side));
            for(auto& v:powerViews) SendDlgItemMessageW(window,701,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(v.name));
            SendDlgItemMessageW(window,700,CB_SETCURSEL,hand,0);
            const auto& current=app.view(hand);
            selectModel(pedalMenu && !pedals(current.model) ? PowerConfig{firstPedal} : current);
            return TRUE;
        }
        if(msg==WM_DRAWITEM && w==702) {
            drawPrompt(*reinterpret_cast<DRAWITEMSTRUCT*>(l),hand ? gold : cyan,base);
            return TRUE;
        }
        const int id=LOWORD(w);
        if(msg==WM_CLOSE || (msg==WM_COMMAND && id==IDCANCEL)) {
            EndDialog(window,IDCANCEL);return TRUE;
        }
        if(msg!=WM_COMMAND) return dialogBackground(msg,w);
        if(id==700 && HIWORD(w)==CBN_SELCHANGE) {
            hand=int(SendDlgItemMessageW(window,700,CB_GETCURSEL,0,0));
            const auto& current=app.view(hand);
            selectModel(pedalMenu && !pedals(current.model) ? PowerConfig{firstPedal} : current);
        } else if(id==701 && HIWORD(w)==CBN_SELCHANGE) {
            unsigned selected=unsigned(SendDlgItemMessageW(window,701,CB_GETCURSEL,0,0));
            if(selected<powerCount) selectModel(app.livePower[hand].model==selected ?
                app.livePower[hand] : PowerConfig{selected});
        } else if(id==703 || id==IDOK) {
            PowerConfig config{model};
            for(unsigned i=0;i<powerViews[model].axes;++i) {
                auto pos=SendDlgItemMessageW(window,720+i,CB_GETCURSEL,0,0);
                config.channels[i]=unsigned(SendDlgItemMessageW(window,720+i,CB_GETITEMDATA,pos,0));
                if(IsDlgButtonChecked(window,730+i)==BST_CHECKED) config.invert|=1u<<i;
            }
            if(!config.valid()) return TRUE;
            if(id==703) app.testPower[hand]=config;
            else {
                auto* d=app.lookup(app.assignments[hand]);
                if(model && (d?d->number:0)!=session) {
                    selectModel(config);
                    MessageBoxW(window,L"Controller changed. Check the live axes and save again.",L"Panel layout",MB_ICONINFORMATION);
                    return TRUE;
                }
                if(!WritePrivateProfileStructW(L"Overlay",App::powerKeys[hand],&config,sizeof(config),app.settings.c_str())) {
                    MessageBoxW(window,L"Could not save the layout.",L"Panel layout",MB_ICONERROR);return TRUE;
                }
                app.livePower[hand]=config;
                app.testPower[hand]={};
            }
            app.demo=false;
            app.notice.clear();
            app.previewStyle();
            EndDialog(window,IDOK);
        } else return FALSE;
        return TRUE;
    }
    static INT_PTR CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l) {
        if(msg==WM_INITDIALOG) SetWindowLongPtrW(h,DWLP_USER,l);
        auto* editor=reinterpret_cast<PowerEditor*>(GetWindowLongPtrW(h,DWLP_USER));
        if(!editor) return FALSE;
        editor->window=h;
        return editor->handle(msg,w,l);
    }
};

void App::throttles(int hand,bool pedalMenu) {
    PowerEditor editor{*this,hand};
    editor.pedalMenu=pedalMenu;
    DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(105),mainWindow,PowerEditor::proc,reinterpret_cast<LPARAM>(&editor));
}
