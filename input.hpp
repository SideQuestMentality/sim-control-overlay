// Copyright (C) 2026 SideQuestMentality
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <commdlg.h>
extern "C" {
#include <hidsdi.h>
}
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cwchar>
#include <map>
#include <optional>
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <cmath>
#include <string>
#include <vector>

#include "bridge.hpp"
#include "calibration.hpp"
#include "storage.hpp"

namespace {
using namespace hud;

constexpr UINT refreshTimer = 1;
constexpr DWORD inputFlags = RIDEV_INPUTSINK | RIDEV_DEVNOTIFY;
constexpr wchar_t section[] = L"Assignments";
constexpr std::array<const wchar_t*, 2> sides{L"Left", L"Right"};

struct Control {
    USHORT page;
    USHORT usage;
    UCHAR report;
    USHORT index;
    USHORT bits;
    LONG minimum;
    LONG maximum;
    bool button;
    std::optional<int64_t> value;
    std::optional<int64_t> baseline;
    bool pressedInReport = false;
    ULONGLONG flashUntil = 0;

    // A channel is addressed by device, report ID and data index, never by usage alone.
    USHORT collection = 0;
    std::optional<float> normalized{};
    bool reserved() const { return !button && page == 0 && usage == 0; }
    bool hat() const { return !button && page == 1 && usage == 0x39; }
};

struct LegacyBinding {
    std::array<wchar_t,17> label{};
    unsigned short mode = 0;
};
struct Binding {
    std::array<wchar_t,17> label{};
    unsigned short mode = 0; // hold, toggle, hidden, timed
    unsigned short duration = 0;
    unsigned short modifier = 0;
    unsigned short icon = 0;
    bool valid() const {
        return !label.back() && mode <= 3 && duration <= 10000 && (mode != 3 || duration >= 50)
            && modifier <= 128 && icon <= 5;
    }
};
constexpr unsigned layerSize = 137;
using Bindings = std::array<Binding,2*layerSize>;
bool validBindings(const Bindings& map) {
    for (unsigned i=0;i<map.size();++i) {
        const auto& b = map[i];
        if (i==layerSize && (b.mode || b.label[0] || b.modifier)) return false;
        if (!b.valid() || (b.modifier && (i < layerSize || b.modifier == i-layerSize))) return false;
    }
    return true;
}
// Existing Bindings2 values retain their meaning. Explicit zero is separate
// so an older dashboard can still read every label, pulse and modifier.
using InstantFlags = std::array<BYTE,2*layerSize>;
struct ReleaseDefaults {
    static constexpr unsigned inherit=0xffffffffu;
    unsigned shared=0;
    std::array<unsigned,2> side{inherit,inherit};
    bool valid() const {
        return shared<=10000 && (side[0]==inherit || side[0]<=10000) && (side[1]==inherit || side[1]<=10000);
    }
    unsigned effective(int hand) const {return side[hand]==inherit ? shared : side[hand];}
    void set(int target,unsigned value) {
        if(target==0) {shared=value;side={inherit,inherit};}
        else if(target==3) shared=value;
        else if(target==1 || target==2) side[target-1]=value;
    }
    bool customized() const {return shared || side[0]!=inherit || side[1]!=inherit;}
};

bool eligible(const Bindings& bindings,unsigned i) {
    if(i>=bindings.size() || !i || i==layerSize) return false;
    const auto& b=bindings[i];
    return !b.mode && (i<=128 || (b.label[0] && (i<layerSize || b.modifier)));
}

unsigned setDurations(Bindings& bindings,InstantFlags& instant,const std::vector<unsigned>& indices,
                      unsigned value) {
    if(value>10000 && value!=ReleaseDefaults::inherit) return 0;
    unsigned count=0;
    for(unsigned i:indices) if(eligible(bindings,i)) {
        instant[i]=value==0;
        bindings[i].duration=value==ReleaseDefaults::inherit ? 0 : static_cast<unsigned short>(value);
        ++count;
    }
    return count;
}

bool writeMappings(const std::wstring& file,const std::wstring& path,Bindings& bindings,InstantFlags& instant) {
    return !path.empty() && validBindings(bindings) &&
        WritePrivateProfileStructW(path.c_str(),L"Bindings2",&bindings,sizeof(bindings),file.c_str()) &&
        WritePrivateProfileStructW(path.c_str(),L"Instant1",&instant,sizeof(instant),file.c_str());
}

struct ActionState {
    ULONGLONG until = 0;
    bool latched = false;
};

int direction(const Control& c, int64_t value) {
    return value < c.minimum || value > c.maximum ? -1 :
        int((value-c.minimum)*8/(int64_t(c.maximum)-c.minimum+1));
}

// Only called while listening for an assignment. Treat the first report of
// a newly connected control as its initial position, never as a gesture.
bool detectionGesture(Control& c, int64_t value) {
    if (c.button) {
        const bool pressed = c.baseline == 0 && value != 0;
        c.baseline = value;
        return pressed;
    }
    if (c.maximum <= c.minimum || c.bits == 0 || c.bits > 32) return false;
    if (c.hat()) {
        const int point = direction(c,value);
        const bool changed = c.baseline && point >= 0 && direction(c,*c.baseline) != point;
        c.baseline = value;
        return changed;
    }
    // Restrict detection to motion controls. Vendor data and status fields
    // may change continuously even with the controller at rest.
    const bool desktopAxis = c.page==1 && c.usage>=0x30 && c.usage<=0x38;
    const bool simulationAxis = c.page==2 && ((c.usage>=0xb0 && c.usage<=0xb2) ||
        (c.usage>=0xb8 && c.usage<=0xbb) || (c.usage>=0xc4 && c.usage<=0xc8));
    if ((!desktopAxis && !simulationAxis) || value<c.minimum || value>c.maximum) return false;
    if (!c.baseline || *c.baseline<c.minimum || *c.baseline>c.maximum) c.baseline=value;
    const auto span = int64_t(c.maximum)-c.minimum;
    return std::abs(value-*c.baseline) >= std::max<int64_t>(1,span/6);
}

struct Device {
    Bindings bindings{};
    InstantFlags instant{};
    unsigned defaultMs=0;
    unsigned releaseMs(unsigned i) const {
        const auto& b=bindings[i];
        return b.mode || instant[i] ? 0 : b.duration ? b.duration : defaultMs;
    }
    std::array<ActionState,2*layerSize> actions{};
    std::array<bool,layerSize> down{},modified{};
    std::array<int,layerSize*2> edges{};
    unsigned edgeCount = 0;

