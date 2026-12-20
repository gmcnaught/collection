// The game's hottest small loops again, with the same result: entity and component lists, sprites, clutter, water.
// They take the place of the game's methods with a jump at the method's start (no Harmony wrapper around each call), so a replacement has the same parameters, with "this" first.
using System;
using System.Collections.Generic;
using System.Reflection;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using HarmonyLib;
using Microsoft.Xna.Framework;
using Microsoft.Xna.Framework.Graphics;
using Celeste;
using Monocle;

[assembly: IgnoresAccessChecksTo("FNA")]
public static unsafe partial class Fast
{
    // CEL_FAST: a sum of 1 lists, 2 sprites, 4 clutter, 8 water, 16 no sprites outside the target (needs 2); -1 all
    static readonly int parts = int.Parse(Environment.GetEnvironmentVariable("CEL_FAST") ?? "-1");
    const BindingFlags Any = BindingFlags.Static | BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic;
    static int swapped; public static readonly HashSet<MethodBase> replaced = new HashSet<MethodBase>();

    static void Swap(Type type, string name, string with, params Type[] args)
    {
        MethodInfo from = type.GetMethod(name, Any | BindingFlags.DeclaredOnly, null, args, null), to = typeof(Fast).GetMethod(with, Any);
        if (from == null || to == null) throw new Exception("Fast: no " + type + "." + name + " or " + with);
        var p = to.GetParameters(); int own = from.IsStatic ? 0 : 1; if (p.Length != args.Length + own || own == 1 && p[0].ParameterType != type || from.ReturnType != to.ReturnType) throw new Exception("Fast: " + with + " doesn't fit " + name);
        for (int i = 0; i < args.Length; i++) if (p[i + own].ParameterType != args[i]) throw new Exception("Fast: " + with + " doesn't fit " + name);
        string e = Memory.DetourMethod(from, to); if (e != null) throw new Exception("Fast: " + name + ": " + e);
        swapped++; replaced.Add(from);
    }

    public static void Install()
    {
        Type v2 = typeof(Vector2), f = typeof(float), col = typeof(Color), fx = typeof(SpriteEffects), rect = typeof(Rectangle), part = typeof(Rectangle?), tex = typeof(Texture2D);
        if ((parts & 1) != 0 && !Same()) Console.Out.WriteLine("Fast: List<T> isn't laid out as expected, lists stay as they are");
        else if ((parts & 1) != 0)
        {
            Swap(typeof(ComponentList), "Update", nameof(Components_Update)); Swap(typeof(ComponentList), "Render", nameof(Components_Render));
            Swap(typeof(ComponentList), "Add", nameof(Components_Add), typeof(Component)); Swap(typeof(ComponentList), "Remove", nameof(Components_Remove), typeof(Component));
            Swap(typeof(EntityList), "Update", nameof(Entities_Update)); Swap(typeof(EntityList), "RenderExcept", nameof(Entities_RenderExcept), typeof(int));
            Swap(typeof(EntityList), "RenderOnly", nameof(Entities_RenderOnly), typeof(int)); Swap(typeof(EntityList), "HasVisibleEntities", nameof(Entities_HasVisible), typeof(int));
        }
        if ((parts & 2) != 0)
        {
            Type b = typeof(SpriteBatch), m = typeof(MTexture);
            Swap(b, "Begin", nameof(Begin), typeof(SpriteSortMode), typeof(BlendState), typeof(SamplerState), typeof(DepthStencilState), typeof(RasterizerState), typeof(Effect), typeof(Matrix));
            Swap(b, "Draw", nameof(Draw1), tex, v2, col); Swap(b, "Draw", nameof(Draw2), tex, v2, part, col);
            Swap(b, "Draw", nameof(Draw3), tex, v2, part, col, f, v2, f, fx, f); Swap(b, "Draw", nameof(Draw4), tex, v2, part, col, f, v2, v2, fx, f);
            Swap(b, "Draw", nameof(Draw5), tex, rect, col); Swap(b, "Draw", nameof(Draw6), tex, rect, part, col); Swap(b, "Draw", nameof(Draw7), tex, rect, part, col, f, v2, fx, f);
            Swap(m, "Draw", nameof(T1), v2); Swap(m, "Draw", nameof(T2), v2, v2); Swap(m, "Draw", nameof(T3), v2, v2, col); Swap(m, "Draw", nameof(T4), v2, v2, col, f); Swap(m, "Draw", nameof(T5), v2, v2, col, f, f);
            Swap(m, "Draw", nameof(T6), v2, v2, col, f, f, fx); Swap(m, "Draw", nameof(T7), v2, v2, col, v2); Swap(m, "Draw", nameof(T8), v2, v2, col, v2, f); Swap(m, "Draw", nameof(T9), v2, v2, col, v2, f, fx);
            Swap(m, "DrawCentered", nameof(C1), v2); Swap(m, "DrawCentered", nameof(C2), v2, col); Swap(m, "DrawCentered", nameof(C3), v2, col, f); Swap(m, "DrawCentered", nameof(C4), v2, col, f, f);
            Swap(m, "DrawCentered", nameof(C5), v2, col, f, f, fx); Swap(m, "DrawCentered", nameof(C6), v2, col, v2); Swap(m, "DrawCentered", nameof(C7), v2, col, v2, f); Swap(m, "DrawCentered", nameof(C8), v2, col, v2, f, fx);
            Swap(typeof(Image), "Render", nameof(Image_Render));
        }
        if ((parts & 5) == 5 && Same()) Swap(typeof(ClutterBlock), "Update", nameof(Clutter_Update));
        if ((parts & 8) != 0)
        {
            Swap(typeof(Water.Surface), "Update", nameof(Surface_Update)); Swap(typeof(Water.Surface), "Render", nameof(Surface_Render), typeof(Camera));
            Swap(typeof(Water), "Render", nameof(Water_Render)); Swap(typeof(Water), "RenderDisplacement", nameof(Water_Displacement));
        }
        InstallMore(); InstallTrails(); InstallChase();
        Console.Out.WriteLine("Fast: " + swapped + " methods, parts " + parts);
    }

