using System.Numerics;
using Elysium;

// Bounces its entity around the screen. Click to move it there; Space speeds it up, R resets it.
public class Ball : Script
{
    static readonly Vector2 StartVelocity = new(220, 160);
    Vector2 velocity = StartVelocity;

    public override void Initialize()
    {
        var transform = Entity.Get<Transform>();
        Engine.Log($"Ball starting at ({transform.X}, {transform.Y}), radius {Entity.Get<Circle>().Radius}");
    }

    public override void Update(float deltaTime)
    {
        var transform = Entity.Get<Transform>();
        float radius = Entity.Get<Circle>().Radius;
        Vector2 size = Engine.ScreenSize;

        transform.X += velocity.X * deltaTime;
        transform.Y += velocity.Y * deltaTime;
        if (transform.X < radius || transform.X > size.X - radius) velocity.X = -velocity.X;
        if (transform.Y < radius || transform.Y > size.Y - radius) velocity.Y = -velocity.Y;
        transform.X = float.Clamp(transform.X, radius, size.X - radius);
        transform.Y = float.Clamp(transform.Y, radius, size.Y - radius);
    }

    public override bool OnEvent(in InputEvent e)
    {
        if (e.Type is EventType.KeyPressed or EventType.MouseButtonPressed) Engine.Log($"Ball got {e}");

        switch (e.Type)
        {
            case EventType.MouseButtonPressed when e.Button == MouseButton.Left:
                var transform = Entity.Get<Transform>();
                transform.X = e.Position.X;
                transform.Y = e.Position.Y;
                return true;
            case EventType.KeyPressed when e.Key == Key.Space:
                velocity *= 1.5f;
                return true;
            case EventType.KeyPressed when e.Key == Key.R:
                velocity = StartVelocity;
                return true;
        }
        return false;
    }
}