    void loadBindings(const std::wstring& file) {
        actions = {};
        modified = {};
        bindings = {};
        instant = {};
        if (path.empty()) return;
        if (GetPrivateProfileStructW(path.c_str(),L"Bindings2",&bindings,sizeof(bindings),file.c_str())) {
            if (!validBindings(bindings)) bindings = {};
            else if(!GetPrivateProfileStructW(path.c_str(),L"Instant1",&instant,sizeof(instant),file.c_str())) instant={};
            for(unsigned i=0;i<instant.size();++i)
                if(instant[i]!=1 || bindings[i].duration || !eligible(bindings,i)) instant[i]=0;
            return;
        }
        bindings = {};
        std::array<LegacyBinding,layerSize> legacy{};
        if (GetPrivateProfileStructW(path.c_str(),L"Bindings1",&legacy,sizeof(legacy),file.c_str()))
            for (unsigned i=1;i<layerSize;++i) {
                auto& b = bindings[i];
                b.label = legacy[i].label;
                b.mode = legacy[i].mode;
                if (!b.valid()) b = {};
            }
    }

    void transition(unsigned id, bool pressed, bool known) {
        if (!id || id >= layerSize || down[id] == pressed) return;
        down[id] = pressed;
        if (known && edgeCount < edges.size()) edges[edgeCount++] = pressed ? int(id) : -int(id);
    }