    // ---- lists. A List's array and size directly, as Mono's List<T> has them; Same() makes sure at the start
    sealed class Items<T> { public T[] items; public object sync; public int size; public int version; }      // Mono puts references before numbers
    [StructLayout(LayoutKind.Explicit)] struct EntityView { [FieldOffset(0)] public List<Entity> list; [FieldOffset(0)] public Items<Entity> of; }
    [StructLayout(LayoutKind.Explicit)] struct ComponentView { [FieldOffset(0)] public List<Component> list; [FieldOffset(0)] public Items<Component> of; }

    static bool Same()
    {
        var e = new List<Entity>(8) { null, null, null }; var c = new List<Component>(8) { null, null, null }; var v = default(EntityView); v.list = e; var w = default(ComponentView); w.list = c;
        return v.of.size == 3 && v.of.items != null && v.of.items.Length == 8 && w.of.size == 3 && w.of.items != null && w.of.items.Length == 8;
    }
    static int waiting;         // grows with each component that is added to or removed from a locked list

    static void Components_Update(ComponentList l)
    {
        if (l.lockMode != ComponentList.LockModes.Open) l.LockMode = ComponentList.LockModes.Locked; else l.lockMode = ComponentList.LockModes.Locked;     // nothing waits in an open list
        int before = waiting; var v = default(ComponentView); v.list = l.components; var o = v.of;
        for (int i = 0; i < o.size; i++) { Component c = o.items[i]; if (c.Active) c.Update(); }
        if (waiting != before) l.LockMode = ComponentList.LockModes.Open; else l.lockMode = ComponentList.LockModes.Open;
    }
    static void Components_Render(ComponentList l)
    {
        if (l.lockMode != ComponentList.LockModes.Open) l.LockMode = ComponentList.LockModes.Error; else l.lockMode = ComponentList.LockModes.Error;
        int before = waiting; var v = default(ComponentView); v.list = l.components; var o = v.of;
        for (int i = 0; i < o.size; i++) { Component c = o.items[i]; if (c.Visible) c.Render(); }
        if (waiting != before) l.LockMode = ComponentList.LockModes.Open; else l.lockMode = ComponentList.LockModes.Open;
    }
    static void Components_Add(ComponentList l, Component c)
    {
        switch (l.lockMode)
        {
            case ComponentList.LockModes.Open: if (l.current.Add(c)) { l.components.Add(c); c.Added(l.Entity); } break;
            case ComponentList.LockModes.Locked: if (!l.current.Contains(c) && l.adding.Add(c)) { l.toAdd.Add(c); waiting++; } break;
            case ComponentList.LockModes.Error: throw new Exception("Cannot add or remove Entities at this time!");
        }
    }
    static void Components_Remove(ComponentList l, Component c)
    {
        switch (l.lockMode)
        {
            case ComponentList.LockModes.Open: if (l.current.Remove(c)) { l.components.Remove(c); c.Removed(l.Entity); } break;
            case ComponentList.LockModes.Locked: if (l.current.Contains(c) && l.removing.Add(c)) { l.toRemove.Add(c); waiting++; } break;
            case ComponentList.LockModes.Error: throw new Exception("Cannot add or remove Entities at this time!");
        }
    }
    static void Entities_Update(EntityList l)
    {
        var v = default(EntityView); v.list = l.entities; var o = v.of; Rows(l, o); var level = l.Scene as Level; eye = level == null ? null : level.Camera; if (Cost.on) { Cost.Entities(o.items, () => o.size, 0, 0, 0); return; }
        for (int i = 0; i < o.size; i++) UpdateOne(i, o.items[i]);
    }
    static void Entities_RenderExcept(EntityList l, int tags)
    {
        var v = default(EntityView); v.list = l.entities; var o = v.of; Rows(l, o); if (Cost.on) { Cost.Entities(o.items, () => o.size, 1, tags, 0); return; }
        for (int i = 0; i < o.size; i++) { Entity e = o.items[i]; if (e.Visible && (e.tag & tags) == 0) RenderOne(i, e); }
    }

