using System;
using System.Linq;
using System.Reflection;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Runtime.Loader;

namespace Elysium;

// The entry points DotnetScriptService calls. A script instance crosses to native code as a
// GCHandle. Exceptions never cross: they're logged and reported as failure.
public static unsafe class Host
{
    static Assembly? scripts;

    [UnmanagedCallersOnly]
    public static int Initialize(void* api)
    {
        Native.Api = (NativeApi*)api;
        try
        {
            // The native side reaches this class through the game's Scripts.dll, but the runtime
            // only uses that path to set up this load context; the assembly itself loads here.
            var context = AssemblyLoadContext.GetLoadContext(typeof(Host).Assembly)!;
            scripts = context.LoadFromAssemblyName(new AssemblyName("Scripts"));
            return 1;
        }
        catch (Exception e)
        {
            Engine.Log($"Loading the game's Scripts assembly: {e}");
            return 0;
        }
    }

    // The instance of the Script subclass named `className`, or 0 when there's none.
    [UnmanagedCallersOnly]
    public static nint CreateScript(byte* className, ulong entity)
    {
        try
        {
            string name = Marshal.PtrToStringUTF8((nint)className) ?? "";
            Type? type = scripts?.GetTypes().FirstOrDefault(t => t.Name == name && t.IsSubclassOf(typeof(Script)) && !t.IsAbstract);
            if (type == null)
            {
                Engine.Log($"No Script class named {name}");
                return 0;
            }
            var script = (Script)Activator.CreateInstance(type)!;
            script.Entity = new Entity(entity);
            return GCHandle.ToIntPtr(GCHandle.Alloc(script));
        }
        catch (Exception e)
        {
            Engine.Log($"Creating script {Marshal.PtrToStringUTF8((nint)className)}: {e}");
            return 0;
        }
    }

    [UnmanagedCallersOnly]
    public static void DestroyScript(nint handle) => GCHandle.FromIntPtr(handle).Free();

    [UnmanagedCallersOnly]
    public static int InitializeScript(nint handle) => Run(handle, script => script.Initialize());

    [UnmanagedCallersOnly]
    public static int UpdateScript(nint handle, float deltaTime) => Run(handle, script => script.Update(deltaTime));

    [UnmanagedCallersOnly]
    public static int RenderScript(nint handle) => Run(handle, script => script.Render());

    // 1 when the script handled the event.
    [UnmanagedCallersOnly]
    public static int EventScript(nint handle, InputEvent* e)
    {
        var script = (Script)GCHandle.FromIntPtr(handle).Target!;
        try
        {
            return script.OnEvent(in *e) ? 1 : 0;
        }
        catch (Exception ex)
        {
            Engine.Log($"{script.GetType().Name}: {ex}");
            return 0;
        }
    }

    static int Run(nint handle, Action<Script> hook)
    {
        var script = (Script)GCHandle.FromIntPtr(handle).Target!;
        try
        {
            hook(script);
            return 1;
        }
        catch (Exception e)
        {
            Engine.Log($"{script.GetType().Name}: {e}");
            return 0;
        }
    }
}