    // Resolve after the entire report so HID descriptor order cannot change a chord.
    void finishReport(ULONGLONG now) {
        for (unsigned i=0;i<edgeCount;++i) {
            const unsigned id = unsigned(abs(edges[i]));
            const bool press = edges[i] > 0;
            if (press) {
                const auto mod = bindings[id+layerSize].modifier;
                modified[id] = mod && down[mod];
            }
            const unsigned index = id + (modified[id] ? layerSize : 0);
            const auto& b = bindings[index];
            auto& a = actions[index];
            if (press && b.mode == 1) a.latched = !a.latched;
            if (press && b.mode == 3) a.until = now + b.duration;
            if (b.mode == 0) {
                if (press && id <= 128) a.until = now+90;
                if (!press && eligible(bindings,index)) {
                    const unsigned delay=releaseMs(index);
                    if(delay) a.until=std::max(a.until,now+delay);
                }
            }
        }
        edgeCount = 0;
    }

    unsigned number = 0;
    USHORT topPage = 1, topUsage = 4, reportBytes = 0;
    DWORD vendor = 0;
    DWORD product = 0;
    std::wstring path;
    std::wstring name;
    std::vector<DWORD> descriptor;
    std::vector<HIDP_DATA> data;
    std::vector<Control> controls;
    std::vector<Control*> byIndex;
    std::array<std::vector<Control*>, 256> reportButtons;
    calibration::Settings tuning{};
    calibration::Values raw{};
    std::array<int64_t,6> counts{};
    calibration::Sweep* capture = nullptr;

    // The descriptor-backed model has no fixed axis or hat count. A view chooses its own semantics.
    const Control* channel(BYTE report, USHORT index) const {
        const auto* c = index < byIndex.size() ? byIndex[index] : nullptr;
        return c && c->report == report ? c : nullptr;
    }

    // Build once at attachment. Controls stay stable until removal.
    void indexControls(size_t size) {
        byIndex.assign(size,nullptr);
        for (auto& group : reportButtons) group.clear();
        for (auto& c : controls) {
            if (c.index < size) byIndex[c.index] = &c;
            if (c.button) reportButtons[c.report].push_back(&c);
        }
    }

    void loadTuning(const std::wstring& file) {
        tuning = {};
        calibration::Settings saved{};
        if (!path.empty() && GetPrivateProfileStructW(path.c_str(),L"Calibration1",&saved,
                sizeof(saved),file.c_str()) && std::all_of(saved.begin(),saved.end(),
                [](const calibration::Axis& axis) { return axis.valid(); })) tuning = saved;
    }

    bool ready = false;
    bool changed = true;

    PHIDP_PREPARSED_DATA preparsed() {
        return reinterpret_cast<PHIDP_PREPARSED_DATA>(descriptor.data());
    }
};

struct Monitor {
    HWND mainWindow = nullptr;

    bool demo = false;
    std::map<HANDLE, Device> devices;
    std::vector<DWORD> packet;
    std::array<std::wstring, 2> assignments;
    std::array<std::wstring, 2> pending;
    bool assignmentsConfigured = false;
    bool editingPanels = false;
    int detectingPanel = -1;
    struct Detection { int hand; unsigned number; bool conflict; };
    std::optional<Detection> detected;
    std::wstring settings;
    std::wstring notice;
    HWND mappingWindow = nullptr;
    HWND listenWindow = nullptr;
    unsigned listenDevice = 0;
    unsigned nextNumber = 1;
    int assigning = -1;
    bool dirty = true;

    std::wstring defaultFile;
    std::wstring profile = L"Default";

    static bool validName(const std::wstring& name) {
        return storage::validName(name);
    }

    std::wstring fileFor(const std::wstring& name) const {
        if (!_wcsicmp(name.c_str(),L"Default")) return defaultFile;
        return defaultFile.substr(0,defaultFile.size()-4) + L"-" + name + L".ini";
    }

    bool loadProfiles(const storage::fs::path& beside, const storage::fs::path& installed,
                      std::wstring& warning, bool isolated=false) try {
        namespace fs = storage::fs;
        warning.clear();
        const auto marker = beside/L"portable.ini";
        const bool portable = isolated || fs::is_regular_file(marker);
        const auto& folder = portable ? beside : installed;
        if (!folder.is_absolute()) return false;
        defaultFile = (folder/storage::defaultName).wstring();
        if (!portable) {
            if (fs::exists(marker)) return false;
            fs::create_directories(folder);
            bool conflict = false;
            if (!storage::migrate(beside,folder,conflict)) return false;
            if (conflict)
                warning = L"Existing profiles were kept. Different copies with the same names remain beside the executable.";
        }
        profile = L"Default";
        wchar_t active[40]{};
        GetPrivateProfileStringW(L"Session",L"Active",L"Default",active,40,defaultFile.c_str());
        if (_wcsicmp(active,L"Default")) {
            if (validName(active) && fs::is_regular_file(fileFor(active))) profile = active;
            else warning += L"\nThe last active profile is unavailable. Opening Default.";
        }
        settings = fileFor(profile);
        if (!storage::writable(defaultFile) || (settings!=defaultFile && !storage::writable(settings)))
            warning += L"\nSettings may not save. Check write access to the profile folder and INI files.";
        readAssignments();
        return true;
    } catch (const storage::fs::filesystem_error&) {
        return false;
    }

