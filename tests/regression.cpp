// Copyright (C) 2026 SideQuestMentality
// SPDX-License-Identifier: GPL-2.0-or-later
// White-box dashboard tests, linked only in the optional console test executable.
#include "../monitor.cpp"
#include "../tools/scenario.hpp"
#include <iostream>
using namespace cvtest;
#define CHECK(expr) require(bool(expr),#expr)

struct Results {
    unsigned failed=0,total=0;
    std::ofstream report;
    explicit Results(const fs::path& file):report(file) {
        CHECK(report);
        report<<"{\n  \"schema\":1,\n  \"scope\":\"decoded HID simulation and application regression\","
            "\n  \"physicalInputReplay\":false,\n  \"cases\":[\n";
    }
    template<class F> void test(const std::string& name,F run) {
        if (total++) report<<",\n";
        report<<"    {\"case\":"<<std::quoted(name);
        try {
            run();
            report<<",\"result\":\"pass\"}";
            std::cout<<"PASS "<<name<<"\n";
        } catch(const std::exception& e) {
            ++failed;
            report<<",\"result\":\"fail\"}";
            std::cerr<<"FAIL "<<name<<" "<<e.what()<<"\n";
        }
    }
    int finish() {
        report<<"\n  ],\n  \"total\":"<<total<<", \"failed\":"<<failed<<"\n}\n";
        report.close();
        CHECK(report);
        return failed ? 1 : 0;
    }
};

void reference(const fs::path& file,int side) {
    Rig r;
    auto& d=r.attach(side,file);
    CHECK(d.vendor==8989 && d.product==unsigned(513-side) && d.reportBytes==64);
    CHECK(d.controls.size()==137 && d.reportButtons[1].size()==128);
    const unsigned s=unsigned(side);
    r.apply({0,s,1,{{136,8}}});
    for(unsigned i=0;i<6;++i) {
        const int high=i<2?4095:i<4?2047:1023;
        for(int val:{0,high/2,high}) {
            r.apply({0,s,1,{{i,val}}});
            CHECK(d.raw[i] && std::abs(*d.raw[i]-float(val)/high)<.00001f);
            CHECK(d.channel(1,USHORT(i))->value==val);
        }
    }
    for(int point=0;point<=8;++point) {
        r.apply({0,s,1,{{136,point}}});
        CHECK(readStick(&d,false,side,0).hat==(point==8?-1:point));
    }
    for(unsigned id=1;id<=128;++id) {
        const ULONGLONG t=id*200;
        r.apply({t,s,1,{{id+7,1}}});
        CHECK(readStick(&d,false,side,t).buttons==std::vector<unsigned>{id});
        r.apply({t+1,s,1,{}});
        CHECK(!d.down[id] && readStick(&d,false,side,t+89).buttons.size()==1);
        CHECK(readStick(&d,false,side,t+90).buttons.empty());
    }
    std::cout<<summary(d)<<"\n";
}

