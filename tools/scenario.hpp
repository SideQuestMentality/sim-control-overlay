// Copyright (C) 2026 SideQuestMentality
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "definitions.hpp"

namespace cvtest {
// Each line represents one decoded report. Omitted buttons on this report
// are released, omitted axis values and all other report IDs are retained.
struct Frame {
    ULONGLONG ms{};
    unsigned slot{}, report{};
    std::vector<std::pair<unsigned,int64_t>> entries;
    void write(std::ostream& out) const {
        out<<ms<<" "<<slot<<" "<<report;
        for (auto [i,v]:entries) out<<" "<<i<<"="<<v;
        out<<"\n";
    }
};

inline Frame parseFrame(const std::string& line) {
    Frame f;
    std::istringstream in(line);
    require(bool(in>>f.ms>>f.slot>>f.report) && f.ms<=86400000 && f.report<=255,"Bad frame header");
    while ((in>>std::ws) && !in.eof()) {
        unsigned index;
        int64_t value;
        char sep;
        require(bool(in>>index>>sep>>value) && sep=='=' && index<=65535 && f.entries.size()<4096,
                "Expected dataIndex=value");
        f.entries.emplace_back(index,value);
    }
    return f;
}

struct Rig {
    Monitor monitor;
    ULONGLONG clock=0;
    static HANDLE key(unsigned slot) { return reinterpret_cast<HANDLE>(UINT_PTR(slot)+1); }
    Device& device(unsigned slot) { return monitor.devices.at(key(slot)); }
    Device& attach(unsigned slot,const fs::path& path) {
        require(slot<256,"Invalid slot");
        auto [pos,inserted]=monitor.devices.try_emplace(key(slot));
        require(inserted,"Duplicate slot");
        auto& d=pos->second;
        loadDefinition(d,path);
        d.number=monitor.nextNumber++;
        d.path=L"Simulation-"+std::to_wstring(slot);
        return d;
    }
    void disconnect(unsigned slot) { monitor.devices.erase(key(slot)); }
    void apply(const Frame& f) {
        auto& d=device(f.slot);
        require(f.ms>=clock && f.report<=255,"Invalid time or report");
        std::vector<HIDP_DATA> items;
        std::set<unsigned> seen;
        require(std::any_of(d.controls.begin(),d.controls.end(),[&](const Control& c){return c.report==f.report;}),
            "Unknown report");
        for (auto [index,value]:f.entries) {
            auto* c=d.channel(BYTE(f.report),USHORT(index));
            require(index<=65535 && c && seen.insert(index).second,"Unknown or repeated channel");
            const auto maxRaw=(int64_t(1)<<c->bits)-1;
            require((value>=c->minimum && value<=c->maximum) ||
                (c->hat() && value==int64_t(c->maximum)+1 && value<=maxRaw),"Outside logical range");
            if (c->button && !value) continue;
            HIDP_DATA item{};
            item.DataIndex=USHORT(index);
            if (c->button) item.On=TRUE;
            else item.RawValue=ULONG(value & maxRaw);
            items.push_back(item);
        }
        clock=f.ms;
        monitor.applyReport(d,BYTE(f.report),items.data(),ULONG(items.size()),clock);
    }
};

inline std::vector<Frame> sweep(const Rig& rig) {
    std::vector<Frame> frames;
    for (int step=0;step<17;++step) {
        for (const auto& [handle,d]:rig.monitor.devices) {
            std::map<unsigned,Frame> reports;
            for (const auto& c:d.controls) {
                if (c.reserved()) continue;
                auto& f=reports[c.report];
                f.slot=unsigned(reinterpret_cast<UINT_PTR>(handle)-1);
                f.report=c.report;
                f.ms=step*125;
                const auto span=int64_t(c.maximum)-c.minimum;
                int64_t value=c.minimum+span*(step<=8?step:16-step)/8;
                if (c.button) value=step>0 && step<16 && (c.usage+step)%4==0;
                if (c.hat()) value=c.minimum+step%(span+1);
                f.entries.emplace_back(c.index,value);
            }
            for (auto& pair:reports) frames.push_back(std::move(pair.second));
        }
    }
    return frames;
}
}