    bool load(std::wstring& warning) {
        std::wstring file(32768, L'\0');
        const auto length = GetModuleFileNameW(nullptr,file.data(),static_cast<DWORD>(file.size()));
        if (!length || length >= file.size()) return false;
        file.resize(length);
        const auto beside = storage::fs::path(file).parent_path();
#ifdef CV_ISOLATED_TEST
        return loadProfiles(beside,{},warning,true);
#else
        return loadProfiles(beside,storage::localFolder(),warning);
#endif
    }

    ReleaseDefaults timing{};
    void setDeviceTiming(Device& d) const {
        const int hand=!d.path.empty() && !_wcsicmp(d.path.c_str(),assignments[0].c_str()) ? 0 :
            !d.path.empty() && !_wcsicmp(d.path.c_str(),assignments[1].c_str()) ? 1 : -1;
        d.defaultMs=hand<0 ? 0 : timing.effective(hand);
    }
    void syncTiming() {
        for(auto& entry:devices) setDeviceTiming(entry.second);
    }
    void readAssignments() {
        cancelSetup();
        ReleaseDefaults stored{};
        timing={};
        if(GetPrivateProfileStructW(L"Timing",L"Defaults1",&stored,sizeof(stored),settings.c_str()) &&
            stored.valid()) timing=stored;
        assignments = {};
        std::wstring pair(65536, L'\0');
        const auto count = GetPrivateProfileStringW(section,L"DevicePaths",L"",pair.data(),
                                                    static_cast<DWORD>(pair.size()),settings.c_str());
        const bool truncated = count == pair.size()-1;
        pair.resize(count);
        const auto separator = pair.find(L'|');
        // A stored "|" deliberately clears both sides. No key means first run.
        assignmentsConfigured = !truncated && separator != std::wstring::npos &&
                                pair.find(L'|',separator+1)==std::wstring::npos;
        if (assignmentsConfigured) {
            assignments[0] = pair.substr(0, separator);
            assignments[1] = pair.substr(separator + 1);
            if (!assignments[0].empty() && !_wcsicmp(assignments[0].c_str(),assignments[1].c_str())) {
                assignments[1].clear();
                assignmentsConfigured = false;
            }
        }
        syncTiming();
    }

