using System.Numerics;

namespace Elysium;

public readonly record struct Color(byte R, byte G, byte B, byte A = 255);

// The engine calls scripts can make.
public static unsafe class Engine
{
    public static void Log(string message)
    {
        fixed (byte* utf8 = Native.Utf8(message)) Native.Api->Log(utf8);
    }

    public static Vector2 ScreenSize
    {
        get
        {
            float width, height;
            Native.Api->ScreenSize(&width, &height);
            return new Vector2(width, height);
        }
    }

    public static void DrawCircle(Vector2 center, float radius, Color color, string layer = "default")
    {
        fixed (byte* utf8 = Native.Utf8(layer)) Native.Api->DrawCircle(center.X, center.Y, radius, color.R, color.G, color.B, color.A, utf8);
    }
}