    // Beside the list, for decals that are nothing but a picture and for clutter: what they are and how far their picture reaches from their position. Those out of sight need no look at anything but their position,
    // and a decal of one picture needs no update. In the list's order; an entity that came or went moves the rest
    struct Row { public Entity e; public int kind; public float l, t, r, b; }      // kind 1 clutter, 2 decal, 3 decal with more than one picture, 4 crystal spinner
    static Row[] rows = new Row[0], older = new Row[0]; static int rowCount; static EntityList rowsOf; public static int unseen;
    static Camera eye;
    static void Rows(EntityList l, Items<Entity> o)
    {
        if ((parts & 131072) == 0) return; int n = o.size, i = 0, had = rowsOf == l ? rowCount : 0; Entity[] items = o.items; Row[] now = rows;
        while (i < n && i < had && (object)now[i].e == (object)items[i]) i++; if (i == n && n == had) return;
        if (older.Length < now.Length) older = new Row[now.Length]; Array.Copy(now, older, rowCount); if (rows.Length < n) { rows = new Row[n + n / 2 + 64]; Array.Copy(older, rows, i); } now = rows;
        for (int j = i; i < n; i++)
        {
            Entity e = items[i]; int k = j, end = Math.Min(had, j + 16); while (k < end && (object)older[k].e != (object)e) k++;
            if (k < end) { now[i] = older[k]; j = k + 1; } else now[i] = Look(e);
        }
        if (rowCount > n) Array.Clear(now, n, Math.Min(rowCount, now.Length) - n); Array.Clear(older, 0, older.Length); rowCount = n; rowsOf = l;
    }
    static Row Look(Entity e)
    {
        var r = new Row { e = e }; if (e == null || (parts & 2) == 0) return r; Type t = e.GetType(); List<Component> c = e.Components.components;
        if (t == typeof(ClutterBlock))
        {
            Image m = ((ClutterBlock)e).Image; if (c.Count != 1 || c[0] != m || m.GetType() != typeof(Image) || !m.Visible || m.Active || m.Texture == null || m.Origin != Vector2.Zero || m.Scale != Vector2.One || m.Rotation != 0f) return r;
            r.kind = 1; r.l = m.X - 4f; r.r = m.X + m.Texture.Width + 4f; r.t = -8f; r.b = m.Texture.Height + 8f;
        }
        else if (t == typeof(Decal))
        {
            var d = (Decal)e; if (c.Count != 1 || c[0].GetType() != typeof(Decal.DecalImage) || !c[0].Visible || d.parallax || d.wave != null || d.scaredAnimal) return r;
            float w = 0f, h = 0f; foreach (MTexture m in d.textures) { w = Math.Max(w, m.Width); h = Math.Max(h, m.Height); } w = w * Math.Abs(d.scale.X) + 4f; h = h * Math.Abs(d.scale.Y) + 4f;      // twice as far as a centred picture reaches
            r.kind = d.textures.Count > 1 ? 3 : 2; r.l = -w; r.r = w; r.t = -h; r.b = h;
        }
        else if (t == typeof(CrystalStaticSpinner) && (parts & 4194304) != 0) r.kind = 4;
        return r;
    }
    public static void UpdateOne(int i, Entity e)
    {
        int kind = i < rowCount && (object)rows[i].e == (object)e ? rows[i].kind : 0; if (kind == 2 || !e.Active) return;
        if (kind == 4)
        {
            if (!e.Visible && eye != null) { Vector2 c = eye.position; float x = e.Position.X, y = e.Position.Y; if (!(x > c.X - 16f && y > c.Y - 16f && x < c.X + 320f + 16f && y < c.Y + 180f + 16f)) { e.Collidable = false; var f = ((CrystalStaticSpinner)e).filler; if (f != null) f.Position = e.Position; return; } }
            e.Update(); return;
        }
        if (kind == 0) e.Update(); else if (kind == 1) Clutter_Move((ClutterBlock)e); else { var d = (Decal)e; if (d.animated) { d.frame += d.AnimationSpeed * Engine.DeltaTime; d.frame %= d.textures.Count; } }
    }
    public static void RenderOne(int i, Entity e)
    {
        int kind = i < rowCount && (object)rows[i].e == (object)e ? rows[i].kind : 0; if (kind == 0 || kind == 4) { e.Render(); return; }
        if (cull) { float x = e.Position.X, y = e.Position.Y; if (x + rows[i].r < left || x + rows[i].l > right || y + rows[i].b < top || y + rows[i].t > bottom) { unseen++; return; } }
        if (kind == 1) Image_Render(((ClutterBlock)e).Image); else { var d = (Decal)e; C6(d.textures[(int)d.frame], d.Position, Color.White, d.scale); }
    }
    // the few entities with one tag (the overlay's) are in a list of their own, in the same order
    static List<Entity> Tagged(EntityList l, int tags)
    {
        if (tags <= 0 || (tags & (tags - 1)) != 0 || l.Scene == null) return null;
        TagLists t = l.Scene.TagLists; int i = 0; while ((1 << i) != tags) i++;
        return i < t.lists.Length && !t.unsorted[i] && !l.unsorted ? t.lists[i] : null;
    }
    static void Entities_RenderOnly(EntityList l, int tags)
    {
        var v = default(EntityView); v.list = Tagged(l, tags) ?? l.entities; var o = v.of;
        for (int i = 0; i < o.size; i++) { Entity e = o.items[i]; if (e.Visible && (e.tag & tags) != 0) e.Render(); }
    }
    static bool Entities_HasVisible(EntityList l, int tags)
    {
        var v = default(EntityView); v.list = Tagged(l, tags) ?? l.entities; var o = v.of;
        for (int i = 0; i < o.size; i++) { Entity e = o.items[i]; if (e.Visible && (e.tag & tags) != 0) return true; }
        return false;
    }

    // ---- sprites
    static bool cull; static float left, top, right, bottom;        // what the target shows, in the batch's coordinates
    static Texture2D last; static float perX, perY;                 // the texture of the last sprite, 1 / its size
    public static int drawn, skipped;

    static void Begin(SpriteBatch b, SpriteSortMode sort, BlendState blend, SamplerState sampler, DepthStencilState depth, RasterizerState raster, Effect effect, Matrix matrix)
    {
        if (b.beginCalled) throw new InvalidOperationException("Begin has been called before calling End after the last call to Begin. Begin cannot be called again until End has been successfully called.");
        b.beginCalled = true; b.sortMode = sort; b.blendState = blend ?? BlendState.AlphaBlend; b.samplerState = sampler ?? SamplerState.LinearClamp; b.depthStencilState = depth ?? DepthStencilState.None;
        b.rasterizerState = raster ?? RasterizerState.CullCounterClockwise; b.customEffect = effect; b.transformMatrix = matrix;
        cull = unit = false;
        if ((parts & 16) != 0 && effect == null && sort == SpriteSortMode.Deferred && matrix.M11 > 0f && matrix.M22 > 0f && matrix.M12 == 0f && matrix.M21 == 0f && matrix.M14 == 0f && matrix.M24 == 0f && matrix.M44 == 1f)
        {
            Viewport v = b.GraphicsDevice.Viewport; cull = true;
            left = -matrix.M41 / matrix.M11 - 1f; right = (v.Width - matrix.M41) / matrix.M11 + 1f; top = -matrix.M42 / matrix.M22 - 1f; bottom = (v.Height - matrix.M42) / matrix.M22 + 1f;
            unit = (parts & 262144) != 0 && matrix.M11 == 1f && matrix.M22 == 1f && matrix.M41 == (int)matrix.M41 && matrix.M42 == (int)matrix.M42 && (b.samplerState == SamplerState.PointClamp || b.samplerState == SamplerState.PointWrap);
        }
        if (sort == SpriteSortMode.Immediate) b.PrepRenderState();
    }

