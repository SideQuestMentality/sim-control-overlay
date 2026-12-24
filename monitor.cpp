// Copyright (C) 2026 SideQuestMentality
// SPDX-License-Identifier: GPL-2.0-or-later
#include "input.hpp"

namespace {
struct App : Monitor {
    ComPtr<ID2D1Factory> factory;
    ComPtr<IDWriteFactory> writer;
    struct Styles {
        std::array<Theme,2> selected{};
        std::array<std::array<Appearance,2>,ThemeCount> bank{};

        Styles() {
            for (unsigned theme = 0; theme < ThemeCount; ++theme)
                for (int hand = 0; hand < 2; ++hand)
                    bank[theme][hand] = defaults(hand,Theme(theme));
        }

        Appearance& operator[](int hand) { return bank[selected[hand]][hand]; }
    } styles;
    PanelOptionsPair appearanceOptions{};
    Publisher publisher;

    void editAppearance();
    void calibrate();
    void profiles();
    void profileMenu();
    void mapping();
    std::array<PowerConfig,2> livePower{}, testPower{};
    static constexpr const wchar_t* powerKeys[2]{L"LeftLevers1",L"RightLevers1"};
    bool previewing() const { return testPower[0].model || testPower[1].model; }
    bool animating() const { return demo || previewing(); }
    void stopPreview() { testPower={}; demo=false; previewStyle(); }
    const PowerConfig& view(int i) const {
        return testPower[i].model ? testPower[i] : livePower[i];
    }
    Reading panelReading(int i,ULONGLONG now) {
        auto data=readPower(lookup(assignments[i]),view(i),demo || testPower[i].model,i,now);
        data.options=appearanceOptions[i];
        return data;
    }
    void throttles(int hand,bool pedalMenu=false);
    HWND calibrationDialog = nullptr;
    void previewStyle() {
        dirty = redrawAll = true;
        schedule();
    }
    Canvas dashboard;
    struct OutputWindow {
        HWND handle = nullptr;
        Canvas canvas;
    };
    std::array<OutputWindow,2> outputs;
    bool split = false;
    bool redrawAll = true;
    static constexpr const wchar_t* rowKeys[2]{L"LeftExpanded",L"RightExpanded"};
    bool expanded[2]{};
    unsigned displayMask(int hand) const {
        return visible[hand] | (expanded[hand] ? unsigned(Expanded) : 0u);
    }
    bool outputHidden(int hand) const {
        return assignments[hand].empty() && !demo && !testPower[hand].model;
    }
    StickState outputState(int hand,ULONGLONG now) {
        if (outputHidden(hand)) {
            StickState empty{};
            empty.mask=UnassignedPanel;
            return empty;
        }
        auto state=pack(panelReading(hand,now),displayMask(hand));
        state.appearance=styles[hand];
        state.theme=styles.selected[hand];
        return state;
    }
    int preferredHand() {
        return !lookup(assignments[0]) && lookup(assignments[1]) ? 1 : 0;
    }
    std::wstring controllerName(int hand) {
        auto* d=lookup(assignments[hand]);
        if (!d) return assignments[hand].empty()?L"Unassigned":L"Disconnected";
        return d->name.empty()?L"Controller #"+std::to_wstring(d->number):d->name;
    }
    std::array<unsigned,2> visible{All, All};

    void loadLayout() {
        testPower={};
        livePower={};
        demo=false;
        for(int hand=0;hand<2;++hand) {
            PowerConfig c{};
            if(GetPrivateProfileStructW(L"Overlay",powerKeys[hand],&c,sizeof(c),settings.c_str()) && c.valid())
                livePower[hand]=c;
        }
        appearanceOptions={};
        PanelOptionsPair opts{};
        if(GetPrivateProfileStructW(L"Appearance",L"PanelOptions1",&opts,sizeof(opts),settings.c_str())
           && opts[0].valid() && opts[1].valid()) appearanceOptions=opts;
        styles = Styles{};
        Styles saved;
        if (GetPrivateProfileStructW(L"Appearance",L"Themes1",&saved,sizeof(saved),settings.c_str())) {
            for (auto& selected : saved.selected)
                if (selected >= ThemeCount) selected = Classic;
            for (auto& pair : saved.bank)
                for (auto& style : pair) style.sanitize();
            styles = saved;
        } else {
            auto legacy = styles.bank[Classic];
            if (GetPrivateProfileStructW(L"Appearance",L"Styles1",&legacy,sizeof(legacy),settings.c_str())) {
                for (auto& style : legacy) style.sanitize();
                styles.bank[Classic] = legacy;
            }
        }
        split = GetPrivateProfileIntW(L"Overlay",L"Split",0,settings.c_str()) != 0;
        for (int i = 0; i < 2; ++i) {
            const unsigned mask = GetPrivateProfileIntW(L"Overlay",sides[i],All,settings.c_str()) & All;
            visible[i] = mask ? mask : All;
            expanded[i] = GetPrivateProfileIntW(L"Overlay",rowKeys[i],0,settings.c_str()) != 0;
        }
    }

