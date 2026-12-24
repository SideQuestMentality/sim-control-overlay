// Copyright (C) 2026 SideQuestMentality
// SPDX-License-Identifier: GPL-2.0-or-later
void assignmentTests(Results& results, const fs::path& left, const fs::path& right) {
    results.test("Sequential wizard still requires and saves two distinct controllers",[&] {
        StorageFixture f;
        CHECK(f.load());
        Rig r;
        auto& m=r.monitor;
        m.settings=f.app.settings;
        const auto a=r.attach(0,left).path,b=r.attach(1,right).path;
        r.apply({0,0,1,{}}); r.apply({0,1,1,{}});
        m.beginSetup();
        r.apply({1,0,1,{{8,1}}});
        CHECK(m.assigning==1 && !m.save());
        r.apply({2,0,1,{}}); r.apply({3,0,1,{{8,1}}});
        CHECK(m.assigning==1);
        r.apply({4,1,1,{{8,1}}});
        CHECK(m.save() && f.load() && f.app.assignmentsConfigured);
        CHECK(f.app.assignments[0]==a && f.app.assignments[1]==b);
    });
    for (bool portableMode : {false,true}) {
        results.test(portableMode ? "Portable independent assignment round trips" :
                                    "Installed independent assignment round trips",[&] {
            StorageFixture f;
            if (portableMode) std::ofstream{f.bin/L"portable.ini"};
            CHECK(f.load() && !f.app.assignmentsConfigured);
            Rig r;
            const auto a=r.attach(0,left).path, b=r.attach(1,right).path;
            auto& m=r.monitor;
            m.settings=f.app.settings;
            auto checkSaved=[&](const std::wstring& first,const std::wstring& second) {
                CHECK(m.save());
                CHECK(f.load() && f.app.assignmentsConfigured && f.app.assigning<0);
                CHECK(f.app.assignments[0]==first && f.app.assignments[1]==second);
                CHECK(f.app.assignments==m.assignments);
            };
            m.beginPanelEdit();
            CHECK(m.stagePanel(0,a));
            checkSaved(a,L"");
            m.beginPanelEdit();
            CHECK(m.stagePanel(1,b));
            checkSaved(a,b);
            m.beginPanelEdit();
            CHECK(m.stagePanel(0,L""));
            checkSaved(L"",b);
            m.beginPanelEdit();
            CHECK(m.stagePanel(1,L""));
            checkSaved(L"",L"");
            CHECK(!portableMode || !fs::exists(f.local));
        });
    }
    results.test("Staged edits, cancel, swap and ambiguous device rejection",[&] {
        StorageFixture f;
        CHECK(f.load());
        Rig r;
        auto& m=r.monitor;
        m.settings=f.app.settings;
        const auto a=r.attach(0,left).path,b=r.attach(1,left).path;
        m.beginPanelEdit();
        CHECK(m.stagePanel(0,a) && !m.stagePanel(1,L"simulation-0"));
        CHECK(!m.stagePanel(1,L"missing") && !m.stagePanel(2,b));
        CHECK(m.stagePanel(1,b) && m.save());
        m.beginPanelEdit();
        CHECK(m.stagePanel(1,L"") && m.assignments[1]==b);
        m.cancelSetup();
        CHECK(!m.save() && !m.stagePanel(0,L"") && m.assignments[1]==b);
        CHECK(f.load() && f.app.assignments==m.assignments);
        m.beginPanelEdit();
        std::swap(m.pending[0],m.pending[1]);
        CHECK(m.save() && m.assignments[0]==b && m.assignments[1]==a);
        m.beginPanelEdit();
        auto& extra=r.attach(2,right);
        CHECK(m.stagePanel(0,extra.path));
        extra.path=a;
        CHECK(!m.save() && !m.stagePanel(0,a) && m.assignments[0]==b);
        CHECK(f.load() && f.app.assignments==m.assignments);
    });
    results.test("Keep offline controller while replacing other side and reconnecting",[&] {
        StorageFixture f;
        CHECK(f.load());
        Rig r;
        auto& m=r.monitor;
        m.settings=f.app.settings;
        const auto a=r.attach(0,left).path,b=r.attach(1,right).path,c=r.attach(2,right).path;
        m.beginPanelEdit();
        CHECK(m.stagePanel(0,a) && m.stagePanel(1,b) && m.save());
        r.disconnect(0);
        m.beginPanelEdit();
        CHECK(m.stagePanel(1,c));
        r.disconnect(2);
        CHECK(!m.save() && m.assignments[1]==b);
        r.attach(2,right);
        CHECK(m.save() && !m.lookup(a) && m.assignments[0]==a);
        m.readAssignments();
        CHECK(m.assignmentsConfigured && m.assignments[1]==c);
        auto& restored=r.attach(0,left);
        CHECK(m.lookup(m.assignments[0])==&restored && m.lookup(c)==&r.device(2));
    });
    results.test("Clearing legacy named assignments preserves device settings and profile isolation",[] {
        StorageFixture f;
        f.legacy();
        CHECK(f.load());
        auto& app=f.app;
        app.beginPanelEdit();
        CHECK(app.stagePanel(1,L"") && app.save());
        app.beginPanelEdit();
        CHECK(app.stagePanel(0,L""));
        app.settings=app.defaultFile;
        app.readAssignments();
        CHECK(!app.assignmentsConfigured && !app.save());
        CHECK(f.load() && app.profile==L"Flight 1" && app.assignments[0]==L"Left" && app.assignments[1].empty());
        Device d; d.path=L"Right";
        d.loadBindings(app.settings);
        d.loadTuning(app.settings);
        app.loadLayout();
        CHECK(d.tuning[0].inner==11 && !wcscmp(d.bindings[1].label.data(),L"Gear") && app.split);
        CHECK(GetPrivateProfileIntW(L"Overlay",L"Split",0,f.named.c_str())==1);
    });
    results.test("Malformed assignments and failed writes preserve saved profiles",[] {
        StorageFixture f;
        CHECK(f.load());
        for (const auto pair : {L"left",L"bad|extra|side",L"Stick|STICK"}) {
            CHECK(WritePrivateProfileStringW(section,L"DevicePaths",pair,f.app.settings.c_str()));
            CHECK(f.load() && !f.app.assignmentsConfigured && f.app.assignments[1].empty());
        }
        CHECK(WritePrivateProfileStringW(section,L"DevicePaths",L"|Right",f.app.settings.c_str()));
        CHECK(f.load());
        f.app.beginPanelEdit();
        CHECK(f.app.stagePanel(1,L""));
        CHECK(SetFileAttributesW(f.app.settings.c_str(),FILE_ATTRIBUTE_READONLY));
        const bool saved=f.app.save();
        CHECK(SetFileAttributesW(f.app.settings.c_str(),FILE_ATTRIBUTE_NORMAL));
        CHECK(!saved && !f.app.notice.empty() && f.app.assignments[1].empty());
        CHECK(f.load() && f.app.assignments[1]==L"Right");
    });
}
