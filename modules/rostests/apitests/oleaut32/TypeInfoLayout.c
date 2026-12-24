/*
 * PROJECT:     LiberNT API tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Layout of the records and unions of a created type library
 * COPYRIGHT:   Copyright 2026 LiberNT
 */

#define COBJMACROS
#include <apitest.h>
#include <ole2.h>

#define DEFAULT_ALIGNMENT 4
#define NOT_SET 0

typedef struct
{
    VARTYPE Type;
    WORD Size32;
    WORD Size64;
    WORD Align32;
    WORD Align64;
} FIELD_TEST;

static const FIELD_TEST Fields[] =
{
    { VT_I1, 1, 1, 1, 1 },
    { VT_UI1, 1, 1, 1, 1 },
    { VT_I2, 2, 2, 2, 2 },
    { VT_UI2, 2, 2, 2, 2 },
    { VT_BOOL, 2, 2, 2, 2 },
    { VT_I4, 4, 4, 4, 4 },
    { VT_UI4, 4, 4, 4, 4 },
    { VT_R4, 4, 4, 4, 4 },
    { VT_ERROR, 4, 4, 4, 4 },
    { VT_I8, 8, 8, 8, 8 },
    { VT_UI8, 8, 8, 8, 8 },
    { VT_R8, 8, 8, 8, 8 },
    { VT_DATE, 8, 8, 8, 8 },
    { VT_CY, 8, 8, 8, 8 },
    { VT_DECIMAL, 16, 16, 8, 8 },
    { VT_VARIANT, 16, 24, 8, 8 },
    { VT_BSTR, 4, 8, 4, 8 },
    { VT_UNKNOWN, 4, 8, 4, 8 },
    { VT_DISPATCH, 4, 8, 4, 8 },
    { VT_LPSTR, 4, 8, 4, 8 },
    { VT_LPWSTR, 4, 8, 4, 8 },
};

static const WORD Alignments[] = { NOT_SET, 1, 2, 4, 8, 16 };

static WORD
RoundUp(WORD Value, WORD Alignment)
{
    return (Value + Alignment - 1) / Alignment * Alignment;
}

static void
AddField(ICreateTypeInfo *Info, UINT Index, const TYPEDESC *Type)
{
    VARDESC Desc = { 0 };
    HRESULT hr;

    Desc.memid = 0x40000000 + Index;
    Desc.varkind = VAR_PERINSTANCE;
    Desc.elemdescVar.tdesc = *Type;
    hr = ICreateTypeInfo_AddVarDesc(Info, Index, &Desc);
    ok(hr == S_OK, "AddVarDesc(%u, %u) returned 0x%lx\n", Index, Type->vt, hr);
}

static void
CheckLayout(ICreateTypeInfo *Create, WORD Offset, ULONG Size, WORD Alignment)
{
    ITypeInfo *Info;
    TYPEATTR *Attr;
    VARDESC *Desc;
    HRESULT hr;

    hr = ICreateTypeInfo_LayOut(Create);
    ok(hr == S_OK, "LayOut returned 0x%lx\n", hr);
    hr = ICreateTypeInfo_QueryInterface(Create, &IID_ITypeInfo, (PVOID *)&Info);
    ok(hr == S_OK, "QueryInterface returned 0x%lx\n", hr);
    if (FAILED(hr))
        return;
    hr = ITypeInfo_GetTypeAttr(Info, &Attr);
    ok(hr == S_OK, "GetTypeAttr returned 0x%lx\n", hr);
    if (SUCCEEDED(hr))
    {
        ok(Attr->cbSizeInstance == Size, "Size is %lu, expected %lu\n", Attr->cbSizeInstance, Size);
        ok(Attr->cbAlignment == Alignment, "Alignment is %u, expected %u\n", Attr->cbAlignment, Alignment);
        ITypeInfo_ReleaseTypeAttr(Info, Attr);
    }
    hr = ITypeInfo_GetVarDesc(Info, 1, &Desc);
    ok(hr == S_OK, "GetVarDesc returned 0x%lx\n", hr);
    if (SUCCEEDED(hr))
    {
        ok(Desc->oInst == Offset, "Offset is %lu, expected %u\n", Desc->oInst, Offset);
        ITypeInfo_ReleaseVarDesc(Info, Desc);
    }
    ITypeInfo_Release(Info);
}

