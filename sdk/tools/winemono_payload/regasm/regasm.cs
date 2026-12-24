/*
 * PROJECT:     LiberNT Wine Mono payload
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     Assembly registration utility
 * COPYRIGHT:   Copyright 2026 LiberNT
 */

using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Text;
using Microsoft.Win32;
using CT = System.Runtime.InteropServices.ComTypes;

class RegAsmException : Exception
{
    public RegAsmException(string message) : base(message) { }
}

class RegistryValue
{
    public string Key;
    public string Name;
    public string Value;
}

static class Registration
{
    const string ManagedCategory = "{62C8FE65-4EBB-45E7-B440-6E39B2CDBF29}";

    public static bool IsCreatable(Type type)
    {
        return type.IsClass && !type.IsAbstract && type.GetConstructor(Type.EmptyTypes) != null;
    }

    public static List<Type> RegistrableTypes(Assembly assembly)
    {
        return TypeLibraryExporter.TypesOf(assembly).Where(t => t.IsValueType || IsCreatable(t)).ToList();
    }

    static string ProgId(Type type)
    {
        object[] attributes = type.GetCustomAttributes(typeof(ProgIdAttribute), false);
        return attributes.Length == 0 ? type.FullName : ((ProgIdAttribute)attributes[0]).Value ?? "";
    }

    static string GuidText(Type type)
    {
        return ComGuids.Class(type).ToString("B").ToUpperInvariant();
    }

    static IEnumerable<RegistryValue> ClassValues(Type type, string key, string codeBase)
    {
        yield return new RegistryValue { Key = key, Name = "Class", Value = type.FullName };
        yield return new RegistryValue { Key = key, Name = "Assembly", Value = type.Assembly.FullName };
        yield return new RegistryValue { Key = key, Name = "RuntimeVersion", Value = type.Assembly.ImageRuntimeVersion };
        if (codeBase != null)
            yield return new RegistryValue { Key = key, Name = "CodeBase", Value = codeBase };
    }

    public static IEnumerable<RegistryValue> Values(Type type, string codeBase)
    {
        string version = type.Assembly.GetName().Version.ToString();
        string guid = GuidText(type);
        if (type.IsValueType)
        {
            foreach (RegistryValue value in ClassValues(type, "Record\\" + guid + "\\" + version, codeBase))
                yield return value;
            yield break;
        }

        string progId = ProgId(type);
        string key = "CLSID\\" + guid;
        string server = key + "\\InprocServer32";
        if (progId != "")
        {
            yield return new RegistryValue { Key = progId, Name = "", Value = type.FullName };
            yield return new RegistryValue { Key = progId + "\\CLSID", Name = "", Value = guid };
        }
        yield return new RegistryValue { Key = key, Name = "", Value = type.FullName };
        yield return new RegistryValue { Key = server, Name = "", Value = "mscoree.dll" };
        yield return new RegistryValue { Key = server, Name = "ThreadingModel", Value = "Both" };
        foreach (RegistryValue value in ClassValues(type, server, codeBase))
            yield return value;
        foreach (RegistryValue value in ClassValues(type, server + "\\" + version, codeBase))
            yield return value;
        if (progId != "")
            yield return new RegistryValue { Key = key + "\\ProgId", Name = "", Value = progId };
        yield return new RegistryValue { Key = key + "\\Implemented Categories\\" + ManagedCategory };
    }

    static void Call(Type type, Type attribute, bool registering)
    {
        const BindingFlags flags = BindingFlags.Static | BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.DeclaredOnly;
        for (Type t = type; t != null && t != typeof(object); t = t.BaseType)
        {
            MethodInfo method = t.GetMethods(flags).FirstOrDefault(m => m.IsDefined(attribute, false));
            if (method == null)
                continue;
            ParameterInfo[] parameters = method.GetParameters();
            if (parameters.Length != 1 || (parameters[0].ParameterType != typeof(Type) && parameters[0].ParameterType != typeof(string)))
                throw new RegAsmException("The registration function " + t.FullName + "." + method.Name + " must take one parameter of type System.Type or System.String");
            object argument = parameters[0].ParameterType == typeof(Type) ? (object)type : "HKEY_CLASSES_ROOT\\CLSID\\" + GuidText(type);
            method.Invoke(null, new[] { argument });
            return;
        }
    }

    public static bool Register(Assembly assembly, string codeBase)
    {
        List<Type> types = RegistrableTypes(assembly);
        foreach (Type type in types)
        {
            foreach (RegistryValue value in Values(type, codeBase))
                using (RegistryKey key = Registry.ClassesRoot.CreateSubKey(value.Key))
                    if (value.Name != null)
                        key.SetValue(value.Name, value.Value);
            if (!type.IsValueType)
                Call(type, typeof(ComRegisterFunctionAttribute), true);
        }
        if (types.Count != 0)
            using (RegistryKey key = Registry.ClassesRoot.CreateSubKey("Component Categories\\" + ManagedCategory))
                key.SetValue("0", ".NET Category");
        return types.Count != 0;
    }