    void persist(const wchar_t* key, unsigned value) {
        if (settings.empty() || !WritePrivateProfileStringW(L"Overlay",key,
                std::to_wstring(value).c_str(),settings.c_str())) {
            notice = L"Layout active for this session only. Could not write settings.";
        }
    }

    int slot(HWND window) const { return window == outputs[1].handle ? 1 : 0; }

    void closeOutputs() {
        for (auto& out : outputs) {
            if (out.handle) DestroyWindow(out.handle);
        }
    }

    void openOutputs() {
        constexpr const wchar_t* titles[]{L"Sim Control Overlay - Left Stick", L"Sim Control Overlay - Right Stick"};
        RECT area{};
        SystemParametersInfoW(SPI_GETWORKAREA,0,&area,0);
        for (int i = 0; i < (split ? 2 : 1); ++i) {
            const int width = split ? 381 : 736;
            const int left = i ? area.right - width - 12 : area.left + 12;
            HWND window = CreateWindowExW(0,L"CVHudOutput",
                split ? titles[i] : L"Sim Control Overlay - OBS Overlay",WS_OVERLAPPEDWINDOW,
                left,area.bottom-366,width,354,nullptr,nullptr,GetModuleHandleW(nullptr),this);
            if (!window) {
                closeOutputs();
                notice = L"Could not open the OBS output. Try opening it again.";
                return;
            }
            ShowWindow(window,SW_SHOWNOACTIVATE);
        }
    }

    void layout(bool separate) {
        if (split == separate) return;
        const bool reopen = outputs[0].handle != nullptr;
        closeOutputs();
        split = separate;
        notice.clear();
        persist(L"Split",split);
        if (reopen) openOutputs();
        dirty = redrawAll = true;
    }
    bool keyed = false;
    bool timerActive = false;
    bool paused = false, trayReady = false;
    HICON trayIcon = nullptr;
    void trayMenu();
    void showDashboard();
    void installTray();

    enum Action { Setup, Calibrate, Mapping, Style, Preview, Output, Key, Cancel, Retry, Swap, Save };
    struct Button {
        Action action;
        float x, width;
        const wchar_t* title;
    };
    std::vector<DeviceChoice> setupDevices;
    std::optional<decltype(pending)> beforeQuick;
    struct Transfer { int hand; unsigned source, destination; };
    std::optional<Transfer> transfer;
    void requestTransfer(int hand,unsigned source);
    void finishTransfer(bool accept);
    bool offerDemo() const {
        return editingPanels && !transfer && detectingPanel<0 && !assignmentsConfigured &&
               pending[0].empty() && pending[1].empty();
    }
    struct SetupLabel {
        std::wstring name;
        ComPtr<IDWriteTextLayout> layout;
        bool truncated = false;
    };
    std::array<SetupLabel,2> setupLabels;
    void drawSetupName(Canvas& g,int hand,const wchar_t* label,bool disabled);
    int hoverPanel = -1;
    void drawSetup(Canvas& g, ULONGLONG now);
    void setupClick(float x,float y);
    void chooseDevice(int hand);
    void selectDevice(int hand,unsigned number);
    void setupInput();
    void setupHover(int hand);
    bool canSaveSetup();

    std::vector<Button> buttons() const {
        if (assigning >= 0) {
            std::vector<Button> actions{{Cancel,20,130,L"Cancel"},{Retry,162,130,L"Restart"}};
            if (assigning == 2) {
                actions.push_back({Swap,571,155,L"Swap sides"});
                actions.push_back({Save,738,202,L"Save assignments"});
            }
            return actions;
        }
        return {{Setup,16,108,L"Set up"}, {Calibrate,132,144,L"Calibration"},
                {Mapping,284,114,L"Mapping"}, {Style,406,139,L"Appearance"},
                {Preview,553,104,animating() ? L"End demo" : L"Demo"},
                {Key,665,116,keyed ? L"Magenta" : L"Dark BG"},
                {Output,789,155,outputs[0].handle ? L"Close windows" : L"Open windows"}};
    }
    void choices(Canvas& g) {
        constexpr const wchar_t* labels[]{L"X / Y",L"Twist",L"POV",L"Mini",L"Z",L"Buttons"};
        g.box(338,18,141,39,grid,8);
        g.label(writer.Get(),L"Throttles   T",338,26,141,16,paper,true);
        g.box(487,18,121,39,grid,8);
        g.label(writer.Get(),L"Pedals   R",487,26,121,16,paper,true);
        g.box(619,18,324,50,panel,10);
        for (int i = 0; i < 2; ++i) {
            const float start = 16.f + i*474;
            if(pedals(view(i).model)) {
                g.box(start,514,452,37,grid);
                g.label(writer.Get(),L"Change   /   "+std::wstring(powerViews[view(i).model].title),start,522,452,15,paper,true);
                g.caption(writer.Get(),44+i,powerViews[view(i).model].name,start+6,556,440,14,muted,true);
            } else {
            g.label(writer.Get(),L"Button layout",start+6,555,149,14,muted);
            for (int option=0;option<2;++option) {
                const bool active = expanded[i] == bool(option);
                const float left = start+152+option*152;
                g.box(left,554,148,25,active ? grid : panel,5);
                g.label(writer.Get(),option ? L"Expanded" : L"Compact",left,556,148,14,
                        active ? (i ? gold : cyan) : muted,true);
            }
            }
            const bool selected = split == bool(i);
            const float tab = 623.f + i*158;
            if (selected) g.box(tab,22,156,42,paper,8);
            g.label(writer.Get(),i ? L"Split" : L"Combined",tab,31,156,17,selected ? base : muted,true);
            if(pedals(view(i).model)) continue;
            if (view(i).model) {
                g.box(start,514,376,37,grid);
                g.label(writer.Get(),L"Change   /   "+std::wstring(powerViews[view(i).model].title),start,522,376,15,paper,true);
            }
            for (int j = view(i).model ? 5 : 0; j < 6; ++j) {
                const float x = 16.f + i*474 + j*76;
                const bool on = (visible[i] & (1u << j)) != 0;
                g.box(x,514,72,37,on ? (i ? gold : cyan) : panel);
                g.label(writer.Get(),labels[j],x,522,72,15,on ? base : muted,true);
            }
        }
    }