    void add(HANDLE handle) {
        if (devices.count(handle)) return;
        RID_DEVICE_INFO info{};
        info.cbSize = sizeof(info);
        UINT size = sizeof(info);
        if (GetRawInputDeviceInfoW(handle, RIDI_DEVICEINFO, &info, &size) == UINT(-1) ||
            info.dwType != RIM_TYPEHID || info.hid.usUsagePage != 1 ||
            (info.hid.usUsage != 4 && info.hid.usUsage != 5 && info.hid.usUsage != 8)) return;

        auto& device = devices.try_emplace(handle).first->second;
        device.number = nextNumber++;
        device.topPage = info.hid.usUsagePage;
        device.topUsage = info.hid.usUsage;
        device.vendor = info.hid.dwVendorId;
        device.product = info.hid.dwProductId;
        dirty = true;
        size = 0;
        if (GetRawInputDeviceInfoW(handle, RIDI_DEVICENAME, nullptr, &size) != UINT(-1) && size) {
            device.path.resize(size);
            if (GetRawInputDeviceInfoW(handle, RIDI_DEVICENAME, device.path.data(), &size) == UINT(-1)) {
                device.path.clear();
            } else {
                device.path.resize(wcslen(device.path.c_str()));
                HANDLE file = CreateFileW(device.path.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                          nullptr, OPEN_EXISTING, 0, nullptr);
                if (file != INVALID_HANDLE_VALUE) {
                    wchar_t name[128]{};
                    if (HidD_GetProductString(file, name, sizeof(name))) device.name = name;
                    CloseHandle(file);
                }
            }
        }

        size = 0;
        if (GetRawInputDeviceInfoW(handle, RIDI_PREPARSEDDATA, nullptr, &size) == UINT(-1) || !size) return;
        device.descriptor.resize((size + sizeof(DWORD) - 1) / sizeof(DWORD));
        if (GetRawInputDeviceInfoW(handle, RIDI_PREPARSEDDATA, device.descriptor.data(), &size) == UINT(-1) ||
            !size) return;
        HIDP_CAPS caps{};
        if (HidP_GetCaps(device.preparsed(), &caps) != HIDP_STATUS_SUCCESS) return;
        device.reportBytes = caps.InputReportByteLength;
        std::vector<HIDP_VALUE_CAPS> values(caps.NumberInputValueCaps);
        std::vector<HIDP_BUTTON_CAPS> buttons(caps.NumberInputButtonCaps);
        if ((!values.empty() && HidP_GetValueCaps(HidP_Input, values.data(), &caps.NumberInputValueCaps,
                                                device.preparsed()) != HIDP_STATUS_SUCCESS) ||
            (!buttons.empty() && HidP_GetButtonCaps(HidP_Input, buttons.data(), &caps.NumberInputButtonCaps,
                                                  device.preparsed()) != HIDP_STATUS_SUCCESS)) return;
        values.resize(caps.NumberInputValueCaps);
        buttons.resize(caps.NumberInputButtonCaps);
        for (const auto& cap : values) {
            if (cap.IsAlias) continue;
            const unsigned first = cap.IsRange ? cap.Range.UsageMin : cap.NotRange.Usage;
            const unsigned last = cap.IsRange ? cap.Range.UsageMax : cap.NotRange.Usage;
            const unsigned index = cap.IsRange ? cap.Range.DataIndexMin : cap.NotRange.DataIndex;
            for (unsigned usage = first; usage <= last; ++usage) {
                device.controls.push_back({cap.UsagePage, static_cast<USHORT>(usage), cap.ReportID,
                    static_cast<USHORT>(index + usage - first), cap.BitSize, cap.LogicalMin,
                    cap.LogicalMax, false, {}, {}});
                device.controls.back().collection = cap.LinkCollection;
            }
        }
        for (const auto& cap : buttons) {
            if (cap.IsAlias) continue;
            const unsigned first = cap.IsRange ? cap.Range.UsageMin : cap.NotRange.Usage;
            const unsigned last = cap.IsRange ? cap.Range.UsageMax : cap.NotRange.Usage;
            const unsigned index = cap.IsRange ? cap.Range.DataIndexMin : cap.NotRange.DataIndex;
            for (unsigned usage = first; usage <= last; ++usage) {
                device.controls.push_back({cap.UsagePage, static_cast<USHORT>(usage), cap.ReportID,
                    static_cast<USHORT>(index + usage - first), 1, 0, 1, true, {}, {}});
                device.controls.back().collection = cap.LinkCollection;
            }
        }
        device.indexControls(caps.NumberInputDataIndices);
        device.data.resize(HidP_MaxDataListLength(HidP_Input, device.preparsed()));
        device.loadTuning(settings);
        device.loadBindings(settings);
        setDeviceTiming(device);
        device.ready = !device.data.empty();
    }

    void enumerate() {
        UINT count = 0;
        if (GetRawInputDeviceList(nullptr, &count, sizeof(RAWINPUTDEVICELIST)) == UINT(-1)) return;
        for (;;) {
            if (!count) return;
            std::vector<RAWINPUTDEVICELIST> list(count);
            const UINT found = GetRawInputDeviceList(list.data(), &count, sizeof(RAWINPUTDEVICELIST));
            if (found == UINT(-1)) {
                if (GetLastError() == ERROR_INSUFFICIENT_BUFFER) continue;
                return;
            }
            for (UINT i = 0; i < found; ++i) {
                if (list[i].dwType == RIM_TYPEHID) add(list[i].hDevice);
            }
            return;
        }
    }

