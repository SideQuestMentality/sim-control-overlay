// Copyright (C) 2026 SideQuestMentality
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "hud.hpp"

namespace hud {
#ifdef CV_ISOLATED_TEST
constexpr wchar_t mapName[] = L"Local\\ControlVisualizer.Test.Readings.v7";
constexpr wchar_t lockName[] = L"Local\\ControlVisualizer.Test.Lock.v7";
#else
constexpr wchar_t mapName[] = L"Local\\ControlVisualizer.Readings.v7";
constexpr wchar_t lockName[] = L"Local\\ControlVisualizer.Lock.v7";

#endif
// Transport-only flag in the existing v7 mask. Older publishers never set it.
// A missing device on an assigned panel must still show Disconnected.
constexpr unsigned UnassignedPanel = 1u << 7;
static_assert(!(UnassignedPanel & (All | Expanded)));
// Fixed-size values only. No pointers or controller paths cross the process boundary.
struct StickState {
    std::array<float,6> axes;
    std::array<unsigned,14> buttons;
    ActionLabels actions;
    unsigned count;
    int hat;
    unsigned mask;
    unsigned connected;
    unsigned model, simulation;
    PanelOptions options;
    std::array<wchar_t,128> name;
    Appearance appearance;
    Theme theme;
};

struct Snapshot {
    DWORD process;
    unsigned demo;
    std::array<StickState,2> sticks;
};

inline StickState pack(const Reading& input, unsigned mask) {
    StickState state{};
    state.options=input.options;
    if(input.options.showName)
        std::copy_n(input.name.begin(),std::min(input.name.size(),state.name.size()-1),state.name.begin());
    state.model = input.model;
    state.simulation = input.simulation;
    state.actions = input.actions;
    state.connected = !input.name.empty();
    state.mask = mask;
    state.hat = input.hat;
    for (size_t i = 0; i < input.axes.size(); ++i)
        state.axes[i] = input.axes[i].value_or(-1.f);
    state.count = static_cast<unsigned>(input.buttons.size());
    std::copy_n(input.buttons.begin(),std::min(input.buttons.size(),state.buttons.size()),state.buttons.begin());
    return state;
}

inline Reading unpack(const StickState& state) {
    Reading result;
    result.model = state.model < powerCount ? state.model : 0;
    result.simulation = state.simulation != 0;
    if(state.options.valid()) result.options=state.options;
    if(state.connected) {
        if(result.options.showName && state.name[0])
            result.name.assign(state.name.begin(),std::find(state.name.begin(),state.name.end(),wchar_t{}));
        else result.name=L"Connected";
    }
    for (size_t i = 0; i < state.axes.size(); ++i) {
        const float v = state.axes[i];
        if (v >= 0 && v <= 1) result.axes[i] = v;
    }
    result.actions = state.actions;
    for (auto& label : result.actions) label.back() = 0;
    result.hat = state.hat;
    result.buttons.resize(std::min(state.count,65536u));
    std::copy_n(state.buttons.begin(),std::min(result.buttons.size(),state.buttons.size()),result.buttons.begin());
    return result;
}

struct Channel {
    HANDLE mutex = CreateMutexW(nullptr,FALSE,lockName);
    HANDLE mapping = CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(Snapshot),mapName);
    Snapshot* data = mapping ? static_cast<Snapshot*>(MapViewOfFile(mapping,FILE_MAP_WRITE,0,0,sizeof(Snapshot))) : nullptr;

    Channel() = default;
    Channel(const Channel&) = delete;
    Channel& operator=(const Channel&) = delete;
    ~Channel() {
        if (data) UnmapViewOfFile(data);
        if (mapping) CloseHandle(mapping);
        if (mutex) CloseHandle(mutex);
    }

    bool acquire() {
        if (!mutex || !data) return false;
        const DWORD status = WaitForSingleObject(mutex,0);
        if (status == WAIT_ABANDONED) *data = {};
        return status == WAIT_OBJECT_0 || status == WAIT_ABANDONED;
    }
};

struct Publisher : Channel {
    bool publish(Snapshot& frame) {
        if (!mutex || !data) return true;
        if (!acquire()) return false;
        frame.process = GetCurrentProcessId();
        *data = frame;
        ReleaseMutex(mutex);
        return true;
    }
    ~Publisher() {
        if (acquire()) {
            if (data->process == GetCurrentProcessId()) *data = {};
            ReleaseMutex(mutex);
        }
    }
};

struct Subscriber : Channel {
    HANDLE producer = nullptr;
    DWORD pid = 0;
    ~Subscriber() { if (producer) CloseHandle(producer); }

    bool read(Snapshot& frame) {
        if (!acquire()) return false;
        frame = *data;
        ReleaseMutex(mutex);
        if (frame.process != pid) {
            if (producer) CloseHandle(producer);
            pid = frame.process;
            producer = pid ? OpenProcess(SYNCHRONIZE,FALSE,pid) : nullptr;
        }
        if (!producer || WaitForSingleObject(producer,0) != WAIT_TIMEOUT) frame = {};
        return true;
    }
};
} // namespace hud