void portable(const fs::path& folder) {
    App app;
    app.settings=(folder/L"local.ini").wstring();
    app.assignments={L"Simulated-L",L"Simulated-R"};
    app.expanded[1]=true;
    app.split=true;
    app.livePower[1].model=3;app.livePower[1].channels[2]=4;app.livePower[1].invert=2;
    app.visible[0]=Buttons;
    app.styles.selected[1]=NightVector;
    app.styles[1].accent=0x123456;
    Bindings map{};
    map[1].mode=1; map[1].icon=3;
    wcscpy_s(map[1].label.data(),17,L"Gear");
    map[1+layerSize].modifier=3;
    map[1+layerSize].mode=3;
    map[1+layerSize].duration=2000;
    wcscpy_s(map[1+layerSize].label.data(),17,L"Lock");
    CHECK(WritePrivateProfileStructW(L"Simulated-R",L"Bindings2",&map,sizeof(map),app.settings.c_str()));
    auto share=(folder/L"shared.cvp").wstring(), dest=(folder/L"import.ini").wstring();
    app.timing.shared=650;
    app.timing.side[0]=0;
    InstantFlags flags{};
    flags[7]=1;
    CHECK(WritePrivateProfileStructW(L"Simulated-R",L"Instant1",&flags,sizeof(flags),app.settings.c_str()));
    app.appearanceOptions[0]={67,1};
    app.appearanceOptions[1]={0,0};
    CHECK(exportDisplay(app,share.c_str()));
    CHECK(!exportDisplay(app,share.c_str()));
    app.appearanceOptions={};
    app.timing={};
    CHECK(WritePrivateProfileStringW(L"Simulated-R",L"Instant1",nullptr,app.settings.c_str()));
    app.livePower={};
    const auto classic=(folder/L"classic.cvp").wstring();
    CHECK(exportDisplay(app,classic.c_str()) && fs::file_size(classic)==sizeof(PortableProfile));
    CHECK(importDisplay(app,classic.c_str(),classic+L".ini"));
    fs::remove(classic);fs::remove(classic+L".ini");
    app.assignments[1]=L"Other-R";
    calibration::Settings tuned{};
    tuned[0].inner=13;
    CHECK(WritePrivateProfileStructW(L"Other-R",L"Calibration1",&tuned,sizeof(tuned),app.settings.c_str()));
    CHECK(importDisplay(app,share.c_str(),dest));
    CHECK(!importDisplay(app,share.c_str(),dest));
    CHECK(!importDisplay(app,app.settings.c_str(),dest+L".bad"));
    Device d; d.path=app.assignments[1]; d.loadBindings(dest); d.loadTuning(dest);
    CHECK(d.tuning[0].inner==13 && d.bindings[1].icon==3 && d.bindings[1+layerSize].duration==2000);
    app.settings=dest; app.loadLayout();
    app.readAssignments();
    CHECK(app.timing.effective(0)==0 && app.timing.effective(1)==650 && d.instant[7]);
    CHECK(app.livePower[1].model==3 && app.livePower[1].channels[2]==4 && app.livePower[1].invert==2);
    CHECK(app.appearanceOptions[0].showName && app.appearanceOptions[0].transparency==67 && !app.appearanceOptions[1].showName);
    CHECK(app.split && !app.expanded[0] && app.expanded[1] && app.visible[0]==Buttons);
    CHECK(app.styles.selected[1]==NightVector && app.styles[1].accent==0x123456);
    std::array<LegacyBinding,layerSize> old{};
    wcscpy_s(old[1].label.data(),17,L"Trigger");
    CHECK(WritePrivateProfileStructW(L"Legacy",L"Bindings1",&old,sizeof(old),dest.c_str()));
    d.path=L"Legacy"; d.loadBindings(dest);
    CHECK(!wcscmp(d.bindings[1].label.data(),L"Trigger"));
}

#include "desktop.inl"
#include "storage.inl"
#include "assignments.inl"
#include "detection.inl"
#include "setup.inl"

// Exercise the real Appearance controls on a memory bitmap, without showing
// the dialog, starting a preview timer, or opening a profile.
void appearanceSliders() {
    INITCOMMONCONTROLSEX bars{sizeof(bars),ICC_BAR_CLASSES};
    CHECK(InitCommonControlsEx(&bars));
    App app;
    app.paused=true;
    StyleEditor editor{app};
    HWND dialog=CreateDialogParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(101),nullptr,
        StyleEditor::dialogProc,reinterpret_cast<LPARAM>(&editor));
    struct DialogGuard {
        HWND window;
        ~DialogGuard() { if (window) DestroyWindow(window); }
    } guard{dialog};
    CHECK(dialog && !IsWindowVisible(dialog));
    for (int hand : {0,1}) {
        const int id=240+100*hand;
        HWND track=GetDlgItem(dialog,id);
        RECT area{};
        CHECK(GetClientRect(track,&area));
        struct Surface {
            HDC dc;
            HBITMAP bitmap;
            ~Surface() { DeleteDC(dc); DeleteObject(bitmap); }
        } surface{CreateCompatibleDC(nullptr),CreateBitmap(area.right,area.bottom,1,32,nullptr)};
        const auto dc=surface.dc;
        CHECK(dc && surface.bitmap && SelectObject(dc,surface.bitmap));
        const auto other=app.appearanceOptions[1-hand].transparency;
        for (unsigned p : {0u,1u,50u,99u,100u,5u,95u,0u}) {
            SendMessageW(track,TBM_SETPOS,TRUE,p);
            SendMessageW(dialog,WM_HSCROLL,MAKEWPARAM(TB_THUMBTRACK,p),reinterpret_cast<LPARAM>(track));
            wchar_t label[16]{};
            GetDlgItemTextW(dialog,id+1,label,16);
            CHECK(label==std::to_wstring(p)+L"%");
            CHECK(app.appearanceOptions[hand].transparency==p);
            CHECK(app.appearanceOptions[1-hand].transparency==other);
            NMCUSTOMDRAW draw{};
            draw.hdr={track,UINT_PTR(id),NM_CUSTOMDRAW};
            draw.dwDrawStage=CDDS_PREPAINT;
            draw.hdc=dc;
            draw.rc=area;
            // Windows may also request a paint while a theme is being filled.
            editor.filling=(p==100);
            CHECK(SendMessageW(dialog,WM_NOTIFY,id,reinterpret_cast<LPARAM>(&draw))==CDRF_SKIPDEFAULT);
            editor.filling=false;
            RECT thumb{};
            SendMessageW(track,TBM_GETTHUMBRECT,0,reinterpret_cast<LPARAM>(&thumb));
            const int x=(thumb.left+thumb.right)/2, y=area.bottom/2;
            CHECK(GetPixel(dc,x,y+5)==StyleEditor::swapRB(app.styles[hand].accent));
            if (!p) CHECK(GetPixel(dc,area.right/2,y)==StyleEditor::swapRB(grid));
            if (p==100) CHECK(GetPixel(dc,area.right/2,y)==StyleEditor::swapRB(app.styles[hand].accent));
        }
    }
}

