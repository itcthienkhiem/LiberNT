/*
 * PROJECT:     LiberNT API tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Shared code of the tests that create .NET classes through COM
 * COPYRIGHT:   Copyright 2026 LiberNT
 */

#pragma once

#define COBJMACROS
#include <apitest.h>
#include <windef.h>
#include <winbase.h>
#include <objbase.h>
#include <strsafe.h>

BOOL CompileClasses(PCSTR Source, PCWSTR SourcePath, PCWSTR LibraryPath);

void
RunComClassTest(PCSTR TestName, PCSTR Source, const PCWSTR *ClassNames, UINT Count, void (*Check)(UINT Index, REFCLSID ClassId));