static ICreateTypeInfo *
CreateInfo(ICreateTypeLib2 *Library, PCWSTR Name, TYPEKIND Kind, WORD Alignment)
{
    ICreateTypeInfo *Info = NULL;
    HRESULT hr;

    hr = ICreateTypeLib2_CreateTypeInfo(Library, (LPOLESTR)Name, Kind, &Info);
    ok(hr == S_OK, "CreateTypeInfo returned 0x%lx\n", hr);
    if (FAILED(hr))
        return NULL;
    if (Alignment != NOT_SET)
    {
        hr = ICreateTypeInfo_SetAlignment(Info, Alignment);
        ok(hr == S_OK, "SetAlignment returned 0x%lx\n", hr);
    }
    return Info;
}

static void
TestField(ICreateTypeLib2 *Library, BOOL Win64, const FIELD_TEST *Test, WORD Packing, BOOL Array)
{
    const TYPEDESC Byte = { { NULL }, VT_UI1 };
    WORD Size = Win64 ? Test->Size64 : Test->Size32;
    WORD Alignment = min(Win64 ? Test->Align64 : Test->Align32, Packing == NOT_SET ? DEFAULT_ALIGNMENT : Packing);
    ARRAYDESC Elements = { { { NULL }, Test->Type }, 1, { { 3, 0 } } };
    TYPEDESC Type = { { NULL }, Test->Type };
    ICreateTypeInfo *Info;
    WCHAR Name[64];

    if (Array)
    {
        Type.lpadesc = &Elements;
        Type.vt = VT_CARRAY;
        Size *= 3;
    }
    winetest_push_context("win%u type %u packing %u array %u", Win64 ? 64 : 32, Test->Type, Packing, Array);
    wsprintfW(Name, L"Record%u_%u_%u", Test->Type, Packing, Array);
    Info = CreateInfo(Library, Name, TKIND_RECORD, Packing);
    if (Info)
    {
        AddField(Info, 0, &Byte);
        AddField(Info, 1, &Type);
        CheckLayout(Info, Alignment, RoundUp(Alignment + Size, Alignment), Alignment);
        ICreateTypeInfo_Release(Info);
    }
    wsprintfW(Name, L"Union%u_%u_%u", Test->Type, Packing, Array);
    Info = CreateInfo(Library, Name, TKIND_UNION, Packing);
    if (Info)
    {
        AddField(Info, 0, &Byte);
        AddField(Info, 1, &Type);
        CheckLayout(Info, 0, RoundUp(Size, Alignment), Alignment);
        ICreateTypeInfo_Release(Info);
    }
    winetest_pop_context();
}

static void
TestNested(ICreateTypeLib2 *Library, WORD InnerPacking, WORD OuterPacking)
{
    const TYPEDESC Byte = { { NULL }, VT_UI1 }, Double = { { NULL }, VT_R8 };
    WORD Inner = min(8, InnerPacking), Outer = min(Inner, OuterPacking);
    ICreateTypeInfo *InnerInfo, *OuterInfo;
    ITypeInfo *Info;
    TYPEDESC Type = { { NULL }, VT_USERDEFINED };
    WCHAR Name[64];
    HRESULT hr;

    winetest_push_context("inner %u outer %u", InnerPacking, OuterPacking);
    wsprintfW(Name, L"Inner%u_%u", InnerPacking, OuterPacking);
    InnerInfo = CreateInfo(Library, Name, TKIND_RECORD, InnerPacking);
    wsprintfW(Name, L"Outer%u_%u", InnerPacking, OuterPacking);
    OuterInfo = CreateInfo(Library, Name, TKIND_RECORD, OuterPacking);
    if (InnerInfo && OuterInfo)
    {
        AddField(InnerInfo, 0, &Byte);
        AddField(InnerInfo, 1, &Double);
        CheckLayout(InnerInfo, Inner, Inner + 8, Inner);
        hr = ICreateTypeInfo_QueryInterface(InnerInfo, &IID_ITypeInfo, (PVOID *)&Info);
        ok(hr == S_OK, "QueryInterface returned 0x%lx\n", hr);
        hr = ICreateTypeInfo_AddRefTypeInfo(OuterInfo, Info, &Type.hreftype);
        ok(hr == S_OK, "AddRefTypeInfo returned 0x%lx\n", hr);
        ITypeInfo_Release(Info);
        AddField(OuterInfo, 0, &Byte);
        AddField(OuterInfo, 1, &Type);
        CheckLayout(OuterInfo, Outer, RoundUp(Outer + Inner + 8, Outer), Outer);
    }
    if (InnerInfo)
        ICreateTypeInfo_Release(InnerInfo);
    if (OuterInfo)
        ICreateTypeInfo_Release(OuterInfo);
    winetest_pop_context();
}

