/*
 * PROJECT:     LiberNT API tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Compile .NET classes and create each one through COM in a process of its own
 * COPYRIGHT:   Copyright 2026 LiberNT
 */

#include "ComClass.h"

static void GetClassId(UINT Index, GUID *ClassId)
{
    static const GUID First = { 0x5b0d6e1d, 0x7a0f, 0x4c43, { 0x9d, 0x5e, 0x6b, 0x1a, 0x2f, 0x7c, 0x90, 0x11 } };

    *ClassId = First;
    ClassId->Data1 += Index;
}

static BOOL WriteText(PCWSTR Path, PCSTR Text)
{
    DWORD Length = lstrlenA(Text), Written = 0;
    HANDLE File;

    File = CreateFileW(Path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (File == INVALID_HANDLE_VALUE)
        return FALSE;
    if (!WriteFile(File, Text, Length, &Written, NULL))
        Written = 0;
    CloseHandle(File);
    return Written == Length;
}

static BOOL WriteManifest(PCWSTR Path, const PCWSTR *ClassNames, UINT Count)
{
    CHAR Text[4096];
    WCHAR Name[40];
    GUID ClassId;
    UINT i;

    StringCchCopyA(Text, RTL_NUMBER_OF(Text),
                   "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n"
                   "<assembly xmlns=\"urn:schemas-microsoft-com:asm.v1\" manifestVersion=\"1.0\">\r\n"
                   "<assemblyIdentity name=\"classes\" version=\"0.0.0.0\" type=\"win32\"/>\r\n");
    for (i = 0; i < Count; i++)
    {
        size_t Length = lstrlenA(Text);

        GetClassId(i, &ClassId);
        StringFromGUID2(&ClassId, Name, RTL_NUMBER_OF(Name));
        StringCchPrintfA(Text + Length, RTL_NUMBER_OF(Text) - Length,
                         "<clrClass clsid=\"%S\" threadingModel=\"Both\" name=\"%S\" runtimeVersion=\"v4.0.30319\"/>\r\n",
                         Name, ClassNames[i]);
    }
    StringCchCatA(Text, RTL_NUMBER_OF(Text), "<file name=\"classes.dll\"/>\r\n</assembly>\r\n");
    return WriteText(Path, Text);
}

BOOL CompileClasses(PCSTR Source, PCWSTR SourcePath, PCWSTR LibraryPath)
{
    static const PCWSTR Compilers[] =
    {
        L"Microsoft.NET\\Framework\\v4.0.30319\\csc.exe",
        L"Microsoft.NET\\Framework\\v2.0.50727\\csc.exe",
    };
    WCHAR Windows[MAX_PATH], Command[4 * MAX_PATH];
    STARTUPINFOW Startup = { sizeof(Startup) };
    PROCESS_INFORMATION Process;
    DWORD ExitCode;
    UINT i;

    if (!WriteText(SourcePath, Source))
        return FALSE;

    GetWindowsDirectoryW(Windows, RTL_NUMBER_OF(Windows));
    for (i = 0; i < RTL_NUMBER_OF(Compilers); i++)
    {
        StringCchPrintfW(Command, RTL_NUMBER_OF(Command), L"\"%s\\%s\" /nologo /t:library /r:Microsoft.VisualBasic.dll /r:System.Drawing.dll \"/out:%s\" \"%s\"",
                         Windows, Compilers[i], LibraryPath, SourcePath);
        if (!CreateProcessW(NULL, Command, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &Startup, &Process))
            continue;
        WaitForSingleObject(Process.hProcess, INFINITE);
        ExitCode = 1;
        GetExitCodeProcess(Process.hProcess, &ExitCode);
        CloseHandle(Process.hThread);
        CloseHandle(Process.hProcess);
        if (ExitCode == 0 && GetFileAttributesW(LibraryPath) != INVALID_FILE_ATTRIBUTES)
            return TRUE;
    }
    return FALSE;
}

static void CheckClass(UINT Index, void (*Check)(UINT Index, REFCLSID ClassId))
{
    ACTCTXW Context = { sizeof(Context) };
    WCHAR Path[MAX_PATH];
    ULONG_PTR Cookie;
    GUID ClassId;
    HANDLE hContext;
    HRESULT hr;

    GetModuleFileNameW(NULL, Path, RTL_NUMBER_OF(Path));
    lstrcpyW(wcsrchr(Path, L'\\') + 1, L"classes.manifest");
    Context.lpSource = Path;
    hContext = CreateActCtxW(&Context);
    ok(hContext != INVALID_HANDLE_VALUE, "CreateActCtxW failed with %lu\n", GetLastError());
    if (hContext == INVALID_HANDLE_VALUE)
        return;
    ok(ActivateActCtx(hContext, &Cookie), "ActivateActCtx failed with %lu\n", GetLastError());

    hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    ok(hr == S_OK, "CoInitializeEx returned 0x%08lx\n", hr);

    GetClassId(Index, &ClassId);
    Check(Index, &ClassId);

    lstrcpyW(wcsrchr(Path, L'\\') + 1, L"classes.done");
    ok(WriteText(Path, "done"), "The result is not written\n");
}

void
RunComClassTest(PCSTR TestName, PCSTR Source, const PCWSTR *ClassNames, UINT Count, void (*Check)(UINT Index, REFCLSID ClassId))
{
    WCHAR Folder[MAX_PATH], SourcePath[MAX_PATH], LibraryPath[MAX_PATH], ManifestPath[MAX_PATH];
    WCHAR DonePath[MAX_PATH], ProgramPath[MAX_PATH], OwnPath[MAX_PATH], Command[MAX_PATH + 64];
    STARTUPINFOW Startup = { sizeof(Startup) };
    PROCESS_INFORMATION Process;
    char **argv;
    UINT i;

    if (winetest_get_mainargs(&argv) >= 3)
    {
        CheckClass(atoi(argv[2]), Check);
        return;
    }

    GetTempPathW(RTL_NUMBER_OF(OwnPath), OwnPath);
    StringCchPrintfW(Folder, RTL_NUMBER_OF(Folder), L"%sComClass%lx", OwnPath, GetCurrentProcessId());
    StringCchPrintfW(SourcePath, RTL_NUMBER_OF(SourcePath), L"%s\\classes.cs", Folder);
    StringCchPrintfW(LibraryPath, RTL_NUMBER_OF(LibraryPath), L"%s\\classes.dll", Folder);
    StringCchPrintfW(ManifestPath, RTL_NUMBER_OF(ManifestPath), L"%s\\classes.manifest", Folder);
    StringCchPrintfW(ProgramPath, RTL_NUMBER_OF(ProgramPath), L"%s\\classes.exe", Folder);
    StringCchPrintfW(DonePath, RTL_NUMBER_OF(DonePath), L"%s\\classes.done", Folder);
    GetModuleFileNameW(NULL, OwnPath, RTL_NUMBER_OF(OwnPath));

    ok(CreateDirectoryW(Folder, NULL), "CreateDirectoryW failed with %lu\n", GetLastError());
    if (!CompileClasses(Source, SourcePath, LibraryPath))
    {
        skip("There is no C# compiler\n");
        goto Cleanup;
    }
    ok(WriteManifest(ManifestPath, ClassNames, Count), "The manifest is not written\n");
    ok(CopyFileW(OwnPath, ProgramPath, FALSE), "CopyFileW failed with %lu\n", GetLastError());

    for (i = 0; i < Count; i++)
    {
        StringCchPrintfW(Command, RTL_NUMBER_OF(Command), L"\"%s\" %S %u", ProgramPath, TestName, i);
        if (!CreateProcessW(NULL, Command, NULL, NULL, FALSE, 0, NULL, NULL, &Startup, &Process))
        {
            ok(FALSE, "CreateProcessW failed with %lu\n", GetLastError());
            continue;
        }
        winetest_wait_child_process(Process.hProcess);
        CloseHandle(Process.hThread);
        CloseHandle(Process.hProcess);
        ok(DeleteFileW(DonePath), "%S: the process ended early\n", ClassNames[i]);
    }

Cleanup:
    DeleteFileW(SourcePath);
    DeleteFileW(LibraryPath);
    DeleteFileW(ManifestPath);
    DeleteFileW(ProgramPath);
    ok(RemoveDirectoryW(Folder), "RemoveDirectoryW failed with %lu\n", GetLastError());
}
