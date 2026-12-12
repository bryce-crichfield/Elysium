using System.Numerics;
using System.Runtime.InteropServices;

namespace Elysium;

// Mirrors ScriptEventType (Core/ScriptModule.h).
public enum EventType { KeyPressed, KeyReleased, MouseButtonPressed, MouseButtonReleased, MouseMoved, MouseWheel }

// An input event, passed to Script.OnEvent. Mirrors ScriptEvent (Core/ScriptModule.h) field for
// field; only the fields its Type uses are set.
[StructLayout(LayoutKind.Sequential)]
public readonly struct InputEvent
{
    public readonly EventType Type;
    readonly int key;
    readonly int button;
    readonly float x, y;
    readonly float wx, wy;
    readonly float dx, dy;
    public readonly float Wheel;

    public Key Key => (Key)key;
    public MouseButton Button => (MouseButton)button;
    // Game screen pixels.
    public Vector2 Position => new(x, y);
    // The point on the ground under Position, through the active camera.
    public Vector2 WorldPosition => new(wx, wy);
    public Vector2 Delta => new(dx, dy);

    public override string ToString() => Type switch
    {
        EventType.KeyPressed or EventType.KeyReleased => $"{Type} {Key}",
        EventType.MouseButtonPressed or EventType.MouseButtonReleased => $"{Type} {Button} at {Position}",
        EventType.MouseMoved => $"{Type} to {Position} by {Delta}",
        _ => $"{Type} {Wheel} at {Position}",
    };
}

// Mirrors Elysium::MouseButton (Core/Input.h).
public enum MouseButton { Left = 0, Right = 1, Middle = 2 }

// Mirrors Elysium::Key (Core/Input.h).
public enum Key
{
    Unknown = -1,

    Space = 32,
    Apostrophe = 39,
    Comma = 44, Minus = 45, Period = 46, Slash = 47,
    Zero = 48, One, Two, Three, Four, Five, Six, Seven, Eight, Nine,
    Semicolon = 59,
    Equal = 61,
    A = 65, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
    LeftBracket = 91, Backslash = 92, RightBracket = 93, GraveAccent = 96,

    Escape = 256, Enter = 257, Tab = 258, Backspace = 259, Insert = 260, Delete = 261,
    Right = 262, Left = 263, Down = 264, Up = 265,
    PageUp = 266, PageDown = 267, Home = 268, End = 269,
    CapsLock = 280, ScrollLock = 281, NumLock = 282, PrintScreen = 283, Pause = 284,

    F1 = 290, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,

    LeftShift = 340, LeftControl = 341, LeftAlt = 342, LeftSuper = 343,
    RightShift = 344, RightControl = 345, RightAlt = 346, RightSuper = 347,
    Menu = 348,
}
