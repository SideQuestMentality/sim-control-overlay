// Copyright (C) 2026 SideQuestMentality
// SPDX-License-Identifier: GPL-2.0-or-later
// Call the editor directly with in-memory controllers. No windows, real HID
// reports, live OBS channel or Windows input events are involved.
void setupTests(Results& results,const fs::path& root) {
    auto addStick=[&](App& app,unsigned slot,const wchar_t* path)->Device& {
        auto& d=app.devices[Rig::key(slot)];
        loadDefinition(d,root/"devices/vkb-left.cvdevice");
        d.path=path;
        d.number=app.nextNumber++;
        return d;
    };
    auto buttonReport=[](App& app,Device& d,bool down) {
        HIDP_DATA item{};
        item.DataIndex=8;
        item.On=TRUE;
        app.applyReport(d,1,&item,down?1:0,100);
        app.setupInput();
    };
    results.test("Setup draft preserves live output until Save and keeps device settings",[&] {
        StorageFixture f;
        f.legacy();
        CHECK(f.load());
        auto& app=f.app;
        auto& left=addStick(app,0,L"Left");
        auto& right=addStick(app,1,L"Right");
        left.name=L"Left stick"; right.name=L"Right stick";
        app.command(App::Setup);
        CHECK(app.editingPanels && app.setupDevices.size()==2);
        app.selectDevice(0,right.number);
        CHECK(app.transfer && app.pending==app.assignments && !app.canSaveSetup());
        app.command(App::Cancel);
        CHECK(!app.transfer && app.pending==app.assignments);
        app.setupClick(470,600); // Swap
        CHECK(app.pending[0]==right.path && app.panelReading(0,100).name==left.name);
        app.setupClick(40,605); // Cancel
        CHECK(app.assigning<0 && storage::sameContents(f.named,app.settings));
        app.command(App::Setup);
        app.setupClick(900,523); // Clear right
        CHECK(app.pending[1].empty() && app.panelReading(1,100).name==right.name);
        app.setupClick(810,604); // Save
        CHECK(app.assigning<0 && app.panelReading(1,100).name.empty());
        CHECK(f.load() && app.assignments[0]==left.path && app.assignments[1].empty());
        right.loadTuning(app.settings);
        right.loadBindings(app.settings);
        CHECK(right.tuning[0].inner==11 && !wcscmp(right.bindings[1].label.data(),L"Gear"));
    });
    results.test("Setup plus, detection lockout, cancel and duplicate feedback",[&] {
        StorageFixture f;
        CHECK(f.load());
        auto& app=f.app;
        auto& d=addStick(app,0,L"Left");
        buttonReport(app,d,false);
        app.command(App::Setup);
        app.setupClick(243,249);
        CHECK(app.detectingPanel==0 && !app.canSaveSetup());
        app.setupClick(819,604);
        app.setupClick(819,40);
        CHECK(app.detectingPanel==0 && app.editingPanels);
        app.setupClick(230,520);
        CHECK(app.detectingPanel<0 && app.editingPanels);
        app.setupClick(305,521);
        buttonReport(app,d,true);
        CHECK(app.pending[0]==d.path && app.detectingPanel<0 && app.assignments[0].empty());
        app.setupClick(717,249);
        buttonReport(app,d,false);
        buttonReport(app,d,true);
        CHECK(app.transfer && app.pending[1].empty());
        app.setupClick(655,44);
        app.setupClick(800,522);
        app.command(App::Cancel);
        CHECK(app.editingPanels && app.detectingPanel<0);
        app.command(App::Cancel);
        CHECK(app.assigning<0 && !fs::exists(app.settings));
    });
    results.test("Quick Setup returns to independent review without changing Demo or OBS",[&] {
        StorageFixture f;
        CHECK(f.load());
        auto& app=f.app;
        auto& left=addStick(app,0,L"Left");
        auto& right=addStick(app,1,L"Right");
        buttonReport(app,left,false);
        buttonReport(app,right,false);
        app.demo=true;
        app.command(App::Setup);
        app.setupClick(834,41);
        CHECK(!app.editingPanels && app.assigning==0 && app.demo);
        buttonReport(app,left,true);
        buttonReport(app,right,true);
        CHECK(app.editingPanels && app.pending[1]==right.path && app.canSaveSetup());
        CHECK(app.demo && app.panelReading(0,100).name==L"Simulated input");
        app.command(App::Save);
        CHECK(!app.demo && app.assigning<0 && f.load() && app.assignments[0]==left.path);
    });
    results.test("Quick Setup restart and cancel restore the previous unsaved draft",[&] {
        StorageFixture f;
        CHECK(f.load());
        auto& a=f.app;
        auto& d=addStick(a,0,L"Test");
        a.command(App::Setup);
        CHECK(a.offerDemo());
        a.command(App::Preview);
        CHECK(a.demo && a.assigning<0 && !fs::exists(a.settings));
        a.command(App::Setup);
        a.selectDevice(1,d.number);
        CHECK(!a.offerDemo());
        a.command(App::Retry);
        a.command(App::Retry);
        a.command(App::Cancel);
        CHECK(a.editingPanels && a.pending[1]==d.path && a.demo);
        a.command(App::Cancel);
        CHECK(a.assigning<0 && !fs::exists(a.settings));
    });
    results.test("Move and swap confirmation changes only the draft and rejects stale devices",[&] {
        StorageFixture f;
        CHECK(f.load());
        auto& a=f.app;
        const auto l=addStick(a,0,L"First").number,r=addStick(a,1,L"Second").number;
        a.command(App::Setup);
        a.selectDevice(0,l);a.selectDevice(1,l);
        CHECK(a.transfer && !a.transfer->destination);
        a.setupClick(814,44);
        CHECK(a.pending[0].empty() && a.pending[1]==L"First");
        a.selectDevice(0,r);a.selectDevice(1,r);
        CHECK(a.transfer && a.transfer->destination==l);
        a.setupClick(810,44);
        CHECK(a.pending[0]==L"First" && a.pending[1]==L"Second");
        a.selectDevice(0,r);
        a.devices.erase(Rig::key(1));
        addStick(a,1,L"Second");
        a.finishTransfer(true);
        CHECK(!a.transfer && a.pending[0]==L"First" && !a.notice.empty());
        CHECK(a.assignments[0].empty() && !fs::exists(a.settings));
    });
    results.test("Unassigned outputs, previews, right-only tools and disconnected state",[&] {
        StorageFixture f;
        CHECK(f.load());
        auto& a=f.app;
        auto& d=addStick(a,1,L"Right");
        a.command(App::Setup);
        a.selectDevice(1,d.number);
        CHECK(a.outputHidden(1));
        a.command(App::Save);
        CHECK(a.preferredHand()==1 && a.controllerName(0)==L"Unassigned");
        CHECK(a.outputState(0,1).mask==UnassignedPanel && a.outputState(1,1).connected);
        a.livePower[1].model=firstPedal;
        CHECK(a.outputState(1,2).model==firstPedal);
        a.testPower[0].model=1;
        CHECK(a.outputState(0,3).simulation && !a.outputHidden(0));
        a.testPower={};a.demo=true;
        CHECK(a.outputState(0,4).connected && !a.outputHidden(1));
        a.demo=false;a.devices.clear();
        CHECK(a.controllerName(1)==L"Disconnected" && !a.outputHidden(1));
        CHECK(!a.outputState(1,5).connected && !(a.outputState(1,5).mask & UnassignedPanel));
    });
    results.test("Menu selection rejects stale connections and unplugged pending devices",[&] {
        StorageFixture f;
        CHECK(f.load());
        auto& app=f.app;
        const unsigned old=addStick(app,0,L"First").number;
        app.command(App::Setup);
        app.devices.clear();
        const unsigned current=addStick(app,0,L"Replacement").number;
        app.selectDevice(0,old);
        CHECK(!app.notice.empty() && app.pending[0].empty());
        app.selectDevice(0,current);
        CHECK(app.canSaveSetup() && app.pending[0]==L"Replacement");
        app.devices.clear();
        app.command(App::Save);
        CHECK(!app.canSaveSetup() && app.editingPanels && !fs::exists(app.settings));
        app.selectDevice(0,0);
        CHECK(app.canSaveSetup());
    });
}
