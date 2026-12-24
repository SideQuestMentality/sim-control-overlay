// Copyright (C) 2026 SideQuestMentality
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <windows.h>
#include <shlobj.h>
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <string>

namespace storage {
namespace fs = std::filesystem;
constexpr wchar_t defaultName[] = L"ControlVisualizer.ini";
constexpr wchar_t prefix[] = L"ControlVisualizer-";

inline bool validName(const std::wstring& name) {
    return !name.empty() && name.size() <= 36 && name.front() != L' ' && name.back() != L' ' &&
        name.find_first_not_of(L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 _-") ==
            std::wstring::npos;
}

inline std::wstring namedProfile(const std::wstring& file) {
    constexpr size_t start = ARRAYSIZE(prefix)-1;
    if (file.size() <= start+4 || _wcsnicmp(file.c_str(),prefix,start) ||
        _wcsicmp(file.c_str()+file.size()-4,L".ini")) return {};
    auto name = file.substr(start,file.size()-start-4);
    if (!validName(name) || !_wcsicmp(name.c_str(),L"Default")) return {};
    return name;
}

inline fs::path localFolder() {
    PWSTR raw = nullptr;
    const HRESULT result = SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&raw);
    fs::path folder;
    if (SUCCEEDED(result) && raw) folder = fs::path(raw)/L"SimControlOverlay";
    CoTaskMemFree(raw);
    return folder;
}

// Test write access without changing an INI or creating an empty default profile.
inline bool writable(const fs::path& file) {
    const bool existing = fs::exists(file);
    auto probe = file;
    if (!existing) probe += L"." + std::to_wstring(GetCurrentProcessId()) + L".probe";
    HANDLE handle = CreateFileW(probe.c_str(),GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,
        nullptr,existing ? OPEN_EXISTING : CREATE_NEW,
        existing ? FILE_ATTRIBUTE_NORMAL : FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_DELETE_ON_CLOSE,nullptr);
    if (handle==INVALID_HANDLE_VALUE) return false;
    CloseHandle(handle);
    return true;
}

inline bool sameContents(const fs::path& a, const fs::path& b) {
    std::ifstream left(a,std::ios::binary), right(b,std::ios::binary);
    if (!left || !right) return false;
    std::array<char,8192> x,y;
    do {
        left.read(x.data(),x.size());
        right.read(y.data(),y.size());
        if (left.bad() || right.bad() || left.gcount()!=right.gcount() ||
            !std::equal(x.begin(),x.begin()+left.gcount(),y.begin())) return false;
    } while (left && right);
    return left.eof() && right.eof();
}

// Leave the old file untouched. Publish only a complete copy, without replacement.
inline bool copyProfile(const fs::path& source, const fs::path& dest, bool& conflict) {
    if (fs::exists(dest)) {
        const DWORD current = GetFileAttributesW(dest.c_str());
        if (current & (FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)) return false;
        if (!sameContents(source,dest)) conflict = true;
        return true;
    }
    auto temp = dest;
    temp += L"." + std::to_wstring(GetCurrentProcessId()) + L"." + std::to_wstring(GetTickCount64()) + L".tmp";
    if (!CopyFileW(source.c_str(),temp.c_str(),TRUE)) return false;
    const bool ok = SetFileAttributesW(temp.c_str(),FILE_ATTRIBUTE_NORMAL) &&
        sameContents(source,temp) && MoveFileExW(temp.c_str(),dest.c_str(),MOVEFILE_WRITE_THROUGH);
    if (!ok) DeleteFileW(temp.c_str());
    return ok;
}

inline bool migrate(const fs::path& beside, const fs::path& folder, bool& conflict) {
    const auto done = folder/L".profiles-migrated-v1";
    if (fs::exists(done)) return fs::is_regular_file(done);
    if (fs::equivalent(beside,folder)) return true;
    bool found = false, hasDefault = false;
    for (const auto& entry : fs::directory_iterator(beside)) {
        const auto file = entry.path().filename();
        const bool isDefault = !_wcsicmp(file.c_str(),defaultName);
        if (!isDefault && namedProfile(file.wstring()).empty()) continue;
        const DWORD attributes = GetFileAttributesW(entry.path().c_str());
        if (attributes==INVALID_FILE_ATTRIBUTES) return false;
        if (attributes & (FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)) continue;
        if (isDefault) {
            hasDefault = true;
            continue;
        }
        if (!copyProfile(entry.path(),folder/file,conflict)) return false;
        found = true;
    }
    // The default file selects the active profile. Copy it last so a failed
    // migration never selects a named file that has not been copied yet.
    if (hasDefault) {
        if (!copyProfile(beside/defaultName,folder/defaultName,conflict)) return false;
        found = true;
    }
    if (!found) return true;
    // A later rename or deletion in Profiles must survive the next launch.
    HANDLE marker = CreateFileW(done.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if (marker==INVALID_HANDLE_VALUE) return false;
    CloseHandle(marker);
    return true;
}
} // namespace storage