    // a part (sx, sy, sw, sh) of t as a picture of w by h whose corner is at (dx, dy) from (px, py) and which is turned around that point
    static void Put(SpriteBatch b, Texture2D t, int sx, int sy, int sw, int sh, float px, float py, float dx, float dy, float w, float h, Color c, float turn, int flip, float depth)
    {
        if (!b.beginCalled) throw new InvalidOperationException("Draw was called, but Begin has not yet been called. Begin must be called successfully before you can call Draw.");
        if ((object)t != (object)last) { perX = 1f / t.Width; perY = 1f / t.Height; last = t; }
        float u = sx * perX, v = sy * perY, du = sw * perX, dv = sh * perY; int n = b.numSprites;
        if (b.sortMode != SpriteSortMode.Deferred || n >= b.vertexInfo.Length)
        {
            b.PushSprite(t, u, v, du, dv, px, py, w, h, c, w == 0f ? 0f : -dx / w, h == 0f ? 0f : -dy / h, (float)Math.Sin(turn), (float)Math.Cos(turn), depth, (byte)(flip & 3));
            return;
        }
        float x0, y0, x1, y1, x2, y2, x3, y3;
        if (turn == 0f)
        {
            x0 = x2 = px + dx; x1 = x3 = x0 + w; y0 = y1 = py + dy; y2 = y3 = y0 + h;
            if (cull && ((x0 < left && x1 < left) || (x0 > right && x1 > right) || (y0 < top && y2 < top) || (y0 > bottom && y2 > bottom))) { skipped++; return; }
        }
        else
        {
            if (cull)
            {
                float r = Math.Max(dx * dx, (dx + w) * (dx + w)) + Math.Max(dy * dy, (dy + h) * (dy + h));      // the farthest corner's distance, squared
                float ax = px < left ? left - px : px > right ? px - right : 0f, ay = py < top ? top - py : py > bottom ? py - bottom : 0f;
                if (ax * ax > r || ay * ay > r) { skipped++; return; }
            }
            float sin = (float)Math.Sin(turn), cos = (float)Math.Cos(turn), ex = cos * w, ey = sin * w, fx = -sin * h, fy = cos * h;
            x0 = px + cos * dx - sin * dy; y0 = py + sin * dx + cos * dy; x1 = x0 + ex; y1 = y0 + ey; x2 = x0 + fx; y2 = y0 + fy; x3 = x1 + fx; y3 = y1 + fy;
        }
        if ((flip & 1) != 0) { u += du; du = -du; }
        if ((flip & 2) != 0) { v += dv; dv = -dv; }
        if (unit && turn == 0f && (w < 2f || h < 2f) && w > 0f && h > 0f)
        {
            int c0, c1, r0, r1; if (Span(x0, x1, out c0, out c1) && Span(y0, y2, out r0, out r1))
            {
                if (c1 <= c0 || r1 <= r0) { skipped++; return; }
                if (c1 - c0 == 1 && r1 - r0 <= 32 || r1 - r0 == 1 && c1 - c0 <= 32) { Strip(b, n, t, c.packedValue, depth, c0, r0, c1, r1, u - x0 * (du / w), du / w, v - y0 * (dv / h), dv / h); return; }
            }
        }
        float ur = u + du, vb = v + dv;
        fixed (void* to = &b.vertexInfo[n])
        {
            float* q = (float*)to; uint color = c.packedValue; uint* k = (uint*)to;
            q[0] = x0; q[1] = y0; q[2] = depth; k[3] = color; q[4] = u; q[5] = v;
            q[6] = x1; q[7] = y1; q[8] = depth; k[9] = color; q[10] = ur; q[11] = v;
            q[12] = x2; q[13] = y2; q[14] = depth; k[15] = color; q[16] = u; q[17] = vb;
            q[18] = x3; q[19] = y3; q[20] = depth; k[21] = color; q[22] = ur; q[23] = vb;
        }
        Texture2D[] of = b.textureInfo; if ((object)of[n] != (object)t) of[n] = t;
        b.numSprites = n + 1; drawn++;
        if (check) Compare(b, n, t, sx, sy, sw, sh, px, py, dx, dy, w, h, c, turn, flip, depth);
    }

    // Where a pixel of the batch is a pixel of the target: the pixels whose centres are from a to before b. False if a centre is so near the edge that the GPU's rounding decides
    static bool unit; public static int strips;
    static bool Span(float a, float b, out int from, out int to)
    {
        float p = a - 0.5f, q = b - 0.5f; from = (int)Math.Floor(p) + 1; to = (int)Math.Floor(q) + 1; float dp = from - p, dq = to - q; return dp > 0.01f && dp < 0.99f && dq > 0.01f && dq < 0.99f;
    }
    // One triangle for a strip of one pixel's width (the GPU sets up triangles more slowly than it fills them): it has the strip's centres inside and no others. The sprite's second triangle has no area, the driver leaves it out
    static void Strip(SpriteBatch b, int n, Texture2D t, uint color, float depth, int c0, int r0, int c1, int r1, float u0, float ku, float v0, float kv)
    {
        float ax, ay, bx, by, cx, cy; if (c1 - c0 == 1) { ax = c0 - 0.4f; bx = c0 + 1.4f; ay = by = r0; cx = c0 + 0.5f; cy = r1 + 0.4f; } else { ax = bx = c0; ay = r0 - 0.4f; by = r0 + 1.4f; cx = c1 + 0.4f; cy = r0 + 0.5f; }
        fixed (void* to = &b.vertexInfo[n])
        {
            float* q = (float*)to; uint* k = (uint*)to;
            q[0] = ax; q[1] = ay; q[2] = depth; k[3] = color; q[4] = u0 + ax * ku; q[5] = v0 + ay * kv;
            q[6] = bx; q[7] = by; q[8] = depth; k[9] = color; q[10] = u0 + bx * ku; q[11] = v0 + by * kv;
            q[12] = q[18] = cx; q[13] = q[19] = cy; q[14] = q[20] = depth; k[15] = k[21] = color; q[16] = q[22] = u0 + cx * ku; q[17] = q[23] = v0 + cy * kv;
        }
        Texture2D[] of = b.textureInfo; if ((object)of[n] != (object)t) of[n] = t; b.numSprites = n + 1; drawn++; strips++;
    }

