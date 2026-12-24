// Copyright (C) 2026 SideQuestMentality
// SPDX-License-Identifier: GPL-2.0-or-later
constexpr UINT trayEvent = WM_APP+20;
const UINT taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
constexpr wchar_t runKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t runEntry[] = L"ControlVisualizer";

bool startEnabled() {
    DWORD size = 0;
    return RegGetValueW(HKEY_CURRENT_USER,runKey,runEntry,RRF_RT_REG_SZ,nullptr,nullptr,&size)==ERROR_SUCCESS;
}

void toggleStartup(HWND window) {
    wchar_t path[MAX_PATH]{};
    DWORD len = GetModuleFileNameW(nullptr,path,MAX_PATH);
    const auto command = L"\""+std::wstring(path)+L"\" --tray";
    if (!len || len>=MAX_PATH || (startEnabled() ?
        RegDeleteKeyValueW(HKEY_CURRENT_USER,runKey,runEntry) :
        RegSetKeyValueW(HKEY_CURRENT_USER,runKey,runEntry,REG_SZ,command.c_str(),
                        DWORD((command.size()+1)*sizeof(wchar_t)))) != ERROR_SUCCESS)
        MessageBoxW(window,L"Could not change the sign-in setting.",L"Sim Control Overlay",MB_ICONERROR);
}

void App::installTray() {
    if (!trayIcon) {
        // A small reticle, generated once. BGRA pixels are fully opaque or transparent.
        DWORD pixels[32*32]{};
        BYTE mask[128]{};
        for (int y=0;y<32;++y) for (int x=0;x<32;++x) {
            const int r = (x-16)*(x-16)+(y-16)*(y-16);
            if (r<=225) pixels[y*32+x] = r<18 ? 0xffffba63 : (r>=135 && r<=190) ||
                abs(x-16)<=1 || abs(y-16)<=1 ? 0xff53e3d1 : 0xff112234;
        }
        ICONINFO ii{};
        ii.fIcon = TRUE;
        ii.hbmColor = CreateBitmap(32,32,1,32,pixels);
        ii.hbmMask = CreateBitmap(32,32,1,1,mask);
        trayIcon = CreateIconIndirect(&ii);
        DeleteObject(ii.hbmColor);
        DeleteObject(ii.hbmMask);
    }
    NOTIFYICONDATAW data{};
    data.cbSize = sizeof(data);
    data.hWnd = mainWindow;
    data.uID = 1;
    data.uFlags = NIF_ICON|NIF_MESSAGE|NIF_TIP;
    data.uCallbackMessage = trayEvent;
    data.hIcon = trayIcon;
    wcscpy_s(data.szTip,L"Sim Control Overlay  |  Right-click for options");
    trayReady = trayIcon && Shell_NotifyIconW(NIM_ADD,&data);
    if (trayIcon) SendMessageW(mainWindow,WM_SETICON,ICON_SMALL,reinterpret_cast<LPARAM>(trayIcon));
}

void App::showDashboard() {
    ShowWindow(mainWindow,SW_RESTORE);
    SetForegroundWindow(mainWindow);
    InvalidateRect(mainWindow,nullptr,FALSE);
}

void App::trayMenu() {
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    AppendMenuW(menu,MF_STRING,1,L"Open Sim Control Overlay");
    auto names = profileNames(this);
    if (assigning<0) {
        HMENU choices = CreatePopupMenu();
        for (unsigned i=0;i<names.size();++i)
            AppendMenuW(choices,names[i]==profile ? MF_CHECKED : MF_STRING,i+100,names[i].c_str());
        AppendMenuW(menu,MF_POPUP,reinterpret_cast<UINT_PTR>(choices),L"Profiles");
        AppendMenuW(menu,MF_STRING,2,paused ? L"Resume visualization" : L"Pause visualization");
    }
    AppendMenuW(menu,startEnabled() ? MF_CHECKED : MF_STRING,3,L"Start with Windows");
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    AppendMenuW(menu,MF_STRING,4,L"Exit Sim Control Overlay");
    POINT mouse{};
    GetCursorPos(&mouse);
    SetForegroundWindow(mainWindow);
    const unsigned id = TrackPopupMenu(menu,TPM_RIGHTBUTTON|TPM_RETURNCMD,mouse.x,mouse.y,0,mainWindow,nullptr);
    DestroyMenu(menu);
    PostMessageW(mainWindow,WM_NULL,0,0);
    if (id==1) showDashboard();
    if (id==2) SendMessageW(mainWindow,WM_KEYDOWN,'P',0);
    if (id==3) toggleStartup(mainWindow);
    if (id==4) PostMessageW(mainWindow,WM_CLOSE,0,0);
    if (id>=100 && id-100<names.size()) activateProfile(this,mainWindow,names[id-100].c_str());
}
