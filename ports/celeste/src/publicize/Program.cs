// publicize: reference copies of Celeste.exe and FNA.dll with every type, method and field public (events' backing
// fields excepted), for compiling CelestePatches against the game's internals. Mono honours
// IgnoresAccessChecksTo, so the patches run against the game's own assemblies. publicize IN_DIR OUT_DIR
using Mono.Cecil; using System.Linq;
foreach (var f in new[] { "Celeste.exe", "FNA.dll" })
{
    var m = ModuleDefinition.ReadModule(System.IO.Path.Combine(args[0], f));
    foreach (var t in m.GetTypes())
    {
        if (t.IsNested) t.IsNestedPublic = true; else t.IsPublic = true;
        foreach (var x in t.Methods) x.IsPublic = true;
        var ev = t.Events.Select(e => e.Name).ToHashSet();
        foreach (var x in t.Fields) if (!ev.Contains(x.Name)) x.IsPublic = true;
    }
    m.Write(System.IO.Path.Combine(args[1], f));
}