    static bool HasSubKeys(string name)
    {
        using (RegistryKey key = Registry.ClassesRoot.OpenSubKey(name))
            return key != null && key.SubKeyCount != 0;
    }

    static void Delete(string name)
    {
        Registry.ClassesRoot.DeleteSubKeyTree(name, false);
    }

    public static bool Unregister(Assembly assembly)
    {
        List<Type> types = RegistrableTypes(assembly);
        string version = assembly.GetName().Version.ToString();
        foreach (Type type in types)
        {
            string key = (type.IsValueType ? "Record\\" : "CLSID\\") + GuidText(type);
            string versions = type.IsValueType ? key : key + "\\InprocServer32";
            if (!type.IsValueType)
                Call(type, typeof(ComUnregisterFunctionAttribute), false);
            Delete(versions + "\\" + version);
            if (HasSubKeys(versions))
                continue;
            Delete(key);
            if (!type.IsValueType && ProgId(type) != "")
                Delete(ProgId(type));
        }
        return types.Count != 0;
    }

    static string Escape(string text)
    {
        return text.Replace("\\", "\\\\").Replace("\"", "\\\"");
    }

    public static bool WriteScript(Assembly assembly, string codeBase, string path)
    {
        List<Type> types = RegistrableTypes(assembly);
        string last = null;
        if (types.Count == 0)
            return false;
        using (var writer = new StreamWriter(path, false, Encoding.Default))
        {
            writer.WriteLine("REGEDIT4");
            foreach (RegistryValue value in types.SelectMany(t => Values(t, codeBase)))
            {
                if (value.Key != last)
                {
                    writer.WriteLine();
                    writer.WriteLine("[HKEY_CLASSES_ROOT\\" + value.Key + "]");
                    last = value.Key;
                }
                if (value.Name != null)
                    writer.WriteLine((value.Name == "" ? "@" : "\"" + value.Name + "\"") + "=\"" + Escape(value.Value) + "\"");
            }
        }
        return true;
    }
}

static class RegAsm
{
    [DllImport("oleaut32", CharSet = CharSet.Unicode, PreserveSig = false)]
    static extern void LoadTypeLibEx(string file, int kind, out CT.ITypeLib library);

    [DllImport("oleaut32", PreserveSig = true)]
    static extern int UnRegisterTypeLib(ref Guid guid, ushort major, ushort minor, int lcid, CT.SYSKIND kind);

    const int REGKIND_REGISTER = 1;

    static string input;
    static string library;
    static string script;
    static string searchPath;
    static bool unregister;
    static bool exportLibrary;
    static bool writeScript;
    static bool codeBase;
    static bool logo = true;
    static bool silent;
    static bool verbose;
    static bool help;

    static void Success(string message)
    {
        if (!silent)
            Console.WriteLine(message);
    }

    static void Warning(string message)
    {
        if (!silent)
            Console.Error.WriteLine("RegAsm : warning RA0000 : " + message);
    }

    static void Logo()
    {
        Console.WriteLine("Assembly Registration Utility");
        Console.WriteLine("Copyright 2026 LiberNT");
        Console.WriteLine();
    }

    static void Usage()
    {
        Console.WriteLine("Syntax: RegAsm AssemblyName [Options]");
        Console.WriteLine("Options:");
        Console.WriteLine("    /unregister          Remove the types from the registry");
        Console.WriteLine("    /tlb[:FileName]      Export and register the type library of the assembly");
        Console.WriteLine("    /regfile[:FileName]  Write a registry script instead of registering the types");
        Console.WriteLine("    /codebase            Store the location of the assembly in the registry");
        Console.WriteLine("    /registered          Use only type libraries that are already registered");
        Console.WriteLine("    /asmpath:Directory   Look for referenced assemblies in this directory");
        Console.WriteLine("    /nologo              Do not display the logo");
        Console.WriteLine("    /silent              Display only errors");
        Console.WriteLine("    /verbose             Display more information");
        Console.WriteLine("    /? or /help          Display this text");
    }

    static bool IsOption(string name, string full, int minimum)
    {
        return name.Length >= minimum && full.StartsWith(name, StringComparison.OrdinalIgnoreCase);
    }

