// Copyright (C) 2026 SideQuestMentality
// SPDX-License-Identifier: GPL-2.0-or-later
// All paths are injected. Never use the Windows user's real profile directory.
struct StorageFixture {
    fs::path root = fs::temp_directory_path() /
        ("SCO storage " + std::to_string(GetCurrentProcessId()) + "-" + std::to_string(GetTickCount64()));
    fs::path bin = root/L"Old build", local = root/L"Local data";
    fs::path base = bin/storage::defaultName, named = bin/L"ControlVisualizer-Flight 1.ini";
    App app;
    std::wstring warning;

    StorageFixture() {
        CHECK(fs::create_directory(root));
        CHECK(fs::create_directory(bin));
    }
    ~StorageFixture() {
        std::error_code ec;
        for (const auto& dir : {local,bin}) {
            for (const auto& entry : fs::directory_iterator(dir,ec)) fs::remove(entry.path(),ec);
            fs::remove(dir,ec);
        }
        fs::remove(root,ec);
    }
    bool load() { return app.loadProfiles(bin,local,warning); }
    void legacy() {
        CHECK(WritePrivateProfileStringW(L"Session",L"Active",L"Flight 1",base.c_str()));
        CHECK(WritePrivateProfileStringW(section,L"DevicePaths",L"Left|Right",named.c_str()));
        CHECK(WritePrivateProfileStringW(L"Overlay",L"Split",L"1",named.c_str()));
        calibration::Settings tuning{};
        tuning[0].inner=11;
        CHECK(WritePrivateProfileStructW(L"Right",L"Calibration1",&tuning,sizeof(tuning),named.c_str()));
        Bindings bindings{};
        wcscpy_s(bindings[1].label.data(),17,L"Gear");
        InstantFlags flags{};
        CHECK(writeMappings(named.wstring(),L"Right",bindings,flags));
        CHECK(WritePrivateProfileStringW(L"Future",L"Unknown",L"preserve me",named.c_str()));
    }
};

void storageTests(Results& results) {
    results.test("Fresh installed storage and settings reload",[] {
        StorageFixture f;
        CHECK(f.load() && f.warning.empty());
        CHECK(f.app.defaultFile==f.local/storage::defaultName && f.app.profile==L"Default");
        CHECK(fs::is_empty(f.bin) && fs::is_empty(f.local));
        CHECK(WritePrivateProfileStringW(section,L"DevicePaths",L"Sim-L|Sim-R",f.app.settings.c_str()));
        CHECK(f.load() && f.app.assignments[1]==L"Sim-R" && fs::is_empty(f.bin));
    });
    results.test("Upgrade copies profiles, restores active settings and preserves originals",[] {
        StorageFixture f;
        f.legacy();
        std::ofstream(f.bin/L"ControlVisualizer-bad!.ini")<<"ignored";
        std::ofstream(f.bin/L"Other.ini")<<"ignored";
        const auto saved = f.local/f.named.filename();
        CHECK(f.load() && f.warning.empty());
        CHECK(storage::sameContents(f.base,f.local/storage::defaultName));
        CHECK(storage::sameContents(f.named,saved));
        CHECK(!fs::exists(f.local/L"Other.ini") && !fs::exists(f.local/L"ControlVisualizer-bad!.ini"));
        CHECK(f.app.settings==saved && f.app.profile==L"Flight 1");
        CHECK(f.app.assignments[0]==L"Left" && f.app.assignments[1]==L"Right");
        f.app.loadLayout();
        CHECK(f.app.split && profileNames(&f.app).size()==2);
        Device right;
        right.path=L"Right";
        right.loadTuning(f.app.settings);
        right.loadBindings(f.app.settings);
        CHECK(right.tuning[0].inner==11 && !wcscmp(right.bindings[1].label.data(),L"Gear"));
        CHECK(WritePrivateProfileStringW(L"Overlay",L"Split",L"0",saved.c_str()));
        CHECK(f.load() && f.warning.empty());
        CHECK(GetPrivateProfileIntW(L"Overlay",L"Split",9,saved.c_str())==0);
        CHECK(GetPrivateProfileIntW(L"Overlay",L"Split",9,f.named.c_str())==1);
        CHECK(WritePrivateProfileStringW(L"Session",L"Active",L"Default",f.app.defaultFile.c_str()));
        CHECK(fs::remove(saved));
        CHECK(f.load() && f.app.profile==L"Default" && !fs::exists(saved));
    });
    results.test("Portable marker and preview isolation bypass installed storage",[] {
        StorageFixture f;
        f.legacy();
        std::ofstream(f.bin/L"portable.ini");
        CHECK(f.load() && f.warning.empty() && f.app.settings==f.named);
        CHECK(!fs::exists(f.local));
        CHECK(fs::remove(f.bin/L"portable.ini"));
        CHECK(f.app.loadProfiles(f.bin,{},f.warning,true) && f.app.settings==f.named);
        CHECK(!fs::exists(f.local));
    });
    results.test("Installed files win conflicts and missing profiles migrate",[] {
        StorageFixture f;
        f.legacy();
        CHECK(fs::create_directory(f.local));
        const auto current=f.local/storage::defaultName;
        CHECK(WritePrivateProfileStringW(L"Session",L"Active",L"Default",current.c_str()));
        CHECK(f.load() && !f.warning.empty() && f.app.profile==L"Default");
        CHECK(storage::sameContents(f.named,f.local/f.named.filename()));
        CHECK(!storage::sameContents(f.base,current));
        CHECK(f.load() && f.warning.empty());
    });
    results.test("Named conflicts keep local data and other named profiles still migrate",[] {
        StorageFixture f;
        f.legacy();
        const auto second = f.bin/L"ControlVisualizer-Space.ini";
        CHECK(fs::copy_file(f.named,second));
        CHECK(fs::create_directory(f.local));
        const auto saved=f.local/f.named.filename();
        CHECK(WritePrivateProfileStringW(section,L"DevicePaths",L"CurrentL|CurrentR",saved.c_str()));
        CHECK(f.load() && !f.warning.empty() && f.app.assignments[0]==L"CurrentL");
        CHECK(storage::sameContents(second,f.local/second.filename()));
        CHECK(storage::sameContents(f.named,second));
        CHECK(profileNames(&f.app).size()==3);
    });
    results.test("Blocked migration retries safely and missing active profile falls back",[] {
        StorageFixture f;
        f.legacy();
        CHECK(fs::create_directory(f.local));
        const auto blocked=f.local/storage::defaultName;
        CHECK(fs::create_directory(blocked));
        CHECK(!f.load() && fs::is_directory(blocked));
        CHECK(storage::sameContents(f.named,f.local/f.named.filename()));
        CHECK(fs::remove(blocked));
        CHECK(f.load() && f.warning.empty() && f.app.profile==L"Flight 1");
        CHECK(fs::remove(f.local/f.named.filename()));
        CHECK(f.load() && !f.warning.empty() && f.app.profile==L"Default");
    });
    results.test("Read-only portable profile warns without switching storage",[] {
        StorageFixture f;
        f.legacy();
        std::ofstream(f.bin/L"portable.ini");
        CHECK(SetFileAttributesW(f.named.c_str(),FILE_ATTRIBUTE_READONLY));
        const bool loaded=f.load();
        CHECK(SetFileAttributesW(f.named.c_str(),FILE_ATTRIBUTE_NORMAL));
        CHECK(loaded && !f.warning.empty() && f.app.settings==f.named && !fs::exists(f.local));
    });
}