int wmain(int argc,wchar_t** argv) try {
    require(argc==3 || (argc==4 && std::wstring(argv[3])==L"--desktop"),"CVTests SOURCE_ROOT REPORT.json [--desktop]");
    fs::path root=fs::absolute(argv[1]), left=root/"devices/vkb-left.cvdevice",right=root/"devices/vkb-right.cvdevice";
    Results results(argv[2]);
    results.test("VKB NXT L 231D:0201 - six axes, POV, 128 advertised slots",[&]{reference(left,0);});
    results.test("VKB NXT R 231D:0200 - six axes, POV, 128 advertised slots",[&]{reference(right,1);});
    constexpr const char* files[]{"x56","twcs","bravo","boeing","airbus"};
    constexpr unsigned levers[]{2,1,6,3,2}, axes[]{4,5,6,3,2};
    for(unsigned n=0;n<5;++n) results.test(std::string("Throttle ")+files[n],[&] {
        Rig rig;
        auto& d=rig.attach(0,root/"devices"/(std::string(files[n])+".cvdevice"));
        PowerConfig cfg{n+1};
        CHECK(d.name==powerViews[n+1].name && !d.vendor && !d.product);
        CHECK(powerViews[n+1].levers==levers[n] && powerViews[n+1].axes==axes[n]);
        CHECK(!readPower(nullptr,cfg,false,0,0).name.size());
        Frame neutral{0,0,1,{}};
        for(unsigned i=0;i<axes[n];++i) neutral.entries.emplace_back(i,0);
        rig.apply(neutral);
        for(unsigned i=0;i<axes[n];++i) {
            rig.apply({1,0,1,{{i,65535},{8,1},{9,1}}});
            auto live=readPower(&d,cfg,false,0,1);
            auto data=unpack(pack(live,All));
            CHECK(data.model==n+1 && !data.simulation && data.buttons.size()==2);
            for(unsigned j=0;j<axes[n];++j) CHECK(data.axes[j]==(i==j?1.f:0.f));
            rig.apply({1,0,1,{{i,0}}});
        }
        cfg.channels[0]=2;cfg.invert=1;
        rig.apply({2,0,1,{{1,16384}}});
        CHECK(std::abs(*readPower(&d,cfg,false,0,100).axes[0]-.75f)<.0001f);
        cfg.channels[0]=41000;
        CHECK(!readPower(&d,cfg,false,0,100).axes[0]);
        if(n==1) {
            rig.apply({3,0,1,{{7,6}}});
            CHECK(readPower(&d,cfg,false,0,3).hat==6);
        }
        for(auto& step:sweep(rig)) {
            step.ms+=500;
            rig.apply(step);
            auto projected=readPower(&d,PowerConfig{n+1},false,1,step.ms);
            CHECK(projected.axes[0] && *projected.axes[0]>=0 && *projected.axes[0]<=1);
        }
        auto demo=unpack(pack(readPower(nullptr,cfg,true,0,0),All));
        CHECK(demo.simulation && demo.model==n+1);
        for(unsigned i=0;i<axes[n];++i) CHECK(demo.axes[i]!=readPower(nullptr,cfg,true,0,370).axes[i]);
    });
    for(unsigned model=12;model<=13;++model) {
        const std::string id=model==12?"tfrp":"logitech-pedals";
        results.test("Pedals "+id,[&] {
            Rig r;
            auto& d=r.attach(0,root/"devices"/(id+".cvdevice"));
            CHECK(d.name==powerViews[model].name && !d.vendor && !d.product);
            auto& stick=r.attach(1,left);
            r.apply({0,1,1,{{0,1234}}});
            const unsigned rud=model==12?2:0, l=model==12?0:1, b=model==12?1:2;
            const int low=model==12?0:-32768, high=model==12?65535:32767, brake=model==12?65535:1023;
            PowerConfig config{model};
            for(int k=0;k<=4;++k) for(int a=0;a<=2;++a) for(int c=0;c<=2;++c) {
                r.apply({1,0,1,{{rud,low+(high-low)*k/4},{l,brake*a/2},{b,brake*c/2}}});
                auto live=readPower(&d,config,false,0,1);
                live.options={55,1};
                auto reading=unpack(pack(live,All));
                CHECK(reading.model==model && reading.name==d.name && reading.options.transparency==55);
                CHECK(std::abs(*reading.axes[0]-k*.25f)<.001f);
                CHECK(std::abs(*reading.axes[1]-a*.5f)<.001f && std::abs(*reading.axes[2]-c*.5f)<.001f);
                CHECK(stick.counts[0]==1234 && !reading.simulation);
            }
            config.invert=7;
            auto inverted=readPower(&d,config,false,0,2);
            CHECK(inverted.axes[0]==0 && inverted.axes[1]==0 && inverted.axes[2]==0);
            CHECK(pack(inverted,All).name[0]==0);
            config.channels[1]=rud+1;
            r.apply({3,0,1,{{rud,low}}});
            CHECK(readPower(&d,config,false,0,3).axes[1]==1);
            r.disconnect(0);
            CHECK(readPower(nullptr,config,false,0,4).name.empty() && stick.counts[0]==1234);
            for(unsigned variant:{model,14u,15u}) {
                auto rest=readPower(nullptr,PowerConfig{variant},true,0,0);
                CHECK(rest.simulation && rest.axes[0]==.5f);
                CHECK(bool(rest.axes[1])==(variant!=15));
                auto deflected=readPower(nullptr,PowerConfig{variant},true,0,3000);
                CHECK(deflected.axes[0]==1);
                if(variant!=15) CHECK(*deflected.axes[1]>.6f && *deflected.axes[2]>.6f);
            }
        });
    }
    results.test("Release inheritance, explicit zero and 90 ms minimum",[&] {
        Rig r;auto& a=r.attach(0,left);auto& b=r.attach(1,right);
        auto& m=r.monitor;
        m.assignments={a.path,b.path};
        m.timing.set(0,500);m.timing.set(1,1200);m.timing.set(3,750);m.syncTiming();
        CHECK(a.defaultMs==1200 && b.defaultMs==750);
        a.bindings[1].duration=400;
        CHECK(setDurations(a.bindings,a.instant,{3},0)==1);
        r.apply({0,0,1,{}});r.apply({0,1,1,{}});
        r.apply({100,0,1,{{8,1},{9,1},{10,1}}});r.apply({100,1,1,{{8,1}}});
        r.apply({110,0,1,{}});r.apply({110,1,1,{}});
        CHECK(a.actions[1].until==510 && a.actions[2].until==1310 && a.actions[3].until==190);
        CHECK(b.actions[1].until==860);
        CHECK(readStick(&a,false,0,189).buttons.size()==3);
        CHECK(readStick(&a,false,0,190).buttons.size()==2);
        CHECK(readStick(&a,false,0,510).buttons.size()==1 && readStick(&a,false,0,1310).buttons.empty());
        m.timing.set(1,ReleaseDefaults::inherit);m.syncTiming();
        CHECK(a.releaseMs(2)==750 && a.releaseMs(3)==0 && a.releaseMs(1)==400);
        m.timing.set(2,250);m.timing.set(0,10000);m.syncTiming();
        CHECK(a.releaseMs(2)==10000 && b.releaseMs(2)==10000);
        CHECK(!setDurations(a.bindings,a.instant,{1},10001) && a.releaseMs(1)==400);
    });
    results.test("Bulk edits preserve icons, modifiers, pulse, toggle and hidden inputs",[&] {
        Rig r;auto& d=r.attach(0,right);
        auto& bindings=d.bindings;
        bindings[1].mode=1;bindings[2].mode=2;bindings[3].mode=3;bindings[3].duration=320;
        auto& chord=bindings[layerSize+1];chord.modifier=3;chord.icon=2;
        wcscpy_s(chord.label.data(),17,L"Missile");
        wcscpy_s(bindings[129].label.data(),17,L"POV");
        std::vector<unsigned> ids{1,2,3,4,layerSize+1,129,130};
        CHECK(setDurations(bindings,d.instant,ids,800)==3);
        CHECK(bindings[3].duration==320 && !bindings[1].duration && !bindings[2].duration);
        CHECK(chord.modifier==3 && chord.icon==2 && !wcscmp(chord.label.data(),L"Missile"));
        r.apply({0,0,1,{{136,8}}});
        r.apply({100,0,1,{{8,1},{10,1},{136,0}}});r.apply({130,0,1,{{136,8}}});
        CHECK(d.actions[layerSize+1].until==930 && d.actions[129].until==930 && d.actions[3].until==420);
        CHECK(setDurations(bindings,d.instant,ids,ReleaseDefaults::inherit)==3);
        CHECK(!chord.duration && !d.instant[4] && bindings[3].duration==320);
    });
    results.test("Dual reference trace and independent releases",[&] {
        Rig r;auto& a=r.attach(0,left);auto& b=r.attach(1,right);
        std::ifstream trace(root/"tests/reference.trace");
        std::string line;int n=0;
        while(std::getline(trace,line)) if (!line.empty() && line[0]!='#') {
            r.apply(parseFrame(line));++n;
            if (n==4) CHECK(a.down[1] && b.down[1] && b.down[3] && a.raw[0]==0 && b.raw[0]==1);
            if (n==5) CHECK(!a.down[1] && b.down[1]);
        }
        CHECK(n==6 && !b.down[1] && !b.down[3]);
    });
    results.test("Three devices, signed axes, duplicate sliders, two hats, report isolation",[&] {
        Rig r;r.attach(0,left);r.attach(1,right);auto& d=r.attach(2,root/"tests/multi-report.cvdevice");
        r.apply({0,2,1,{{0,-32768},{8,3},{10,1}}});
        r.apply({1,2,2,{{6,0},{7,4095},{9,7},{11,1}}});
        CHECK(d.raw[0]==0 && d.channel(2,6)->normalized==0 && d.channel(2,7)->normalized==1);
        CHECK(d.channel(1,8)->value==3 && d.channel(2,9)->value==7 && !d.channel(1,9));
        r.apply({2,2,1,{{0,32767}}});
        CHECK(d.raw[0]==1 && !d.down[1] && d.down[2]);
    });
    results.test("Assignment wizard, identical devices, ambiguity and reconnect",[&] {
        Rig r; auto& a=r.attach(0,left);auto& b=r.attach(1,left);
        r.apply({0,0,1,{}});r.apply({0,1,1,{}});
        r.monitor.beginSetup();
        r.apply({1,0,1,{{8,1}}});r.apply({2,1,1,{{8,1}}});
        CHECK(r.monitor.assigning==2 && r.monitor.pending[0]==a.path && r.monitor.pending[1]==b.path);
        auto old=a.number;
        r.disconnect(0);
        CHECK(!r.monitor.lookup(L"Simulation-0") && b.down[1]);
        auto& c=r.attach(0,left);
        CHECK(c.number!=old && !c.down[1] && r.monitor.lookup(c.path)==&c);
        c.path=b.path; CHECK(!r.monitor.lookup(b.path));
    });
    results.test("Press to bind, modifier, icon, timer restart, toggle and hidden",[&] {
        Rig r;auto& d=r.attach(0,left);r.attach(1,right);
        auto& m=r.monitor;
        auto show=[&](ULONGLONG t){return unpack(pack(readStick(&d,false,0,t),All));};
        r.apply({0,0,1,{}});r.apply({0,1,1,{}});
        m.listenDevice=d.number;m.listenWindow=HWND_MESSAGE;
        r.apply({1,1,1,{{8,1}}});CHECK(m.listenDevice==d.number);
        auto& b=d.bindings[1+layerSize];
        b.modifier=3;b.mode=3;b.icon=4;b.duration=2000;
        wcscpy_s(b.label.data(),17,L"Lock");
        d.bindings[3].mode=2;
        r.apply({10,0,1,{{8,1},{10,1}}});
        CHECK(!m.listenDevice && show(10).buttons.size()==1 && !wcscmp(show(10).actions[0].data(),L"\u2605 Lock"));
        r.apply({50,0,1,{{10,1}}});r.apply({300,0,1,{{10,1},{8,1}}});
        CHECK(show(2299).buttons.size()==1 && show(2300).buttons.empty());
        r.apply({2400,0,1,{}});
        d.bindings[1].mode=1;
        r.apply({2500,0,1,{{8,1}}});r.apply({2501,0,1,{{8,1}}});
        r.apply({2600,0,1,{}});CHECK(show(3000).buttons.size()==1);
        r.apply({3100,0,1,{{8,1}}});CHECK(show(3100).buttons.empty());
        r.apply({3200,0,1,{}}); d.bindings[1].mode=0; d.bindings[1].duration=1500;
        r.apply({3300,0,1,{{8,1}}});r.apply({3600,0,1,{}});
        CHECK(show(5099).buttons.size()==1 && show(5100).buttons.empty());
    });
    results.test("Sweep calibration, throttle, inversion and raw preservation",[&] {
        Rig r;auto& d=r.attach(0,left);
        r.apply({0,0,1,{{0,2000},{3,0}}});
        calibration::Sweep capture;capture.begin(d.raw);d.capture=&capture;
        r.apply({1,0,1,{{0,100},{3,2000}}});r.apply({2,0,1,{{0,3900}}});
        CHECK(capture.apply(d.tuning)==9);
        d.tuning[0].inverted=1;d.tuning[0].inner=5;d.tuning[0].outer=4;d.tuning[0].exponent=130;
        auto output=readStick(&d,false,0,2);
        CHECK(output.axes[0]==0 && output.axes[3]==1 && d.counts[0]==3900);
        r.apply({3,0,1,{{0,2000}}});CHECK(readStick(&d,false,0,3).axes[0]==.5f);
    });
    results.test("Rejected invalid frames leave state unchanged",[&] {
        Rig r;auto& d=r.attach(0,left);
        for (auto text:{"0 0 1 0=4096","0 0 1 0=1 0=2","0 0 2","0 0 1 999=1","bad"}) {
            bool rejected=false;
            try {r.apply(parseFrame(text));}catch(const std::exception&){rejected=true;}
            CHECK(rejected && !d.raw[0]);
        }
    });
    results.test("Portable import, export, legacy migration, appearance and independent layouts",[] {
        auto folder=fs::temp_directory_path()/("CVTests-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));
        CHECK(fs::create_directory(folder));
        portable(folder);
        for (auto file:{"local.ini","shared.cvp","import.ini"}) fs::remove(folder/file);
        fs::remove(folder);
    });
    results.test("Demo and isolated OBS state transport",[] {
        Publisher pub; Subscriber sub; Snapshot frame{},copy{};
        for (int i=0;i<2;++i) {
            auto data=readStick(nullptr,true,i,2000); CHECK(data.axes[0] && !data.buttons.empty());
            frame.sticks[i]=pack(data,i?All|Expanded:All);
        }
        CHECK(pub.publish(frame) && sub.read(copy) && copy.process==GetCurrentProcessId());
        CHECK(copy.sticks[0].mask==All && copy.sticks[1].mask==(All|Expanded));
    });
    results.test("Appearance transparency drag, percentages and custom painting on both panels",appearanceSliders);
    storageTests(results);
    assignmentTests(results,left,right);
    detectionTests(results,root);
    setupTests(results,root);
    if(argc==4) results.test("Tray, pause, standalone outputs, themes, dialogs and profile management",[&]{desktop(root);});
    return results.finish();
} catch(const std::exception& e) {std::cerr<<e.what()<<"\n";return 2;}
