using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Linq;
using System.Reflection;
using Celeste;
using HarmonyLib;
using Monocle;

// CEL_COST=1: prints every 600 frames how long each type of entity, backdrop and step of the frame took, in microseconds per frame; CEL_COSTSTEPS="Player.GetChasePosition ..." adds methods of the game to the steps
static class Cost
{
    public static readonly bool on = Environment.GetEnvironmentVariable("CEL_COST") == "1";
    class Sum { public long ticks; public int calls, sprites; }
    static readonly Dictionary<string, Sum> sums = new Dictionary<string, Sum>(); static readonly Dictionary<Type, Sum>[] of = { new Dictionary<Type, Sum>(), new Dictionary<Type, Sum>() };
    static readonly Dictionary<MethodBase, Sum> steps = new Dictionary<MethodBase, Sum>(); static int frames;
    static Sum Get(string name) { Sum s; if (!sums.TryGetValue(name, out s)) sums[name] = s = new Sum(); return s; }
    static Sum Get(int what, Type t) { Sum s; if (!of[what].TryGetValue(t, out s)) of[what][t] = s = Get((what == 0 ? "update " : "render ") + t.Name); return s; }
    // neighbours of one type are measured together
    public static void Entities(Entity[] items, Func<int> size, int what, int except, int only)
    {
        Type now = null; Sum s = null; long at = 0; int had = Fast.drawn;
        for (int i = 0; i < size(); i++)
        {
            Entity e = items[i]; if (what == 0 ? !e.Active : !e.Visible || (e.tag & except) != 0 || only != 0 && (e.tag & only) == 0) continue;
            Type t = e.GetType(); if (t != now) { long n = Stopwatch.GetTimestamp(); if (s != null) { s.ticks += n - at; s.sprites += Fast.drawn - had; } had = Fast.drawn; at = n; now = t; s = Get(what, t); }
            s.calls++; if (what == 0) Fast.UpdateOne(i, e); else Fast.RenderOne(i, e);
        }
        if (s != null) { s.ticks += Stopwatch.GetTimestamp() - at; s.sprites += Fast.drawn - had; }
    }
    static void Before(out long __state) { __state = Stopwatch.GetTimestamp(); }
    static void After(long __state, MethodBase __originalMethod) { Sum s = steps[__originalMethod]; s.ticks += Stopwatch.GetTimestamp() - __state; s.calls++; }
    static void Frame()
    {
        if (++frames < 600) return;
        foreach (var p in sums.Where(p => p.Value.ticks > 0).OrderByDescending(p => p.Value.ticks).Take(70)) Console.WriteLine($"cost {p.Value.ticks * 1e6 / Stopwatch.Frequency / frames,7:0} us {(double)p.Value.calls / frames,6:0.0} x {p.Key}{(p.Value.sprites > 0 ? ", sprites " + (p.Value.sprites / frames) : "")}");
        Console.WriteLine("cost ----"); foreach (Sum s in sums.Values) { s.ticks = 0; s.calls = 0; s.sprites = 0; } frames = 0;
    }
    public static void Install()
    {
        var h = new Harmony("cost"); var flags = BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.Instance | BindingFlags.Static | BindingFlags.DeclaredOnly; var list = new List<MethodInfo>();
        foreach (Type t in typeof(Level).Assembly.GetTypes()) if (typeof(Backdrop).IsAssignableFrom(t) || typeof(Renderer).IsAssignableFrom(t)) list.AddRange(t.GetMethods(flags).Where(m => !m.IsAbstract && (m.Name == "Update" || m.Name == "Render" || m.Name == "BeforeRender" || m.Name == "AfterRender" || m.Name == "Apply")));
        foreach (string n in "Level.Update Level.BeforeRender Level.Render Level.AfterRender Distort.Render Glitch.Apply EntityList.Update EntityList.UpdateLists Tracker.GetComponents Audio.Update MInput.Update SpriteBatch.End".Split(' ').Concat((Environment.GetEnvironmentVariable("CEL_COSTSTEPS") ?? "").Split(new[] { ' ' }, StringSplitOptions.RemoveEmptyEntries)))      // CEL_COSTSTEPS: more, "Type.Method ..."
        {
            string[] p = n.Split('.'); Type t = p[0] == "SpriteBatch" ? typeof(Microsoft.Xna.Framework.Graphics.SpriteBatch) : AccessTools.TypeByName("Celeste." + p[0]) ?? AccessTools.TypeByName("Monocle." + p[0]); if (t == null) continue;
            list.AddRange(t.GetMethods(flags).Where(m => m.Name == p[1] && !m.IsGenericMethod));
        }
        Type[] gfx = { typeof(Microsoft.Xna.Framework.Graphics.SpriteBatch), typeof(Microsoft.Xna.Framework.Graphics.GraphicsDevice), typeof(Microsoft.Xna.Framework.Graphics.EffectPass), typeof(Microsoft.Xna.Framework.Graphics.DynamicVertexBuffer), typeof(GaussianBlur), typeof(LightingRenderer), typeof(GFX) };
        foreach (string n in "PrepRenderState FlushBatch UpdateVertexBuffer SetDataPointerEXT DrawPrimitives DrawIndexedPrimitives DrawUserPrimitives DrawUserIndexedPrimitives SetRenderTarget SetRenderTargets Clear ApplyState PrepareVertexBindingArray PrepareUserVertexBuffer PrepareUserIndexBuffer Apply Blur ClearDirtyLights DrawLightGradients DrawLightOccluders DrawIndexedVertices".Split(' '))
            foreach (Type t in gfx) list.AddRange(t.GetMethods(flags).Where(m => m.Name == n && !m.IsGenericMethod && !m.IsAbstract));
        foreach (MethodInfo m in list.Distinct())
        {
            if (Fast.replaced.Contains(m)) continue;      // Harmony would put the original back

            if (m.GetMethodBody() == null || m.GetMethodBody().GetILAsByteArray().Length < 16) continue;      // shorter than the jump: compiled ahead, the next method would be overwritten
            if (m.DeclaringType == typeof(EntityList) && m.Name == "Update") continue;
            steps[m] = Get("step " + m.DeclaringType.Name + "." + m.Name);
            try { h.Patch(m, new HarmonyMethod(typeof(Cost), nameof(Before)), new HarmonyMethod(typeof(Cost), nameof(After))); } catch (Exception e) { Console.WriteLine("cost: " + m.DeclaringType.Name + "." + m.Name + ": " + e.Message); }
        }
        h.Patch(AccessTools.Method(typeof(Level), "AfterRender"), null, new HarmonyMethod(typeof(Cost), nameof(Frame)));
        Console.WriteLine("cost: " + steps.Count + " steps");
    }
}