    static void Parse(string[] arguments)
    {
        foreach (string argument in arguments)
        {
            if (argument.Length == 0)
                continue;
            if (argument[0] != '/' && argument[0] != '-')
            {
                if (input == null)
                    input = argument;
                continue;
            }
            int colon = argument.IndexOf(':');
            string name = colon < 0 ? argument.Substring(1) : argument.Substring(1, colon - 1);
            string value = colon < 0 ? null : argument.Substring(colon + 1).Trim('"');
            if (name == "?" || IsOption(name, "help", 1))
                help = true;
            else if (IsOption(name, "unregister", 1))
                unregister = true;
            else if (IsOption(name, "tlb", 1))
            {
                exportLibrary = true;
                library = value;
            }
            else if (IsOption(name, "regfile", 4))
            {
                writeScript = true;
                script = value;
            }
            else if (IsOption(name, "registered", 4))
                continue;
            else if (IsOption(name, "codebase", 1))
                codeBase = true;
            else if (IsOption(name, "asmpath", 1))
                searchPath = value;
            else if (IsOption(name, "nologo", 1))
                logo = false;
            else if (IsOption(name, "silent", 1))
                silent = true;
            else if (IsOption(name, "verbose", 1))
                verbose = true;
            else
                throw new RegAsmException("Unknown option: /" + argument.Substring(1));
        }
    }

    static Assembly Load(string path)
    {
        string[] directories = { Path.GetDirectoryName(path), searchPath };
        AppDomain.CurrentDomain.AssemblyResolve += (sender, e) =>
        {
            foreach (string directory in directories.Where(d => !string.IsNullOrEmpty(d)))
            {
                string file = Path.Combine(directory, new AssemblyName(e.Name).Name + ".dll");
                if (File.Exists(file))
                    return Assembly.LoadFrom(file);
            }
            return null;
        };
        try
        {
            return Assembly.LoadFrom(path);
        }
        catch (BadImageFormatException)
        {
            throw new RegAsmException("Failed to load '" + path + "' because it is not a valid .NET assembly");
        }
    }

    static void ExportLibrary(Assembly assembly, string path)
    {
        CT.ITypeLib registered;
        path = Path.GetFullPath(library ?? Path.ChangeExtension(path, ".tlb"));
        TypeLibraryExporter.Export(assembly, path);
        LoadTypeLibEx(path, REGKIND_REGISTER, out registered);
        Success("Assembly exported to '" + path + "', and the type library was registered successfully");
    }

    static void RemoveLibrary(Assembly assembly)
    {
        Guid guid = ComGuids.Library(assembly);
        Version version = ComGuids.LibraryVersion(assembly);
        int hr = UnRegisterTypeLib(ref guid, (ushort)version.Major, (ushort)version.Minor, 0,
                                   IntPtr.Size == 8 ? CT.SYSKIND.SYS_WIN64 : CT.SYSKIND.SYS_WIN32);
        if (hr == 0)
            Success("Type library un-registered successfully");
        else
            Warning("The type library is not registered");
    }

    static void Run()
    {
        if (input == null)
            throw new RegAsmException("No input file has been specified");
        if (writeScript && exportLibrary)
            throw new RegAsmException("The /regfile option cannot be used with the /tlb option");
        if (writeScript && unregister)
            throw new RegAsmException("The /regfile option cannot be used with the /unregister option");
        string path = Path.GetFullPath(input);
        if (!File.Exists(path))
            throw new RegAsmException("Unable to locate input assembly '" + input + "' or one of its dependencies.");

        Assembly assembly = Load(path);
        string location = codeBase ? new Uri(path).GetLeftPart(UriPartial.Scheme) + "/" + path.Replace('\\', '/') : null;
        if (codeBase && assembly.GetName().GetPublicKeyToken().Length == 0)
            Warning("The assembly has no strong name. /codebase is intended for assemblies with a strong name, others can interfere with programs on this computer.");

        if (writeScript)
        {
            script = Path.GetFullPath(script ?? Path.ChangeExtension(path, ".reg"));
            if (Registration.WriteScript(assembly, location, script))
                Success("Registry script '" + script + "' generated successfully");
            else
                Warning("No registry script will be produced since there are no types to register");
        }
        else if (unregister)
        {
            if (Registration.Unregister(assembly))
                Success("Types un-registered successfully");
            else
                Warning("No types were un-registered");
            if (exportLibrary)
                RemoveLibrary(assembly);
        }
        else
        {
            if (Registration.Register(assembly, location))
                Success("Types registered successfully");
            else
                Warning("No types were registered");
            if (exportLibrary)
                ExportLibrary(assembly, path);
        }
    }

    static string Describe(Exception exception)
    {
        while (exception is TargetInvocationException && exception.InnerException != null)
            exception = exception.InnerException;
        var load = exception as ReflectionTypeLoadException;
        if (load != null && load.LoaderExceptions.Length != 0)
            return load.LoaderExceptions[0].Message;
        return exception is RegAsmException ? exception.Message : exception.GetType().Name + ": " + exception.Message;
    }

    static int Main(string[] arguments)
    {
        try
        {
            Parse(arguments);
            if (logo && !silent)
                Logo();
            if (help || arguments.Length == 0)
            {
                Usage();
                return 0;
            }
            Run();
            return 0;
        }
        catch (Exception exception)
        {
            Console.Error.WriteLine("RegAsm : error RA0000 : " + Describe(exception));
            if (verbose)
                Console.Error.WriteLine(exception.StackTrace);
            return 100;
        }
    }
}
