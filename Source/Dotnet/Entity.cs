namespace Elysium;

// A component view (generated, Components.g.cs): T.From(entity) reaches that entity's T.
public interface IComponent<T> where T : struct, IComponent<T>
{
    static abstract int Id { get; }
    static abstract T From(Entity entity);
}

public readonly record struct Entity(ulong Id)
{
    // What a scene script's Entity is. Must match DotnetScriptService's kNoEntity.
    public static readonly Entity None = new(ulong.MaxValue);

    public bool Has<T>() where T : struct, IComponent<T> => Native.HasComponent(this, T.Id);

    // A view on the entity's T. Its fields throw if the entity doesn't have one (see Has).
    public T Get<T>() where T : struct, IComponent<T> => T.From(this);

    public override string ToString() => $"Entity {Id}";
}
