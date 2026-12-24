// Copyright (C) 2026 SideQuestMentality
// SPDX-License-Identifier: GPL-2.0-or-later
// Optional, interactive Windows desktop required. Never point a test at a live profile.
void desktop(const fs::path& root) {
    auto folder=fs::temp_directory_path()/("CVDashboard-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));
    CHECK(fs::create_directory(folder));
    App app;
    app.settings=app.defaultFile=(folder/L"ControlVisualizer.ini").wstring();
    app.assignments={L"fixture-left",L"fixture-right"};
    CHECK(WritePrivateProfileStringW(section,L"DevicePaths",L"fixture-left|fixture-right",app.settings.c_str()));
    INITCOMMONCONTROLSEX controls{sizeof(controls),ICC_BAR_CLASSES|ICC_LISTVIEW_CLASSES};
    InitCommonControlsEx(&controls);
    CHECK(SUCCEEDED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,app.factory.GetAddressOf())));
    CHECK(SUCCEEDED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),
        reinterpret_cast<IUnknown**>(app.writer.GetAddressOf()))));
    WNDCLASSW type{};
    type.lpfnWndProc=procedure;
    type.hInstance=GetModuleHandleW(nullptr);
    type.lpszClassName=L"CVHudOutput";
    CHECK(RegisterClassW(&type));
    type.lpszClassName=L"CVTestDashboard";
    CHECK(RegisterClassW(&type));
    HWND win=CreateWindowW(type.lpszClassName,L"Sim Control Overlay tests",WS_OVERLAPPEDWINDOW,
        0,0,976,719,nullptr,nullptr,type.hInstance,&app);
    CHECK(win && app.trayReady);
    for (unsigned i=0;i<2;++i) {
        auto& d=app.devices[Rig::key(100+i)];
        loadDefinition(d,root/(i?"devices/vkb-right.cvdevice":"devices/vkb-left.cvdevice"));
        d.number=500+i;d.path=app.assignments[i];
    }
    ShowWindow(win,SW_SHOWNOACTIVATE);
    UpdateWindow(win);
    CHECK(app.dashboard.target);
    ShowWindow(win,SW_MINIMIZE);
    CHECK(!IsWindowVisible(win) && !app.dashboard.target);
    app.refresh();
    Snapshot frame{};Subscriber subscriber;
    CHECK(subscriber.read(frame) && frame.sticks[0].connected && frame.sticks[1].connected);
    SendMessageW(win,trayEvent,1,WM_LBUTTONUP);
    CHECK(IsWindowVisible(win));
    SendMessageW(win,WM_KEYDOWN,'P',0);
    CHECK(app.paused && !app.timerActive);
    SendMessageW(win,WM_KEYDOWN,'P',0);
    CHECK(!app.paused && app.timerActive);
    app.command(App::Preview);
    app.command(App::Output);
    CHECK(app.demo && app.outputs[0].handle && !app.outputs[1].handle);
    app.layout(true);
    CHECK(app.outputs[1].handle);
    app.command(App::Key);
    CHECK(app.keyed);
    for(unsigned theme=0;theme<ThemeCount;++theme) {
        app.styles.selected={Theme(theme),Theme(theme)};
        app.draw(win);
        for(auto& o:app.outputs) {app.draw(o.handle);CHECK(o.canvas.target);}
    }
    app.closeOutputs();app.command(App::Preview);
    auto dialog=[&](int resource,DLGPROC callback,void* context) {
        HWND h=CreateDialogParamW(type.hInstance,MAKEINTRESOURCEW(resource),win,callback,reinterpret_cast<LPARAM>(context));
        CHECK(h);return h;
    };
    auto text=[](HWND h,int id) {
        wchar_t label[256]{};GetDlgItemTextW(h,id,label,256);return std::wstring(label);
    };
    PowerEditor power{app,0};
    auto layoutDialog=dialog(105,PowerEditor::proc,&power);
    power.selectModel(PowerConfig{3});
    SendMessageW(layoutDialog,WM_COMMAND,703,0);
    CHECK(app.previewing() && app.view(0).model==3 && app.view(1).model==0);
    app.draw(win);
    app.command(App::Preview);
    CHECK(!app.animating() && !app.view(0).model);
    DestroyWindow(layoutDialog);
    layoutDialog=dialog(105,PowerEditor::proc,&power);
    power.selectModel(PowerConfig{2});
    CheckDlgButton(layoutDialog,730,BST_CHECKED);
    SendMessageW(layoutDialog,WM_COMMAND,IDOK,0);
    DestroyWindow(layoutDialog);
    app.loadLayout();
    CHECK(app.view(0).model==2 && app.view(0).invert==1 && !app.view(1).model);
    StyleEditor style{app};
    auto h=dialog(101,StyleEditor::dialogProc,&style);
    CHECK(GetDlgItem(h,203) && GetDlgItem(h,304));
    SendDlgItemMessageW(h,240,TBM_SETPOS,TRUE,72);
    SendMessageW(h,WM_HSCROLL,0,reinterpret_cast<LPARAM>(GetDlgItem(h,240)));
    SendDlgItemMessageW(h,242,BM_CLICK,0,0);
    CHECK(app.appearanceOptions[0].showName && app.appearanceOptions[0].transparency==72);
    CHECK(!app.appearanceOptions[1].showName && app.appearanceOptions[1].transparency==101);
    SendMessageW(h,WM_COMMAND,IDOK,0);
    app.loadLayout();
    CHECK(app.appearanceOptions[0].showName && app.appearanceOptions[0].transparency==72);
    DestroyWindow(h);
    CalibrationEditor cal{app};
    h=dialog(102,CalibrationEditor::proc,&cal);
    CHECK(text(h,416).find(L"OVERLAY ONLY")!=std::wstring::npos);
    SendMessageW(h,WM_COMMAND,403,0);
    CHECK(text(h,402).find(L"1 / 3")!=std::wstring::npos);
    DestroyWindow(h);app.calibrationDialog=nullptr;
    MappingEditor editor{app};
    h=dialog(104,MappingEditor::proc,&editor);
    SetDlgItemTextW(h,606,L"Boost");
    SendDlgItemMessageW(h,609,CB_SETCURSEL,3,0);
    SendDlgItemMessageW(h,610,CB_SETCURSEL,2,0);
    SendDlgItemMessageW(h,607,CB_SETCURSEL,3,0);
    SetDlgItemInt(h,611,1250,FALSE);
    SendMessageW(h,WM_COMMAND,IDOK,0);
    CHECK(text(h,602).find(L"saved")!=std::wstring::npos);
    auto* device=app.lookup(app.assignments[0]);
    CHECK(device->bindings[1+layerSize].duration==1250);
    CHECK(ListView_GetItemCount(editor.table)==137);
    SendDlgItemMessageW(h,621,CB_SETCURSEL,2,0);
    SendMessageW(h,WM_COMMAND,MAKEWPARAM(621,CBN_SELCHANGE),0);
    SendMessageW(h,WM_COMMAND,624,0);
    CHECK(device->defaultMs==500 && app.timing.shared==500);
    SendDlgItemMessageW(h,620,CB_SETCURSEL,1,0);
    SendMessageW(h,WM_COMMAND,MAKEWPARAM(620,CBN_SELCHANGE),0);
    SetDlgItemInt(h,622,900,FALSE);
    SendMessageW(h,WM_COMMAND,624,0);
    CHECK(device->defaultMs==900 && app.timing.effective(1)==500);
    SetDlgItemTextW(h,626,L"boost");
    CHECK(ListView_GetItemCount(editor.table)==1 && editor.rowId(0)==layerSize+1);
    SetDlgItemTextW(h,626,L"button 12");
    CHECK(ListView_GetItemCount(editor.table)==10);
    ListView_SetItemState(editor.table,-1,LVIS_SELECTED,LVIS_SELECTED);
    SendMessageW(h,WM_APP+4,0,0);
    CHECK(!IsWindowEnabled(GetDlgItem(h,606)) && IsWindowEnabled(GetDlgItem(h,632)));
    NMLISTVIEW column{};
    column.hdr.code=LVN_COLUMNCLICK;column.iSubItem=0;
    editor.tableNotification(&column.hdr);
    CHECK(editor.rowId(0)==128 && editor.selectedRows().size()==10);
    SetDlgItemInt(h,631,2000,FALSE);
    SendMessageW(h,WM_COMMAND,632,0);
    CHECK(device->releaseMs(12)==2000 && device->releaseMs(128)==2000 && device->releaseMs(11)==900);
    SendMessageW(h,WM_COMMAND,633,0);
    CHECK(device->releaseMs(12)==900 && device->releaseMs(128)==900);
    SetDlgItemInt(h,631,0,FALSE);
    SendMessageW(h,WM_COMMAND,632,0);
    CHECK(device->releaseMs(12)==0 && device->instant[12]);
    SendMessageW(h,WM_COMMAND,625,0);
    CHECK(device->defaultMs==500 && device->instant[12]);
    CHECK(device->bindings[1+layerSize].duration==1250);
    DestroyWindow(h);app.mappingWindow=nullptr;
    h=dialog(103,profileProc,&app);
    SetDlgItemTextW(h,501,L"Copy");
    SendMessageW(h,WM_COMMAND,502,0);
    CHECK(app.profile==L"Copy" && fs::exists(app.settings));
    DestroyWindow(h);
    h=dialog(103,profileProc,&app);
    SetDlgItemTextW(h,501,L"Renamed");
    SendMessageW(h,WM_COMMAND,503,0);
    CHECK(app.profile==L"Renamed" && !fs::exists(app.fileFor(L"Copy")));
    DestroyWindow(h);
    CHECK(activateProfile(&app,win,L"Default"));
    CHECK(app.lookup(app.assignments[0])->bindings[1+layerSize].duration==1250);
    CHECK(device->defaultMs==500 && device->instant[12]);
    TimingEdit edit(app);
    edit.clearOverrides(1);
    CHECK(edit.commit() && device->releaseMs(12)==500 && !device->instant[12]);
    CHECK(device->bindings[1+layerSize].duration==1250);
    // Answer only our own thread's confirmation for the disposable copy.
    h=dialog(103,profileProc,&app);
    SendDlgItemMessageW(h,500,CB_SETCURSEL,1,0);
    CHECK(text(h,500)==L"Renamed");
    SetTimer(h,998,50,[](HWND parent,UINT,UINT_PTR id,DWORD){
        HWND confirm=GetLastActivePopup(parent);
        if (confirm==parent || GetWindowThreadProcessId(confirm,nullptr)!=GetCurrentThreadId()) {
            confirm=GetActiveWindow();
        }
        wchar_t caption[64]{};
        GetWindowTextW(confirm,caption,64);
        if (GetWindow(confirm,GW_OWNER)==parent && !wcscmp(caption,L"Delete profile")) {
            KillTimer(parent,id);
            PostMessageW(confirm,WM_COMMAND,IDYES,0);
        }
    });
    SendMessageW(h,WM_COMMAND,504,0);
    CHECK(!fs::exists(app.fileFor(L"Renamed")));
    DestroyWindow(h);
    DestroyWindow(win);
    fs::remove(app.defaultFile);
    fs::remove(folder);
}