static void
TestAlias(ICreateTypeLib2 *Library, BOOL Win64, const FIELD_TEST *Test, WORD Packing, BOOL Array)
{
    WORD Size = Win64 ? Test->Size64 : Test->Size32;
    WORD Alignment = min(Win64 ? Test->Align64 : Test->Align32, Packing == NOT_SET ? DEFAULT_ALIGNMENT : Packing);
    ARRAYDESC Elements = { { { NULL }, Test->Type }, 1, { { 3, 0 } } };
    TYPEDESC Type = { { NULL }, Test->Type };
    ICreateTypeInfo *Create;
    ITypeInfo *Info;
    TYPEATTR *Attr;
    WCHAR Name[64];
    HRESULT hr;

    if (Array)
    {
        Type.lpadesc = &Elements;
        Type.vt = VT_CARRAY;
        Size *= 3;
    }
    winetest_push_context("win%u alias of type %u packing %u array %u", Win64 ? 64 : 32, Test->Type, Packing, Array);
    wsprintfW(Name, L"Alias%u_%u_%u", Test->Type, Packing, Array);
    Create = CreateInfo(Library, Name, TKIND_ALIAS, Packing);
    if (Create)
    {
        hr = ICreateTypeInfo_SetTypeDescAlias(Create, &Type);
        ok(hr == S_OK, "SetTypeDescAlias returned 0x%lx\n", hr);
        hr = ICreateTypeInfo_LayOut(Create);
        ok(hr == S_OK, "LayOut returned 0x%lx\n", hr);
        hr = ICreateTypeInfo_QueryInterface(Create, &IID_ITypeInfo, (PVOID *)&Info);
        ok(hr == S_OK, "QueryInterface returned 0x%lx\n", hr);
        if (SUCCEEDED(hr))
        {
            hr = ITypeInfo_GetTypeAttr(Info, &Attr);
            ok(hr == S_OK, "GetTypeAttr returned 0x%lx\n", hr);
            if (SUCCEEDED(hr))
            {
                ok(Attr->cbSizeInstance == Size, "Size is %lu, expected %u\n", Attr->cbSizeInstance, Size);
                ok(Attr->cbAlignment == Alignment, "Alignment is %u, expected %u\n", Attr->cbAlignment, Alignment);
                ITypeInfo_ReleaseTypeAttr(Info, Attr);
            }
            ITypeInfo_Release(Info);
        }
        ICreateTypeInfo_Release(Create);
    }
    winetest_pop_context();
}

static void
TestRepeated(ICreateTypeLib2 *Library, WORD Packing)
{
    const TYPEDESC Byte = { { NULL }, VT_UI1 }, Double = { { NULL }, VT_R8 };
    WORD Alignment = min(8, Packing == NOT_SET ? DEFAULT_ALIGNMENT : Packing);
    ICreateTypeInfo *Info;
    WCHAR Name[64];
    HRESULT hr;

    winetest_push_context("repeated layout packing %u", Packing);
    wsprintfW(Name, L"Repeated%u", Packing);
    Info = CreateInfo(Library, Name, TKIND_RECORD, Packing);
    if (Info)
    {
        AddField(Info, 0, &Byte);
        AddField(Info, 1, &Byte);
        CheckLayout(Info, 1, 2, 1);
        AddField(Info, 2, &Double);
        CheckLayout(Info, 1, RoundUp(2, Alignment) + 8, Alignment);
        hr = ICreateTypeInfo_LayOut(Info);
        ok(hr == S_OK, "LayOut returned 0x%lx\n", hr);
        CheckLayout(Info, 1, RoundUp(2, Alignment) + 8, Alignment);
        ICreateTypeInfo_Release(Info);
    }
    winetest_pop_context();
}

