// Copyright (C) 2026 SideQuestMentality
// SPDX-License-Identifier: GPL-2.0-or-later
// Dialogs share the dashboard's input thread. Only an open calibration dialog
// requests meter repaints, and sweep extrema are captured at HID report rate.
INT_PTR dialogBackground(UINT msg, WPARAM w) {
    if (msg != WM_CTLCOLORDLG && msg != WM_CTLCOLORSTATIC && msg != WM_CTLCOLOREDIT)
        return FALSE;
    HDC dc = reinterpret_cast<HDC>(w);
    const COLORREF bg = StyleEditor::swapRB(msg == WM_CTLCOLOREDIT ? grid : panel);
    SetDCBrushColor(dc,bg);
    SetBkColor(dc,bg);
    SetTextColor(dc,StyleEditor::swapRB(paper));
    return reinterpret_cast<INT_PTR>(GetStockObject(DC_BRUSH));
}

INT_PTR drawSlider(HWND dialog, LPARAM l, Color accent) {
    auto* draw = reinterpret_cast<NMCUSTOMDRAW*>(l);
    if (draw->hdr.code != NM_CUSTOMDRAW || draw->dwDrawStage != CDDS_PREPAINT) return FALSE;
    const auto track = draw->hdr.hwndFrom;
    RECT area{};
    GetClientRect(track,&area);
    SetDCBrushColor(draw->hdc,StyleEditor::swapRB(panel));
    FillRect(draw->hdc,&area,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    RECT thumb{};
    SendMessageW(track,TBM_GETTHUMBRECT,0,reinterpret_cast<LPARAM>(&thumb));
    const int x = (thumb.left+thumb.right)/2;
    const int y = area.bottom/2;
    HGDIOBJ oldPen = SelectObject(draw->hdc,GetStockObject(NULL_PEN));
    HGDIOBJ oldBrush = SelectObject(draw->hdc,GetStockObject(DC_BRUSH));
    SetDCBrushColor(draw->hdc,StyleEditor::swapRB(grid));
    Rectangle(draw->hdc,6,y-2,area.right-6,y+3);
    SetDCBrushColor(draw->hdc,StyleEditor::swapRB(accent));
    Rectangle(draw->hdc,6,y-2,x,y+3);
    Ellipse(draw->hdc,x-7,y-7,x+8,y+8);
    SelectObject(draw->hdc,oldPen);
    SelectObject(draw->hdc,oldBrush);
    if (GetFocus() == track) DrawFocusRect(draw->hdc,&area);
    SetWindowLongPtrW(dialog,DWLP_MSGRESULT,CDRF_SKIPDEFAULT);
    return TRUE;
}

// High contrast prompts use the dialog font and scale with the dialog units.
void drawPrompt(const DRAWITEMSTRUCT& item, Color background, Color foreground) {
    HDC dc = item.hDC;
    int saved = SaveDC(dc);
    RECT r = item.rcItem;
    SetDCBrushColor(dc,StyleEditor::swapRB(background));
    FillRect(dc,&r,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    LOGFONTW font{};
    GetObjectW(reinterpret_cast<HFONT>(SendMessageW(GetParent(item.hwndItem),WM_GETFONT,0,0)),sizeof(font),&font);
    font.lfWeight = FW_BOLD;
    HFONT bold = CreateFontIndirectW(&font);
    SelectObject(dc,bold);
    SetTextColor(dc,StyleEditor::swapRB(foreground));
    SetBkMode(dc,TRANSPARENT);
    wchar_t text[256]{};
    GetWindowTextW(item.hwndItem,text,256);
    InflateRect(&r,-10,0);
    RECT bounds = r;
    constexpr UINT flags = DT_WORDBREAK|DT_NOPREFIX|DT_CENTER;
    DrawTextW(dc,text,-1,&bounds,flags|DT_CALCRECT);
    r.top += std::max(0L,(r.bottom-bounds.bottom)/2);
    DrawTextW(dc,text,-1,&r,flags);
    RestoreDC(dc,saved);
    DeleteObject(bold);
}

struct CalibrationEditor {
    App& app;
    HWND window = nullptr;
    int hand = 0;
    int axis = 0;
    enum Step { Idle, Rest, Travel, Review } step = Idle;
    calibration::Sweep sweep{};
    std::array<calibration::Settings,2> draft{};
    std::array<bool,2> changed{};
    unsigned session = 0;

    Device* device() { return app.lookup(app.assignments[hand]); }

    void show(int id, const std::wstring& value) {
        SetDlgItemTextW(window,id,value.c_str());
        if (id == 402) InvalidateRect(GetDlgItem(window,id),nullptr,FALSE);
    }

    void controls() {
        const auto& a = draft[hand][axis];
        CheckDlgButton(window,408,a.inverted ? BST_CHECKED : BST_UNCHECKED);
        const unsigned values[]{a.inner,a.outer,a.exponent};
        for (int i=0; i<3; ++i) {
            SendDlgItemMessageW(window,410+i,TBM_SETRANGE,TRUE,i==2 ? MAKELPARAM(25,300) : MAKELPARAM(0,40));
            SendDlgItemMessageW(window,410+i,TBM_SETPOS,TRUE,values[i]);
            show(413+i,std::to_wstring(values[i])+L"%");
        }
        wchar_t range[90]{};
        if (axis == calibration::throttle)
            swprintf_s(range,L"Min %.1f%%    Max %.1f%%",100*a.low,100*a.high);
        else
            swprintf_s(range,L"Min %.1f%%    Center %.1f%%    Max %.1f%%",100*a.low,100*a.center,100*a.high);
        show(405,range);
        InvalidateRect(GetDlgItem(window,406),nullptr,FALSE);
    }

    void stage(Step next) {
        auto* d = device();
        if (d) d->capture = nullptr;
        step = next;
        const bool measuring = step == Rest || step == Travel;
        EnableWindow(GetDlgItem(window,400),!measuring);
        EnableWindow(GetDlgItem(window,404),measuring);
        EnableWindow(GetDlgItem(window,IDOK),!measuring);
        EnableWindow(GetDlgItem(window,403),d && d->ready);
        for (int id : {408,409,410,411,412})
            EnableWindow(GetDlgItem(window,id),!measuring && d && d->ready);
        show(403,step == Rest ? L"Capture center" : step == Travel ? L"Finish sweep" : L"Start calibration");
        if (!d || !d->ready) show(402,L"Controller unavailable. Reconnect the assigned stick or choose another device.");
        else if (step == Rest) {
            show(402,L"1 / 3    Release the grip, twist and analog mini-stick.\nSet throttle to either end. Click Capture center.");
        } else if (step == Travel) {
            d->capture = &sweep;
            show(402,L"2 / 3    Move X/Y, twist, mini-stick and throttle to both limits.\nRelease the grip and click Finish sweep.");
        } else if (step == Review) {
            std::wstring list;
            for (int i=0; i<6; ++i) {
                if (sweep.accepted & (1u << i)) list += (list.empty() ? L"" : L", ") + std::wstring(calibration::names[i]);
            }
            show(402,L"3 / 3    Updated " + list + L". Other axes unchanged.\nCheck the meters. Choose the other stick or click Save.");
        } else {
            show(402,L"NEXT    Choose a stick and click Start calibration.\nFor manual tuning, select an axis below the meters.");
        }
        controls();
    }

    void selectDevice() {
        auto* d = device();
        session = d ? d->number : 0;
        if (d && changed[hand]) d->tuning = draft[hand];
        else if (d) draft[hand] = d->tuning;
        stage(Idle);
    }

    void preview() {
        changed[hand] = true;
        if (auto* d = device()) d->tuning = draft[hand];
        app.previewStyle();
        controls();
    }

    void advance() {
        auto* d = device();
        if (!d || d->number != session) { selectDevice(); return; }
        if (step == Rest) {
            if (std::none_of(d->raw.begin(),d->raw.end(),[](auto v){return v.has_value();})) {
                show(402,L"Waiting for input. Move the stick once, release it, then capture center.");
                return;
            }
            sweep.begin(d->raw);
            stage(Travel);
        } else if (step == Travel) {
            if (!sweep.apply(draft[hand])) {
                show(402,L"No complete range yet. Move at least one axis to both limits or cancel the sweep to recapture center.");
                return;
            }
            stage(Review);
            preview();
        } else stage(Rest);
    }

    void meters(const DRAWITEMSTRUCT& item) {
        auto* d = device();
        const auto raw = d ? d->raw : calibration::Values{};
        const auto adjusted = calibration::adjusted(raw,draft[hand]);
        const int width = item.rcItem.right;
        const int height = item.rcItem.bottom;
        HDC dc = item.hDC;
        auto fill = [&](RECT r, Color c) {
            SetDCBrushColor(dc,StyleEditor::swapRB(c));
            FillRect(dc,&r,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        };
        const auto previous = SelectObject(dc,reinterpret_cast<HFONT>(SendMessageW(window,WM_GETFONT,0,0)));
        SetBkMode(dc,TRANSPARENT);
        SetTextColor(dc,StyleEditor::swapRB(paper));
        for (int i=0; i<6; ++i) {
            const int top = height*i/6, bottom = height*(i+1)/6, mid = (top+bottom)/2;
            fill({0,top,width,bottom},i==axis ? grid : base);
            RECT title{6,top,width/6,bottom};
            DrawTextW(dc,calibration::names[i],-1,&title,DT_LEFT|DT_VCENTER|DT_SINGLELINE);
            for (int j=0; j<2; ++j) {
                const auto value = j ? adjusted[i] : raw[i];
                const int left = width*(j ? 59 : 16)/100;
                const int bar = width*25/100;
                fill({left,mid-4,left+bar,mid+4},0x506071);
                wchar_t number[40] = L"--";
                if (value) {
                    if (!j && step == Travel && sweep.minimum[i]) {
                        const int low = left+int(*sweep.minimum[i]*bar);
                        const int high = left+int(*sweep.maximum[i]*bar);
                        fill({low,mid+6,high+1,mid+9},hand ? gold : cyan);
                    }
                    const int end = left+int(std::round(*value*bar));
                    const int start = i==calibration::throttle ? left : left+bar/2;
                    const Color tone = j ? (hand ? gold : cyan) : 0xb6c9db;
                    fill({std::min(start,end),mid-4,std::max(start,end),mid+4},tone);
                    fill({end-1,mid-7,end+2,mid+7},tone);
                    if (!j) swprintf_s(number,L"%lld",static_cast<long long>(d->counts[i]));
                    else if (i==calibration::throttle) swprintf_s(number,L"%.1f%%",*value*100);
                    else swprintf_s(number,L"%+.1f%%",(*value*2-1)*100);
                }
                RECT label{left+bar+8,top,left+bar+width*14/100,bottom};
                DrawTextW(dc,number,-1,&label,DT_LEFT|DT_VCENTER|DT_SINGLELINE);
            }
        }
        SelectObject(dc,previous);
    }

    bool save() {
        // Commit all edited devices together by replacing a complete profile copy.
        if (!changed[0] && !changed[1]) return true;
        const auto temp = app.settings + L".cal-" + std::to_wstring(GetCurrentProcessId());
        if (!CopyFileW(app.settings.c_str(),temp.c_str(),TRUE)) return false;
        for (int i=0;i<2;++i) {
            if (changed[i] && !WritePrivateProfileStructW(app.assignments[i].c_str(),L"Calibration1",
                    &draft[i],sizeof(draft[i]),temp.c_str())) {
                DeleteFileW(temp.c_str());
                return false;
            }
        }
        WritePrivateProfileStringW(nullptr,nullptr,nullptr,temp.c_str());
        if (!MoveFileExW(temp.c_str(),app.settings.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) {
            DeleteFileW(temp.c_str());
            return false;
        }
        return true;
    }

    INT_PTR handle(UINT msg, WPARAM w, LPARAM l) {
        if (msg == WM_INITDIALOG) {
            app.calibrationDialog = window;
            for (int i=0;i<2;++i) {
                const auto title = std::wstring(sides[i]) + L"   /   " + app.controllerName(i);
                SendDlgItemMessageW(window,400,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(title.c_str()));
            }
            for (const auto name : calibration::names)
                SendDlgItemMessageW(window,407,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(name));
            hand = app.preferredHand();
            SendDlgItemMessageW(window,400,CB_SETCURSEL,hand,0);
            SendDlgItemMessageW(window,407,CB_SETCURSEL,axis,0);
            show(401,L"Profile   /   " + app.profile);
            selectDevice();
            return TRUE;
        }
        if (msg == WM_APP+1) {
            auto* d = device();
            if ((d ? d->number : 0) != session) selectDevice();
            InvalidateRect(GetDlgItem(window,406),nullptr,FALSE);
            return TRUE;
        }
        if (msg == WM_NOTIFY && w >= 410 && w <= 412)
            return drawSlider(window,l,hand ? gold : cyan);
        if (msg == WM_DRAWITEM && (w == 402 || w == 416)) {
            drawPrompt(*reinterpret_cast<DRAWITEMSTRUCT*>(l),w == 416 ? grid : (hand ? gold : cyan),
                       w == 416 ? paper : base);
            return TRUE;
        }
        if (msg == WM_DRAWITEM && w == 406) {
            meters(*reinterpret_cast<DRAWITEMSTRUCT*>(l));
            return TRUE;
        }
        if (msg == WM_CLOSE) {
            EndDialog(window,IDCANCEL);
            return TRUE;
        }
        auto& a = draft[hand][axis];
        if (msg == WM_HSCROLL) {
            const int id = GetDlgCtrlID(reinterpret_cast<HWND>(l));
            if (id < 410 || id > 412) return FALSE;
            const auto value = unsigned(SendDlgItemMessageW(window,id,TBM_GETPOS,0,0));
            if (id == 410) a.inner = value;
            if (id == 411) a.outer = value;
            if (id == 412) a.exponent = value;
            preview();
            return TRUE;
        }
        if (msg != WM_COMMAND) return dialogBackground(msg,w);
        switch (LOWORD(w)) {
        case 400:
            if (HIWORD(w) != CBN_SELCHANGE) return FALSE;
            hand = int(SendDlgItemMessageW(window,400,CB_GETCURSEL,0,0));
            selectDevice();
            break;
        case 403: advance(); break;
        case 404: stage(Idle); break;
        case 407:
            if (HIWORD(w) != CBN_SELCHANGE) return FALSE;
            axis = int(SendDlgItemMessageW(window,407,CB_GETCURSEL,0,0));
            controls();
            break;
        case 408:
            a.inverted = IsDlgButtonChecked(window,408)==BST_CHECKED;
            preview();
            break;
        case 409: a = {}; preview(); break;
        case IDOK:
            if (step == Rest || step == Travel) return TRUE;
            if (!save()) {
                MessageBoxW(window,L"Could not write the profile. Check that its folder is writable.",L"Calibration",MB_ICONERROR);
                return TRUE;
            }
            EndDialog(window,IDOK);
            break;
        case IDCANCEL: EndDialog(window,IDCANCEL); break;
        default: return FALSE;
        }
        return TRUE;
    }

    static INT_PTR CALLBACK proc(HWND window, UINT msg, WPARAM w, LPARAM l) {
        if (msg == WM_INITDIALOG) SetWindowLongPtrW(window,DWLP_USER,l);
        auto* self = reinterpret_cast<CalibrationEditor*>(GetWindowLongPtrW(window,DWLP_USER));
        if (!self) return FALSE;
        self->window = window;
        return self->handle(msg,w,l);
    }
};

void App::calibrate() {
    stopPreview();
    previewStyle();
    CalibrationEditor editor{*this};
    const auto result = DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(102),mainWindow,
                                        CalibrationEditor::proc,reinterpret_cast<LPARAM>(&editor));
    calibrationDialog = nullptr;
    for (auto& entry : devices) {
        entry.second.capture = nullptr;
        entry.second.loadTuning(settings);
    }
    notice = result == IDOK ? L"Calibration saved in " + profile : L"";
    previewStyle();
}

std::vector<std::wstring> profileNames(App* app) {
    std::vector<std::wstring> names{L"Default"};
    WIN32_FIND_DATAW file{};
    const auto pattern = app->fileFor(L"*");
    HANDLE search = FindFirstFileW(pattern.c_str(),&file);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if (file.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)) continue;
            auto name = storage::namedProfile(file.cFileName);
            if (!name.empty()) names.push_back(name);
        } while (FindNextFileW(search,&file));
        FindClose(search);
    }
    return names;
}