    void click(float x, float y) {
        if (paused) return;
        if (editingPanels) {
            setupClick(x,y);
            schedule();
            return;
        }
        if (assigning < 0 && x>=338 && x<=608 && y>=18 && y<=57) {
            throttles(preferredHand(),x>=487);
        } else if (assigning < 0 && x >= 16 && x <= 312 && y >= 59 && y <= 98) {
            profileMenu();
        } else if (assigning < 0 && y >= 18 && y <= 68 && x >= 619 && x <= 943) {
            layout(x >= 781);
        } else if (assigning < 0 && y >= 514 && y <= 551) {
            const int hand = x >= 490;
            const float offset = x - 16 - hand*474;
            if(pedals(view(hand).model) && offset>=0 && offset<452) {throttles(hand,true);return;}
            if(view(hand).model && offset>=0 && offset<376) { throttles(hand); return; }
            if (offset < 0 || offset >= 452 || fmodf(offset,76) >= 72) return;
            const unsigned mask = visible[hand] ^ (1u << int(offset / 76));
            if (mask || view(hand).model) {
                visible[hand] = mask ? mask : Main;
                notice.clear();
                persist(sides[hand],visible[hand]);
            } else notice = L"Keep at least one instrument visible on each stick.";
            dirty = redrawAll = true;
        } else if (assigning < 0 && y >= 554 && y <= 579) {
            const int hand = x >= 490;
            if(pedals(view(hand).model)) return;
            const float offset = x-168-hand*474;
            if (offset < 0 || offset >= 300 || fmodf(offset,152) >= 148) return;
            expanded[hand] = offset >= 152;
            notice = (visible[hand] & Buttons) ? L"" : L"Enable Buttons to show the selected layout.";
            persist(rowKeys[hand],expanded[hand]);
            dirty = redrawAll = true;
        } else if (y >= 584 && y <= 630) {
            for (const auto& b : buttons()) {
                if (x >= b.x && x <= b.x+b.width) {
                    command(b.action);
                    break;
                }
            }
        }
        schedule();
    }

    void draw(HWND window) {
        const bool stream = window != mainWindow;
        Canvas& g = stream ? outputs[slot(window)].canvas : dashboard;
        g.mono = false;
        const bool transparent = stream && keyed;
        if (!g.start(window,factory.Get(),stream,transparent,stream && split)) return;
        if (!stream && editingPanels) drawSetup(g,GetTickCount64());
        else drawDashboardOrOutput(g,stream,transparent,window);
        if (FAILED(g.target->EndDraw())) {
            g.release();
            dirty = true;
        }
    }

