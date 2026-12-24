// Copyright (C) 2026 SideQuestMentality
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "../input.hpp"
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <set>

namespace cvtest {
namespace fs = std::filesystem;
inline void require(bool ok,const std::string& why) {
    if (!ok) throw std::runtime_error(why);
}

inline std::string utf8(const std::wstring& s) {
    int count = WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),nullptr,0,nullptr,nullptr);
    std::string out(count,0);
    WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),out.data(),count,nullptr,nullptr);
    return out;
}
inline std::wstring wide(const std::string& s) {
    int count = MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),nullptr,0);
    require(count>0 && count<=256,"Invalid name");
    std::wstring out(count,0);
    MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),out.data(),count);
    return out;
}

inline void writeDefinition(const Device& d,const fs::path& file) {
    require(!fs::exists(file),"Refusing to replace "+file.string());
    std::ofstream out(file);
    out<<"CVDEVICE 1 "<<std::quoted(utf8(d.name))<<" "<<d.vendor<<" "<<d.product<<" "
       <<d.topPage<<" "<<d.topUsage<<" "<<d.reportBytes<<"\n";
    for (const auto& c:d.controls)
        out<<(c.button?"button":c.reserved()?"reserved":c.hat()?"hat":"axis")<<" "<<int(c.report)<<" "<<c.index<<" "
           <<c.collection<<" "<<c.page<<" "<<c.usage<<" "<<c.bits<<" "<<c.minimum<<" "<<c.maximum<<"\n";
    out.close();
    require(bool(out),"Cannot write definition");
}

inline void loadDefinition(Device& d,const fs::path& file) {
    std::ifstream in(file);
    std::string line,magic,name,extra;
    require(bool(std::getline(in,line)) && line.size()<=1024,"Missing header in "+file.string());
    std::istringstream head(line);
    int version=0;
    require(bool(head>>magic>>version>>std::quoted(name)>>d.vendor>>d.product>>d.topPage>>d.topUsage>>d.reportBytes)
        && !(head>>extra) && magic=="CVDEVICE" && version==1 && d.vendor<=65535 && d.product<=65535
        && d.reportBytes>0,"Invalid header");
    d.name=wide(name);
    std::set<unsigned> seen;
    while (std::getline(in,line)) {
        std::istringstream fields(line);
        int report{};
        Control c{};
        std::string kind;
        require(line.size()<256 && line.find('-')!=0 && bool(fields>>kind>>report>>c.index>>c.collection
            >>c.page>>c.usage>>c.bits>>c.minimum>>c.maximum) && !(fields>>extra),"Invalid channel row");
        c.button=kind=="button";
        require(report>=0 && report<=255 && c.bits>0 && c.bits<=32 && c.minimum<c.maximum
            && seen.insert(c.index).second && seen.size()<=4096 &&
            (c.button ? (c.bits==1 && c.minimum==0 && c.maximum==1) : kind==(c.reserved()?"reserved":c.hat()?"hat":"axis")),
            "Invalid range, kind or duplicate channel");
        c.report=BYTE(report);
        d.controls.push_back(c);
    }
    require(!seen.empty() && in.eof(),"Empty or unreadable device");
    d.indexControls(*seen.rbegin()+1);
    d.ready=true;
}

inline std::string summary(const Device& d) {
    unsigned axes=0,hats=0,buttons=0;
    for (auto& c:d.controls) {
        if (c.button) ++buttons;
        else if (c.hat()) ++hats;
        else if (!c.reserved()) ++axes;
    }
    return utf8(d.name)+" / "+std::to_string(axes)+" axes, "+std::to_string(hats)+ " hat(s), "+
           std::to_string(buttons)+" buttons";
}
}
