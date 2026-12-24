// Copyright (C) 2026 SideQuestMentality
// SPDX-License-Identifier: GPL-2.0-or-later
// Prepare all device changes in a private copy. Commit once, then update
// in-memory settings. Existing toggles, timers and calibration stay live.
struct TimingEdit {
    struct Changes {
        Bindings bindings{};
        InstantFlags instant{};
        bool write=false;
        void stage(const Device& d) {
            bindings=d.bindings; instant=d.instant; write=true;
        }
    } updates[2];
    ReleaseDefaults defaults{};
    App& app;
    explicit TimingEdit(App& a):defaults(a.timing),app(a) {}
    void clearOverrides(int target) {
        for(int h=0;h<2;++h) {
            if((target && target!=h+1) || app.assignments[h].empty()) continue;
            auto& change=updates[h];
            Device saved;
            auto* d=app.lookup(app.assignments[h]);
            if(!d) {
                saved.path=app.assignments[h];
                saved.loadBindings(app.settings);
                d=&saved;
            }
            for(unsigned i=1;i<d->bindings.size();++i) {
                if(!eligible(d->bindings,i) || (!d->instant[i] && !d->bindings[i].duration)) continue;
                if(!change.write) change.stage(*d);
                change.bindings[i].duration=0;
                change.instant[i]=0;
            }
        }
    }
    bool commit() {
        if(!defaults.valid() || app.settings.empty()) return false;
        const auto tmp=app.settings+L".timing-"+std::to_wstring(GetCurrentProcessId())+
            L"-"+std::to_wstring(GetTickCount64());
        if(!CopyFileW(app.settings.c_str(),tmp.c_str(),TRUE)) return false;
        bool ok=WritePrivateProfileStructW(L"Timing",L"Defaults1",&defaults,sizeof(defaults),tmp.c_str())!=FALSE;
        for(int h=0;h<2 && ok;++h) if(updates[h].write)
            ok=writeMappings(tmp,app.assignments[h],updates[h].bindings,updates[h].instant);
        WritePrivateProfileStringW(nullptr,nullptr,nullptr,tmp.c_str());
        if(!ok || !MoveFileExW(tmp.c_str(),app.settings.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) {
            DeleteFileW(tmp.c_str());
            return false;
        }
        app.timing=defaults;
        app.syncTiming();
        for(int h=0;h<2;++h) if(updates[h].write) {
            if(auto* d=app.lookup(app.assignments[h])) {
                d->bindings=updates[h].bindings;
                d->instant=updates[h].instant;
            }
        }
        app.previewStyle();
        return true;
    }
};