    void resetBaselines() {
        for (auto& entry : devices) {
            for (auto& control : entry.second.controls) control.baseline = control.value;
        }
    }

    unsigned matches(const std::wstring& path) const {
        if (path.empty()) return 0;
        return static_cast<unsigned>(std::count_if(devices.begin(), devices.end(), [&](const auto& entry) {
            return _wcsicmp(entry.second.path.c_str(), path.c_str()) == 0;
        }));
    }

    bool identifiable(const Device& d) const {
        return d.ready && d.number && d.path.find(L'|')==std::wstring::npos && matches(d.path)==1;
    }

    // Session numbers survive list reordering. Re-resolve a choice on use
    // so a stale selection cannot bind a replacement device after hotplug.
    const Device* identify(unsigned number) const {
        for (const auto& entry : devices) {
            const auto& d = entry.second;
            if (d.number==number && identifiable(d)) return &d;
        }
        return nullptr;
    }

    struct DeviceChoice { unsigned number; std::wstring label; };
    std::vector<DeviceChoice> deviceChoices() const {
        std::vector<DeviceChoice> choices;
        for (const auto& entry : devices) {
            const auto& d = entry.second;
            if (!identifiable(d)) continue;
            const auto first=d.name.find_first_not_of(L" \t\r\n");
            const auto last=d.name.find_last_not_of(L" \t\r\n");
            choices.push_back({d.number,first==std::wstring::npos ? L"Controller" :
                               d.name.substr(first,last-first+1)});
        }
        std::sort(choices.begin(),choices.end(),[](const auto& a,const auto& b){return a.number<b.number;});
        const auto original=choices;
        for (auto& choice : choices) {
            if (!_wcsicmp(choice.label.c_str(),L"Controller") ||
                std::any_of(original.begin(),original.end(),[&](const DeviceChoice& other){
                    return other.number!=choice.number && !_wcsicmp(choice.label.c_str(),other.label.c_str());
                })) choice.label += L" #" + std::to_wstring(choice.number);
        }
        return choices;
    }

    void update(Device& device, Control& control, int64_t value, bool& moved, ULONGLONG now) {
        if (control.value != value) {
            device.changed = true;
            dirty = true;
            unsigned id = 0;
            if (control.button && control.usage <= 128) {
                device.transition(control.usage,value != 0,control.value.has_value());
                if (value) id = control.usage;
            }
            if (control.hat()) {
                const int point = direction(control,value);
                const int old = control.value ? direction(control,*control.value) : -1;
                if (point != old) {
                    if (old >= 0) device.transition(129+old,false,true);
                    if (point >= 0) {
                        id = 129+point;
                        device.transition(id,true,control.value.has_value());
                    }
                }
            }
            if (id && control.value) {
                if (listenWindow && listenDevice == device.number) {
                    PostMessageW(listenWindow,WM_APP+2,id,device.number);
                    listenDevice = 0;
                }
            }
            if (control.button && control.usage > 128) {
                if(value) control.flashUntil=now+90;
                else if(control.value && device.defaultMs) control.flashUntil=std::max(control.flashUntil,now+device.defaultMs);
            }
        }
        control.value = value;
        if (detectingPanel>=0 && detectionGesture(control,value)) moved=true;
    }

    void decode(Device& device, BYTE* report, DWORD bytes) {
        ULONG count = static_cast<ULONG>(device.data.size());
        const auto result = HidP_GetData(HidP_Input, device.data.data(), &count, device.preparsed(),
                                         reinterpret_cast<char*>(report), bytes);
        if (result != HIDP_STATUS_SUCCESS) return;
        applyReport(device, report[0], device.data.data(), count, GetTickCount64());
    }

