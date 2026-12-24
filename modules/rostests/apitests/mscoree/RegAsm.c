/*
 * PROJECT:     LiberNT API tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Test the exit codes and the registry script of the assembly registration tool
 * COPYRIGHT:   Copyright 2026 LiberNT
 */

#include "ComClass.h"

static const char Source[] =
    "using System; using System.Reflection; using System.Runtime.InteropServices;\r\n"
    "[assembly: ComVisible(true)] [assembly: AssemblyVersion(\"1.2.3.4\")] [assembly: Guid(\"0f7c4b2e-53c1-4b0e-9d6a-3a3d3f0a1b2c\")]\r\n"
    "namespace Space {\r\n"
    "  public class Plain { }\r\n"
    "  [Guid(\"5a0c6d1e-1111-4c43-9d5e-6b1a2f7c9011\"), ProgId(\"Named.Tool\")] public class Tool { public class Inner { } }\r\n"
    "  [ProgId(\"\")] public class Nameless { }\r\n"
    "  public class Argument { public Argument(int value) { } }\r\n"
    "  public abstract class Base { public Base() { } }\r\n"
    "  [ComVisible(false)] public class Hidden { }\r\n"
    "  public class Generic<T> { }\r\n"
    "  public static class Helper { }\r\n"
    "  class Internal { }\r\n"
    "  public struct Point { public int X; }\r\n"
    "  public enum Color { Red }\r\n"
    "  public interface IThing { }\r\n"
    "}\r\n";

