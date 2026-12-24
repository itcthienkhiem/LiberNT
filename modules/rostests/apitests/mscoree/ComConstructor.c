/*
 * PROJECT:     LiberNT API tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Test COM activation of .NET classes that cannot be constructed
 * COPYRIGHT:   Copyright 2026 LiberNT
 */

#include "ComClass.h"
#include <corerror.h>

static const char Source[] =
    "using System; using System.Runtime.InteropServices;\r\n"
    "[assembly: ComVisible(true)] [assembly: System.Reflection.AssemblyInformationalVersion(\"1.2.3\")]\r\n"
    "public class Good { }\r\n"
    "public class State { public State() { throw new InvalidOperationException(\"state\"); } }\r\n"
    "public class Null { string text; public Null() { text.Trim(); } }\r\n"
    "public class Code { public Code() { throw new COMException(\"code\", unchecked((int)0x80041234)); } }\r\n"
    "public class Heir : State { }\r\n"
    "public class Initializer { static int number = int.Parse(\"text\"); public Initializer() { number++; } }\r\n"
    "public class Argument { public Argument(int number) { } }\r\n"
    "public class Header { public Header() {\r\n"
    "  Type type = typeof(Uri).Assembly.GetType(\"System.Net.Configuration.SettingsSectionInternal\");\r\n"
    "  object section = type.InvokeMember(\"Section\", (System.Reflection.BindingFlags)4136, null, null, null);\r\n"
    "  System.Reflection.FieldInfo field = type.GetField(\"useUnsafeHeaderParsing\", (System.Reflection.BindingFlags)36);\r\n"
    "  if ((bool)field.GetValue(section)) throw new COMException(\"set\", unchecked((int)0x80041235));\r\n"
    "  field.SetValue(section, true);\r\n"
    "  if (!(bool)field.GetValue(section)) throw new COMException(\"unset\", unchecked((int)0x80041236)); } }\r\n"
    "public class Sessions { public Sessions() {\r\n"
    "  Type type = typeof(System.Net.Security.SslStream).Assembly.GetType(\"System.Net.Security.SslSessionsCache\");\r\n"
    "  if (type == null) throw new COMException(\"type\", unchecked((int)0x80041237));\r\n"
    "  ((System.Collections.Hashtable)type.GetField(\"s_CachedCreds\", (System.Reflection.BindingFlags)40).GetValue(null)).Clear(); } }\r\n"
    "public class Version { public Version() {\r\n"
    "  string path = typeof(Version).Assembly.Location, copy = path + \".tmp\", version;\r\n"
    "  byte[] data = System.IO.File.ReadAllBytes(path), key = System.Text.Encoding.Unicode.GetBytes(\"ProductVersion\");\r\n"
    "  int i = data.Length - key.Length, j = 0;\r\n"
    "  while (j != key.Length) for (i--, j = 0; j < key.Length && data[i + j] == key[j]; j++) { }\r\n"
    "  data[i - 4] *= 2;\r\n"
    "  System.IO.File.WriteAllBytes(copy, data);\r\n"
    "  try { version = System.Diagnostics.FileVersionInfo.GetVersionInfo(copy).ProductVersion; } finally { System.IO.File.Delete(copy); }\r\n"
    "  if (version != \"1.2.3\") throw new COMException(version, unchecked((int)0x80041238)); } }\r\n";

static const PCWSTR ClassNames[] = { L"Good", L"State", L"Null", L"Code", L"Heir", L"Initializer", L"Argument", L"Header", L"Sessions", L"Version" };

static const HRESULT Results[RTL_NUMBER_OF(ClassNames)] =
{
    S_OK,
    COR_E_INVALIDOPERATION,
    E_POINTER,
    0x80041234,
    COR_E_INVALIDOPERATION,
    COR_E_TYPEINITIALIZATION,
    COR_E_MEMBERACCESS,
    S_OK,
    S_OK,
    S_OK,
};

static void CheckConstructor(UINT Index, REFCLSID ClassId)
{
    IUnknown *Object = NULL;
    HRESULT hr;

    hr = CoCreateInstance(ClassId, NULL, CLSCTX_INPROC_SERVER, &IID_IUnknown, (void **)&Object);
    ok(hr == Results[Index], "%S: CoCreateInstance returned 0x%08lx\n", ClassNames[Index], hr);
    ok(!Object == FAILED(Results[Index]), "%S: the object is %p\n", ClassNames[Index], Object);
    if (Object)
        IUnknown_Release(Object);
}

START_TEST(ComConstructor)
{
    RunComClassTest("ComConstructor", Source, ClassNames, RTL_NUMBER_OF(ClassNames), CheckConstructor);
}