    // Live HID and offline simulation share the same decoded-report boundary.
    void applyReport(Device& device, BYTE reportId, const HIDP_DATA* items, ULONG count, ULONGLONG now) {
        bool moved = false;
        // Only pressed buttons appear in the data list. Consume each report's
        // entries into temporary flags, then publish both presses and releases.
        for (ULONG i = 0; i < count; ++i) {
            const auto& item = items[i];
            if (item.DataIndex >= device.byIndex.size()) continue;
            auto* control = device.byIndex[item.DataIndex];
            if (!control || control->report != reportId) continue;
            if (control->button) {
                control->pressedInReport = item.On != FALSE;
                continue;
            }
            int64_t value = item.RawValue;
            if (control->minimum < 0 && control->bits >= 1 && control->bits <= 32) {
                const int64_t modulus = int64_t{1} << control->bits;
                if (value & (modulus >> 1)) value -= modulus;
            }
            if (!control->reserved() && !control->hat() && control->maximum > control->minimum)
                control->normalized = std::clamp(float(value-control->minimum) /
                    float(int64_t(control->maximum)-control->minimum),0.f,1.f);
            // Preserve the six-axis Phase 2.2 projection without discarding other channels.
            if (control->normalized && control->page == 1 && control->usage >= 0x30 && control->usage <= 0x35) {
                constexpr int slots[]{0, 1, 3, 4, 5, 2};
                const int index = slots[control->usage - 0x30];
                device.counts[index] = value;
                device.raw[index] = control->normalized;
                if (device.capture) device.capture->observe(index,*device.raw[index]);
            }
            update(device, *control, value, moved, now);
        }
        for (auto* button : device.reportButtons[reportId]) {
            update(device, *button, button->pressedInReport ? 1 : 0, moved, now);
            button->pressedInReport = false;
        }

        if (device.edgeCount) device.finishReport(now);
        if (!moved || !identifiable(device)) return;
        if (editingPanels) {
            // Leave an opposite-side match available for a future Move/Swap
            // prompt, without changing either side on conflict.
            const bool staged=stagePanel(detectingPanel,device.path);
            detected=Detection{detectingPanel,device.number,!staged};
            detectingPanel=-1;
            dirty=true;
        } else if (stagePanel(assigning,device.path)) {
            ++assigning;
            detectingPanel = assigning==2 ? -1 : assigning;
            if (detectingPanel>=0) resetBaselines();
        }
    }

    void cancelDetection() {
        detectingPanel=-1;
        detected.reset();
    }

    bool beginDetection(int hand) {
        if (!editingPanels || hand<0 || hand>1) return false;
        detected.reset();
        detectingPanel=hand;
        resetBaselines();
        return true;
    }

    void beginSetup() {
        editingPanels = false;
        pending = {};
        assigning = 0;
        detected.reset();
        detectingPanel = 0;
        resetBaselines();
        notice.clear();
        dirty = true;
    }

    // Independent edits start at the review step. Quick Setup still detects
    // both devices in order, starting with an empty draft.
    void beginPanelEdit() {
        cancelDetection();
        editingPanels = true;
        pending = assignments;
        assigning = 2;
        notice.clear();
        dirty = true;
    }

    void cancelSetup() {
        cancelDetection();
        editingPanels = false;
        pending = {};
        assigning = -1;
        notice.clear();
        dirty = true;
    }

    bool stagePanel(int hand, const std::wstring& path) {
        if (assigning < 0 || hand < 0 || hand > 1) return false;
        if (!path.empty() && (path.find(L'|') != std::wstring::npos || matches(path)!=1 ||
            !_wcsicmp(path.c_str(),pending[1-hand].c_str()))) return false;
        pending[hand] = path;
        dirty = true;
        return true;
    }

    bool pendingValid() const {
        if (!pending[0].empty() && !_wcsicmp(pending[0].c_str(),pending[1].c_str())) return false;
        for (int hand=0; hand<2; ++hand) {
            const auto& path = pending[hand];
            // Editing one side must not require reconnecting the other.
            if (path.empty() || (editingPanels && path==assignments[hand])) continue;
            if (matches(path)!=1) return false;
        }
        return true;
    }

