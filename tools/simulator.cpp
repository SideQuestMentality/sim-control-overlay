// Copyright (C) 2026 SideQuestMentality
// SPDX-License-Identifier: GPL-2.0-or-later
#include "scenario.hpp"
#include <iostream>
using namespace cvtest;

int wmain(int argc,wchar_t** argv) try {
    if (argc==4 && std::wstring(argv[1])==L"capture") {
        Monitor monitor;
        monitor.settings=fs::absolute(argv[2]).wstring();
        require(fs::is_regular_file(monitor.settings),"Select a local profile INI");
        monitor.readAssignments();
        monitor.enumerate();
        fs::create_directories(argv[3]);
        for(int i=0;i<2;++i) {
            auto* d=monitor.lookup(monitor.assignments[i]);
            require(d && d->ready && d->vendor==0x231d,"Missing or ambiguous assigned VKB");
            std::cout<<summary(*d)<<"\n";
            writeDefinition(*d,fs::path(argv[3])/(i?"vkb-right.cvdevice":"vkb-left.cvdevice"));
        }
        return 0;
    }
    if (argc>=4 && (std::wstring(argv[1])==L"generate" || std::wstring(argv[1])==L"replay")) {
        Rig rig;
        for(int i=3;i<argc;++i) {
            auto& d=rig.attach(i-3,argv[i]);
            std::cerr<<"Slot "<<i-3<<" "<<summary(d)<<"\n";
        }
        if (std::wstring(argv[1])==L"generate") {
            require(!fs::exists(argv[2]),"Choose an unused trace name");
            std::ofstream out{fs::path(argv[2])};
            for (const auto& f:sweep(rig)) f.write(out);
            out.close();
            require(bool(out),"Trace write failed");
        } else {
            std::ifstream in{fs::path(argv[2])};
            require(bool(in),"Cannot open trace");
            std::cout<<"ms,slot,report,index,page,usage,raw,normalized\n";
            std::string line;
            size_t count=0;
            while (std::getline(in,line)) {
                if (line.empty() || line.front()=='#') continue;
                Frame f=parseFrame(line);
                rig.apply(f);
                ++count;
                for (auto& c:rig.device(f.slot).controls) {
                    if (c.report!=f.report || !c.value) continue;
                    std::cout<<f.ms<<","<<f.slot<<","<<f.report<<","<<c.index<<","<<c.page<<","
                             <<c.usage<<","<<*c.value<<",";
                    if (c.normalized) std::cout<<*c.normalized;
                    std::cout<<"\n";
                }
            }
            require(in.eof() && count,"Empty or corrupt trace");
        }
        return 0;
    }
    throw std::runtime_error("Usage: CVSimulator capture PROFILE.ini OUTPUT_DIR | generate|replay TRACE DEVICE...");
} catch(const std::exception& e) {
    std::cerr<<e.what()<<"\n";return 1;
}