    // CEL_FASTCHECK=1: every sprite again as FNA does it, every height of the water again as the game does it; the largest differences every 600 frames
    static readonly bool check = Environment.GetEnvironmentVariable("CEL_FASTCHECK") == "1"; static SpriteBatch.VertexPositionColorTexture4[] one; static float worstAt, worstTexel, worstHeight; static int compared, colours, heightsCompared; static ulong told;
    static void Compare(SpriteBatch b, int n, Texture2D t, int sx, int sy, int sw, int sh, float px, float py, float dx, float dy, float w, float h, Color c, float turn, int flip, float depth)
    {
        if (one == null) one = new SpriteBatch.VertexPositionColorTexture4[1]; if (w == 0f || h == 0f) return;
        fixed (SpriteBatch.VertexPositionColorTexture4* a = &one[0], z = &b.vertexInfo[n])
        {
            float su = (float)sx / t.Width, sv = (float)sy / t.Height, du = (float)sw / t.Width, dv = (float)sh / t.Height;
            SpriteBatch.GenerateVertexInfo(a, su, sv, du, dv, px, py, w, h, c, -dx / w, -dy / h, (float)Math.Sin(turn), (float)Math.Cos(turn), depth, (byte)flip);
            float* p = (float*)a, q = (float*)z; for (int i = 0; i < 24; i += 6)
            {
                worstAt = Math.Max(worstAt, Math.Max(Math.Abs(p[i] - q[i]), Math.Abs(p[i + 1] - q[i + 1]))); worstTexel = Math.Max(worstTexel, Math.Max(Math.Abs(p[i + 4] - q[i + 4]) * t.Width, Math.Abs(p[i + 5] - q[i + 5]) * t.Height));
                if (((uint*)p)[i + 3] != ((uint*)q)[i + 3] || p[i + 2] != q[i + 2]) colours++;
            }
        }
        compared++; if (Engine.FrameCounter >= told + 600) { told = Engine.FrameCounter; Console.Error.WriteLine("fast check: " + compared + " sprites, position off by " + worstAt + " pixels, texture by " + worstTexel + " texels, " + colours + " colours or depths wrong; " + heightsCompared + " water heights off by " + worstHeight + " pixels"); }
    }

    static void Draw1(SpriteBatch b, Texture2D t, Vector2 p, Color c) { Put(b, t, 0, 0, t.Width, t.Height, p.X, p.Y, 0f, 0f, t.Width, t.Height, c, 0f, 0, 0f); }
    static void Draw2(SpriteBatch b, Texture2D t, Vector2 p, Rectangle? s, Color c)
    {
        Rectangle r = s.HasValue ? s.GetValueOrDefault() : new Rectangle(0, 0, t.Width, t.Height); Put(b, t, r.X, r.Y, r.Width, r.Height, p.X, p.Y, 0f, 0f, r.Width, r.Height, c, 0f, 0, 0f);
    }
    static void Draw3(SpriteBatch b, Texture2D t, Vector2 p, Rectangle? s, Color c, float turn, Vector2 o, float scale, SpriteEffects fx, float depth)
    {
        Rectangle r = s.HasValue ? s.GetValueOrDefault() : new Rectangle(0, 0, t.Width, t.Height); Put(b, t, r.X, r.Y, r.Width, r.Height, p.X, p.Y, -o.X * scale, -o.Y * scale, r.Width * scale, r.Height * scale, c, turn, (int)fx, depth);
    }
    static void Draw4(SpriteBatch b, Texture2D t, Vector2 p, Rectangle? s, Color c, float turn, Vector2 o, Vector2 scale, SpriteEffects fx, float depth)
    {
        Rectangle r = s.HasValue ? s.GetValueOrDefault() : new Rectangle(0, 0, t.Width, t.Height); Put(b, t, r.X, r.Y, r.Width, r.Height, p.X, p.Y, -o.X * scale.X, -o.Y * scale.Y, r.Width * scale.X, r.Height * scale.Y, c, turn, (int)fx, depth);
    }
    static void Draw5(SpriteBatch b, Texture2D t, Rectangle d, Color c) { Put(b, t, 0, 0, t.Width, t.Height, d.X, d.Y, 0f, 0f, d.Width, d.Height, c, 0f, 0, 0f); }
    static void Draw6(SpriteBatch b, Texture2D t, Rectangle d, Rectangle? s, Color c)
    {
        Rectangle r = s.HasValue ? s.GetValueOrDefault() : new Rectangle(0, 0, t.Width, t.Height); Put(b, t, r.X, r.Y, r.Width, r.Height, d.X, d.Y, 0f, 0f, d.Width, d.Height, c, 0f, 0, 0f);
    }
    static void Draw7(SpriteBatch b, Texture2D t, Rectangle d, Rectangle? s, Color c, float turn, Vector2 o, SpriteEffects fx, float depth)
    {
        Rectangle r = s.HasValue ? s.GetValueOrDefault() : new Rectangle(0, 0, t.Width, t.Height);
        Put(b, t, r.X, r.Y, r.Width, r.Height, d.X, d.Y, o.X == 0f ? 0f : -o.X * d.Width / r.Width, o.Y == 0f ? 0f : -o.Y * d.Height / r.Height, d.Width, d.Height, c, turn, (int)fx, depth);
    }

