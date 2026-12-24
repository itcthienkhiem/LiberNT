/*
 * PROJECT:     LiberNT Wine Mono payload
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Export the COM visible types of an assembly to a type library
 * COPYRIGHT:   Copyright 2026 LiberNT
 */

using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using CT = System.Runtime.InteropServices.ComTypes;

[ComImport, Guid("00020405-0000-0000-C000-000000000046"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
interface ICreateTypeInfo
{
    void SetGuid(ref Guid guid);
    void SetTypeFlags(uint flags);
    void SetDocString([MarshalAs(UnmanagedType.LPWStr)] string text);
    void SetHelpContext(uint context);
    void SetVersion(ushort major, ushort minor);
    void AddRefTypeInfo(CT.ITypeInfo info, out int reference);
    void AddFuncDesc(uint index, ref CT.FUNCDESC desc);
    void AddImplType(uint index, int reference);
    void SetImplTypeFlags(uint index, int flags);
    void SetAlignment(ushort alignment);
    void SetSchema([MarshalAs(UnmanagedType.LPWStr)] string schema);
    void AddVarDesc(uint index, ref CT.VARDESC desc);
    void SetFuncAndParamNames(uint index, [MarshalAs(UnmanagedType.LPArray, ArraySubType = UnmanagedType.LPWStr)] string[] names, uint count);
    void SetVarName(uint index, [MarshalAs(UnmanagedType.LPWStr)] string name);
    void SetTypeDescAlias(ref CT.TYPEDESC desc);
    void DefineFuncAsDllEntry(uint index, [MarshalAs(UnmanagedType.LPWStr)] string dll, [MarshalAs(UnmanagedType.LPWStr)] string name);
    void SetFuncDocString(uint index, [MarshalAs(UnmanagedType.LPWStr)] string text);
    void SetVarDocString(uint index, [MarshalAs(UnmanagedType.LPWStr)] string text);
    void SetFuncHelpContext(uint index, uint context);
    void SetVarHelpContext(uint index, uint context);
    void SetMops(uint index, [MarshalAs(UnmanagedType.BStr)] string mops);
    void SetTypeIdldesc(IntPtr desc);
    void LayOut();
    void DeleteFuncDesc(uint index);
    void DeleteFuncDescByMemId(int id, int kind);
    void DeleteVarDesc(uint index);
    void DeleteVarDescByMemId(int id);
    void DeleteImplType(uint index);
    void SetCustData(ref Guid guid, IntPtr value);
}

[ComImport, Guid("0002040F-0000-0000-C000-000000000046"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
interface ICreateTypeLib2
{
    [PreserveSig]
    int CreateTypeInfo([MarshalAs(UnmanagedType.LPWStr)] string name, CT.TYPEKIND kind, out IntPtr info);
    void SetName([MarshalAs(UnmanagedType.LPWStr)] string name);
    void SetVersion(ushort major, ushort minor);
    void SetGuid(ref Guid guid);
    void SetDocString([MarshalAs(UnmanagedType.LPWStr)] string text);
    void SetHelpFileName([MarshalAs(UnmanagedType.LPWStr)] string name);
    void SetHelpContext(uint context);
    void SetLcid(int lcid);
    void SetLibFlags(uint flags);
    void SaveAllChanges();
    void DeleteTypeInfo([MarshalAs(UnmanagedType.LPWStr)] string name);
    void SetCustData(ref Guid guid, IntPtr value);
}

static class ComGuids
{
    static readonly byte[] NameSpace = { 0x69, 0xf9, 0xcb, 0xc9, 0xda, 0x05, 0x11, 0xd1, 0x94, 0x08, 0x00, 0x00, 0xf8, 0x08, 0x34, 0x60 };

    static Guid FromHash(List<byte> data)
    {
        byte[] hash;
        if (((NameSpace.Length + data.Count) & 1) != 0)
            data.Add(0);
        using (MD5 md5 = MD5.Create())
            hash = md5.ComputeHash(NameSpace.Concat(data).ToArray());
        hash[6] = (byte)((hash[6] & 0x0f) | 0x30);
        hash[8] = (byte)((hash[8] & 0x3f) | 0x80);
        Array.Reverse(hash, 0, 4);
        Array.Reverse(hash, 4, 2);
        Array.Reverse(hash, 6, 2);
        return new Guid(hash);
    }

    static List<byte> LibraryData(Assembly assembly)
    {
        AssemblyName name = assembly.GetName();
        Version version = name.Version;
        byte[] key = name.GetPublicKey();
        var data = new List<byte>();
        object[] compatible = assembly.GetCustomAttributes(typeof(ComCompatibleVersionAttribute), false);

        if (compatible.Length != 0)
        {
            var attribute = (ComCompatibleVersionAttribute)compatible[0];
            version = new Version(attribute.MajorVersion, attribute.MinorVersion, attribute.BuildNumber, attribute.RevisionNumber);
        }
        data.AddRange(Encoding.Unicode.GetBytes(name.Name.ToLowerInvariant().Replace('.', '_').Replace(' ', '_')));
        data.AddRange(Encoding.ASCII.GetBytes("TypeLib"));
        foreach (int part in new[] { version.Major, version.Major, version.Build, version.Revision })
            data.AddRange(BitConverter.GetBytes((ushort)part));
        if (version.Minor != 0)
            data.AddRange(BitConverter.GetBytes((ushort)version.Minor));
        if (key != null)
            data.AddRange(key);
        return data;
    }

    static Guid? FromAttribute(ICustomAttributeProvider provider)
    {
        object[] attributes = provider.GetCustomAttributes(typeof(GuidAttribute), false);
        return attributes.Length == 0 ? (Guid?)null : new Guid(((GuidAttribute)attributes[0]).Value);
    }

    public static Guid Library(Assembly assembly)
    {
        return FromAttribute(assembly) ?? FromHash(LibraryData(assembly));
    }

    public static Version LibraryVersion(Assembly assembly)
    {
        object[] attributes = assembly.GetCustomAttributes(typeof(TypeLibVersionAttribute), false);
        Version version = assembly.GetName().Version;
        if (attributes.Length != 0)
            return new Version(((TypeLibVersionAttribute)attributes[0]).MajorVersion, ((TypeLibVersionAttribute)attributes[0]).MinorVersion);
        return version.Major == 0 && version.Minor == 0 ? new Version(1, 0) : new Version(version.Major, version.Minor);
    }

    public static Guid Class(Type type)
    {
        Guid? guid = FromAttribute(type);
        if (guid.HasValue)
            return guid.Value;
        var data = new List<byte>(Encoding.Unicode.GetBytes(type.FullName));
        data.AddRange(LibraryData(type.Assembly));
        return FromHash(data);
    }

    public static Guid Interface(Type type)
    {
        return FromAttribute(type) ?? Members(type, TypeLibraryExporter.Declared(type));
    }

    public static Guid Members(Type type, IEnumerable<MethodInfo> methods)
    {
        var data = new List<byte>(Encoding.Unicode.GetBytes(type.FullName));
        foreach (MethodInfo method in methods)
        {
            data.AddRange(Encoding.UTF8.GetBytes(Signature(method)));
            foreach (ParameterInfo parameter in method.GetParameters())
                data.Add((byte)parameter.Attributes);
        }
        return FromHash(data);
    }

    static string Name(Type type)
    {
        return string.IsNullOrEmpty(type.Namespace) || type.IsNested ? type.Name : type.Namespace + "." + type.Name;
    }

    static string Signature(Type type)
    {
        if (type.IsByRef)
            return Signature(type.GetElementType()) + "&";
        if (type.IsPointer)
            return Signature(type.GetElementType()) + "*";
        if (type.IsArray)
            return Signature(type.GetElementType()) + "[" + new string(',', type.GetArrayRank() - 1) + "]";
        if (type.IsGenericParameter)
            return (type.DeclaringMethod != null ? "!!" : "!") + type.GenericParameterPosition;
        if (type.IsGenericType && !type.IsGenericTypeDefinition)
            return Signature(type.GetGenericTypeDefinition()) + "<" + string.Join(",", type.GetGenericArguments().Select(Signature).ToArray()) + ">";
        if (!type.IsEnum)
        {
            switch (type.FullName)
            {
            case "System.Void": return "void";
            case "System.Boolean": return "bool";
            case "System.Char": return "wchar";
            case "System.SByte": return "int8";
            case "System.Byte": return "unsigned int8";
            case "System.Int16": return "int16";
            case "System.UInt16": return "unsigned int16";
            case "System.Int32": return "int32";
            case "System.UInt32": return "unsigned int32";
            case "System.Int64": return "int64";
            case "System.UInt64": return "unsigned int64";
            case "System.Single": return "float32";
            case "System.Double": return "float64";
            case "System.IntPtr": return "int";
            case "System.UIntPtr": return "unsigned int";
            case "System.TypedReference": return "refany";
            }
        }
        return (type.IsValueType ? "value class " : "class ") + Name(type);
    }

    static string Signature(MethodInfo method)
    {
        return (method.IsStatic ? "" : "instance ") + (method.IsGenericMethod ? "generic " : "") + Signature(method.ReturnType) +
               "(" + string.Join(",", method.GetParameters().Select(p => Signature(p.ParameterType)).ToArray()) + ")";
    }
}

class TypeLibraryExporter
{
    const int S_OK = 0;
    const int TYPE_E_AMBIGUOUSNAME = unchecked((int)0x8002802C);
    const int IMPLTYPEFLAG_FDEFAULT = 1;
    const int IMPLTYPEFLAG_FSOURCE = 2;
    const int TYPEFLAG_FCANCREATE = 0x2;
    const int TYPEFLAG_FHIDDEN = 0x10;
    const int TYPEFLAG_FDUAL = 0x40;
    const int TYPEFLAG_FNONEXTENSIBLE = 0x80;
    const int TYPEFLAG_FOLEAUTOMATION = 0x100;
    const int TYPEFLAG_FDISPATCHABLE = 0x1000;
    const int DISPID_VALUE = 0;
    const int DISPID_NEWENUM = -4;

    static readonly Guid ManagedName = new Guid("0F21F359-AB84-41E8-9A78-36D110E6D2F9");
    static readonly Guid ExportedFromComPlus = new Guid("90883F05-3D28-11D2-8F17-00A0C9A6186D");
    static readonly Guid StdOle = new Guid("00020430-0000-0000-C000-000000000046");
    static readonly int ElementSize = Marshal.SizeOf(typeof(CT.ELEMDESC));

    class Entry
    {
        public Type Type;
        public string Name;
        public CT.TYPEKIND Kind;
        public Guid Guid;
        public int Flags;
        public bool Dual;
        public bool ClassInterface;
        public List<MethodInfo> Methods;
        public ICreateTypeInfo Info;
        public Dictionary<Type, int> References = new Dictionary<Type, int>();
        public Dictionary<string, int> Libraries = new Dictionary<string, int>();
    }

    [DllImport("oleaut32", CharSet = CharSet.Unicode, PreserveSig = false)]
    static extern void CreateTypeLib2(CT.SYSKIND kind, string file, out ICreateTypeLib2 library);

    [DllImport("oleaut32", PreserveSig = true)]
    static extern int LoadRegTypeLib(ref Guid guid, ushort major, ushort minor, int lcid, out CT.ITypeLib library);

    readonly Assembly assembly;
    readonly bool win64 = IntPtr.Size == 8;
    readonly List<Entry> entries = new List<Entry>();
    readonly Dictionary<Type, Entry> types = new Dictionary<Type, Entry>();
    readonly Dictionary<Type, Entry> classInterfaces = new Dictionary<Type, Entry>();
    readonly Dictionary<Guid, CT.ITypeLib> libraries = new Dictionary<Guid, CT.ITypeLib>();
    readonly List<IntPtr> memory = new List<IntPtr>();

    TypeLibraryExporter(Assembly assembly)
    {
        this.assembly = assembly;
    }

    public static void Export(Assembly assembly, string path)
    {
        new TypeLibraryExporter(assembly).Run(path);
    }

    static T Attribute<T>(ICustomAttributeProvider provider) where T : Attribute
    {
        object[] attributes = provider.GetCustomAttributes(typeof(T), false);
        return attributes.Length == 0 ? null : (T)attributes[0];
    }

    static bool MemberVisible(ICustomAttributeProvider member)
    {
        var attribute = Attribute<ComVisibleAttribute>(member);
        return attribute == null || attribute.Value;
    }

    static PropertyInfo PropertyOf(MethodInfo method)
    {
        const BindingFlags all = BindingFlags.Instance | BindingFlags.Static | BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.DeclaredOnly;
        return method.DeclaringType.GetProperties(all).FirstOrDefault(
            p => IsSame(p.GetGetMethod(true), method) || IsSame(p.GetSetMethod(true), method));
    }

    static bool IsSame(MethodInfo left, MethodInfo right)
    {
        return left != null && left.MetadataToken == right.MetadataToken && left.Module == right.Module;
    }

    static bool MethodVisible(MethodInfo method)
    {
        if (method.IsGenericMethod || !MemberVisible(method))
            return false;
        PropertyInfo property = PropertyOf(method);
        return property == null || MemberVisible(property);
    }

    public static IEnumerable<MethodInfo> Declared(Type type)
    {
        const BindingFlags declared = BindingFlags.Instance | BindingFlags.Public | BindingFlags.DeclaredOnly;
        IEnumerable<MethodInfo> methods = type.GetMethods(declared);
        if (type == typeof(object))
        {
            string[] order = { "ToString", "Equals", "GetHashCode", "GetType" };
            return methods.OrderBy(m => Array.IndexOf(order, m.Name));
        }
        return methods.OrderBy(m => m.MetadataToken).Where(MethodVisible);
    }

    static IEnumerable<MethodInfo> ClassMembers(Type type)
    {
        var chain = new List<Type>();
        for (Type t = type; t != null; t = t.BaseType)
            chain.Insert(0, t);
        return chain.SelectMany(t => Declared(t).Where(
            m => t == typeof(object) || !m.IsVirtual || (m.Attributes & MethodAttributes.NewSlot) != 0));
    }

    static ClassInterfaceType ClassInterfaceOf(Type type)
    {
        var attribute = Attribute<ClassInterfaceAttribute>(type) ?? Attribute<ClassInterfaceAttribute>(type.Assembly);
        return attribute == null ? ClassInterfaceType.AutoDispatch : attribute.Value;
    }

    public static bool IsExported(Type type)
    {
        return type.IsVisible && Marshal.IsTypeVisibleFromCom(type) && !type.ContainsGenericParameters && !type.IsImport;
    }

    public static IEnumerable<Type> TypesOf(Assembly assembly)
    {
        return assembly.GetTypes().Where(IsExported);
    }

    void Collect()
    {
        foreach (Type type in TypesOf(assembly))
        {
            var entry = new Entry { Type = type, Name = type.Name };
            if (type.IsEnum || type.IsValueType)
            {
                entry.Kind = type.IsEnum ? CT.TYPEKIND.TKIND_ENUM : CT.TYPEKIND.TKIND_RECORD;
                entry.Guid = ComGuids.Class(type);
            }
            else if (type.IsInterface)
            {
                var attribute = Attribute<InterfaceTypeAttribute>(type);
                ComInterfaceType kind = attribute == null ? ComInterfaceType.InterfaceIsDual : attribute.Value;
                entry.Kind = kind == ComInterfaceType.InterfaceIsIDispatch ? CT.TYPEKIND.TKIND_DISPATCH : CT.TYPEKIND.TKIND_INTERFACE;
                entry.Dual = kind == ComInterfaceType.InterfaceIsDual;
                entry.Flags = kind == ComInterfaceType.InterfaceIsIUnknown ? TYPEFLAG_FOLEAUTOMATION :
                              kind == ComInterfaceType.InterfaceIsIDispatch ? TYPEFLAG_FDISPATCHABLE :
                              TYPEFLAG_FDUAL | TYPEFLAG_FDISPATCHABLE | TYPEFLAG_FOLEAUTOMATION;
                entry.Methods = Declared(type).ToList();
                entry.Guid = ComGuids.Interface(type);
            }
            else
            {
                entry.Kind = CT.TYPEKIND.TKIND_COCLASS;
                entry.Guid = ComGuids.Class(type);
                entry.Flags = Registration.IsCreatable(type) ? TYPEFLAG_FCANCREATE : 0;
                AddClassInterface(type);
            }
            types[type] = entry;
            entries.Add(entry);
        }
        List<Entry> interfaces = entries.Where(e => classInterfaces.ContainsKey(e.Type)).Select(e => classInterfaces[e.Type]).ToList();
        AssignNames();
        entries.AddRange(interfaces);
    }

    void AssignNames()
    {
        var used = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        var repeated = new HashSet<string>(entries.GroupBy(e => e.Name, StringComparer.OrdinalIgnoreCase).Where(g => g.Count() > 1).Select(g => g.Key),
                                           StringComparer.OrdinalIgnoreCase);
        var renamed = new List<Entry>();

        foreach (Entry entry in entries)
        {
            if (!entry.Type.IsNested && repeated.Contains(entry.Name))
                entry.Name = entry.Type.FullName.Replace('.', '_');
        }
        foreach (Entry entry in entries)
        {
            if (used.Add(entry.Name))
                continue;
            string name = entry.Name + "_2";
            for (int i = 3; !used.Add(name); i++)
                name = name.Substring(0, name.Length - 2) + "_" + i;
            entry.Name = name;
            renamed.Add(entry);
        }
        entries.RemoveAll(renamed.Contains);
        entries.AddRange(renamed);
        foreach (Entry entry in classInterfaces.Values)
            entry.Name = "_" + types[entry.Type].Name;
    }

    void AddClassInterface(Type type)
    {
        ClassInterfaceType kind = ClassInterfaceOf(type);
        if (kind == ClassInterfaceType.None)
            return;
        var entry = new Entry { Type = type, Name = "_" + type.Name, Kind = CT.TYPEKIND.TKIND_INTERFACE, Dual = true, ClassInterface = true };
        entry.Flags = TYPEFLAG_FHIDDEN | TYPEFLAG_FDUAL | TYPEFLAG_FDISPATCHABLE | TYPEFLAG_FOLEAUTOMATION;
        if (kind == ClassInterfaceType.AutoDual)
        {
            entry.Flags |= TYPEFLAG_FNONEXTENSIBLE;
            entry.Methods = ClassMembers(type).ToList();
        }
        else
            entry.Methods = new List<MethodInfo>();
        entry.Guid = ComGuids.Members(type, entry.Methods);
        classInterfaces[type] = entry;
    }

    IntPtr Allocate(int size)
    {
        IntPtr block = Marshal.AllocCoTaskMem(size);
        for (int i = 0; i < size; i++)
            Marshal.WriteByte(block, i, 0);
        memory.Add(block);
        return block;
    }

    IntPtr VariantOf(object value)
    {
        IntPtr variant = Allocate(8 + 2 * IntPtr.Size);
        Marshal.GetNativeVariantForObject(value, variant);
        return variant;
    }

    CT.ITypeLib LoadLibrary(Guid guid, Version version)
    {
        CT.ITypeLib library;
        if (!libraries.TryGetValue(guid, out library))
        {
            if (LoadRegTypeLib(ref guid, (ushort)version.Major, (ushort)version.Minor, 0, out library) != S_OK)
                library = null;
            libraries[guid] = library;
        }
        return library;
    }

    int? LibraryReference(Entry owner, CT.ITypeLib library, string name)
    {
        int reference;
        if (library == null)
            return null;
        if (owner.Libraries.TryGetValue(name, out reference))
            return reference;
        for (int i = 0; i < library.GetTypeInfoCount(); i++)
        {
            string text, doc, help;
            int context;
            library.GetDocumentation(i, out text, out doc, out context, out help);
            if (text != name)
                continue;
            CT.ITypeInfo info;
            library.GetTypeInfo(i, out info);
            owner.Info.AddRefTypeInfo(info, out reference);
            owner.Libraries[name] = reference;
            return reference;
        }
        return null;
    }

    int StdOleReference(Entry owner, string name)
    {
        int? reference = LibraryReference(owner, LoadLibrary(StdOle, new Version(2, 0)), name);
        if (!reference.HasValue)
            throw new TypeLoadException("The type library of OLE Automation does not contain " + name);
        return reference.Value;
    }

    int? Reference(Entry owner, Type type, bool classInterface)
    {
        Entry target;
        int reference;
        if ((classInterface ? classInterfaces : types).TryGetValue(type, out target))
        {
            Dictionary<Type, int> known = owner.References;
            if (!classInterface && known.TryGetValue(type, out reference))
                return reference;
            owner.Info.AddRefTypeInfo((CT.ITypeInfo)target.Info, out reference);
            if (!classInterface)
                known[type] = reference;
            return reference;
        }
        if (type.Assembly == assembly || !IsExported(type))
            return null;
        return LibraryReference(owner, LoadLibrary(ComGuids.Library(type.Assembly), ComGuids.LibraryVersion(type.Assembly)),
                                (classInterface ? "_" : "") + type.Name);
    }

    static CT.TYPEDESC Simple(VarEnum type)
    {
        return new CT.TYPEDESC { vt = (short)type };
    }

    CT.TYPEDESC Wrap(VarEnum type, CT.TYPEDESC inner)
    {
        IntPtr block = Allocate(Marshal.SizeOf(typeof(CT.TYPEDESC)));
        Marshal.StructureToPtr(inner, block, false);
        return new CT.TYPEDESC { vt = (short)type, lpValue = block };
    }

    static CT.TYPEDESC User(int reference)
    {
        return new CT.TYPEDESC { vt = (short)VarEnum.VT_USERDEFINED, lpValue = new IntPtr(reference) };
    }

    CT.TYPEDESC InterfacePointer(int? reference)
    {
        return reference.HasValue ? Wrap(VarEnum.VT_PTR, User(reference.Value)) : Simple(VarEnum.VT_UNKNOWN);
    }

    static bool IsLibraryEnum(Type type)
    {
        Type underlying = Enum.GetUnderlyingType(type);
        return underlying == typeof(int) || underlying == typeof(uint);
    }

    static bool IsExportable(Type type)
    {
        while (type.IsByRef || type.IsPointer)
            type = type.GetElementType();
        if (type.IsEnum)
            return IsExported(type) || !IsLibraryEnum(type);
        return type.IsPrimitive || type == typeof(void) || type == typeof(decimal) || type == typeof(DateTime) || type == typeof(Guid) ||
               type.FullName == "System.Drawing.Color" || (!type.IsValueType && !type.IsGenericType) || IsExported(type);
    }

    static bool IsExportable(MethodInfo method)
    {
        return IsExportable(method.ReturnType) && method.GetParameters().All(p => IsExportable(p.ParameterType));
    }

    CT.TYPEDESC DefaultInterface(Entry owner, Type type)
    {
        if (!IsExported(type))
            return Simple(VarEnum.VT_UNKNOWN);
        for (Type t = type; t != null && t != typeof(object); t = t.BaseType)
        {
            var attribute = Attribute<ComDefaultInterfaceAttribute>(t);
            if (attribute != null && attribute.Value != null)
                return InterfacePointer(Reference(owner, attribute.Value, false));
            if (!IsExported(t))
                continue;
            if (ClassInterfaceOf(t) != ClassInterfaceType.None)
                return InterfacePointer(Reference(owner, t, true));
            foreach (Type implemented in OwnInterfaces(t))
            {
                int? reference = Reference(owner, implemented, false);
                if (reference.HasValue)
                    return InterfacePointer(reference);
            }
        }
        return InterfacePointer(Reference(owner, typeof(object), true));
    }

    CT.TYPEDESC? Marshalled(Entry owner, Type type, MarshalAsAttribute marshal, bool field)
    {
        Type element = type.IsArray ? type.GetElementType() : null;
        switch (marshal.Value)
        {
        case UnmanagedType.Bool: return Simple(VarEnum.VT_I4);
        case UnmanagedType.I1: return Simple(VarEnum.VT_I1);
        case UnmanagedType.U1: return Simple(VarEnum.VT_UI1);
        case UnmanagedType.I2: return Simple(VarEnum.VT_I2);
        case UnmanagedType.U2: return Simple(VarEnum.VT_UI2);
        case UnmanagedType.I4: return Simple(VarEnum.VT_I4);
        case UnmanagedType.U4: return Simple(VarEnum.VT_UI4);
        case UnmanagedType.I8: return Simple(VarEnum.VT_I8);
        case UnmanagedType.U8: return Simple(VarEnum.VT_UI8);
        case UnmanagedType.R4: return Simple(VarEnum.VT_R4);
        case UnmanagedType.R8: return Simple(VarEnum.VT_R8);
        case UnmanagedType.Currency: return Simple(VarEnum.VT_CY);
        case UnmanagedType.BStr: return Simple(VarEnum.VT_BSTR);
        case UnmanagedType.LPStr: return Simple(VarEnum.VT_LPSTR);
        case UnmanagedType.LPWStr: return Simple(VarEnum.VT_LPWSTR);
        case UnmanagedType.IUnknown: return Simple(VarEnum.VT_UNKNOWN);
        case UnmanagedType.IDispatch: return Simple(VarEnum.VT_DISPATCH);
        case UnmanagedType.VariantBool: return Simple(VarEnum.VT_BOOL);
        case UnmanagedType.Error: return Simple(VarEnum.VT_HRESULT);
        case UnmanagedType.SysInt: return Simple(win64 ? VarEnum.VT_I8 : VarEnum.VT_I4);
        case UnmanagedType.SysUInt: return Simple(win64 ? VarEnum.VT_UI8 : VarEnum.VT_UI4);
        case UnmanagedType.Struct:
            if (type == typeof(object))
                return Simple(VarEnum.VT_VARIANT);
            break;
        case UnmanagedType.Interface:
            if (type == typeof(object))
                return Simple(VarEnum.VT_UNKNOWN);
            break;
        case UnmanagedType.SafeArray:
            if (element != null && marshal.SafeArraySubType != VarEnum.VT_EMPTY)
                return Wrap(VarEnum.VT_SAFEARRAY, Simple(marshal.SafeArraySubType));
            break;
        case UnmanagedType.LPArray:
            if (element != null)
                return Wrap(VarEnum.VT_PTR, Map(owner, element, null, false, true));
            break;
        case UnmanagedType.ByValArray:
            if (element != null && field)
                return CArray(Map(owner, element, null, true, true), marshal.SizeConst);
            break;
        case UnmanagedType.ByValTStr:
            return CArray(Simple(VarEnum.VT_UI1), marshal.SizeConst);
        }
        return null;
    }

    CT.TYPEDESC CArray(CT.TYPEDESC element, int count)
    {
        int size = Marshal.SizeOf(typeof(CT.TYPEDESC));
        IntPtr block = Allocate(size + 12);
        Marshal.StructureToPtr(element, block, false);
        Marshal.WriteInt16(block, size, 1);
        Marshal.WriteInt32(block, size + 4, count);
        return new CT.TYPEDESC { vt = (short)VarEnum.VT_CARRAY, lpValue = block };
    }

    CT.TYPEDESC Map(Entry owner, Type type, MarshalAsAttribute marshal, bool field, bool unicode)
    {
        if (type.IsByRef)
            return Wrap(VarEnum.VT_PTR, Map(owner, type.GetElementType(), marshal, field, unicode));
        if (type.IsPointer)
            return Wrap(VarEnum.VT_PTR, Map(owner, type.GetElementType(), null, field, unicode));
        if (marshal != null)
        {
            CT.TYPEDESC? marshalled = Marshalled(owner, type, marshal, field);
            if (marshalled.HasValue)
                return marshalled.Value;
        }
        if (type.IsArray)
            return Wrap(VarEnum.VT_SAFEARRAY, Map(owner, type.GetElementType(), null, false, true));
        if (type.IsGenericType || type.IsGenericParameter)
            return Simple(VarEnum.VT_UNKNOWN);

        switch (type.FullName)
        {
        case "System.Void": return Simple(VarEnum.VT_VOID);
        case "System.Boolean": return Simple(field ? VarEnum.VT_I4 : VarEnum.VT_BOOL);
        case "System.Char": return Simple(field && !unicode ? VarEnum.VT_UI1 : VarEnum.VT_UI2);
        case "System.SByte": return Simple(VarEnum.VT_I1);
        case "System.Byte": return Simple(VarEnum.VT_UI1);
        case "System.Int16": return Simple(VarEnum.VT_I2);
        case "System.UInt16": return Simple(VarEnum.VT_UI2);
        case "System.Int32": return Simple(VarEnum.VT_I4);
        case "System.UInt32": return Simple(VarEnum.VT_UI4);
        case "System.Int64": return Simple(VarEnum.VT_I8);
        case "System.UInt64": return Simple(VarEnum.VT_UI8);
        case "System.Single": return Simple(VarEnum.VT_R4);
        case "System.Double": return Simple(VarEnum.VT_R8);
        case "System.String": return Simple(!field ? VarEnum.VT_BSTR : unicode ? VarEnum.VT_LPWSTR : VarEnum.VT_LPSTR);
        case "System.Object": return Simple(field ? VarEnum.VT_UNKNOWN : VarEnum.VT_VARIANT);
        case "System.IntPtr": return Simple(win64 ? VarEnum.VT_I8 : VarEnum.VT_I4);
        case "System.UIntPtr": return Simple(win64 ? VarEnum.VT_UI8 : VarEnum.VT_UI4);
        case "System.Text.StringBuilder": return Simple(VarEnum.VT_LPWSTR);
        case "System.Decimal": return Simple(VarEnum.VT_DECIMAL);
        case "System.DateTime": return Simple(VarEnum.VT_DATE);
        case "System.Guid": return User(StdOleReference(owner, "GUID"));
        case "System.Drawing.Color": return User(StdOleReference(owner, "OLE_COLOR"));
        case "System.Collections.IEnumerator": return Wrap(VarEnum.VT_PTR, User(StdOleReference(owner, "IEnumVARIANT")));
        }

        if (type.IsEnum)
        {
            if (!IsLibraryEnum(type))
                return Map(owner, Enum.GetUnderlyingType(type), null, field, unicode);
            int? reference = Reference(owner, type, false);
            return reference.HasValue ? User(reference.Value) : Map(owner, Enum.GetUnderlyingType(type), null, field, unicode);
        }
        if (type.IsValueType)
        {
            int? reference = Reference(owner, type, false);
            return reference.HasValue ? User(reference.Value) : Simple(VarEnum.VT_UNKNOWN);
        }
        if (type.IsInterface)
            return InterfacePointer(Reference(owner, type, false));
        return DefaultInterface(owner, type);
    }

    static bool IsReferenceProperty(CT.TYPEDESC type)
    {
        VarEnum vt = (VarEnum)type.vt;
        if (vt == VarEnum.VT_PTR)
            return (VarEnum)((CT.TYPEDESC)Marshal.PtrToStructure(type.lpValue, typeof(CT.TYPEDESC))).vt == VarEnum.VT_USERDEFINED;
        return vt == VarEnum.VT_VARIANT || vt == VarEnum.VT_UNKNOWN || vt == VarEnum.VT_DISPATCH;
    }

    static MarshalAsAttribute MarshalOf(ICustomAttributeProvider provider)
    {
        return Attribute<MarshalAsAttribute>(provider);
    }

    static int? DispIdOf(ICustomAttributeProvider member)
    {
        var attribute = Attribute<DispIdAttribute>(member);
        return attribute == null ? (int?)null : attribute.Value;
    }

    class Member
    {
        public MethodInfo Method;
        public PropertyInfo Property;
        public string Name;
        public int Id;
        public int Slot;
        public CT.INVOKEKIND Kind;
        public bool Setter { get { return (Kind & (CT.INVOKEKIND.INVOKE_PROPERTYPUT | CT.INVOKEKIND.INVOKE_PROPERTYPUTREF)) != 0; } }
    }

    List<Member> MembersOf(Entry entry)
    {
        var members = new List<Member>();
        var names = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        var properties = new Dictionary<PropertyInfo, Member>();
        var attribute = (DefaultMemberAttribute)System.Attribute.GetCustomAttribute(entry.Type, typeof(DefaultMemberAttribute));
        string defaultName = attribute == null ? null : attribute.MemberName;
        int slot = entry.Dual || entry.Kind == CT.TYPEKIND.TKIND_DISPATCH ? 0x60020000 : 0x60010000;

        foreach (MethodInfo method in entry.Methods)
        {
            PropertyInfo property = PropertyOf(method);
            var member = new Member { Method = method, Property = property, Slot = members.Count, Kind = CT.INVOKEKIND.INVOKE_FUNC };
            ICustomAttributeProvider source = property != null ? (ICustomAttributeProvider)property : method;
            Member first = null;

            if (property != null && IsSame(property.GetGetMethod(true), method))
                member.Kind = CT.INVOKEKIND.INVOKE_PROPERTYGET;
            else if (property != null)
            {
                ParameterInfo value = method.GetParameters().Last();
                member.Kind = IsReferenceProperty(Map(entry, value.ParameterType, MarshalOf(value), false, true)) ?
                              CT.INVOKEKIND.INVOKE_PROPERTYPUTREF : CT.INVOKEKIND.INVOKE_PROPERTYPUT;
            }
            if (property != null)
                properties.TryGetValue(property, out first);

            if (first != null)
                member.Name = first.Name;
            else
            {
                string name = property != null ? property.Name : method.Name;
                member.Name = name;
                for (int i = 2; !names.Add(member.Name); i++)
                    member.Name = name + "_" + i;
            }
            member.Id = DispIdOf(method) ?? DispIdOf(source) ?? (first != null ? first.Id : slot + members.Count);
            if (property != null && first == null)
                properties[property] = member;
            members.Add(member);
        }

        if (!members.Any(m => m.Id == DISPID_VALUE))
        {
            foreach (Member member in members.Where(m => m.Property != null && m.Property.Name == defaultName && !DispIdOf(m.Property).HasValue && !DispIdOf(m.Method).HasValue))
                member.Id = DISPID_VALUE;
            Member text = members.FirstOrDefault(m => m.Method.Name == "ToString" && m.Method.GetParameters().Length == 0);
            if (text != null && !members.Any(m => m.Id == DISPID_VALUE) && !DispIdOf(text.Method).HasValue)
            {
                text.Id = DISPID_VALUE;
                text.Kind = CT.INVOKEKIND.INVOKE_PROPERTYGET;
            }
        }
        if (!members.Any(m => m.Id == DISPID_NEWENUM))
        {
            Member enumerator = members.FirstOrDefault(m => m.Method.Name == "GetEnumerator" && m.Method.GetParameters().Length == 0 &&
                                                            m.Method.ReturnType == typeof(System.Collections.IEnumerator) && !DispIdOf(m.Method).HasValue);
            if (enumerator != null)
                enumerator.Id = DISPID_NEWENUM;
        }
        return members;
    }

    void AddFunction(Entry entry, uint index, Member member)
    {
        ParameterInfo[] parameters = member.Method.GetParameters();
        bool dispatch = entry.Kind == CT.TYPEKIND.TKIND_DISPATCH;
        bool preserve = (member.Method.GetMethodImplementationFlags() & MethodImplAttributes.PreserveSig) != 0;
        CT.TYPEDESC result = Map(entry, member.Method.ReturnType, MarshalOf(member.Method.ReturnTypeCustomAttributes), false, true);
        bool hasResult = !dispatch && !preserve && (VarEnum)result.vt != VarEnum.VT_VOID;
        int count = parameters.Length + (hasResult ? 1 : 0);
        IntPtr elements = count == 0 ? IntPtr.Zero : Allocate(count * ElementSize);
        var names = new List<string> { member.Name };
        var desc = new CT.FUNCDESC { memid = member.Id, invkind = member.Kind, cParams = (short)count, lprgelemdescParam = elements };

        for (int i = 0; i < count; i++)
        {
            var element = new CT.ELEMDESC();
            CT.PARAMFLAG flags;
            if (i == parameters.Length)
            {
                element.tdesc = Wrap(VarEnum.VT_PTR, result);
                flags = CT.PARAMFLAG.PARAMFLAG_FOUT | CT.PARAMFLAG.PARAMFLAG_FRETVAL;
                names.Add("pRetVal");
            }
            else
            {
                ParameterInfo parameter = parameters[i];
                element.tdesc = Map(entry, parameter.ParameterType, MarshalOf(parameter), false, true);
                flags = parameter.IsIn ? CT.PARAMFLAG.PARAMFLAG_FIN : 0;
                if (parameter.IsOut)
                    flags |= CT.PARAMFLAG.PARAMFLAG_FOUT;
                if (flags == 0)
                    flags = parameter.ParameterType.IsByRef || parameter.ParameterType == typeof(StringBuilder) ? CT.PARAMFLAG.PARAMFLAG_FIN | CT.PARAMFLAG.PARAMFLAG_FOUT : CT.PARAMFLAG.PARAMFLAG_FIN;
                if (i == parameters.Length - 1 && parameter.IsDefined(typeof(ParamArrayAttribute), false) && parameter.ParameterType == typeof(object[]))
                    desc.cParamsOpt = -1;
                else if (parameter.IsOptional)
                {
                    flags |= CT.PARAMFLAG.PARAMFLAG_FOPT;
                    AddDefault(parameter, ref element, ref flags);
                }
                if (!member.Setter || i != parameters.Length - 1)
                    names.Add(string.IsNullOrEmpty(parameter.Name) ? "param" + (i + 1) : parameter.Name);
            }
            element.desc.paramdesc.wParamFlags = flags;
            Marshal.StructureToPtr(element, new IntPtr(elements.ToInt64() + i * ElementSize), false);
        }

        if (!dispatch)
            desc.oVft = (short)((member.Slot + (entry.Dual ? 7 : 3)) * IntPtr.Size);
        desc.funckind = dispatch ? CT.FUNCKIND.FUNC_DISPATCH : CT.FUNCKIND.FUNC_PUREVIRTUAL;
        desc.callconv = CT.CALLCONV.CC_STDCALL;
        desc.elemdescFunc.tdesc = dispatch || preserve ? result : Simple(VarEnum.VT_HRESULT);
        entry.Info.AddFuncDesc(index, ref desc);
        entry.Info.SetFuncAndParamNames(index, names.ToArray(), (uint)names.Count);
        AddDescription(member.Property != null ? (ICustomAttributeProvider)member.Property : member.Method, text => entry.Info.SetFuncDocString(index, text));
    }

    void AddDefault(ParameterInfo parameter, ref CT.ELEMDESC element, ref CT.PARAMFLAG flags)
    {
        var constant = Attribute<System.Runtime.CompilerServices.DecimalConstantAttribute>(parameter);
        if (constant == null && (parameter.Attributes & ParameterAttributes.HasDefault) == 0)
            return;
        object value = constant != null ? constant.Value : parameter.RawDefaultValue;
        if (value is Missing)
            return;
        IntPtr block = Allocate(8 + 8 + 2 * IntPtr.Size);
        Marshal.WriteInt32(block, 8 + 8 + 2 * IntPtr.Size);
        if (value == null)
            Marshal.WriteInt16(block, 8, (short)(parameter.ParameterType == typeof(string) ? VarEnum.VT_BSTR : VarEnum.VT_UNKNOWN));
        else
            Marshal.GetNativeVariantForObject(value, new IntPtr(block.ToInt64() + 8));
        element.desc.paramdesc.lpVarValue = block;
        flags |= CT.PARAMFLAG.PARAMFLAG_FHASDEFAULT;
    }

    static void AddDescription(ICustomAttributeProvider provider, Action<string> set)
    {
        foreach (CustomAttributeData data in provider is MemberInfo ? CustomAttributeData.GetCustomAttributes((MemberInfo)provider) : new CustomAttributeData[0])
        {
            if (data.Constructor.DeclaringType.FullName == "System.ComponentModel.DescriptionAttribute" && data.ConstructorArguments.Count == 1)
                set((string)data.ConstructorArguments[0].Value);
        }
    }

    void AddFields(Entry entry)
    {
        const BindingFlags flags = BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.DeclaredOnly;
        bool constants = entry.Type.IsEnum;
        bool unicode = !entry.Type.IsAnsiClass;
        uint index = 0;

        if (!constants)
            entry.Info.SetAlignment((ushort)Math.Max(1, entry.Type.StructLayoutAttribute.Pack == 0 ? 8 : entry.Type.StructLayoutAttribute.Pack));
        foreach (FieldInfo field in entry.Type.GetFields(flags | (constants ? BindingFlags.Static : BindingFlags.Instance)).OrderBy(f => f.MetadataToken))
        {
            if (!constants && !IsExportable(field.FieldType))
                continue;
            var desc = new CT.VARDESC { memid = 0x40000000 + (int)index };
            if (constants)
            {
                desc.varkind = CT.VARKIND.VAR_CONST;
                desc.elemdescVar.tdesc = Simple(VarEnum.VT_I4);
                desc.desc.lpvarValue = VariantOf(unchecked((int)Convert.ToInt64(field.GetRawConstantValue())));
            }
            else
            {
                desc.varkind = CT.VARKIND.VAR_PERINSTANCE;
                desc.elemdescVar.tdesc = Map(entry, field.FieldType, MarshalOf(field), true, unicode);
            }
            entry.Info.AddVarDesc(index, ref desc);
            entry.Info.SetVarName(index, constants ? entry.Name + "_" + field.Name : field.Name);
            AddDescription(field, text => entry.Info.SetVarDocString(index, text));
            index++;
        }
    }

    static IEnumerable<Type> Interfaces(Type type)
    {
        IEnumerable<Type> inherited = type.BaseType == null ? new Type[0] : type.BaseType.GetInterfaces();
        Type[] all = type.GetInterfaces();
        return all.Where(i => inherited.Contains(i)).Concat(all.Where(i => !inherited.Contains(i)));
    }

    static IEnumerable<Type> OwnInterfaces(Type type)
    {
        return Interfaces(type).Skip(type.BaseType == null ? 0 : type.BaseType.GetInterfaces().Length);
    }

    void AddImplementations(Entry entry)
    {
        Type type = entry.Type;
        var references = new List<int>();
        uint index = 0;
        int? defaultReference = null;
        var defaultInterface = Attribute<ComDefaultInterfaceAttribute>(type);

        if (classInterfaces.ContainsKey(type))
        {
            defaultReference = Reference(entry, type, true);
            references.Add(defaultReference.Value);
        }
        if (defaultInterface != null && defaultInterface.Value != null)
            defaultReference = Reference(entry, defaultInterface.Value, false) ?? defaultReference;

        for (Type t = type.BaseType; t != null; t = t.BaseType)
        {
            if (IsExported(t) && ClassInterfaceOf(t) == ClassInterfaceType.AutoDual)
                AddReference(references, Reference(entry, t, true));
        }
        foreach (Type implemented in Interfaces(type))
            AddReference(references, Reference(entry, implemented, false));
        if (!defaultReference.HasValue)
            defaultReference = OwnInterfaces(type).Select(i => Reference(entry, i, false)).FirstOrDefault(i => i.HasValue);
        if (!defaultReference.HasValue && type.BaseType == typeof(object) && references.Count != 0)
            defaultReference = references[0];

        foreach (int reference in references)
        {
            entry.Info.AddImplType(index, reference);
            if (reference == defaultReference)
                entry.Info.SetImplTypeFlags(index, IMPLTYPEFLAG_FDEFAULT);
            index++;
        }

        bool first = true;
        for (Type t = type; t != null; t = t.BaseType)
        {
            var sources = Attribute<ComSourceInterfacesAttribute>(t);
            if (sources == null)
                continue;
            foreach (string name in sources.Value.Split(new[] { '\0' }, StringSplitOptions.RemoveEmptyEntries))
            {
                Type source = t.Assembly.GetType(name.Split(',')[0]) ?? Type.GetType(name, false);
                int? reference = source == null ? null : Reference(entry, source, false);
                if (!reference.HasValue)
                    continue;
                entry.Info.AddImplType(index, reference.Value);
                entry.Info.SetImplTypeFlags(index, first ? IMPLTYPEFLAG_FSOURCE | IMPLTYPEFLAG_FDEFAULT : IMPLTYPEFLAG_FSOURCE);
                first = false;
                index++;
            }
        }
    }

    static void AddReference(List<int> references, int? reference)
    {
        if (reference.HasValue && !references.Contains(reference.Value))
            references.Add(reference.Value);
    }

    void Create(ICreateTypeLib2 library, Entry entry)
    {
        IntPtr info;
        int hr = library.CreateTypeInfo(entry.Name, entry.Kind, out info);

        for (int i = 2; hr == TYPE_E_AMBIGUOUSNAME && i < 1000; i++)
            hr = library.CreateTypeInfo(entry.Name + "_" + i, entry.Kind, out info);
        Marshal.ThrowExceptionForHR(hr);
        entry.Info = (ICreateTypeInfo)Marshal.GetObjectForIUnknown(info);
        Marshal.Release(info);
        entry.Info.SetGuid(ref entry.Guid);
        if (!entry.ClassInterface)
            entry.Info.SetVersion(1, 0);
        if (entry.Flags != 0)
            entry.Info.SetTypeFlags((uint)entry.Flags);
        SetCustomData(entry.Info.SetCustData, ManagedName, entry.Type.FullName);
        AddDescription(entry.Type, entry.Info.SetDocString);
    }

    delegate void CustomDataSetter(ref Guid guid, IntPtr value);

    void SetCustomData(CustomDataSetter set, Guid guid, string text)
    {
        set(ref guid, VariantOf(text));
    }

    void Fill(Entry entry)
    {
        switch (entry.Kind)
        {
        case CT.TYPEKIND.TKIND_ENUM:
        case CT.TYPEKIND.TKIND_RECORD:
            AddFields(entry);
            break;
        case CT.TYPEKIND.TKIND_COCLASS:
            AddImplementations(entry);
            break;
        default:
            entry.Info.AddImplType(0, StdOleReference(entry, entry.Dual || entry.Kind == CT.TYPEKIND.TKIND_DISPATCH ? "IDispatch" : "IUnknown"));
            uint index = 0;
            foreach (Member member in MembersOf(entry).Where(m => IsExportable(m.Method)))
                AddFunction(entry, index++, member);
            break;
        }
    }

    void Run(string path)
    {
        ICreateTypeLib2 library;
        Guid guid = ComGuids.Library(assembly);
        Version version = ComGuids.LibraryVersion(assembly);
        var description = Attribute<AssemblyDescriptionAttribute>(assembly);

        Collect();
        CreateTypeLib2(win64 ? CT.SYSKIND.SYS_WIN64 : CT.SYSKIND.SYS_WIN32, path, out library);
        try
        {
            library.SetGuid(ref guid);
            library.SetVersion((ushort)version.Major, (ushort)version.Minor);
            library.SetLcid(0);
            library.SetName(assembly.GetName().Name.Replace('.', '_').Replace(' ', '_').Replace('-', '_'));
            if (description != null && !string.IsNullOrEmpty(description.Description))
                library.SetDocString(description.Description);
            SetCustomData(library.SetCustData, ExportedFromComPlus, assembly.FullName);
            foreach (Entry entry in entries)
                Create(library, entry);
            foreach (Entry entry in entries)
                Fill(entry);
            foreach (Entry entry in entries)
                entry.Info.LayOut();
            library.SaveAllChanges();
        }
        finally
        {
            foreach (Entry entry in entries)
                if (entry.Info != null)
                    Marshal.FinalReleaseComObject(entry.Info);
            Marshal.FinalReleaseComObject(library);
            foreach (IntPtr block in memory)
                Marshal.FreeCoTaskMem(block);
        }
    }
}
