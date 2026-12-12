namespace Elysium;

// A script: a class named after its file (Scripts/Ball.cs -> Ball) in the game's Scripts folder,
// run by a scene (<SceneScript>) or an entity (ScriptComponent).
public abstract class Script
{
    // The entity running this script; Entity.None for a scene script.
    public Entity Entity { get; internal set; }

    public virtual void Initialize() { }
    public virtual void Update(float deltaTime) { }
    public virtual void Render() { }
    // True when this script handled the event, which stops it reaching anything else.
    public virtual bool OnEvent(in InputEvent e) => false;
}