static void
CheckFunctions(ITypeInfo *Info, PCSTR State, WORD Count)
{
    TYPEATTR *Attr;
    FUNCDESC *Desc;
    HRESULT hr;
    WORD i;

    hr = ITypeInfo_GetTypeAttr(Info, &Attr);
    ok(hr == S_OK, "%s: GetTypeAttr returned 0x%lx\n", State, hr);
    if (FAILED(hr))
        return;
    ok(Attr->cFuncs == Count, "%s: %u functions, expected %u\n", State, Attr->cFuncs, Count);
    ok(Attr->cbSizeVft == 7 * sizeof(PVOID), "%s: vtable size %u\n", State, Attr->cbSizeVft);
    ITypeInfo_ReleaseTypeAttr(Info, Attr);
    for (i = 0; i < Count; i++)
    {
        hr = ITypeInfo_GetFuncDesc(Info, i, &Desc);
        ok(hr == S_OK, "%s: GetFuncDesc(%u) returned 0x%lx\n", State, i, hr);
        if (FAILED(hr))
            continue;
        ok(Desc->memid == i + 1, "%s: member %u is 0x%lx\n", State, i, Desc->memid);
        ok(Desc->oVft == 0, "%s: offset %u is %u\n", State, i, Desc->oVft);
        ITypeInfo_ReleaseFuncDesc(Info, Desc);
    }
    hr = ITypeInfo_GetFuncDesc(Info, Count, &Desc);
    ok(hr == TYPE_E_ELEMENTNOTFOUND, "%s: GetFuncDesc(%u) returned 0x%lx\n", State, Count, hr);
}

static void
TestDispatch(PCWSTR Path, WORD Count, BOOL Inherit)
{
    ICreateTypeLib2 *Library;
    ICreateTypeInfo *Create;
    ITypeLib *StdOle, *Loaded;
    ITypeInfo *Info, *Base;
    FUNCDESC Desc = { 0 };
    HREFTYPE Reference;
    HRESULT hr;
    WORD i;

    winetest_push_context("dispinterface with %u functions, inherit %d", Count, Inherit);
    hr = CreateTypeLib2(sizeof(PVOID) == 8 ? SYS_WIN64 : SYS_WIN32, Path, &Library);
    ok(hr == S_OK, "CreateTypeLib2 returned 0x%lx\n", hr);
    Create = CreateInfo(Library, L"Events", TKIND_DISPATCH, NOT_SET);
    if (Inherit)
    {
        hr = LoadTypeLibEx(L"stdole2.tlb", REGKIND_NONE, &StdOle);
        ok(hr == S_OK, "LoadTypeLibEx returned 0x%lx\n", hr);
        hr = ITypeLib_GetTypeInfoOfGuid(StdOle, &IID_IDispatch, &Base);
        ok(hr == S_OK, "GetTypeInfoOfGuid returned 0x%lx\n", hr);
        hr = ICreateTypeInfo_AddRefTypeInfo(Create, Base, &Reference);
        ok(hr == S_OK, "AddRefTypeInfo returned 0x%lx\n", hr);
        hr = ICreateTypeInfo_AddImplType(Create, 0, Reference);
        ok(hr == S_OK, "AddImplType returned 0x%lx\n", hr);
        ITypeInfo_Release(Base);
        ITypeLib_Release(StdOle);
    }
    Desc.funckind = FUNC_DISPATCH;
    Desc.invkind = INVOKE_FUNC;
    Desc.callconv = CC_STDCALL;
    Desc.elemdescFunc.tdesc.vt = VT_VOID;
    for (i = 0; i < Count; i++)
    {
        Desc.memid = i + 1;
        hr = ICreateTypeInfo_AddFuncDesc(Create, i, &Desc);
        ok(hr == S_OK, "AddFuncDesc(%u) returned 0x%lx\n", i, hr);
    }
    hr = ICreateTypeInfo_LayOut(Create);
    ok(hr == S_OK, "LayOut returned 0x%lx\n", hr);
    hr = ICreateTypeInfo_QueryInterface(Create, &IID_ITypeInfo, (PVOID *)&Info);
    ok(hr == S_OK, "QueryInterface returned 0x%lx\n", hr);
    CheckFunctions(Info, "created", Count);
    ITypeInfo_Release(Info);
    hr = ICreateTypeLib2_SaveAllChanges(Library);
    ok(hr == S_OK, "SaveAllChanges returned 0x%lx\n", hr);
    ICreateTypeInfo_Release(Create);
    ICreateTypeLib2_Release(Library);

    hr = LoadTypeLibEx(Path, REGKIND_NONE, &Loaded);
    ok(hr == S_OK, "LoadTypeLibEx returned 0x%lx\n", hr);
    if (SUCCEEDED(hr))
    {
        hr = ITypeLib_GetTypeInfo(Loaded, 0, &Info);
        ok(hr == S_OK, "GetTypeInfo returned 0x%lx\n", hr);
        CheckFunctions(Info, "loaded", Count);
        ITypeInfo_Release(Info);
        ITypeLib_Release(Loaded);
    }
    winetest_pop_context();
}