    static void Tex(MTexture m, float px, float py, float ox, float oy, Color c, float kx, float ky, float turn, int flip)
    {
        Rectangle r = m.ClipRect; Vector2 d = m.DrawOffset; Put(Draw.SpriteBatch, m.Texture.Texture, r.X, r.Y, r.Width, r.Height, px, py, (d.X - ox) * kx, (d.Y - oy) * ky, r.Width * kx, r.Height * ky, c, turn, flip, 0f);
    }
    static void T1(MTexture m, Vector2 p) { Tex(m, p.X, p.Y, 0f, 0f, Color.White, 1f, 1f, 0f, 0); }
    static void T2(MTexture m, Vector2 p, Vector2 o) { Tex(m, p.X, p.Y, o.X, o.Y, Color.White, 1f, 1f, 0f, 0); }
    static void T3(MTexture m, Vector2 p, Vector2 o, Color c) { Tex(m, p.X, p.Y, o.X, o.Y, c, 1f, 1f, 0f, 0); }
    static void T4(MTexture m, Vector2 p, Vector2 o, Color c, float k) { Tex(m, p.X, p.Y, o.X, o.Y, c, k, k, 0f, 0); }
    static void T5(MTexture m, Vector2 p, Vector2 o, Color c, float k, float turn) { Tex(m, p.X, p.Y, o.X, o.Y, c, k, k, turn, 0); }
    static void T6(MTexture m, Vector2 p, Vector2 o, Color c, float k, float turn, SpriteEffects fx) { Tex(m, p.X, p.Y, o.X, o.Y, c, k, k, turn, (int)fx); }
    static void T7(MTexture m, Vector2 p, Vector2 o, Color c, Vector2 k) { Tex(m, p.X, p.Y, o.X, o.Y, c, k.X, k.Y, 0f, 0); }
    static void T8(MTexture m, Vector2 p, Vector2 o, Color c, Vector2 k, float turn) { Tex(m, p.X, p.Y, o.X, o.Y, c, k.X, k.Y, turn, 0); }
    static void T9(MTexture m, Vector2 p, Vector2 o, Color c, Vector2 k, float turn, SpriteEffects fx) { Tex(m, p.X, p.Y, o.X, o.Y, c, k.X, k.Y, turn, (int)fx); }
    static void C1(MTexture m, Vector2 p) { Vector2 o = m.Center; Tex(m, p.X, p.Y, o.X, o.Y, Color.White, 1f, 1f, 0f, 0); }
    static void C2(MTexture m, Vector2 p, Color c) { Vector2 o = m.Center; Tex(m, p.X, p.Y, o.X, o.Y, c, 1f, 1f, 0f, 0); }
    static void C3(MTexture m, Vector2 p, Color c, float k) { Vector2 o = m.Center; Tex(m, p.X, p.Y, o.X, o.Y, c, k, k, 0f, 0); }
    static void C4(MTexture m, Vector2 p, Color c, float k, float turn) { Vector2 o = m.Center; Tex(m, p.X, p.Y, o.X, o.Y, c, k, k, turn, 0); }
    static void C5(MTexture m, Vector2 p, Color c, float k, float turn, SpriteEffects fx) { Vector2 o = m.Center; Tex(m, p.X, p.Y, o.X, o.Y, c, k, k, turn, (int)fx); }
    static void C6(MTexture m, Vector2 p, Color c, Vector2 k) { Vector2 o = m.Center; Tex(m, p.X, p.Y, o.X, o.Y, c, k.X, k.Y, 0f, 0); }
    static void C7(MTexture m, Vector2 p, Color c, Vector2 k, float turn) { Vector2 o = m.Center; Tex(m, p.X, p.Y, o.X, o.Y, c, k.X, k.Y, turn, 0); }
    static void C8(MTexture m, Vector2 p, Color c, Vector2 k, float turn, SpriteEffects fx) { Vector2 o = m.Center; Tex(m, p.X, p.Y, o.X, o.Y, c, k.X, k.Y, turn, (int)fx); }
    static void Image_Render(Image m)
    {
        MTexture t = m.Texture; if (t == null) return; Entity e = m.Entity; float x = m.Position.X, y = m.Position.Y; if (e != null) { x += e.Position.X; y += e.Position.Y; }
        Tex(t, x, y, m.Origin.X, m.Origin.Y, m.Color, m.Scale.X, m.Scale.Y, m.Rotation, (int)m.Effects);
    }