    void drawDashboardOrOutput(Canvas& g,bool stream,bool transparent,HWND window) {
        const bool wizard = assigning >= 0 && !stream;
        if (!stream) {
            std::wstring heading = previewing() ? L"Panel preview" : demo ? L"Demo mode" : L"Sim Control Overlay";
            std::wstring instruction = notice.empty() ?
                L"Choose what to show in OBS. Minimize to the system tray." : notice;
            if (wizard) {
                constexpr const wchar_t* prompts[]{L"1 / 3     Activate the LEFT controller",
                    L"2 / 3     Activate the RIGHT controller",L"3 / 3     Check both controllers"};
                heading = prompts[assigning];
                instruction = assigning == 2 ? L"Move each stick to check its side. Swap if needed, then save." :
                    L"Press a button or move an axis. Keep the other controller still.";
                if (setupDevices.size() < 2) instruction = L"Quick Setup needs two controllers. Press Esc to assign one.";
            }
            g.label(writer.Get(),heading,22,14,920,31,wizard ? (assigning == 1 ? gold : cyan) : paper);
            if (!wizard && previewing()) instruction=L"Simulated panels are marked DEMO in OBS. End demo restores live inputs.";
            if (paused) instruction = L"Output paused   /   Press P to resume before editing";
            if (wizard) g.label(writer.Get(),instruction,24,67,912,17,muted);
            else {
                g.box(16,59,296,39,grid,7);
                g.caption(writer.Get(),40,(L"Profile   /   "+profile).c_str(),29,67,243,16,paper);
                g.line(283,75,289,81,cyan,2);
                g.line(289,81,295,75,cyan,2);
                g.caption(writer.Get(),41,instruction.c_str(),328,68,607,16,muted);
            }
            if (!wizard) choices(g);
            for (const auto& b : buttons()) {
                const bool primary = b.action == Calibrate || b.action == Save;
                g.box(b.x,584,b.width,46,primary ? cyan : grid,9);
                g.label(writer.Get(),b.title,b.x,595,b.width,17,primary ? base : paper,true);
            }
            g.label(writer.Get(),wizard ? L"Esc   Return to controller setup" :
                L"M   Mapping      F2   Setup      F3   Demo      F4   Background      F5   Windows      F6   Layout      F7   Appearance      F8   Calibration      F9   Profiles",22,642,920,13,muted);
        }
        const auto now = GetTickCount64();
        for (int hand = 0; hand < 2; ++hand) {
            if (stream && ((split && slot(window) != hand) || outputHidden(hand))) continue;
            const auto& path = wizard ? pending[hand] : assignments[hand];
            const auto* missing = wizard ? L"Waiting for input" :
                path.empty() ? L"Unassigned" : L"Disconnected";
            drawStick(writer.Get(),g,wizard ? readStick(lookup(path),false,hand,now) : panelReading(hand,now),hand,
                      stream ? 16.f : 114.f,stream,transparent,wizard ? All : displayMask(hand),
                      split,demo,missing,wizard ? defaults(hand) : styles[hand],
                      wizard ? Classic : styles.selected[hand]);
        }
    }

    void command(Action action) {
        switch (action) {
        case Calibrate: calibrate(); break;
        case Mapping: mapping(); break;
        case Style: editAppearance(); break;
        case Setup:
            beforeQuick.reset();
            transfer.reset();
            setupDevices=deviceChoices();
            hoverPanel=-1;
            beginPanelEdit();
            break;
        case Retry:
            if (editingPanels) beforeQuick=pending;
            beginSetup();
            break;
        case Cancel:
            if (transfer) finishTransfer(false);
            else if (editingPanels && detectingPanel>=0) cancelDetection();
            else if (beforeQuick) {
                beginPanelEdit();
                pending=*beforeQuick;
                beforeQuick.reset();
            }
            else cancelSetup();
            break;
        case Swap:
            if (detectingPanel<0) {
                std::swap(pending[0],pending[1]);
                notice.clear();
            }
            break;
        case Save:
            if (canSaveSetup()) {
                save();
                if (assigning<0) { testPower={}; demo=false; }
            }
            break;
        case Preview:
            if (offerDemo()) cancelSetup();
            if(animating()) stopPreview(); else demo=true;
            notice.clear(); break;
        case Key:
            keyed = !keyed;
            if (!settings.empty()) WritePrivateProfileStringW(L"Overlay", L"Magenta",
                keyed ? L"1" : L"0", settings.c_str());
            notice = keyed ? L"OBS Window Capture    /    Add a Color Key filter using magenta (#FF00FF)." :
                             L"Dark background selected for the OBS window.";
            break;
        case Output:
            if (outputs[0].handle) closeOutputs();
            else openOutputs();
            break;
        }
        dirty = redrawAll = true;
    }
    void schedule() {
        if (!paused && !timerActive && (dirty || animating())) {
            timerActive = SetTimer(mainWindow,refreshTimer,16,nullptr) != 0;
        }
    }