    bool save() {
        if (assigning != 2 || detectingPanel>=0 || !pendingValid()) return false;
        if (!editingPanels && (pending[0].empty() || pending[1].empty())) return false;
        assignments = pending;
        assignmentsConfigured = true;
        syncTiming();
        cancelSetup();
        const auto pair = assignments[0] + L"|" + assignments[1];
        const bool saved = !settings.empty() &&
            WritePrivateProfileStringW(section, L"DevicePaths", pair.c_str(), settings.c_str());
        if (!saved) notice = L"Active for this session only. Could not write settings.";
        else if (!assignments[0].empty() && !assignments[1].empty())
            notice = L"Left and right assignments saved";
        return saved;
    }
    void input(HRAWINPUT raw) {
        UINT bytes = 0;
        if (GetRawInputData(raw, RID_INPUT, nullptr, &bytes, sizeof(RAWINPUTHEADER)) == UINT(-1)) return;
        packet.resize((bytes + sizeof(DWORD) - 1) / sizeof(DWORD));
        const UINT read = GetRawInputData(raw, RID_INPUT, packet.data(), &bytes, sizeof(RAWINPUTHEADER));
        constexpr size_t payloadOffset = offsetof(RAWINPUT, data.hid.bRawData);
        if (read == UINT(-1) || read < payloadOffset) return;
        auto& event = *reinterpret_cast<RAWINPUT*>(packet.data());
        if (event.header.dwType != RIM_TYPEHID) return;
        const auto found = devices.find(event.header.hDevice);
        if (found == devices.end() || !found->second.ready) return;
        auto& hid = event.data.hid;
        if (!hid.dwSizeHid || hid.dwCount > (read - payloadOffset) / hid.dwSizeHid) return;
        for (DWORD i = 0; i < hid.dwCount; ++i) {
            decode(found->second, hid.bRawData + size_t{i} * hid.dwSizeHid, hid.dwSizeHid);
        }
    }


    Device* lookup(const std::wstring& path) {
        if (matches(path) != 1) return nullptr;
        for (auto& entry : devices) {
            if (!_wcsicmp(entry.second.path.c_str(), path.c_str())) return &entry.second;
        }
        return nullptr;
    }
};

Reading readStick(const Device* device, bool demo, int hand, ULONGLONG now) {
    Reading result;
    if (demo) {
        result.name = L"Simulated input";
        const float t = float(now % 60000) * 0.001f + hand * 2.f;
        result.axes = {0.5f + 0.38f * sinf(t * 2), 0.5f + 0.38f * cosf(t * 2),
                       0.5f + 0.45f * sinf(t), 0.5f + 0.45f * cosf(t),
                       0.5f + 0.32f * cosf(t), 0.5f + 0.32f * sinf(t)};
        result.hat = int(t * 2) % 9 - 1;
        if (int(t * 3) % 2) result.buttons.push_back(1);
        result.buttons.push_back(2 + int(t) % 8);
        return result;
    }
    if (!device) return result;
    result.name = device->name.empty() ? L"Controller #" + std::to_wstring(device->number) : device->name;
    if (!device->ready) result.name += L"  /  HID unavailable";
    auto append = [&](unsigned id) {
        for (unsigned layer=0;layer<2;++layer) {
            const unsigned index = id + layerSize*layer;
            const auto& b = device->bindings[index];
            if ((layer && !b.modifier) || (id>128 && !b.label[0]) || b.mode==2) continue;
            const auto& a = device->actions[index];
            const bool held = device->down[id] && device->modified[id] == bool(layer);
            if (!(b.mode==1 ? a.latched : (a.until > now || (!b.mode && held)))) continue;
            if (result.buttons.size() < result.actions.size()) {
                auto& title = result.actions[result.buttons.size()];
                title = b.label;
                if (b.icon) {
                    constexpr wchar_t icons[] = L" \u25cf\u25b2\u25c6\u2605\u2191";
                    std::copy_n(b.label.begin(),14,title.begin()+2);
                    title[0] = icons[b.icon];
                    title[1] = L' ';
                    title.back() = 0;
                }
            }
            result.buttons.push_back(id);
        }
    };
    for (const auto& c : device->controls) {
        if (!c.value) continue;
        if (c.button) {
            if (c.usage <= 128) append(c.usage);
            else if (*c.value || c.flashUntil > now) result.buttons.push_back(c.usage);
        } else if (c.hat()) result.hat = direction(c,*c.value);
    }
    for (unsigned i=129;i<=136;++i) append(i);
    result.axes = calibration::adjusted(device->raw,device->tuning);
    return result;
}

#include "power-input.inl"

}
