// Copyright (C) 2026 SideQuestMentality
// SPDX-License-Identifier: GPL-2.0-or-later
// Portable files contain only fixed-size display data, never device paths or calibration.
struct PortableProfile {
    DWORD version = 0x31505643; // CVP1
    DWORD split{};
    unsigned masks[2]{};
    App::Styles styles;
    Bindings maps[2]{};
    bool valid() const {
        if (version!=0x31505643 || split>1) return false;
        for (int i=0;i<2;++i)
            if (!(masks[i]&All) || (masks[i]&~unsigned(All|Expanded)) ||
                styles.selected[i]>=ThemeCount || !validBindings(maps[i])) return false;
        for (auto& pair : styles.bank) for (auto& style : pair) {
            if (style.stroke<50 || style.stroke>250 || style.marker<50 || style.marker>180) return false;
            for (auto& text : style.labels) if (text[20]) return false;
        }
        return true;
    }
};

struct LeverExtension {
    DWORD version=0x32505643; // CVP2 suffix, present only for live lever configurations
    PowerConfig config[2]{};
};

struct DisplayExtension {
    DWORD version=0x33505643;
    PanelOptionsPair options{};
};
struct TimingExtension {
    DWORD version=0x34505643;
    ReleaseDefaults defaults{};
    InstantFlags instant[2]{};
    bool valid() const {
        if(version!=0x34505643 || !defaults.valid()) return false;
        for(auto& group:instant) for(BYTE flag:group) if(flag>1) return false;
        return true;
    }
};
bool exportDisplay(App& app,const wchar_t* path) {
    PortableProfile p{};
    TimingExtension timing{};
    timing.defaults=app.timing;
    bool hasTiming=app.timing.customized();
    p.split = app.split;
    p.styles = app.styles;
    for (int hand=0;hand<2;++hand) {
        p.masks[hand] = app.displayMask(hand);
        Device d;
        d.path = app.assignments[hand];
        d.loadBindings(app.settings);
        p.maps[hand] = d.bindings;
        timing.instant[hand]=d.instant;
        for(auto flag:d.instant) if(flag) hasTiming=true;
    }
    if (!p.valid()) return false;
    HANDLE f = CreateFileW(path,GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if (f==INVALID_HANDLE_VALUE) return false;
    DWORD bytes{};
    bool ok = WriteFile(f,&p,sizeof(p),&bytes,nullptr) && bytes==sizeof(p);
    const bool options=hasTiming || std::any_of(app.appearanceOptions.begin(),app.appearanceOptions.end(),
        [](const PanelOptions& o){return o.showName || o.transparency!=101;});
    if (ok && (options || app.livePower[0].model || app.livePower[1].model)) {
        LeverExtension ext{};
        ext.config[0]=app.livePower[0]; ext.config[1]=app.livePower[1];
        ok=WriteFile(f,&ext,sizeof(ext),&bytes,nullptr) && bytes==sizeof(ext);
    }
    if(ok && options) {
        DisplayExtension extra{};
        extra.options=app.appearanceOptions;
        ok=WriteFile(f,&extra,sizeof(extra),&bytes,nullptr) && bytes==sizeof(extra);
    }
    if(ok && hasTiming) ok=WriteFile(f,&timing,sizeof(timing),&bytes,nullptr) && bytes==sizeof(timing);
    CloseHandle(f);
    if (!ok) DeleteFileW(path);
    return ok;
}

bool importDisplay(App& app,const wchar_t* path,const std::wstring& dest) {
    PortableProfile p{};
    HANDLE f = CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if (f==INVALID_HANDLE_VALUE) return false;
    DWORD bytes{};
    LARGE_INTEGER size{};
    LeverExtension ext{};
    DisplayExtension extra{};
    TimingExtension timing{};
    const auto extendedSize=sizeof(p)+sizeof(ext)+sizeof(extra);
    bool ok = GetFileSizeEx(f,&size) &&
              (size.QuadPart==sizeof(p) || size.QuadPart==sizeof(p)+sizeof(ext) || size.QuadPart==extendedSize || size.QuadPart==extendedSize+sizeof(timing)) &&
              ReadFile(f,&p,sizeof(p),&bytes,nullptr) && bytes==sizeof(p);
    if (ok && size.QuadPart!=sizeof(p))
        ok=ReadFile(f,&ext,sizeof(ext),&bytes,nullptr) && bytes==sizeof(ext) &&
            ext.version==0x32505643 && ext.config[0].valid() && ext.config[1].valid();
    if(ok && size.QuadPart>=extendedSize)
        ok=ReadFile(f,&extra,sizeof(extra),&bytes,nullptr) && bytes==sizeof(extra) &&
            extra.version==0x33505643 && extra.options[0].valid() && extra.options[1].valid();
    if(ok && size.QuadPart>extendedSize)
        ok=ReadFile(f,&timing,sizeof(timing),&bytes,nullptr) && bytes==sizeof(timing) && timing.valid();
    CloseHandle(f);
    if (!ok || !p.valid() || !CopyFileW(app.settings.c_str(),dest.c_str(),TRUE)) return false;
    auto set = [&](const wchar_t* key,unsigned v) {
        return WritePrivateProfileStringW(L"Overlay",key,std::to_wstring(v).c_str(),dest.c_str());
    };
    ok = WritePrivateProfileStructW(L"Timing",L"Defaults1",&timing.defaults,sizeof(timing.defaults),dest.c_str()) &&
        set(L"Split",p.split) &&
        WritePrivateProfileStructW(L"Appearance",L"PanelOptions1",&extra.options,sizeof(extra.options),dest.c_str()) &&
        WritePrivateProfileStructW(L"Appearance",L"Themes1",
        &p.styles,sizeof(p.styles),dest.c_str());
    for (int i=0;i<2 && ok;++i) {
        ok = set(sides[i],p.masks[i]&All) && set(App::rowKeys[i],(p.masks[i]&Expanded)!=0);
        ok=ok && WritePrivateProfileStructW(L"Overlay",App::powerKeys[i],&ext.config[i],sizeof(PowerConfig),dest.c_str());
        if (!app.assignments[i].empty())
            ok = ok && writeMappings(dest,app.assignments[i],p.maps[i],timing.instant[i]);
    }
    WritePrivateProfileStringW(nullptr,nullptr,nullptr,dest.c_str());
    if (!ok) DeleteFileW(dest.c_str());
    return ok;
}

INT_PTR CALLBACK profileProc(HWND dialog, UINT msg, WPARAM w, LPARAM l) {
    if (msg==WM_INITDIALOG) SetWindowLongPtrW(dialog,DWLP_USER,l);
    auto* app = reinterpret_cast<App*>(GetWindowLongPtrW(dialog,DWLP_USER));
    if (!app) return FALSE;
    HWND list = GetDlgItem(dialog,500);
    auto refresh = [&] {
        SendMessageW(list,CB_RESETCONTENT,0,0);
        for (const auto& n : profileNames(app))
            SendMessageW(list,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(n.c_str()));
        auto index = SendMessageW(list,CB_FINDSTRINGEXACT,WPARAM(-1),reinterpret_cast<LPARAM>(app->profile.c_str()));
        SendMessageW(list,CB_SETCURSEL,index,0);
        SetDlgItemTextW(dialog,507,(L"SHARE     /     Active profile     "+app->profile).c_str());
    };
    if (msg==WM_INITDIALOG) {
        SendDlgItemMessageW(dialog,501,EM_SETLIMITTEXT,36,0);
        refresh();
        return TRUE;
    }
    const int id = LOWORD(w);
    if (msg==WM_CLOSE || (msg==WM_COMMAND && id==IDCANCEL)) {
        EndDialog(dialog,IDCANCEL);
        return TRUE;
    }
    if (msg!=WM_COMMAND || (id!=IDOK && (id<502 || id>506))) return dialogBackground(msg,w);
    auto error = [&](const wchar_t* text) -> INT_PTR {
        MessageBoxW(dialog,text,L"Profiles",MB_ICONWARNING);
        return TRUE;
    };
    wchar_t selected[40]{}, name[40]{};
    GetDlgItemTextW(dialog,500,selected,40);
    GetDlgItemTextW(dialog,501,name,40);
    if (!App::validName(selected)) return error(L"Select an existing profile.");
    const auto source = app->fileFor(selected);
    const bool active = !_wcsicmp(selected,app->profile.c_str());
    if ((id==503 || id==504) && !_wcsicmp(selected,L"Default"))
        return error(L"Default is protected. Duplicate it to create a named profile.");
    if (id==504) {
        if (active) return error(L"Load a different profile before deleting this one.");
        if (MessageBoxW(dialog,(L"Permanently delete "+std::wstring(selected)+L" and all its settings?").c_str(),
                L"Delete profile",MB_YESNO|MB_DEFBUTTON2|MB_ICONWARNING)==IDYES) {
            if (!DeleteFileW(source.c_str())) return error(L"Could not delete the selected profile.");
            refresh();
        }
        return TRUE;
    }
    if (id==IDOK) wcscpy_s(name,selected);
    if (id!=505 && !App::validName(name))
        return error(L"Use 1 to 36 letters A-Z, digits, spaces, hyphens or underscores. Avoid leading or trailing spaces.");
    const auto dest = app->fileFor(name);
    if (id!=IDOK && id!=505 && (!_wcsicmp(name,L"Default") || GetFileAttributesW(dest.c_str())!=INVALID_FILE_ATTRIBUTES))
        return error(L"Choose a new, unused profile name.");
    if (id==505 || id==506) {
        wchar_t path[MAX_PATH]{};
        OPENFILENAMEW picker{};
        picker.lStructSize = sizeof(picker);
        picker.hwndOwner = dialog;
        picker.lpstrFilter = L"Sim Control Overlay profile (*.cvp)\0*.cvp\0";
        picker.lpstrFile = path;
        picker.nMaxFile = MAX_PATH;
        picker.lpstrDefExt = L"cvp";
        picker.Flags = OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_EXPLORER;
        if (id==505) {
            wcscpy_s(path,(app->profile+L".cvp").c_str());
            if (GetSaveFileNameW(&picker) && !exportDisplay(*app,path))
                return error(L"Export failed. Choose an unused filename in a writable folder.");
            return TRUE;
        }
        picker.Flags |= OFN_FILEMUSTEXIST;
        if (!GetOpenFileNameW(&picker)) return TRUE;
        if (!importDisplay(*app,path,dest)) return error(L"Check the .cvp file, profile name and folder permissions.");
    }
    if (id==502 && !CopyFileW(source.c_str(),dest.c_str(),TRUE))
        return error(L"Could not duplicate this profile.");
    if (id==503) {
        if (!MoveFileW(source.c_str(),dest.c_str())) return error(L"Could not rename this profile.");
        if (!active) { refresh(); return TRUE; }
    }
    if (!activateProfile(app,dialog,name)) {
        if (id==503) MoveFileW(dest.c_str(),source.c_str());
        refresh();
        return TRUE;
    }
    EndDialog(dialog,IDOK);
    return TRUE;
}
