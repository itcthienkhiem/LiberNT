/*
 * PROJECT:     LiberNT unit tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Tests the shortcuts lntget creates for portable applications
 * COPYRIGHT:   Copyright 2026 LiberNT
 */

#include <apitest.h>
#include <shlobj.h>

#include "portable.hpp"

using namespace lntget;

static bool Exists(const std::wstring &path)
{
    return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

static std::wstring SystemCopy(const std::wstring &root, const wchar_t *name)
{
    wchar_t system[MAX_PATH];
    const std::wstring target = root + L"\\" + name;

    GetSystemDirectoryW(system, MAX_PATH);
    ok(CopyFileW((std::wstring(system) + L"\\" + name).c_str(), target.c_str(), FALSE), "CopyFile failed: %lu\n",
       GetLastError());
    return target;
}

START_TEST(PortableShortcut)
{
    wchar_t temp[MAX_PATH];
    GetTempPathW(MAX_PATH, temp);
    const std::wstring root = std::wstring(temp) + L"lntget-shortcut-" + std::to_wstring(GetCurrentProcessId());
    const std::wstring programs = root + L"\\programs", desktop = root + L"\\desktop";

    ok(CreateDirectoryW(root.c_str(), NULL), "CreateDirectory failed: %lu\n", GetLastError());
    CreateDirectoryW(programs.c_str(), NULL);
    CreateDirectoryW(desktop.c_str(), NULL);
    const std::wstring window = SystemCopy(root, L"notepad.exe");
    const std::wstring console = SystemCopy(root, L"cmd.exe");

    std::vector<std::wstring> created;
    Status status = CreateShortcuts(L"Command: Tool", {console}, {programs, desktop}, created);
    ok(!!status, "failed with %lu\n", status.code);
    ok(created.empty(), "%u shortcuts for a console program\n", (unsigned)created.size());

    status = CreateShortcuts(L"Uni/Key", {window}, {programs, desktop}, created);
    ok(!!status, "failed with %lu\n", status.code);
    ok(created.size() == 2, "%u shortcuts for a window program, expected 2\n", (unsigned)created.size());
    ok(Exists(programs + L"\\Uni_Key.lnk"), "no shortcut among the programs\n");
    ok(Exists(desktop + L"\\Uni_Key.lnk"), "no shortcut on the desktop\n");

    std::vector<std::wstring> other;
    const std::wstring second = SystemCopy(root, L"taskmgr.exe");
    status = CreateShortcuts(L"Uni/Key", {second}, {programs, desktop}, other);
    ok(!!status, "failed with %lu\n", status.code);
    ok(other.empty(), "%u shortcuts of another program overwritten\n", (unsigned)other.size());

    RemoveShortcuts(created);
    ok(!Exists(programs + L"\\Uni_Key.lnk"), "the shortcut among the programs stays\n");
    ok(!Exists(desktop + L"\\Uni_Key.lnk"), "the shortcut on the desktop stays\n");

    DeleteFileW(window.c_str());
    DeleteFileW(console.c_str());
    DeleteFileW(second.c_str());
    RemoveDirectoryW(programs.c_str());
    RemoveDirectoryW(desktop.c_str());
    RemoveDirectoryW(root.c_str());
}