static const char Script[] =
    "REGEDIT4\r\n"
    "\r\n"
    "[HKEY_CLASSES_ROOT\\Space.Plain]\r\n"
    "@=\"Space.Plain\"\r\n"
    "\r\n"
    "[HKEY_CLASSES_ROOT\\Space.Plain\\CLSID]\r\n"
    "@=\"{5DEEA362-AAB4-3A49-B421-8F88C5BB21FD}\"\r\n"
    "\r\n"
    "[HKEY_CLASSES_ROOT\\CLSID\\{5DEEA362-AAB4-3A49-B421-8F88C5BB21FD}]\r\n"
    "@=\"Space.Plain\"\r\n"
    "\r\n"
    "[HKEY_CLASSES_ROOT\\CLSID\\{5DEEA362-AAB4-3A49-B421-8F88C5BB21FD}\\InprocServer32]\r\n"
    "@=\"mscoree.dll\"\r\n"
    "\"ThreadingModel\"=\"Both\"\r\n"
    "\"Class\"=\"Space.Plain\"\r\n"
    "\"Assembly\"=\"classes, Version=1.2.3.4, Culture=neutral, PublicKeyToken=null\"\r\n"
    "\"RuntimeVersion\"=\"v4.0.30319\"\r\n"
    "\r\n"
    "[HKEY_CLASSES_ROOT\\CLSID\\{5DEEA362-AAB4-3A49-B421-8F88C5BB21FD}\\InprocServer32\\1.2.3.4]\r\n"
    "\"Class\"=\"Space.Plain\"\r\n"
    "\"Assembly\"=\"classes, Version=1.2.3.4, Culture=neutral, PublicKeyToken=null\"\r\n"
    "\"RuntimeVersion\"=\"v4.0.30319\"\r\n"
    "\r\n"
    "[HKEY_CLASSES_ROOT\\CLSID\\{5DEEA362-AAB4-3A49-B421-8F88C5BB21FD}\\ProgId]\r\n"
    "@=\"Space.Plain\"\r\n"
    "\r\n"
    "[HKEY_CLASSES_ROOT\\CLSID\\{5DEEA362-AAB4-3A49-B421-8F88C5BB21FD}\\Implemented Categories\\{62C8FE65-4EBB-45E7-B440-6E39B2CDBF29}]\r\n"
    "\r\n"
    "[HKEY_CLASSES_ROOT\\Named.Tool]\r\n"
    "@=\"Space.Tool\"\r\n"
    "\r\n"
    "[HKEY_CLASSES_ROOT\\Named.Tool\\CLSID]\r\n"
    "@=\"{5A0C6D1E-1111-4C43-9D5E-6B1A2F7C9011}\"\r\n"
    "\r\n"
    "[HKEY_CLASSES_ROOT\\CLSID\\{5A0C6D1E-1111-4C43-9D5E-6B1A2F7C9011}]\r\n"
    "@=\"Space.Tool\"\r\n"
    "\r\n"
    "[HKEY_CLASSES_ROOT\\CLSID\\{5A0C6D1E-1111-4C43-9D5E-6B1A2F7C9011}\\InprocServer32]\r\n"
    "@=\"mscoree.dll\"\r\n"
    "\"ThreadingModel\"=\"Both\"\r\n"
    "\"Class\"=\"Space.Tool\"\r\n"
    "\"Assembly\"=\"classes, Version=1.2.3.4, Culture=neutral, PublicKeyToken=null\"\r\n"
    "\"RuntimeVersion\"=\"v4.0.30319\"\r\n"
    "\r\n"
    "[HKEY_CLASSES_ROOT\\CLSID\\{5A0C6D1E-1111-4C43-9D5E-6B1A2F7C9011}\\InprocServer32\\1.2.3.4]\r\n"
    "\"Class\"=\"Space.Tool\"\r\n"
    "\"Assembly\"=\"classes, Version=1.2.3.4, Culture=neutral, PublicKeyToken=null\"\r\n"
    "\"RuntimeVersion\"=\"v4.0.30319\"\r\n"
    "\r\n"
    "[HKEY_CLASSES_ROOT\\CLSID\\{5A0C6D1E-1111-4C43-9D5E-6B1A2F7C9011}\\ProgId]\r\n"
    "@=\"Named.Tool\"\r\n"
    "\r\n"
    "[HKEY_CLASSES_ROOT\\CLSID\\{5A0C6D1E-1111-4C43-9D5E-6B1A2F7C9011}\\Implemented Categories\\{62C8FE65-4EBB-45E7-B440-6E39B2CDBF29}]\r\n"
    "\r\n"
    "[HKEY_CLASSES_ROOT\\Space.Tool+Inner]\r\n"
    "@=\"Space.Tool+Inner\"\r\n"
    "\r\n"
    "[HKEY_CLASSES_ROOT\\Space.Tool+Inner\\CLSID]\r\n"
    "@=\"{3DCE5E96-027A-30E6-95F2-109C14F875D5}\"\r\n"
    "\r\n"
    "[HKEY_CLASSES_ROOT\\CLSID\\{3DCE5E96-027A-30E6-95F2-109C14F875D5}]\r\n"
    "@=\"Space.Tool+Inner\"\r\n"
    "\r\n"
    "[HKEY_CLASSES_ROOT\\CLSID\\{3DCE5E96-027A-30E6-95F2-109C14F875D5}\\InprocServer32]\r\n"
    "@=\"mscoree.dll\"\r\n"
    "\"ThreadingModel\"=\"Both\"\r\n"
    "\"Class\"=\"Space.Tool+Inner\"\r\n"
    "\"Assembly\"=\"classes, Version=1.2.3.4, Culture=neutral, PublicKeyToken=null\"\r\n"
    "\"RuntimeVersion\"=\"v4.0.30319\"\r\n"
    "\r\n"
    "[HKEY_CLASSES_ROOT\\CLSID\\{3DCE5E96-027A-30E6-95F2-109C14F875D5}\\InprocServer32\\1.2.3.4]\r\n"
    "\"Class\"=\"Space.Tool+Inner\"\r\n"
    "\"Assembly\"=\"classes, Version=1.2.3.4, Culture=neutral, PublicKeyToken=null\"\r\n"
    "\"RuntimeVersion\"=\"v4.0.30319\"\r\n"
    "\r\n"
    "[HKEY_CLASSES_ROOT\\CLSID\\{3DCE5E96-027A-30E6-95F2-109C14F875D5}\\ProgId]\r\n"
    "@=\"Space.Tool+Inner\"\r\n"
    "\r\n"
    "[HKEY_CLASSES_ROOT\\CLSID\\{3DCE5E96-027A-30E6-95F2-109C14F875D5}\\Implemented Categories\\{62C8FE65-4EBB-45E7-B440-6E39B2CDBF29}]\r\n"
    "\r\n"
    "[HKEY_CLASSES_ROOT\\CLSID\\{51E62509-28CF-3BA9-B6E3-A21626897034}]\r\n"
    "@=\"Space.Nameless\"\r\n"
    "\r\n"
    "[HKEY_CLASSES_ROOT\\CLSID\\{51E62509-28CF-3BA9-B6E3-A21626897034}\\InprocServer32]\r\n"
    "@=\"mscoree.dll\"\r\n"
    "\"ThreadingModel\"=\"Both\"\r\n"
    "\"Class\"=\"Space.Nameless\"\r\n"
    "\"Assembly\"=\"classes, Version=1.2.3.4, Culture=neutral, PublicKeyToken=null\"\r\n"
    "\"RuntimeVersion\"=\"v4.0.30319\"\r\n"
    "\r\n"
    "[HKEY_CLASSES_ROOT\\CLSID\\{51E62509-28CF-3BA9-B6E3-A21626897034}\\InprocServer32\\1.2.3.4]\r\n"
    "\"Class\"=\"Space.Nameless\"\r\n"
    "\"Assembly\"=\"classes, Version=1.2.3.4, Culture=neutral, PublicKeyToken=null\"\r\n"
    "\"RuntimeVersion\"=\"v4.0.30319\"\r\n"
    "\r\n"
    "[HKEY_CLASSES_ROOT\\CLSID\\{51E62509-28CF-3BA9-B6E3-A21626897034}\\Implemented Categories\\{62C8FE65-4EBB-45E7-B440-6E39B2CDBF29}]\r\n"
    "\r\n"
    "[HKEY_CLASSES_ROOT\\Record\\{961ABAEF-7858-3848-99DE-CEE10C2DEA0A}\\1.2.3.4]\r\n"
    "\"Class\"=\"Space.Point\"\r\n"
    "\"Assembly\"=\"classes, Version=1.2.3.4, Culture=neutral, PublicKeyToken=null\"\r\n"
    "\"RuntimeVersion\"=\"v4.0.30319\"\r\n"
    "\r\n"
    "[HKEY_CLASSES_ROOT\\Record\\{0767B4D6-1BBD-3CA5-8C90-EA6643B280AF}\\1.2.3.4]\r\n"
    "\"Class\"=\"Space.Color\"\r\n"
    "\"Assembly\"=\"classes, Version=1.2.3.4, Culture=neutral, PublicKeyToken=null\"\r\n"
    "\"RuntimeVersion\"=\"v4.0.30319\"\r\n";

