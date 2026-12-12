using System;
using System.Runtime.InteropServices;
using System.Text;

namespace Elysium;

// Must match DotnetScriptService's NativeApi field for field.
[StructLayout(LayoutKind.Sequential)]
internal unsafe struct NativeApi
{
    public delegate* unmanaged<byte*, void> Log;
    public delegate* unmanaged<float*, float*, void> ScreenSize;
    public delegate* unmanaged<float, float, float, byte, byte, byte, byte, byte*, void> DrawCircle;
    public delegate* unmanaged<byte*, int> ComponentId;
    public delegate* unmanaged<ulong, int, int, void*> ComponentField;
    public delegate* unmanaged<void*, byte*> GetString;
    public delegate* unmanaged<void*, byte*, void> SetString;
}

// The calls generated and hand-written wrappers make into the engine.
internal static unsafe class Native
{
    internal static NativeApi* Api;

    internal static byte[] Utf8(string text) => Encoding.UTF8.GetBytes(text + '\0');

    public static int ComponentId(string name)
    {
        fixed (byte* utf8 = Utf8(name))
        {
            int id = Api->ComponentId(utf8);
            if (id < 0) throw new InvalidOperationException($"The engine has no component named {name}");
            return id;
        }
    }

    // The component itself for field -1. Fetched on every access: component storage moves when
    // entities are added, so an address is never kept.
    public static void* Field(Entity entity, int component, int field)
    {
        void* address = Api->ComponentField(entity.Id, component, field);
        if (address == null) throw new InvalidOperationException($"{entity} has no component {component}");
        return address;
    }

    public static bool HasComponent(Entity entity, int component) => Api->ComponentField(entity.Id, component, -1) != null;

    public static string GetString(void* field) => Marshal.PtrToStringUTF8((nint)Api->GetString(field)) ?? "";

    public static void SetString(void* field, string value)
    {
        fixed (byte* utf8 = Utf8(value)) Api->SetString(field, utf8);
    }
}