    // ---- the clutter of area 3: hundreds of blocks that each looked for the player and worked out a sine that all blocks of a column share
    static Scene players; static List<Entity> player; static readonly int[] column = new int[64]; static readonly float[] when = new float[64], wave = new float[64];
    static void Clutter_Update(ClutterBlock b)
    {
        Components_Update(b.Components); Clutter_Move(b);
    }
    static void Clutter_Move(ClutterBlock b)
    {
        if (b.OnTheGround) return;
        float dt = Engine.DeltaTime;
        if (b.floatDelay <= 0f && (b.TopSideOpen || b.LeftSideOpen || b.RightSideOpen))
        {
            Scene s = b.Scene; if (s != players) { player = s.Tracker.Entities[typeof(Player)]; players = s; }
            if (player.Count > 0)
            {
                var p = (Player)player[0];
                if ((b.TopSideOpen && p.Right > b.Left && p.Left < b.Right && p.Bottom >= b.Top - 1f && p.Bottom <= b.Top + 4f)
                    | (b.LeftSideOpen && p.StateMachine.State == 1 && p.Right >= b.Left - 1f && p.Right < b.Left + 4f && p.Bottom > b.Top && p.Top < b.Bottom)
                    | (b.RightSideOpen && p.StateMachine.State == 1 && p.Left <= b.Right + 1f && p.Left > b.Right - 4f && p.Bottom > b.Top && p.Top < b.Bottom)) b.WeightDown();
            }
        }
        b.floatTimer += dt; b.floatDelay -= dt;
        if (b.floatDelay <= 0f)
        {
            int x = (int)b.Position.X / 16, i = x & 63; float t = b.floatTimer;
            if (column[i] != x || when[i] != t) { column[i] = x; when[i] = t; wave[i] = 0f - ((float)Math.Sin((float)x * 0.25f + t * 2f) + 1f) / 2f - 1f; }
            float to = wave[i], at = b.floatTarget, step = dt * 4f; b.floatTarget = at > to ? Math.Max(at - step, to) : Math.Min(at + step, to);
        }
        b.Image.Position.Y = b.floatTarget;
    }

    // ---- water: its heights once for each point instead of twice, the sine from a table, and the picture only when it is drawn and seen
    static float[] at = new float[8], strength = new float[8], heights = new float[256], sines = new float[0], cosines = new float[0]; static int ripples;
    static float Clamp01(float v) { return v < 0f ? 0f : v > 1f ? 1f : v; }