static void
CheckLoaded(ICreateTypeLib2 *Library, PCWSTR Path)
{
    ITypeLib *Created, *Loaded;
    ITypeInfo *Infos[2];
    TYPEATTR *Attrs[2];
    BSTR Name;
    HRESULT hr;
    UINT i;

    hr = ICreateTypeLib2_SaveAllChanges(Library);
    ok(hr == S_OK, "SaveAllChanges returned 0x%lx\n", hr);
    hr = ICreateTypeLib2_QueryInterface(Library, &IID_ITypeLib, (PVOID *)&Created);
    ok(hr == S_OK, "QueryInterface returned 0x%lx\n", hr);
    hr = LoadTypeLibEx(Path, REGKIND_NONE, &Loaded);
    ok(hr == S_OK, "LoadTypeLibEx returned 0x%lx\n", hr);
    if (FAILED(hr))
    {
        ITypeLib_Release(Created);
        return;
    }
    ok_int(ITypeLib_GetTypeInfoCount(Loaded), ITypeLib_GetTypeInfoCount(Created));
    for (i = 0; i < ITypeLib_GetTypeInfoCount(Loaded); i++)
    {
        ITypeLib_GetTypeInfo(Created, i, &Infos[0]);
        ITypeLib_GetTypeInfo(Loaded, i, &Infos[1]);
        ITypeLib_GetDocumentation(Loaded, i, &Name, NULL, NULL, NULL);
        ITypeInfo_GetTypeAttr(Infos[0], &Attrs[0]);
        ITypeInfo_GetTypeAttr(Infos[1], &Attrs[1]);
        ok(Attrs[1]->cbSizeInstance == Attrs[0]->cbSizeInstance, "%S: loaded size is %lu, created %lu\n",
           Name, Attrs[1]->cbSizeInstance, Attrs[0]->cbSizeInstance);
        ok(Attrs[1]->cbAlignment == Attrs[0]->cbAlignment, "%S: loaded alignment is %u, created %u\n",
           Name, Attrs[1]->cbAlignment, Attrs[0]->cbAlignment);
        ITypeInfo_ReleaseTypeAttr(Infos[0], Attrs[0]);
        ITypeInfo_ReleaseTypeAttr(Infos[1], Attrs[1]);
        ITypeInfo_Release(Infos[0]);
        ITypeInfo_Release(Infos[1]);
        SysFreeString(Name);
    }
    ITypeLib_Release(Loaded);
    ITypeLib_Release(Created);
}

START_TEST(TypeInfoLayout)
{
    WCHAR Directory[MAX_PATH], Path[MAX_PATH];
    ICreateTypeLib2 *Library;
    BOOL Win64;
    HRESULT hr;
    ULONG i, j;

    GetTempPathW(_countof(Directory), Directory);
    GetTempFileNameW(Directory, L"tlb", 0, Path);
    for (Win64 = FALSE; Win64 <= TRUE; Win64++)
    {
        hr = CreateTypeLib2(Win64 ? SYS_WIN64 : SYS_WIN32, Path, &Library);
        ok(hr == S_OK, "CreateTypeLib2 returned 0x%lx\n", hr);
        if (FAILED(hr))
            continue;
        for (i = 0; i < _countof(Fields); i++)
        {
            for (j = 0; j < _countof(Alignments); j++)
            {
                TestField(Library, Win64, &Fields[i], Alignments[j], FALSE);
                TestField(Library, Win64, &Fields[i], Alignments[j], TRUE);
                TestAlias(Library, Win64, &Fields[i], Alignments[j], FALSE);
                TestAlias(Library, Win64, &Fields[i], Alignments[j], TRUE);
            }
        }
        for (i = 0; i < _countof(Alignments); i++)
            TestRepeated(Library, Alignments[i]);
        for (i = 1; i < _countof(Alignments); i++)
        {
            for (j = 1; j < _countof(Alignments); j++)
                TestNested(Library, Alignments[i], Alignments[j]);
        }
        if (Win64 == (sizeof(PVOID) == 8))
            CheckLoaded(Library, Path);
        ICreateTypeLib2_Release(Library);
    }
    for (i = 0; i < 3; i++)
    {
        TestDispatch(Path, i, FALSE);
        TestDispatch(Path, i, TRUE);
    }
    DeleteFileW(Path);
}