static DWORD Run(PCWSTR Program, PCWSTR Arguments)
{
    STARTUPINFOW Startup = { sizeof(Startup) };
    PROCESS_INFORMATION Process;
    WCHAR Command[6 * MAX_PATH];
    DWORD ExitCode = MAXDWORD;

    StringCchPrintfW(Command, RTL_NUMBER_OF(Command), L"\"%s\" /nologo /silent %s", Program, Arguments);
    if (!CreateProcessW(NULL, Command, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &Startup, &Process))
    {
        ok(FALSE, "%S does not start: %lu\n", Program, GetLastError());
        return ExitCode;
    }
    WaitForSingleObject(Process.hProcess, INFINITE);
    ok(GetExitCodeProcess(Process.hProcess, &ExitCode), "GetExitCodeProcess failed with %lu\n", GetLastError());
    CloseHandle(Process.hThread);
    CloseHandle(Process.hProcess);
    return ExitCode;
}

static void CheckScript(PCWSTR Path)
{
    static CHAR Text[0x4000];
    HANDLE File;
    DWORD Length = 0;
    PCSTR Expected = Script, Line = Text;
    UINT Number;

    File = CreateFileW(Path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    ok(File != INVALID_HANDLE_VALUE, "There is no script: %lu\n", GetLastError());
    if (File == INVALID_HANDLE_VALUE)
        return;
    ok(ReadFile(File, Text, sizeof(Text) - 1, &Length, NULL), "ReadFile failed with %lu\n", GetLastError());
    CloseHandle(File);
    Text[Length] = 0;
    ok(Length == sizeof(Script) - 1, "The script has %lu bytes, expected %lu\n", Length, (ULONG)sizeof(Script) - 1);
    for (Number = 1; *Expected && *Line; Number++)
    {
        size_t Size = strcspn(Line, "\n"), ExpectedSize = strcspn(Expected, "\n");

        ok(Size == ExpectedSize && !memcmp(Line, Expected, Size), "Line %u is %.*s\n", Number, (int)Size, Line);
        Line += Size + (Line[Size] != 0);
        Expected += ExpectedSize + (Expected[ExpectedSize] != 0);
    }
}

static void TestTool(PCWSTR Program, PCWSTR Folder, PCWSTR LibraryPath)
{
    WCHAR Arguments[4 * MAX_PATH], ScriptPath[MAX_PATH];
    DWORD ExitCode;

    StringCchPrintfW(ScriptPath, RTL_NUMBER_OF(ScriptPath), L"%s\\classes.reg", Folder);

    StringCchPrintfW(Arguments, RTL_NUMBER_OF(Arguments), L"\"%s\" \"/regfile:%s\"", LibraryPath, ScriptPath);
    ExitCode = Run(Program, Arguments);
    ok(ExitCode == 0, "/regfile returned %lu\n", ExitCode);
    CheckScript(ScriptPath);
    DeleteFileW(ScriptPath);

    StringCchPrintfW(Arguments, RTL_NUMBER_OF(Arguments), L"\"%s\" /regfile", LibraryPath);
    ExitCode = Run(Program, Arguments);
    ok(ExitCode == 0, "/regfile without a name returned %lu\n", ExitCode);
    CheckScript(ScriptPath);
    DeleteFileW(ScriptPath);

    StringCchPrintfW(Arguments, RTL_NUMBER_OF(Arguments), L"\"%s\\missing.dll\" /regfile", Folder);
    ExitCode = Run(Program, Arguments);
    ok(ExitCode == 100, "A missing file returned %lu\n", ExitCode);

    StringCchPrintfW(Arguments, RTL_NUMBER_OF(Arguments), L"\"%s\" /regfile /tlb", LibraryPath);
    ExitCode = Run(Program, Arguments);
    ok(ExitCode == 100, "/regfile with /tlb returned %lu\n", ExitCode);

    StringCchPrintfW(Arguments, RTL_NUMBER_OF(Arguments), L"\"%s\" /regfile /unregister", LibraryPath);
    ExitCode = Run(Program, Arguments);
    ok(ExitCode == 100, "/regfile with /unregister returned %lu\n", ExitCode);

    StringCchPrintfW(Arguments, RTL_NUMBER_OF(Arguments), L"\"%s\" /regfile /strange", LibraryPath);
    ExitCode = Run(Program, Arguments);
    ok(ExitCode == 100, "An unknown option returned %lu\n", ExitCode);

    ExitCode = Run(Program, L"/help");
    ok(ExitCode == 0, "/help returned %lu\n", ExitCode);

    ok(GetFileAttributesW(ScriptPath) == INVALID_FILE_ATTRIBUTES, "A script is left\n");
}

START_TEST(RegAsm)
{
    static const PCWSTR Tools[] =
    {
        L"Microsoft.NET\\Framework\\v4.0.30319\\RegAsm.exe",
#ifdef _WIN64
        L"Microsoft.NET\\Framework64\\v4.0.30319\\RegAsm.exe",
#endif
    };
    WCHAR Folder[MAX_PATH], SourcePath[MAX_PATH], LibraryPath[MAX_PATH], Windows[MAX_PATH], Program[MAX_PATH];
    UINT i;

    GetTempPathW(RTL_NUMBER_OF(Program), Program);
    StringCchPrintfW(Folder, RTL_NUMBER_OF(Folder), L"%sRegAsm%lx", Program, GetCurrentProcessId());
    StringCchPrintfW(SourcePath, RTL_NUMBER_OF(SourcePath), L"%s\\classes.cs", Folder);
    StringCchPrintfW(LibraryPath, RTL_NUMBER_OF(LibraryPath), L"%s\\classes.dll", Folder);
    ok(CreateDirectoryW(Folder, NULL), "CreateDirectoryW failed with %lu\n", GetLastError());
    if (CompileClasses(Source, SourcePath, LibraryPath))
    {
        GetWindowsDirectoryW(Windows, RTL_NUMBER_OF(Windows));
        for (i = 0; i < RTL_NUMBER_OF(Tools); i++)
        {
            StringCchPrintfW(Program, RTL_NUMBER_OF(Program), L"%s\\%s", Windows, Tools[i]);
            winetest_push_context("%S", Tools[i]);
            TestTool(Program, Folder, LibraryPath);
            winetest_pop_context();
        }
    }
    else
    {
        skip("There is no C# compiler\n");
    }
    DeleteFileW(SourcePath);
    DeleteFileW(LibraryPath);
    ok(RemoveDirectoryW(Folder), "RemoveDirectoryW failed with %lu\n", GetLastError());
}