    void refresh() {
        bool flashing = false;
        const auto now = GetTickCount64();
        for (auto& entry : devices) {
            for (auto& a : entry.second.actions) {
                if (!a.until) continue;
                if (now < a.until) flashing = true;
                else {
                    a.until = 0;
                    dirty = entry.second.changed = true;
                }
            }
            for (auto& c : entry.second.controls) {
                if (!c.flashUntil) continue;
                if (now < c.flashUntil) flashing = true;
                else {
                    c.flashUntil = 0;
                    if (!c.value.value_or(0)) dirty = entry.second.changed = true;
                }
            }
        }
        if (dirty || animating()) {
            if (calibrationDialog) PostMessageW(calibrationDialog,WM_APP+1,0,0);
            Snapshot frame{};
            frame.demo = demo;
            for (int hand = 0; hand < 2; ++hand) {
                frame.sticks[hand] = outputState(hand,now);
            }
            dirty = !publisher.publish(frame);
            if (IsWindowVisible(mainWindow) && !IsIconic(mainWindow)) InvalidateRect(mainWindow,nullptr,FALSE);
            for (int i = 0; i < 2; ++i) {
                const HWND output = outputs[i].handle;
                if (!output || IsIconic(output)) continue;
                const auto* device = lookup(assignments[i]);
                if (redrawAll || demo || testPower[i].model || !split || (device && device->changed))
                    InvalidateRect(output,nullptr,FALSE);
            }
            for (auto& entry : devices) entry.second.changed = false;
            redrawAll = false;
        }
        if (!dirty && !flashing && !animating()) {
            KillTimer(mainWindow,refreshTimer);
            timerActive = false;
        }
    }
};

#include "setup.inl"

INT_PTR drawSlider(HWND dialog, LPARAM l, Color accent);
INT_PTR dialogBackground(UINT msg, WPARAM w);

struct StyleEditor {
    App& app;
    bool filling = false;
    COLORREF custom[16]{};

    Color& color(int id) {
        auto& style = app.styles[id / 100 - 2];
        if (id % 100 == 0) return style.accent;
        if (id % 100 == 1) return style.lines;
        return style.text;
    }

    static unsigned swapRB(unsigned c) {
        return RGB((c >> 16) & 255,(c >> 8) & 255,c & 255);
    }

    static void refreshSliders(HWND dialog, int hand) {
        for (int field : {3,4,40}) {
            if (HWND track = GetDlgItem(dialog,200+100*hand+field))
                InvalidateRect(track,nullptr,FALSE);
        }
    }

    void fill(HWND dialog, int hand) {
        filling = true;
        const int first = 200 + 100 * hand;
        HWND combo = GetDlgItem(dialog,first+30);
        if (!SendMessageW(combo,CB_GETCOUNT,0,0)) {
            for (auto name : {L"Classic",L"Alpine",L"Night Vector",L"Orbital"})
                SendMessageW(combo,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(name));
        }
        SendMessageW(combo,CB_SETCURSEL,app.styles.selected[hand],0);
        auto& style = app.styles[hand];
        for (int i = 0; i < 3; ++i)
            InvalidateRect(GetDlgItem(dialog,first+i),nullptr,TRUE);
        for (int i = 0; i < 2; ++i) {
            const unsigned value = i ? style.marker : style.stroke;
            SendDlgItemMessageW(dialog,first+3+i,TBM_SETRANGE,FALSE,MAKELPARAM(50,i ? 180 : 250));
            SendDlgItemMessageW(dialog,first+3+i,TBM_SETPOS,FALSE,value);
            SetDlgItemTextW(dialog,first+5+i,(std::to_wstring(value)+L"%").c_str());
        }
        const auto& opts=app.appearanceOptions[hand];
        const unsigned percent=opts.percent(app.styles.selected[hand]);
        SendDlgItemMessageW(dialog,first+40,TBM_SETRANGE,FALSE,MAKELPARAM(0,100));
        SendDlgItemMessageW(dialog,first+40,TBM_SETPOS,FALSE,percent);
        refreshSliders(dialog,hand);
        SetDlgItemTextW(dialog,first+41,(std::to_wstring(percent)+L"%").c_str());
        CheckDlgButton(dialog,first+42,opts.showName?BST_CHECKED:BST_UNCHECKED);
        constexpr int limits[]{20,14,14,9,12,10};
        for (int i = 0; i < 6; ++i) {
            SendDlgItemMessageW(dialog,first+10+i,EM_SETLIMITTEXT,limits[i],0);
            SetDlgItemTextW(dialog,first+10+i,style.labels[i]);
        }
        filling = false;
    }