    static void Surface_Update(Water.Surface s)
    {
        float dt = Engine.DeltaTime; s.timer += dt;
        for (int i = s.Ripples.Count - 1; i >= 0; i--)
        {
            var r = s.Ripples[i]; if (r.Percent > 1f) { s.Ripples.RemoveAt(i); continue; }
            r.Position += r.Speed * dt; if (r.Position < 0f || r.Position > s.Width) { r.Speed = -r.Speed; r.Position = Math.Max(0f, Math.Min(s.Width, r.Position)); }
            r.Percent += dt / r.Duration;
        }
        for (int i = 0, n = s.Rays.Count; i < n; i++) { var r = s.Rays[i]; if (r.Percent > 1f) r.Reset(0f); r.Percent += dt / r.Duration; }
        // what moves the surface can come or change between now and the drawing, and the game builds the mesh here: with ripples or tensions do it here too, without any build it when it is drawn, without those that came since
        Calm c; if (!calm.TryGetValue(s, out c)) calm.Add(s, c = new Calm()); c.now = s.Ripples.Count == 0 && s.Tensions.Count == 0; if (!c.now) Surface_Build(s, false);
    }
    sealed class Calm { public bool now; }
    static readonly ConditionalWeakTable<Water.Surface, Calm> calm = new ConditionalWeakTable<Water.Surface, Calm>(); static bool still;
    static float Height(Water.Surface s, float x, float sine)
    {
        if (x < 0f || x > s.Width) return 0f;
        float h = 0f;
        for (int i = 0; i < ripples; i++)
        {
            float d = Math.Abs(at[i] - x); if (d >= 32f) continue;
            h += (d < 12f ? d / 16f * -1.75f + 1f : d <= 16f ? -0.75f : (d - 16f) / 16f * 0.75f - 0.75f) * strength[i];
        }
        h = h < -4f ? -4f : h > 4f ? 4f : h;
        if (!still) for (int i = 0, n = s.Tensions.Count; i < n; i++) { var t = s.Tensions[i]; float d = Math.Abs(t.Position - x); if (d < 24f) h += Ease.CubeOut(1f - d / 24f) * t.Strength * 12f; }
        float v = x / s.Width; h *= 0.5f + 0.5f * Clamp01(v / 0.1f); h *= 1f - 0.5f * Clamp01((v - 0.9f) / (1f - 0.9f));
        return h + sine + 6f;
    }
    static void Surface_Build(Water.Surface s, bool flat)
    {
        still = flat; ripples = flat ? 0 : s.Ripples.Count; if (at.Length < ripples) { at = new float[ripples * 2]; strength = new float[ripples * 2]; }
        for (int i = 0; i < ripples; i++) { var r = s.Ripples[i]; at[i] = r.Position; float e = 1f - r.Percent; strength[i] = r.Height * e * e * e; }
        int w = s.Width, n = (w + 3) / 4;
        if (heights.Length < n + 1) heights = new float[n + 65];
        if (sines.Length < n + 1) { sines = new float[n + 65]; cosines = new float[n + 65]; for (int i = 0; i < sines.Length; i++) { sines[i] = (float)Math.Sin(i * 4 * 0.1f); cosines[i] = (float)Math.Cos(i * 4 * 0.1f); } }
        float sin = (float)Math.Sin(s.timer), cos = (float)Math.Cos(s.timer);
        for (int i = 0; i < n; i++) heights[i] = Height(s, i * 4, sin * cosines[i] + cos * sines[i]);
        heights[n] = Height(s, w, (float)Math.Sin(s.timer + w * 0.1f));
        if (check && (!flat || s.Ripples.Count + s.Tensions.Count == 0)) for (int i = 0; i <= n; i++) { worstHeight = Math.Max(worstHeight, Math.Abs(heights[i] - s.GetSurfaceHeight((float)Math.Min(i * 4, w)))); heightsCompared++; }
        float ox = s.Outwards.X, oy = s.Outwards.Y, vx = -oy, vy = ox, px = s.Position.X + vx * (-w / 2), py = s.Position.Y + vy * (-w / 2);
        fixed (VertexPositionColor* mesh = &s.mesh[0])
        {
            VertexPositionColor* a = mesh + s.fillStartIndex, b = mesh + s.surfaceStartIndex; float h = heights[0], bx = px, by = py;
            for (int i = 0; i < n; i++, a += 6, b += 6)
            {
                int to = Math.Min(i * 4 + 4, w); float h2 = heights[i + 1], cx = px + vx * to, cy = py + vy * to;
                Vector3 p0 = new Vector3(bx, by, 0f), p1 = new Vector3(cx, cy, 0f), q0 = new Vector3(bx + ox * h, by + oy * h, 0f), q1 = new Vector3(cx + ox * h2, cy + oy * h2, 0f);
                Vector3 r0 = new Vector3(bx + ox * (h + 1f), by + oy * (h + 1f), 0f), r1 = new Vector3(cx + ox * (h2 + 1f), cy + oy * (h2 + 1f), 0f);
                a[0].Position = q0; a[1].Position = q1; a[2].Position = p0; a[3].Position = q1; a[4].Position = p1; a[5].Position = p0;
                b[0].Position = r0; b[1].Position = r1; b[2].Position = q0; b[3].Position = r1; b[4].Position = q1; b[5].Position = q0;
                h = h2; bx = cx; by = cy;
            }
            px = s.Position.X + vx * (-w / 2f); py = s.Position.Y + vy * (-w / 2f); a = mesh + s.rayStartIndex;
            for (int i = 0, m = s.Rays.Count; i < m; i++, a += 6)
            {
                var r = s.Rays[i]; float k = r.Percent < 0.1f ? Clamp01(r.Percent / 0.1f) : r.Percent > 0.9f ? 1f - Clamp01((r.Percent - 0.9f) / (1f - 0.9f)) : 1f;
                float x0 = Math.Max(0f, r.Position - r.Width / 2f), x1 = Math.Min(w, r.Position + r.Width / 2f), deep = Math.Min(s.BodyHeight, 0.7f * r.Length), aside = 0.3f * r.Length;
                float h0 = Height(s, x0, (float)Math.Sin(s.timer + x0 * 0.1f)), h1 = Height(s, x1, (float)Math.Sin(s.timer + x1 * 0.1f)); Color c = Water.RayTopColor * k;
                Vector3 p0 = new Vector3(px + vx * x0 + ox * h0, py + vy * x0 + oy * h0, 0f), p1 = new Vector3(px + vx * x1 + ox * h1, py + vy * x1 + oy * h1, 0f);
                Vector3 p2 = new Vector3(px + vx * (x1 - aside) - ox * deep, py + vy * (x1 - aside) - oy * deep, 0f), p3 = new Vector3(px + vx * (x0 - aside) - ox * deep, py + vy * (x0 - aside) - oy * deep, 0f);
                a[0].Position = p0; a[0].Color = c; a[1].Position = p1; a[1].Color = c; a[2].Position = p3; a[3].Position = p1; a[3].Color = c; a[4].Position = p2; a[5].Position = p3;
            }
        }
    }
    static void Surface_Render(Water.Surface s, Camera camera) { Calm c; if (!calm.TryGetValue(s, out c)) Surface_Build(s, false); else if (c.now) Surface_Build(s, true); GFX.DrawVertices(camera.Matrix, s.mesh, s.mesh.Length); }
    static bool Seen(Water.Surface s, Camera c)
    {
        const float more = 100f;        // rays reach 90 down and 38 to the side
        if (c.Zoom != 1f || c.Angle != 0f) return true;
        Vector2 p = s.Position, at = c.Position; float half = s.Width / 2f + more; return p.X + half > at.X && p.X - half < at.X + 320f && p.Y + more > at.Y && p.Y - more < at.Y + 180f;
    }
    static void Water_Render(Water w)
    {
        Rectangle fill = w.fill; Draw.Rect(w.X + fill.X, w.Y + fill.Y, fill.Width, fill.Height, Water.FillColor);
        Camera c = ((Level)w.Scene).Camera; bool any = false; for (int i = 0; i < w.Surfaces.Count; i++) any |= Seen(w.Surfaces[i], c);
        if (!any) return;
        GameplayRenderer.End(); for (int i = 0; i < w.Surfaces.Count; i++) if (Seen(w.Surfaces[i], c)) w.Surfaces[i].Render(c); GameplayRenderer.Begin();
    }
    sealed class Cells { public int[] of; }     // x, y, width, height of each rectangle, from the water's corner
    static readonly ConditionalWeakTable<Water, Cells> cells = new ConditionalWeakTable<Water, Cells>();
    static void Water_Displacement(Water w)
    {
        Cells q; if (!cells.TryGetValue(w, out q)) cells.Add(w, q = new Cells { of = Join(w.grid) });
        Color c = new Color(0.5f, 0.5f, 0.25f, 1f); int[] r = q.of; float x = w.X, y = w.Y; for (int i = 0; i < r.Length; i += 4) Draw.Rect(x + r[i], y + r[i + 1], r[i + 2], r[i + 3], c);
    }
    static int[] Join(bool[,] grid)
    {
        var open = new List<int[]>(); var all = new List<int>(); int nx = grid.GetLength(0), ny = grid.GetLength(1);
        for (int i = 0; i <= nx; i++)
        {
            var now = new List<int[]>();
            if (i < nx) for (int j = 0; j < ny; j++) if (grid[i, j])
            {
                int k = 1; if (j > 0) while (j + k < ny && grid[i, j + k]) k++;       // the first row is a strip of its own, 5 high
                now.Add(j == 0 ? new[] { i * 8, 3, 8, 5 } : new[] { i * 8, j * 8, 8, k * 8 }); j += k - 1;
            }
            foreach (var o in open) { var same = now.Find(a => a[1] == o[1] && a[3] == o[3]); if (same != null) { same[0] = o[0]; same[2] = o[2] + 8; } else all.AddRange(o); }
            open = now;
        }
        return all.ToArray();
    }
}