bool activateProfile(App* app, HWND dialog, const wchar_t* name) {
    const auto file = app->fileFor(name);
    if (GetFileAttributesW(file.c_str()) == INVALID_FILE_ATTRIBUTES ||
        !WritePrivateProfileStringW(L"Session",L"Active",name,app->defaultFile.c_str())) {
        MessageBoxW(dialog,L"Could not activate this profile.",L"Profiles",MB_ICONERROR);
        return false;
    }
    const bool reopen = app->outputs[0].handle != nullptr;
    if (reopen) app->closeOutputs();
    app->profile = name;
    app->settings = file;
    app->readAssignments();
    app->loadLayout();
    app->keyed = GetPrivateProfileIntW(L"Overlay",L"Magenta",0,file.c_str()) != 0;
    for (auto& entry : app->devices) {
        entry.second.loadTuning(file);
        entry.second.loadBindings(file);
    }
    app->notice.clear();
    if (reopen) app->openOutputs();
    app->previewStyle();
    return true;
}

#include "profiles.inl"

void App::profiles() {
    DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(103),mainWindow,
                    profileProc,reinterpret_cast<LPARAM>(this));
}





void App::profileMenu() {
    auto names = profileNames(this);
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    for (size_t i=0;i<names.size();++i)
        AppendMenuW(menu,MF_STRING | (!_wcsicmp(profile.c_str(),names[i].c_str()) ? MF_CHECKED : 0),
                    i+1,names[i].c_str());
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    AppendMenuW(menu,MF_STRING,names.size()+1,L"Manage profiles...");
    POINT pt{LONG(dashboard.dx+16*dashboard.scale),LONG(dashboard.dy+98*dashboard.scale)};
    ClientToScreen(mainWindow,&pt);
    const unsigned choice = TrackPopupMenu(menu,TPM_RETURNCMD,pt.x,pt.y,0,mainWindow,nullptr);
    DestroyMenu(menu);
    if (choice > names.size()) profiles();
    else if (choice && names[choice-1] != profile) activateProfile(this,mainWindow,names[choice-1].c_str());
}