    static INT_PTR CALLBACK dialogProc(HWND dialog, UINT msg, WPARAM w, LPARAM l) {
        if (msg == WM_INITDIALOG) {
            SetWindowLongPtrW(dialog,DWLP_USER,l);
            auto* editor = reinterpret_cast<StyleEditor*>(l);
            editor->fill(dialog,0);
            editor->fill(dialog,1);
            return TRUE;
        }
        auto* editor = reinterpret_cast<StyleEditor*>(GetWindowLongPtrW(dialog,DWLP_USER));
        if (!editor) return FALSE;
        auto& app = editor->app;
        if (msg == WM_NOTIFY) {
            const int id = int(reinterpret_cast<NMHDR*>(l)->idFrom);
            if (id==203 || id==204 || id==303 || id==304 || id==240 || id==340)
                return drawSlider(dialog,l,app.styles[id/100-2].accent);
        }
        if (editor->filling) return FALSE;
        if (msg == WM_CTLCOLORDLG || msg == WM_CTLCOLORSTATIC || msg == WM_CTLCOLOREDIT)
            return dialogBackground(msg,w);
        if (msg == WM_DRAWITEM) {
            const auto& item = *reinterpret_cast<DRAWITEMSTRUCT*>(l);
            if (item.CtlID < 200 || item.CtlID > 302 || item.CtlID % 100 > 2) return FALSE;
            const auto rgb = editor->color(item.CtlID);
            HBRUSH brush = CreateSolidBrush(swapRB(rgb));
            RECT area = item.rcItem;
            FillRect(item.hDC,&area,brush);
            DeleteObject(brush);
            const auto brightness = 3*((rgb>>16)&255) + 6*((rgb>>8)&255) + (rgb&255);
            SetTextColor(item.hDC,brightness > 1400 ? RGB(0,0,0) : RGB(255,255,255));
            SetBkMode(item.hDC,TRANSPARENT);
            wchar_t hex[10]{};
            swprintf_s(hex,L"#%06X",rgb & 0xffffff);
            DrawTextW(item.hDC,hex,-1,&area,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
            if (item.itemState & ODS_FOCUS) DrawFocusRect(item.hDC,&area);
            return TRUE;
        }
        if (msg == WM_CLOSE) {
            EndDialog(dialog,IDCANCEL);
            return TRUE;
        }
        if (msg != WM_COMMAND && msg != WM_HSCROLL) return FALSE;
        const int id = msg == WM_HSCROLL ? GetDlgCtrlID(reinterpret_cast<HWND>(l)) : LOWORD(w);
        if (id == IDOK || id == IDCANCEL) {
            if (id == IDOK && (!WritePrivateProfileStructW(L"Appearance",L"Themes1",
                    &app.styles,sizeof(app.styles),app.settings.c_str()) ||
                    !WritePrivateProfileStructW(L"Appearance",L"PanelOptions1",&app.appearanceOptions,
                    sizeof(app.appearanceOptions),app.settings.c_str()))) {
                MessageBoxW(dialog,L"Could not save ControlVisualizer.ini. Check folder permissions.",
                            L"Appearance",MB_ICONERROR);
                return TRUE;
            }
            EndDialog(dialog,id);
            return TRUE;
        }
        if (id < 200 || id >= 400) return FALSE;
        const int hand = id / 100 - 2;
        const int field = id % 100;
        auto& style = app.styles[hand];
        if (msg == WM_HSCROLL && (field == 3 || field == 4 || field == 40)) {
            const HWND track = reinterpret_cast<HWND>(l);
            const unsigned value = unsigned(SendMessageW(track,TBM_GETPOS,0,0));
            if (field == 40) app.appearanceOptions[hand].transparency = value;
            else if (field == 3) style.stroke = value;
            else style.marker = value;
            // The custom circle and colored rail extend outside the native thumb's
            // dirty rectangles. Repaint this whole track without a separate erase.
            InvalidateRect(track,nullptr,FALSE);
            SetDlgItemTextW(dialog,id+(field == 40 ? 1 : 2),(std::to_wstring(value)+L"%").c_str());
        } else if(field==42 && HIWORD(w)==BN_CLICKED) {
            app.appearanceOptions[hand].showName=IsDlgButtonChecked(dialog,id)==BST_CHECKED;
        } else if (field < 3 && HIWORD(w) == BN_CLICKED) {
            CHOOSECOLORW choice{sizeof(choice)};
            choice.hwndOwner = dialog;
            choice.rgbResult = swapRB(editor->color(id));
            choice.lpCustColors = editor->custom;
            choice.Flags = CC_FULLOPEN | CC_RGBINIT;
            if (!ChooseColorW(&choice)) return TRUE;
            editor->color(id) = swapRB(choice.rgbResult);
            if (field == 0) refreshSliders(dialog,hand);
            InvalidateRect(GetDlgItem(dialog,id),nullptr,TRUE);
        } else if (field >= 10 && field < 16 && HIWORD(w) == EN_CHANGE) {
            GetDlgItemTextW(dialog,id,style.labels[field-10],21);
        } else if (field == 20 && HIWORD(w) == BN_CLICKED) {
            style = defaults(hand,app.styles.selected[hand]);
            app.appearanceOptions[hand]={};
            editor->fill(dialog,hand);
        } else if (field == 30 && HIWORD(w) == CBN_SELCHANGE) {
            const auto selection = SendDlgItemMessageW(dialog,id,CB_GETCURSEL,0,0);
            if (selection < 0 || selection >= ThemeCount) return FALSE;
            app.styles.selected[hand] = Theme(selection);
            editor->fill(dialog,hand);
        } else return FALSE;
        app.previewStyle();
        return TRUE;
    }
};

void App::editAppearance() {
    const auto previous = styles;
    const auto priorOptions=appearanceOptions;
    StyleEditor editor{*this};
    const auto result = DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(101),mainWindow,
                                        StyleEditor::dialogProc,reinterpret_cast<LPARAM>(&editor));
    if (result != IDOK) {styles = previous;appearanceOptions=priorOptions;}
    if (result == -1) notice = L"Could not open the appearance editor.";
    previewStyle();
}

#include "configuration.inl"
#include "mapping.inl"
#include "power-editor.inl"
#include "tray.inl"

LRESULT CALLBACK procedure(HWND window, UINT msg, WPARAM key, LPARAM param) {
    if (msg == WM_NCCREATE) {
        auto* app = static_cast<App*>(reinterpret_cast<CREATESTRUCTW*>(param)->lpCreateParams);
        SetWindowLongPtrW(window,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(app));
        if (!app->mainWindow) app->mainWindow = window;
        else app->outputs[app->outputs[0].handle ? 1 : 0].handle = window;
    }
    auto* app = reinterpret_cast<App*>(GetWindowLongPtrW(window,GWLP_USERDATA));
    if (!app) return DefWindowProcW(window,msg,key,param);
    const bool main = window == app->mainWindow;
    if (main && msg == taskbarCreated && taskbarCreated) {
        app->trayReady = false;
        app->installTray();
        if (!app->trayReady) app->showDashboard();
        return 0;
    }
    switch (msg) {
    case trayEvent:
        if (!main || !IsWindowEnabled(window)) return 0;
        if (param==WM_LBUTTONUP) app->showDashboard();
        else if (param==WM_RBUTTONUP || param==WM_CONTEXTMENU) app->trayMenu();
        return 0;
    case WM_CREATE:
        if (main) {
            RAWINPUTDEVICE registrations[]{{1,4,inputFlags,window},{1,5,inputFlags,window},{1,8,inputFlags,window}};
            if (!RegisterRawInputDevices(registrations,3,sizeof(RAWINPUTDEVICE))) return -1;
            app->enumerate();
            app->installTray();
            if (!app->assignmentsConfigured) app->command(App::Setup);
        }
        return 0;
    case WM_GETMINMAXINFO:
        reinterpret_cast<MINMAXINFO*>(param)->ptMinTrackSize = main ? POINT{740,510} : POINT{350,190};
        return 0;
    case WM_ERASEBKGND: return 1;
    case WM_SIZE: {
        auto& g = main ? app->dashboard : app->outputs[app->slot(window)].canvas;
        if (main && key==SIZE_MINIMIZED && app->trayReady) {
            ShowWindow(window,SW_HIDE);
            app->dashboard.release();
        }
        if (key != SIZE_MINIMIZED) {
            if (g.target && FAILED(g.hwndTarget->Resize(SizeU(LOWORD(param),HIWORD(param))))) g.release();
            InvalidateRect(window,nullptr,FALSE);
        }
        return 0;
    }
    case WM_PAINT: {
        PAINTSTRUCT paint{};
        BeginPaint(window,&paint);
        app->draw(window);
        EndPaint(window,&paint);
        app->schedule();
        return 0;
    }
    case WM_MOUSEMOVE:
        if (main && app->editingPanels) {
            const auto& g=app->dashboard;
            const float x=(short(LOWORD(param))-g.dx)/g.scale;
            const float y=(short(HIWORD(param))-g.dy)/g.scale;
            const int hand=x>=490;
            const float offset=x-16-hand*474;
            app->setupHover(y>=502 && y<=546 && offset>=0 && offset<262 ? hand : -1);
        }
        break;
    case WM_MOUSELEAVE:
        if (main) app->setupHover(-1);
        break;
    case WM_LBUTTONUP:
        if (main) {
            const auto& g = app->dashboard;
            const float x = (short(LOWORD(param))-g.dx)/g.scale;
            const float y = (short(HIWORD(param))-g.dy)/g.scale;
            app->click(x,y);
        }
        return 0;
    case WM_KEYDOWN:
        if (main && !(param & (1L<<30))) {
            if (app->paused && key != 'P') return 0;
            if (app->assigning >= 0) {
                if (key == VK_ESCAPE) app->command(App::Cancel);
                if (key == VK_F3 && app->offerDemo()) app->command(App::Preview);
                if (key == VK_RETURN && app->assigning == 2) app->command(App::Save);
            } else if (key == 'P') {
                app->paused = !app->paused;
                if (app->paused) {
                    KillTimer(window,refreshTimer);
                    app->timerActive = false;
                }
                app->dirty = app->redrawAll = true;
                InvalidateRect(window,nullptr,FALSE);
            } else if (key == 'R') {
                app->throttles(app->preferredHand(),true);
            } else if (key == 'T') {
                app->throttles(app->preferredHand());
            } else if (key == 'M') {
                app->mapping();
            } else if (key == VK_F8) {
                app->calibrate();
            } else if (key == VK_F9) {
                app->profiles();
            } else if (key == VK_F7) {
                app->editAppearance();
            } else if (key == VK_F6) {
                app->layout(!app->split);
            } else if (key >= VK_F2 && key <= VK_F5) {
                constexpr App::Action shortcuts[]{App::Setup,App::Preview,App::Key,App::Output};
                app->command(shortcuts[key-VK_F2]);
            }
            app->schedule();
        }
        return 0;
    case WM_INPUT:
        app->input(reinterpret_cast<HRAWINPUT>(param));
        app->setupInput();
        app->schedule();
        break;
    case WM_INPUT_DEVICE_CHANGE:
        if (key == GIDC_ARRIVAL) app->add(reinterpret_cast<HANDLE>(param));
        if (key == GIDC_REMOVAL) app->devices.erase(reinterpret_cast<HANDLE>(param));
        if (app->mappingWindow) PostMessageW(app->mappingWindow,WM_APP+3,0,0);
        if (app->transfer) app->finishTransfer(false);
        if (app->assigning>=0) app->setupDevices=app->deviceChoices();
        if (app->assigning >= 0 && !app->editingPanels && !app->pendingValid()) app->beginSetup();
        app->dirty = app->redrawAll = true;
        app->schedule();
        return 0;
    case WM_TIMER: if (!app->paused) app->refresh(); return 0;
    case WM_CLOSE:
        if (main) DestroyWindow(window);
        else app->closeOutputs();
        return 0;
    case WM_DESTROY:
        if (main) {
            NOTIFYICONDATAW icon{};
            icon.cbSize = sizeof(icon);
            icon.hWnd = window;
            icon.uID = 1;
            Shell_NotifyIconW(NIM_DELETE,&icon);
            if (app->trayIcon) DestroyIcon(app->trayIcon);
            app->closeOutputs();
            PostQuitMessage(0);
        } else {
            auto& output = app->outputs[app->slot(window)];
            output.canvas.release();
            output.handle = nullptr;
            app->dirty = app->redrawAll = true;
            app->schedule();
        }
        return 0;
    }
    return DefWindowProcW(window,msg,key,param);
}
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR args, int show) {
    SetProcessDPIAware();
    INITCOMMONCONTROLSEX controls{sizeof(controls),ICC_BAR_CLASSES|ICC_LISTVIEW_CLASSES};
    InitCommonControlsEx(&controls);
#ifdef CV_ISOLATED_TEST
    HANDLE singleton = nullptr;
#else
    HANDLE singleton = CreateMutexW(nullptr,FALSE,L"Local\\ControlVisualizer.HUD.22");
    if (singleton && GetLastError()==ERROR_ALREADY_EXISTS) {
        if (HWND existing = FindWindowW(L"CVHudDashboard",L"Sim Control Overlay - Dashboard"))
            PostMessageW(existing,trayEvent,1,WM_LBUTTONUP);
        CloseHandle(singleton);
        return 0;
    }
#endif
    App app;
    std::wstring warning;
    if (!app.load(warning)) {
        const auto message = L"Could not prepare profiles. Check folder permissions and available space, then try again. Original profiles were preserved.\n" + app.defaultFile;
        MessageBoxW(nullptr,message.c_str(),L"Sim Control Overlay",MB_ICONERROR);
        return 1;
    }
    if (!warning.empty()) MessageBoxW(nullptr,warning.c_str(),L"Sim Control Overlay",MB_ICONWARNING);
    app.loadLayout();
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,app.factory.GetAddressOf())) ||
        FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),
            reinterpret_cast<IUnknown**>(app.writer.GetAddressOf())))) return 1;
    WNDCLASSW type{};
    type.lpfnWndProc = procedure;
    type.hInstance = instance;
    type.hCursor = LoadCursorW(nullptr,IDC_ARROW);
    type.lpszClassName = L"CVHudOutput";
    if (!RegisterClassW(&type)) return 1;
    type.lpszClassName = L"CVHudDashboard";
    if (!RegisterClassW(&type)) return 1;
    HWND window = CreateWindowExW(0,type.lpszClassName,L"Sim Control Overlay - Dashboard",
        WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,976,719,nullptr,nullptr,instance,&app);
    if (!window) {
        MessageBoxW(nullptr,L"Unable to start the Raw Input monitor.",L"Sim Control Overlay",MB_ICONERROR);
        return 1;
    }
    if (wcscmp(args,L"--tray") || !app.trayReady || app.assigning>=0) ShowWindow(window,show);
    app.schedule();
    app.keyed = GetPrivateProfileIntW(L"Overlay", L"Magenta", 0, app.settings.c_str()) != 0;
    if (wcscmp(args,L"--obs") == 0) {
        app.keyed = true;
        app.command(App::Output);
    } else if (wcscmp(args,L"--overlay") == 0) app.command(App::Output);
    MSG message{};
    BOOL result;
    while ((result = GetMessageW(&message,nullptr,0,0)) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    if (singleton) CloseHandle(singleton);
    return result == -1 ? 1 : 0;
}










