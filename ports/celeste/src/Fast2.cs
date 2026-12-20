// More of the game's hot loops, as in Fast.cs: tiles, particles, backdrops, seeker barriers, collisions.
using System; using System.Linq;
using System.Collections.Generic;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices; using System.Reflection;
using Microsoft.Xna.Framework;
using Microsoft.Xna.Framework.Graphics;
using Celeste;
using Monocle;

public static unsafe partial class Fast
{
    // CEL_FAST, further: 32 tiles, 64 particles, 128 backdrops, 256 seeker barriers, 512 collisions, 1024 the glitch effect, 2048 nothing prepared for unseen backdrops, 4096 mirrors, 8192 no background behind solid ground, 16384 nothing else behind it either, 32768 no displacement map that nobody reads, 65536 no target cleared twice, 131072 decals and clutter by a table, 262144 one triangle for strips, 524288 lightning only where it is seen, 1048576 no more of a light than its circle, 2097152 the black hole straight into the level's picture, 8388608 the overworld's 3D models by indices, unseen meshes left out, 16777216 trails drawn only where they have something (Trail.cs), 33554432 the chasers' look into the past by halving (Chase.cs) (all but 128 need 1, the drawing needs 2)
    static void InstallMore()
    {
        Type v2 = typeof(Vector2), e = typeof(Entity), many = typeof(IEnumerable<Entity>), into = typeof(List<Entity>);
        if ((parts & 34) == 34)
        {
            Swap(typeof(AnimatedTiles), "Update", nameof(Animated_Update)); Swap(typeof(AnimatedTiles), "RenderAt", nameof(Animated_Render), v2); Swap(typeof(TileGrid), "RenderAt", nameof(Grid_Render), v2);
        }
        if ((parts & 66) == 66)      // whether there are any is asked as they are drawn: the settings are read after this, and the menu changes them
        {
            Swap(typeof(ParticleSystem), "Update", nameof(Particles_Update)); Swap(typeof(ParticleSystem), "Render", nameof(Particles_Render)); Swap(typeof(ParticleSystem), "Render", nameof(Particles_RenderAlpha), typeof(float));
        }
        if ((parts & 128) != 0)
        {
            Swap(typeof(BackdropRenderer), "Update", nameof(Backdrops_Update), typeof(Scene)); Swap(typeof(Session), "SetFlag", nameof(Session_SetFlag), typeof(string), typeof(bool));
            Swap(typeof(Starfield), "Update", nameof(Stars_Update), typeof(Scene)); Swap(typeof(Starfield), "Render", nameof(Stars_Render), typeof(Scene));
        }
        if ((parts & 258) == 258)
        {
            Swap(typeof(SeekerBarrierRenderer), "UpdateEdges", nameof(Barrier_Edges)); Swap(typeof(SeekerBarrierRenderer), "OnRenderBloom", nameof(Barrier_Bloom)); Swap(typeof(SeekerBarrierRenderer), "Render", nameof(Barrier_Render));
        }
        if ((parts & 2048) != 0) Swap(typeof(BackdropRenderer), "BeforeRender", nameof(Backdrops_Before), typeof(Scene));
        if ((parts & 4098) == 4098) { Swap(typeof(MirrorSurfaces), "BeforeRender", nameof(Mirrors_Before)); Swap(typeof(MirrorSurfaces), "Render", nameof(Mirrors_Render)); }
        if ((parts & 8192) != 0) { Swap(typeof(BackdropRenderer), "Render", nameof(Backdrops_Render), typeof(Scene)); }
        if ((parts & 32768) != 0) Swap(typeof(DisplacementRenderer), "BeforeRender", nameof(Displacement_Before), typeof(Scene));
        if ((parts & 65536) != 0)
        {
            Type g = typeof(GraphicsDevice); Swap(g, "SetRenderTargets", nameof(Targets), typeof(RenderTargetBinding[])); Swap(g, "Clear", nameof(Clear), typeof(ClearOptions), typeof(Vector4), typeof(float), typeof(int));
            Swap(g, "ApplyState", nameof(State)); Swap(g, "Present", nameof(Show));
        }
        if ((parts & 262144) != 0) Swap(typeof(BigWaterfall), "Render", nameof(Waterfall_Render));
        if ((parts & 524288) != 0) Swap(typeof(LightningRenderer), "OnBeforeRender", nameof(Lightning_Before));
        if ((parts & 1048576) != 0) { Swap(typeof(LightingRenderer), "ClearDirtyLights", nameof(Lights_Clear), typeof(Matrix)); Swap(typeof(LightingRenderer), "SetOccluder", nameof(Lights_Occluder), typeof(Vector3), typeof(Color), v2, v2, v2); }
        if ((parts & 16386) == 16386) Swap(typeof(SpriteBatch), "End", nameof(End));
        if ((parts & 1024) != 0 && System.IO.File.Exists(System.IO.Path.Combine(Environment.GetEnvironmentVariable("CEL_SHADERS") ?? "", "5a3537c0.glsl"))) Swap(typeof(Glitch), "Apply", nameof(Glitch_Apply), typeof(VirtualRenderTarget), typeof(float), typeof(float), typeof(float));
        if ((parts & 4194304) != 0 && SamePoints())
        {
            Swap(typeof(MapData), "Get", nameof(Map_Get), typeof(string)); Swap(typeof(FloatySpaceBlock), "Update", nameof(Floaty_Update));
            if ((parts & 2) != 0) { Swap(typeof(SeekerBarrier), "Update", nameof(Specks_Update)); Swap(typeof(SeekerBarrier), "Render", nameof(Specks_Render)); }
        }
        if ((parts & 8388608) != 0) Swap(typeof(ObjModel), "Draw", nameof(Obj_Draw), typeof(Effect));   // Mtn.cs
        if ((parts & 513) == 513 && Same())
        {
            Type c = typeof(Collide);
            Swap(c, "Check", nameof(Hit), e, e); Swap(c, "Check", nameof(Hit_At), e, e, v2); Swap(c, "Check", nameof(Any_Hit), e, many); Swap(c, "Check", nameof(Any_HitAt), e, many, v2);
            Swap(c, "First", nameof(First_Hit), e, many); Swap(c, "First", nameof(First_HitAt), e, many, v2); Swap(c, "All", nameof(All_Hit), e, many, into); Swap(c, "All", nameof(All_HitAt), e, many, into, v2);
            Swap(typeof(Solid), "HasRider", nameof(Solid_HasRider)); Swap(typeof(Solid), "GetPlayerRider", nameof(Solid_PlayerRider));
        }
    }

    // a sine from a table, within 0.0000005 for small angles
    static readonly float[] table = Table();
    static float[] Table() { var t = new float[4097]; for (int i = 0; i < t.Length; i++) t[i] = (float)Math.Sin(i * Math.PI * 2 / 4096); return t; }
    static float Sin(float x)
    {
        float f = x * (4096f / 6.283185307f); int i = (int)f; if (f < i) i--; f -= i; i &= 4095; float a = table[i]; return a + (table[i + 1] - a) * f;
    }

    // ---- tiles. Of the animated ones only those there are, column by column, instead of a look at each of the 1000 places on the screen; nothing adds one after a map is made
    sealed class Places { public int[] column; public int[] row; public List<AnimatedTiles.Tile>[] of; }
    static readonly ConditionalWeakTable<AnimatedTiles, Places> places = new ConditionalWeakTable<AnimatedTiles, Places>();
    static Places At(AnimatedTiles t)
    {
        Places p; if (places.TryGetValue(t, out p)) return p;
        int nx = t.tiles.Columns, ny = t.tiles.Rows; var column = new int[nx + 1]; var row = new List<int>(); var of = new List<List<AnimatedTiles.Tile>>();
        for (int i = 0; i < nx; i++)
        {
            column[i] = row.Count; for (int j = 0; j < ny; j++) { if (!t.tiles.AnyInSegmentAtTile(i, j)) { j = (j / 50 + 1) * 50 - 1; continue; } var l = t.tiles[i, j]; if (l != null && l.Count > 0) { row.Add(j); of.Add(l); } }
        }
        column[nx] = row.Count; p = new Places { column = column, row = row.ToArray(), of = of.ToArray() }; places.Add(t, p); return p;
    }
    static void Animated_Update(AnimatedTiles t)
    {
        Places p = At(t); if (p.of.Length == 0) return; Rectangle r = t.GetClippedRenderTiles(1); int top = r.Y, bottom = r.Y + r.Height; float dt = Engine.DeltaTime; var bank = t.Bank.Animations;
        for (int i = r.X, right = r.X + r.Width; i < right; i++) for (int k = p.column[i], end = p.column[i + 1]; k < end; k++)
        {
            int j = p.row[k]; if (j < top || j >= bottom) continue; var l = p.of[k]; for (int n = 0; n < l.Count; n++) { var a = l[n]; a.Frame += dt / bank[a.AnimationID].Delay; }
        }
    }
    static void Animated_Render(AnimatedTiles t, Vector2 position)
    {
        Places p = At(t); if (p.of.Length == 0) return; Rectangle r = t.GetClippedRenderTiles(1); int top = r.Y, bottom = r.Y + r.Height; Color color = t.Color * t.Alpha; var bank = t.Bank.Animations;
        for (int i = r.X, right = r.X + r.Width; i < right; i++) for (int k = p.column[i], end = p.column[i + 1]; k < end; k++)
        {
            int j = p.row[k]; if (j < top || j >= bottom) continue; var l = p.of[k];
            for (int n = 0; n < l.Count; n++) { var a = l[n]; var m = bank[a.AnimationID]; T7(m.Frames[(int)a.Frame % m.Frames.Length], position + m.Offset + new Vector2(i + 0.5f, j + 0.5f) * 8f, m.Origin, color, a.Scale); }
        }
    }
    static void Grid_Render(TileGrid g, Vector2 position)
    {
        if ((parts & 16384) != 0 && g.Alpha > 0f) Behind(g);
        if (g.Alpha <= 0f || g.ClipCamera != null && (CelestePatches.TileLayer.Back.Show(g, position) || CelestePatches.TileLayer.Front.Show(g, position))) return;
        Rectangle r = g.GetClippedRenderTiles(); int x0 = r.X, x1 = r.X + r.Width, y0 = r.Y, y1 = r.Y + r.Height, w = g.TileWidth, h = g.TileHeight; Color color = g.Color * g.Alpha;
        if (cull && w > 0 && h > 0)
        {
            x0 = Math.Max(x0, (int)Math.Floor((left - position.X) / w) - 4); x1 = Math.Min(x1, (int)Math.Ceiling((right - position.X) / w) + 4); y0 = Math.Max(y0, (int)Math.Floor((top - position.Y) / h) - 4); y1 = Math.Min(y1, (int)Math.Ceiling((bottom - position.Y) / h) + 4);
        }
        var all = g.Tiles.segments; MTexture empty = g.Tiles.EmptyValue;
        for (int i = x0; i < x1; i++)
        {
            int sx = i / 50, ix = i - sx * 50; float x = position.X + i * w;
            for (int j = y0; j < y1; )
            {
                int sy = j / 50, to = Math.Min(y1, sy * 50 + 50); MTexture[,] s = all[sx, sy]; if (s == null && empty == null) { j = to; continue; }
                for (; j < to; j++) { MTexture m = s == null ? empty : s[ix, j - sy * 50]; if (m != null) Tex(m, x, position.Y + j * h, 0f, 0f, color, 1f, 1f, 0f, 0); }
            }
        }
    }

    // ---- particles. They are made in a ring: only the part from the oldest living one to the newest is looked at (and all of it every 32nd time)
    sealed class Ring { public int last, count, turn; }
    static readonly ConditionalWeakTable<ParticleSystem, Ring> rings = new ConditionalWeakTable<ParticleSystem, Ring>();
    static Ring Window(ParticleSystem s)
    {
        Ring r; int n = s.particles.Length; if (!rings.TryGetValue(s, out r)) { rings.Add(s, r = new Ring { last = s.nextSlot, count = n }); return r; }
        int more = s.nextSlot - r.last; if (more < 0) more += n; r.count = Math.Min(n, r.count + more); r.last = s.nextSlot; return r;
    }
    static void Particles_Update(ParticleSystem s)
    {
        if (!CelestePatches.particlesEnabled) return;
        Ring r = Window(s); Particle[] p = s.particles; int n = p.Length; if ((++r.turn & 31) == 0) r.count = n; int at = r.last - r.count; if (at < 0) at += n;
        for (int k = 0, i = at; k < r.count; k++) { if (p[i].Active) p[i].Update(null); if (++i == n) i = 0; }
        if (check) { int living = 0, seen = 0; for (int i = 0; i < n; i++) if (p[i].Active) living++; for (int k = 0, i = at; k < r.count; k++) { if (p[i].Active) seen++; if (++i == n) i = 0; } if (living != seen) wrongRings++; }
        while (r.count > 0 && !p[at].Active) { r.count--; if (++at == n) at = 0; }
    }
    static void Particles_Render(ParticleSystem s) { Particles_Draw(s, 1f, false); }
    static void Particles_RenderAlpha(ParticleSystem s, float alpha) { Particles_Draw(s, alpha, true); }
    static void Particles_Draw(ParticleSystem s, float alpha, bool fade)
    {
        if (!CelestePatches.particlesEnabled) return;
        Ring r = Window(s); int n = s.particles.Length, at = r.last - r.count;       // in the order of the array, as the game draws them
        if (at >= 0) Particles_Part(s.particles, at, r.last, alpha, fade); else { Particles_Part(s.particles, 0, r.last, alpha, fade); Particles_Part(s.particles, at + n, n, alpha, fade); }
    }
    static void Particles_Part(Particle[] all, int from, int to, float alpha, bool fade)
    {
        SpriteBatch b = Draw.SpriteBatch;
        for (int i = from; i < to; i++)
        {
            ref Particle p = ref all[i]; if (!p.Active) continue;
            float x = (int)p.Position.X, y = (int)p.Position.Y, k = p.Size; if (p.Track != null) { x += p.Track.Position.X; y += p.Track.Position.Y; }
            MTexture m = p.Source; Rectangle c = m.ClipRect; Vector2 o = m.Center; Put(b, m.Texture.Texture, c.X, c.Y, c.Width, c.Height, x, y, -o.X * k, -o.Y * k, c.Width * k, c.Height * k, fade ? p.Color * alpha : p.Color, p.Rotation, 0, 0f);
        }
    }

    // ---- backdrops: most of an area's dozens belong to other rooms. Whether a room shows them changes only with the room, a flag or the dream
    static int flagged; static void Session_SetFlag(Session s, string flag, bool to) { flagged++; if (to) s.Flags.Add(flag); else s.Flags.Remove(flag); }
    sealed class Shown { public Session session; public string level; public int flags = -1; public bool dreaming; public bool[] of = new bool[0]; public Backdrop[] who = new Backdrop[0]; }
    static readonly ConditionalWeakTable<BackdropRenderer, Shown> shown = new ConditionalWeakTable<BackdropRenderer, Shown>();
    static void Backdrops_Update(BackdropRenderer r, Scene scene)
    {
        var level = scene as Level; List<Backdrop> all = r.Backdrops; int n = all.Count;
        Shown q = null;
        if (level != null)
        {
            if (!shown.TryGetValue(r, out q)) shown.Add(r, q = new Shown()); Session s = level.Session; bool same = q.session == s && (object)q.level == (object)s.Level && q.flags == flagged && q.dreaming == s.Dreaming && q.of.Length == n;
            if (!same) { q.session = s; q.level = s.Level; q.flags = flagged; q.dreaming = s.Dreaming; if (q.of.Length != n) { q.of = new bool[n]; q.who = new Backdrop[n]; } for (int i = 0; i < n; i++) q.who[i] = null; }
        }
        float dt = Engine.DeltaTime; Vector2 wind = level != null ? level.Wind : Vector2.Zero; bool moving = level != null && level.Transitioning;
        for (int i = 0; i < n; i++)
        {
            Backdrop b = all[i]; if (level == null || b.GetType() != typeof(Parallax)) { b.Update(scene); continue; }
            var p = (Parallax)b; if ((object)q.who[i] != (object)b) { q.who[i] = b; bool f = b.ForceVisible; b.ForceVisible = false; q.of[i] = b.IsVisible(level); b.ForceVisible = f; }
            bool now = b.ForceVisible || q.of[i]; if (check && now != b.IsVisible(level)) wrongShown++;
            if (moving) { if (b.InstantIn && now) b.Visible = true; if (b.InstantOut && !now) b.Visible = false; } else b.Visible = now;
            p.Position.X += p.Speed.X * dt; p.Position.Y += p.Speed.Y * dt; p.Position.X += p.WindMultiplier * wind.X * dt; p.Position.Y += p.WindMultiplier * wind.Y * dt;
            float to = b.Visible ? 1f : 0f; p.fadeIn = !p.DoFadeIn ? to : p.fadeIn > to ? Math.Max(p.fadeIn - dt, to) : Math.Min(p.fadeIn + dt, to);
        }
    }
    static float[] nodeX = new float[16], nodeY = new float[16], asideX = new float[16], asideY = new float[16];
    static void Stars_Update(Starfield f, Scene scene)
    {
        var level = scene as Level; bool now = f.IsVisible(level); if (level.Transitioning) { if (f.InstantIn && now) f.Visible = true; if (f.InstantOut && !now) f.Visible = false; } else f.Visible = now;
        List<float> y = f.YNodes; int n = y.Count - 1; if (nodeX.Length < n) { nodeX = new float[n]; nodeY = new float[n]; asideX = new float[n]; asideY = new float[n]; }
        for (int i = 0; i < n; i++) { float d = y[i + 1] - y[i], l = (float)Math.Sqrt(32f * 32f + d * d); nodeY[i] = y[i]; nodeX[i] = d; asideX[i] = -d / l; asideY[i] = 32f / l; }
        float dt = Engine.DeltaTime, flow = dt * f.FlowSpeed, along = dt * 0.25f * f.FlowSpeed; Starfield.Star[] all = f.Stars;
        for (int i = 0; i < all.Length; i++)
        {
            ref Starfield.Star s = ref all[i]; s.Sine += flow; s.NodePercent += along;
            if (s.NodePercent >= 1f) { s.NodePercent -= 1f; if (++s.NodeIndex >= n) { s.NodeIndex = 0; s.Position.X -= 448f; } }
            int k = s.NodeIndex; float a = s.Distance * Sin(s.Sine), x = k * 32 + 32f * s.NodePercent + asideX[k] * a, z = nodeY[k] + nodeX[k] * s.NodePercent + asideY[k] * a;
            s.Position.X += (x - s.Position.X) * (1f / 50f); s.Position.Y += (z - s.Position.Y) * (1f / 50f);
        }
    }
    static float Mod(float x, float m) { float q = x / m; int i = (int)q; if (q < i) i--; return x - i * m; }
    static void Stars_Render(Starfield f, Scene scene)
    {
        Vector2 p = ((Level)scene).Camera.Position; float dx = p.X * f.Scroll.X, dy = p.Y * f.Scroll.Y, fade = f.FadeAlphaMultiplier; Starfield.Star[] all = f.Stars;
        for (int i = 0; i < all.Length; i++) { ref Starfield.Star s = ref all[i]; C2(s.Texture, new Vector2(-64f + Mod(s.Position.X - dx, 448f), -16f + Mod(s.Position.Y - dy, 212f)), fade == 1f ? s.Color : s.Color * fade); }
    }

    // the northern lights (three passes) and the black hole are drawn into pictures of their own before the frame: only where the room shows them
    static void Backdrops_Before(BackdropRenderer r, Scene scene) { var level = scene as Level;
if ((parts & 8192) != 0 && level != null && r == level.Background) { Cover.Frame(level); ground = level; behind = (parts & 16384) != 0 && Cover.ready && level.SolidTiles.Scene == level && (level.SolidTiles.tag & (int)Tags.HUD) == 0; }
        List<Backdrop> all = r.Backdrops; for (int i = 0; i < all.Count; i++) if (all[i].Visible) { if (level != null && r == level.Background && First(all, i)) continue; all[i].BeforeRender(scene); } }
    static bool First(List<Backdrop> all, int i) { if ((parts & 2097152) == 0) return false; var b = all[i] as BlackholeBG; if (b == null || !CelestePatches.Blackhole_BeforeRender.Can(b)) return false; for (int k = 0; k < i; k++) if (all[k].Visible) return false; return true; }

    // ---- mirrors: the costly shader and its picture only where the mask has something, in squares of 8 pixels joined to rectangles, instead of all over the screen
    static readonly List<Rectangle> mirrors = new List<Rectangle>(); static readonly bool[] square = new bool[48 * 31];
    static void Mirrors_Before(MirrorSurfaces m)
    {
        var level = (Level)m.Scene; mirrors.Clear(); List<Component> seen = level.Tracker.Components[typeof(MirrorReflection)], on = level.Tracker.Components[typeof(MirrorSurface)]; m.hasReflections = on.Count > 0 && seen.Count > 0; if (!m.hasReflections) return;
        if (m.target == null) m.target = VirtualContent.CreateRenderTarget("mirror-surfaces", 320, 180);
        Matrix at = Matrix.CreateTranslation(32f, 32f, 0f) * level.Camera.Matrix; GraphicsDevice g = Engine.Instance.GraphicsDevice; SpriteBatch b = Draw.SpriteBatch; VirtualRenderTarget mask = GameplayBuffers.MirrorMasks;
        g.SetRenderTarget(mask); g.Clear(Color.Transparent);
        b.Begin(SpriteSortMode.Deferred, BlendState.AlphaBlend, SamplerState.PointClamp, null, RasterizerState.CullNone, null, at); int before = drawn;
        foreach (MirrorSurface s in on) if (s.Visible && s.OnRender != null) s.OnRender();
        if (!b.beginCalled || drawn - before != b.numSprites || at.M12 != 0f || at.M21 != 0f || mask.Width != 384 || mask.Height != 244) mirrors.Add(new Rectangle(32, 32, 320, 180)); else Squares(b, at);
        b.End(); components_sorted(seen); if (mirrors.Count == 0) return;
        g.SetRenderTarget(GameplayBuffers.MirrorSources); g.Clear(Color.Transparent);
        b.Begin(SpriteSortMode.Deferred, BlendState.AlphaBlend, SamplerState.PointClamp, DepthStencilState.None, RasterizerState.CullNone, null, at);
        foreach (MirrorReflection r in seen) if ((r.Entity.Visible || r.IgnoreEntityVisible) && r.Visible) { r.IsRendering = true; r.Entity.Render(); r.IsRendering = false; }
        b.End();
        g.SetRenderTarget(m.target); g.Clear(Color.Transparent); g.Textures[1] = (RenderTarget2D)GameplayBuffers.MirrorSources;
        GFX.FxMirrors.Parameters["pixel"].SetValue(new Vector2(1f / mask.Width, 1f / mask.Height));
        b.Begin(SpriteSortMode.Deferred, BlendState.AlphaBlend, SamplerState.PointClamp, null, null, GFX.FxMirrors, Matrix.Identity);
        for (int i = 0; i < mirrors.Count; i++) { Rectangle q = mirrors[i]; b.Draw((RenderTarget2D)mask, new Vector2(q.X - 32, q.Y - 32), q, Color.White); }
        b.End();
    }
    static void components_sorted(List<Component> all) { all.Sort((Component a, Component b) => b.Entity.Depth - a.Entity.Depth); }
    // the squares the batch's sprites touch, within the 320 by 180 that are seen, as rectangles that don't overlap
    static void Squares(SpriteBatch b, Matrix at)
    {
        const int nx = 48, ny = 31; Array.Clear(square, 0, square.Length); int n = b.numSprites; if (n == 0) return;
        fixed (void* first = &b.vertexInfo[0]) for (int i = 0; i < n; i++)
        {
            float* q = (float*)first + i * 24; float x0 = q[0], x1 = x0, y0 = q[1], y1 = y0; for (int k = 6; k < 24; k += 6) { x0 = Math.Min(x0, q[k]); x1 = Math.Max(x1, q[k]); y0 = Math.Min(y0, q[k + 1]); y1 = Math.Max(y1, q[k + 1]); }
            x0 = x0 * at.M11 + at.M41; x1 = x1 * at.M11 + at.M41; y0 = y0 * at.M22 + at.M42; y1 = y1 * at.M22 + at.M42; if (x1 < 32f || y1 < 32f || x0 > 352f || y0 > 212f) continue;
            int cx0 = Math.Max(4, (int)Math.Floor((x0 - 0.01f) / 8f)), cx1 = Math.Min(43, (int)Math.Floor((x1 + 0.01f) / 8f)), cy0 = Math.Max(4, (int)Math.Floor((y0 - 0.01f) / 8f)), cy1 = Math.Min(26, (int)Math.Floor((y1 + 0.01f) / 8f));
            for (int y = cy0; y <= cy1; y++) for (int x = cx0; x <= cx1; x++) square[y * nx + x] = true;
        }
        for (int y = 4; y < 27; y++) for (int x = 4; x < 44; x++)
        {
            if (!square[y * nx + x]) continue; int w = 1, h = 1; while (x + w < 44 && square[y * nx + x + w]) w++;
            for (bool all = true; y + h < 27; h++) { for (int k = 0; k < w; k++) all &= square[(y + h) * nx + x + k]; if (!all) break; }
            for (int j = 0; j < h; j++) for (int k = 0; k < w; k++) square[(y + j) * nx + x + k] = false;
            mirrors.Add(new Rectangle(x * 8, y * 8, w * 8, Math.Min(h * 8, 212 - y * 8)));
        }
    }
    static void Mirrors_Render(MirrorSurfaces m)
    {
        if (!m.hasReflections || mirrors.Count == 0) return; Vector2 c = ((Level)m.Scene).Camera.Position; float x = (int)Math.Floor(c.X), y = (int)Math.Floor(c.Y);
        for (int i = 0; i < mirrors.Count; i++) { Rectangle q = mirrors[i]; q.X -= 32; q.Y -= 32; Draw.SpriteBatch.Draw((RenderTarget2D)m.target, new Vector2(x + q.X, y + q.Y), q, Color.White * 0.5f); }
    }

    // ---- no background where opaque tiles of the foreground will cover it. Which tiles are opaque is seen once for each map, by drawing one of each kind
    static readonly Dictionary<MTexture, bool> solid = new Dictionary<MTexture, bool>();
    static void Learn(VirtualMap<MTexture> all)
    {
        const int side = 64; var kinds = new HashSet<MTexture>(); for (int x = 0; x < all.Columns; x++) for (int y = 0; y < all.Rows; y++) { if (!all.AnyInSegmentAtTile(x, y)) { y = (y / 50 + 1) * 50 - 1; continue; } MTexture t = all[x, y]; if (t != null) kinds.Add(t); }
        var list = kinds.Where(t => !solid.ContainsKey(t)).ToList(); GraphicsDevice g = Engine.Instance.GraphicsDevice; int yes = 0;
        for (int first = 0; first < list.Count; first += side * side) using (var to = new RenderTarget2D(g, side * 8, side * 8, false, SurfaceFormat.Color, DepthFormat.None, 0, RenderTargetUsage.PreserveContents))
        {
            int n = Math.Min(side * side, list.Count - first); var c = new Color[side * side * 64]; g.SetRenderTarget(to); g.Clear(Color.Transparent);
            Draw.SpriteBatch.Begin(SpriteSortMode.Deferred, BlendState.Opaque, SamplerState.PointClamp, DepthStencilState.None, RasterizerState.CullNone, null);
            for (int i = 0; i < n; i++) { MTexture t = list[first + i]; if (t.ClipRect.Width == 8 && t.ClipRect.Height == 8 && t.DrawOffset == Vector2.Zero) Draw.SpriteBatch.Draw(t.Texture.Texture, new Vector2(i % side * 8, i / side * 8), t.ClipRect, Color.White); }
            Draw.SpriteBatch.End(); g.SetRenderTarget(null); to.GetData(c);
            for (int i = 0; i < n; i++) { bool full = true; for (int k = 0; k < 64 && full; k++) full = c[(i / side * 8 + k / 8) * side * 8 + i % side * 8 + k % 8].A == 255; solid[list[first + i]] = full; if (full) yes++; }
        }
        Console.Out.WriteLine("Fast: " + kinds.Count + " kinds of tiles, " + list.Count + " new, of them " + yes + " opaque");
    }
    static bool Opaque(MTexture t) { bool yes; return t != null && solid.TryGetValue(t, out yes) && yes; }

    // what the opaque tiles cover of the picture, in cells of 8 pixels: cell 0, 0 begins at ox, oy, up to 8 pixels outside. Worked out anew when the camera gets to other tiles; nothing changes a map's tiles after it is loaded
    sealed class Cover
    {
        const int NX = 42, NY = 24; const ulong All = (1ul << NX) - 1;
        sealed class Map { public VirtualMap<MTexture> of; public int nx, ny; public bool[] full; }
        static Map front = new Map(), back = new Map(); static int ox, oy, tx = int.MinValue, ty; static bool withBack;
        public static readonly Cover Ground = new Cover(), Both = new Cover();      // the foreground's tiles; those and the background's
        public static bool ready;                                                  // for this frame
        readonly ulong[] row = new ulong[NY], hide = new ulong[NY]; int[] cells = new int[NX * NY * 4], other = new int[NX * NY * 4]; public int count; int hidden;

        static void Read(Map m, VirtualMap<MTexture> of)
        {
            if (m.of == of) return; Learn(of); m.of = of; m.nx = of.Columns; m.ny = of.Rows; m.full = new bool[m.nx * m.ny]; tx = int.MinValue;
            for (int x = 0; x < m.nx; x++) for (int y = 0; y < m.ny; y++) { if (!of.AnyInSegmentAtTile(x, y)) { y = (y / 50 + 1) * 50 - 1; continue; } m.full[y * m.nx + x] = Opaque(of[x, y]); }
        }
        static bool Plain(Entity e, TileGrid t) { return e.Visible && t != null && t.Visible && t.Alpha == 1f && t.Color == Color.White && t.Entity == e && t.TileWidth == 8 && t.TileHeight == 8; }
        // before anything of the frame is drawn, with the camera as the frame will have it
        public static void Frame(Level level)
        {
            ready = false; SolidTiles s = level.SolidTiles; BackgroundTiles b = level.BgTiles; Matrix m = level.Camera.Matrix; if (s == null || !Plain(s, s.Tiles) || m.M11 != 1f || m.M22 != 1f || m.M12 != 0f || m.M21 != 0f) return;
            float fx = s.X + s.Tiles.Position.X + m.M41, fy = s.Y + s.Tiles.Position.Y + m.M42; int px = (int)fx, py = (int)fy; if (px != fx || py != fy) return;
            Read(front, s.Tiles.Tiles); bool two = b != null && Plain(b, b.Tiles) && b.Position + b.Tiles.Position == s.Position + s.Tiles.Position; if (two) Read(back, b.Tiles.Tiles);
            ox = ((px % 8) + 8) % 8 - 8; oy = ((py % 8) + 8) % 8 - 8; int nx = (ox - px) / 8, ny = (oy - py) / 8; ready = true; if (nx == tx && ny == ty && two == withBack) return;
            tx = nx; ty = ny; withBack = two;
            for (int y = 0; y < NY; y++) { ulong r = Row(front, ty + y); Ground.row[y] = r; Both.row[y] = two ? r | Row(back, ty + y) : r; }
            Ground.Find(); Both.Find();
        }
        static ulong Row(Map m, int y) { if (y < 0 || y >= m.ny) return 0; ulong r = 0; for (int x = Math.Max(0, -tx); x < NX && tx + x < m.nx; x++) if (m.full[y * m.nx + tx + x]) r |= 1ul << x; return r; }
        // of the covered cells the blocks of at least w by h; what is left open, as rectangles, along the rows or the columns. The size that saves the most: a cell about 80 clocks of the GPU, a rectangle costs about 600
        static readonly int[] sizes = { 3, 2, 4, 3, 6, 4, 8, 6 }; int[] best = new int[NX * NY * 4];
        void Find()
        {
            int most = 0, size = 0; hidden = count = 0; for (int y = 0; y < NY; y++) for (ulong r = row[y]; r != 0; r &= r - 1) hidden++; if (hidden < 80) return;
            for (int i = 0; i < sizes.Length; i += 2)
            {
                int got = Hide(sizes[i], sizes[i + 1]); if (got * 80 <= most) break; int a = Rectangles(cells, false), b = Rectangles(other, true); bool columns = b < a; if (columns) a = b; int gain = got * 80 - a * 600; if (gain <= most) continue;
                most = gain; size = i; count = a; int[] t = columns ? other : cells; Array.Copy(t, best, a * 4);
            }
        }
        int Hide(int w, int h)
        {
            Array.Clear(hide, 0, NY); int n = 0;
            for (int y = 0; y + h <= NY; y++)
            {
                ulong r = All; for (int j = 0; j < h; j++) r &= row[y + j]; for (int k = 1; k < w; k++) r &= r >> 1; if (r == 0) continue;
                ulong p = r; for (int k = 1; k < w; k++) p |= p << 1; for (int j = 0; j < h; j++) hide[y + j] |= p;
            }
            for (int y = 0; y < NY; y++) for (ulong m = hide[y]; m != 0; m &= m - 1) n++; return n;
        }
        // nothing of the picture is left open
        public bool Whole()
        {
            if (!ready || hidden < 40 * 22) return false; int x0 = -ox / 8, x1 = (319 - ox) / 8, y1 = (179 - oy) / 8; ulong m = ((1ul << (x1 - x0 + 1)) - 1) << x0; for (int y = -oy / 8; y <= y1; y++) if ((row[y] & m) != m) return false; return true;
        }
        static readonly bool[] open = new bool[NX * NY];
        int Rectangles(int[] to, bool columns)
        {
            int n = 0, na = columns ? NY : NX, nb = columns ? NX : NY, sa = columns ? NX : 1, sb = columns ? 1 : NX; for (int y = 0; y < NY; y++) for (int x = 0; x < NX; x++) open[y * NX + x] = (hide[y] >> x & 1) == 0;
            for (int b = 0; b < nb; b++) for (int a = 0; a < na; a++)
            {
                if (!open[b * sb + a * sa]) continue; int w = 1, h = 1; while (a + w < na && open[b * sb + (a + w) * sa]) w++;
                for (; b + h < nb; h++) { bool same = true; for (int k = 0; k < w && same; k++) same = open[(b + h) * sb + (a + k) * sa]; if (!same) break; }
                for (int j = 0; j < h; j++) for (int k = 0; k < w; k++) open[(b + j) * sb + (a + k) * sa] = false;
                to[n++] = columns ? b : a; to[n++] = columns ? a : b; to[n++] = columns ? b + h : a + w; to[n++] = columns ? a + w : b + h;
            }
            return n / 4;
        }

        static float[] spare = new float[0]; static Texture2D[] spareOf = new Texture2D[0]; public static int seen, dropped, cut, pieces;
        // takes out of the batch what is wholly covered and cuts what is large to the open rectangles, in the same order. The batch's matrix may only move
        public void Cull(SpriteBatch b)
        {
            int n = b.numSprites; if (!ready || hidden == 0 || n == 0 || !b.beginCalled || b.sortMode != SpriteSortMode.Deferred || b.customEffect != null) return; Matrix m = b.transformMatrix;
            if (m.M11 != 1f || m.M22 != 1f || m.M12 != 0f || m.M21 != 0f) return; float mx = m.M41 - ox, my = m.M42 - oy; int at = 0, large = 0; Texture2D[] of = b.textureInfo;
            fixed (void* first = &b.vertexInfo[0])
            {
                float* q = (float*)first, o = q;
                for (int i = 0; i < n; i++, q += 24)
                {
                    float x0 = q[0], x1 = x0, y0 = q[1], y1 = y0; for (int k = 6; k < 24; k += 6) { float x = q[k], y = q[k + 1]; if (x < x0) x0 = x; else if (x > x1) x1 = x; if (y < y0) y0 = y; else if (y > y1) y1 = y; }
                    int hits = 0, cellsOf = Look(x0 + mx, y0 + my, x1 + mx, y1 + my, ref hits); if (cellsOf > 0 && hits == cellsOf) continue;
                    if (hits >= 24 && count > 0 && Upright(q)) large++;
                    if (o != q) { for (int k = 0; k < 24; k++) ((uint*)o)[k] = ((uint*)q)[k]; of[at] = of[i]; } at++; o += 24;
                }
            }
            seen += n; dropped += n - at; b.numSprites = n = at; if (large == 0 || n + large * count > b.vertexInfo.Length) return;
            if (spare.Length < n * 24) { spare = new float[n * 48]; spareOf = new Texture2D[n * 2]; }
            fixed (float* from = spare) fixed (void* first = &b.vertexInfo[0])
            {
                float* p = (float*)first; for (int i = 0; i < n * 24; i++) ((uint*)from)[i] = ((uint*)p)[i]; Array.Copy(of, spareOf, n); at = 0;
                for (int i = 0; i < n; i++)
                {
                    float* q = from + i * 24; float x0 = q[0], y0 = q[1], x1 = q[6], y1 = q[13]; int hits = 0;
                    if (!Upright(q) || Look(x0 + mx, y0 + my, x1 + mx, y1 + my, ref hits) == 0 || hits < 24) { Set(p + at * 24, q); of[at++] = spareOf[i]; continue; }
                    float u0 = q[4], v0 = q[5], ku = (q[10] - u0) / (x1 - x0), kv = (q[17] - v0) / (y1 - y0); cut++;
                    for (int k = 0; k < count; k++)
                    {
                        float a = Math.Max(x0, best[k * 4] * 8 - mx), d = Math.Max(y0, best[k * 4 + 1] * 8 - my), c = Math.Min(x1, best[k * 4 + 2] * 8 - mx), e = Math.Min(y1, best[k * 4 + 3] * 8 - my); if (a >= c || d >= e) continue;
                        float* o = p + at * 24; Set(o, q); o[0] = o[12] = a; o[6] = o[18] = c; o[1] = o[7] = d; o[13] = o[19] = e;
                        o[4] = o[16] = u0 + (a - x0) * ku; o[10] = o[22] = u0 + (c - x0) * ku; o[5] = o[11] = v0 + (d - y0) * kv; o[17] = o[23] = v0 + (e - y0) * kv; of[at++] = spareOf[i]; pieces++;
                    }
                }
            }
            b.numSprites = at;
        }
        // how many cells of the picture it touches, how many of them are covered. Half a pixel's tolerance to the outside
        int Look(float x0, float y0, float x1, float y1, ref int hits)
        {
            if (!(x1 > 0f && y1 > 0f && x0 < NX * 8 && y0 < NY * 8)) return 0; int cx0 = x0 <= 0.5f ? 0 : (int)((x0 - 0.5f) * 0.125f), cy0 = y0 <= 0.5f ? 0 : (int)((y0 - 0.5f) * 0.125f), cx1 = Math.Min(NX - 1, (int)((x1 + 0.5f) * 0.125f)), cy1 = Math.Min(NY - 1, (int)((y1 + 0.5f) * 0.125f));
            if (x1 > 8f && cx1 > cx0 && x1 == cx1 * 8) cx1--; if (y1 > 8f && cy1 > cy0 && y1 == cy1 * 8) cy1--; if (cx0 > 0 && x0 == cx0 * 8 + 8) cx0++; if (cy0 > 0 && y0 == cy0 * 8 + 8) cy0++;      // exactly at the cells' edge
            if (cx1 < cx0 || cy1 < cy0) return 0; int w = cx1 - cx0 + 1; ulong mask = (1ul << w) - 1 << cx0; int got = 0;
            if (w * (cy1 - cy0 + 1) < 24) { for (int y = cy0; y <= cy1; y++) if ((row[y] & mask) != mask) return w; hits = w; return w; }      // a small one: wholly covered or not
            for (int y = cy0; y <= cy1; y++) for (ulong r = row[y] & mask; r != 0; r &= r - 1) got++; hits = got; return w * (cy1 - cy0 + 1);
        }
        static void Set(float* to, float* from) { for (int i = 0; i < 24; i++) ((uint*)to)[i] = ((uint*)from)[i]; }
        // corners are top left, top right, bottom left, bottom right
        static bool Upright(float* q) { return q[6] > q[0] && q[13] > q[1] && q[1] == q[7] && q[0] == q[12] && q[6] == q[18] && q[13] == q[19] && q[4] == q[16] && q[5] == q[11] && q[10] == q[22] && q[17] == q[23]; }
        static int frames; public static void Tell() { if (!check || ++frames < 200) return; frames = 0; Console.Error.WriteLine("cover: of " + seen / 200 + " sprites a frame " + dropped / 200 + " dropped, " + cut / 200f + " cut to " + pieces / 200f + "; open rectangles " + Ground.count + " and " + Both.count + ", covered cells " + Ground.hidden + " and " + Both.hidden); seen = dropped = cut = pieces = 0; }
    }
    // the gameplay's batches until the foreground's tiles are drawn over them
    static bool behind;
    static bool OnGameplay() { GraphicsDevice d = Engine.Instance.GraphicsDevice; return d.renderTargetCount == 1 && ReferenceEquals(d.renderTargetBindings[0].RenderTarget, GameplayBuffers.Gameplay.Target); }
    static void Behind(TileGrid g)
    {
        if (!behind || g.Entity != ground?.SolidTiles || !OnGameplay()) return; behind = false; Cover.Ground.Cull(Draw.SpriteBatch);
    }
    static Level ground;
    static void End(SpriteBatch b)
    {
        if (!b.beginCalled) throw new InvalidOperationException("End was called, but Begin has not yet been called. You must call Begin  successfully before you can call End.");
        if (behind && b.numSprites > 0 && OnGameplay()) Cover.Ground.Cull(b);
        b.beginCalled = false; if (b.sortMode != SpriteSortMode.Immediate) b.FlushBatch(); b.customEffect = null;
    }
    static void Backdrops_Render(BackdropRenderer r, Scene scene)
    {
        var level = scene as Level; bool cut = level != null && r == level.Background; cut &= Cover.ready && !(CelestePatches.distortEnabled && (Distort.anxiety > 0f || Distort.gamerate < 1f || level.Displacement.HasDisplacement(level))); if (cut) { Cover.Tell(); if (Cover.Both.Whole()) return; } BlendState blend = BlendState.AlphaBlend; List<Backdrop> all = r.Backdrops;
        for (int i = 0; i < all.Count; i++)
        {
            Backdrop b = all[i]; if (!b.Visible) continue; var p = b as Parallax;
            if (p == null && level != null && r == level.Background && First(all, i)) { CelestePatches.Blackhole_BeforeRender.straight = true; b.BeforeRender(scene); CelestePatches.Blackhole_BeforeRender.straight = false; continue; }
            if (p != null && p.BlendState != blend) { if (cut && r.usingSpritebatch) Cover.Both.Cull(Draw.SpriteBatch); r.EndSpritebatch(); blend = p.BlendState; }
            if (b.UseSpritebatch && !r.usingSpritebatch) r.StartSpritebatch(blend);
            if (!b.UseSpritebatch && r.usingSpritebatch) { if (cut) Cover.Both.Cull(Draw.SpriteBatch); r.EndSpritebatch(); }
            b.Render(scene);
        }
        if (r.Fade > 0f) Draw.Rect(-10f, -10f, 340f, 200f, r.FadeColor * r.Fade);
        if (cut && r.usingSpritebatch) Cover.Both.Cull(Draw.SpriteBatch); r.EndSpritebatch();
    }

    // ---- a waterfall of the background is drawn in rows of 3 pixels that swing from side to side; rows that stand at the same place are drawn as one
    static void Waterfall_Render(BigWaterfall f)
    {
        Vector2 camera = ((Level)f.Scene).Camera.Position; float x = f.RenderPositionAtCamera(camera + new Vector2(160f, 90f)).X, top = f.Y; Color fill = f.fillColor * f.fade, edge = f.surfaceColor * f.fade;
        Draw.Rect(x, top, f.width, f.height, fill); List<float> lines = f.lines;
        if (f.layer == BigWaterfall.Layers.FG)
        {
            Draw.Rect(x - 1f, top, 3f, f.height, edge); Draw.Rect(x + f.width - 2f, top, 3f, f.height, edge); for (int i = 0; i < lines.Count; i++) Draw.Rect(x + lines[i], top, 1f, f.height, edge); return;
        }
        float from = Math.Max(top, (float)Math.Floor(camera.Y / 3f) * 3f), to = Math.Min(top + f.height, camera.Y + 180f); bool whole = from == (int)from;
        for (float y = from; y < to;)
        {
            int at = (int)(Math.Sin(y / 6f - f.sine * 8f) * 2.0), rows = 1; while (whole && y + rows * 3 < to && (int)(Math.Sin((y + rows * 3) / 6f - f.sine * 8f) * 2.0) == at) rows++;
            float h = rows * 3; Draw.Rect(x, y, 4 + at, h, edge); Draw.Rect(x + f.width - 4f + at, y, 4 - at, h, edge); for (int i = 0; i < lines.Count; i++) Draw.Rect(x + at + lines[i], y, 1f, h, edge); y += h;
        }
    }

    // ---- the picture of the bolts, which only the lightning that is seen shows
    static void Lightning_Before(LightningRenderer r)
    {
        if (r.list.Count <= 0) return; Camera c = ((Level)r.Scene).Camera; bool seen = false;
        for (int i = 0; i < r.list.Count && !seen; i++) { Lightning l = r.list[i]; seen = l.Visible && l.X + l.VisualWidth >= c.Left - 2f && l.X <= c.Right + 2f && l.Y + l.VisualHeight >= c.Top - 2f && l.Y <= c.Bottom + 2f; }
        if (!seen) return;
        GraphicsDevice g = Engine.Instance.GraphicsDevice; g.SetRenderTarget(GameplayBuffers.Lightning); g.Clear(Color.Lerp(Calc.HexToColor("f7b262") * 0.1f, Color.White, r.Fade));
        Draw.SpriteBatch.Begin(); foreach (LightningRenderer.Bolt b in r.bolts) b.Render(); Draw.SpriteBatch.End();
    }

    // ---- a light's place in the buffer is 256 pixels wide, its circle mostly less: only as much is cleared as was drawn there the last time, and the shadows end a little outside the circle
    static readonly float[] used = new float[64]; static Texture2D usedOf; static float reach = 128f;
    static void Lights_Clear(LightingRenderer r, Matrix matrix)
    {
        Texture2D buffer = GameplayBuffers.LightBuffer.Target; if (!ReferenceEquals(buffer, usedOf) || GameplayBuffers.LightBuffer.Target.IsContentLost) { usedOf = buffer; for (int i = 0; i < 64; i++) used[i] = 128f; }
        r.StartDrawingPrimitives(); float most = 0f;
        for (int i = 0; i < 64; i++)
        {
            VertexLight l = r.lights[i]; if (l == null || !l.Dirty) continue; r.SetClear(i); Vector3 c = r.GetCenter(i); float s = used[i], now = Calc.Clamp(l.EndRadius, 0f, 120f); used[i] = (float)Math.Ceiling(Math.Max(now, Calc.Clamp(l.StartRadius, 0f, 120f))) + 2f; most = Math.Max(most, used[i]);
            int n = r.vertexCount; r.verts[n - 4].Position = c + new Vector3(-s, -s, 0f); r.verts[n - 3].Position = c + new Vector3(s, -s, 0f); r.verts[n - 2].Position = c + new Vector3(s, s, 0f); r.verts[n - 1].Position = c + new Vector3(-s, s, 0f);
        }
        reach = Math.Min(128f, most * 1.09f + 3f); if (r.vertexCount <= 0) return;
        GraphicsDevice g = Engine.Instance.GraphicsDevice; g.BlendState = LightingRenderer.OccludeBlendState; GFX.FxPrimitive.Parameters["World"].SetValue(matrix);
        foreach (EffectPass pass in GFX.FxPrimitive.CurrentTechnique.Passes) { pass.Apply(); g.DrawUserIndexedPrimitives(PrimitiveType.TriangleList, r.verts, 0, r.vertexCount, r.indices, 0, r.indexCount / 3); }
    }
    // steps of 45 degrees: the chords stay outside the circle with 1.09 times its radius
    static void Lights_Occluder(LightingRenderer r, Vector3 center, Color mask, Vector2 light, Vector2 edgeA, Vector2 edgeB)
    {
        Vector2 a = (edgeA - light).Floor(), b = (edgeB - light).Floor(); float at = a.Angle(), to = b.Angle(), far = Math.Min(128f, Math.Max(reach, Math.Max(a.Length(), b.Length()) + 1f)); int first = r.vertexCount, n = first, k = r.indexCount; var v = r.verts; int[] x = r.indices;
        v[n].Position = center + new Vector3(a, 0f); v[n++].Color = mask; v[n].Position = center + new Vector3(b, 0f); v[n++].Color = mask;
        while (at != to) { v[n].Position = center + new Vector3(Calc.AngleToVector(at, far), 0f); v[n].Color = mask; x[k++] = first; x[k++] = n; x[k++] = n + 1; n++; at = Calc.AngleApproach(at, to, (float)Math.PI / 4f); }
        v[n].Position = center + new Vector3(Calc.AngleToVector(at, far), 0f); v[n].Color = mask; x[k++] = first; x[k++] = n; x[k++] = first + 1; n++; r.vertexCount = n; r.indexCount = k;
    }

    // ---- the displacement map, read by Distort.Render alone
    static void Displacement_Before(DisplacementRenderer r, Scene scene)
    {
        var level = (Level)scene; Camera camera = level.Camera; Distort.WaterSine = r.timer * 16f; Distort.WaterCameraY = (int)Math.Floor(camera.Y);
        if (!CelestePatches.distortEnabled || !(Distort.anxiety > 0f || Distort.gamerate < 1f || r.HasDisplacement(scene))) return;
        Color none = new Color(0.5f, 0.5f, 0f, 1f); GraphicsDevice g = Engine.Instance.GraphicsDevice; g.SetRenderTarget(GameplayBuffers.Displacement.Target); g.Clear(none); if (!r.Enabled) return;
        Draw.SpriteBatch.Begin(SpriteSortMode.Deferred, BlendState.AlphaBlend, SamplerState.LinearClamp, DepthStencilState.Default, RasterizerState.CullNone, null, camera.Matrix);
        HeatWave heat = level.Foreground.Get<HeatWave>(); if (heat != null) heat.RenderDisplacement(level);
        foreach (DisplacementRenderHook h in scene.Tracker.GetComponents<DisplacementRenderHook>()) if (h.Visible && h.RenderDisplacement != null) h.RenderDisplacement();
        foreach (DisplacementRenderer.Burst b in r.points) b.Render();
        foreach (Entity e in scene.Tracker.GetEntities<FakeWall>()) Draw.Rect(e.X, e.Y, e.Width, e.Height, none);
        Draw.SpriteBatch.End();
    }

    // ---- FNA clears a target that it sets, and then the game clears it: the first clear waits until something is drawn, and is left out if the other comes before
    static bool clearDue; const ClearOptions Everything = ClearOptions.Target | ClearOptions.DepthBuffer | ClearOptions.Stencil;
    static void Now(GraphicsDevice g) { clearDue = false; ClearNow(g, Everything, GraphicsDevice.DiscardColor, g.Viewport.MaxDepth, 0); }
    static void ClearNow(GraphicsDevice g, ClearOptions options, Vector4 color, float depth, int stencil)
    {
        DepthFormat f = g.renderTargetCount != 0 ? ((IRenderTarget)g.renderTargetBindings[0].RenderTarget).DepthStencilFormat : FNA3D.FNA3D_GetBackbufferDepthFormat(g.GLDevice);
        if (f == DepthFormat.None) options &= ClearOptions.Target; else if (f != DepthFormat.Depth24Stencil8) options &= ~ClearOptions.Stencil;
        FNA3D.FNA3D_Clear(g.GLDevice, options, ref color, depth, stencil);
    }
    static void Clear(GraphicsDevice g, ClearOptions options, Vector4 color, float depth, int stencil) { if (clearDue) { if ((options & Everything) == Everything) clearDue = false; else Now(g); } ClearNow(g, options, color, depth, stencil); }
    static void Show(GraphicsDevice g) { if (clearDue) Now(g); FNA3D.FNA3D_SwapBuffers(g.GLDevice, IntPtr.Zero, IntPtr.Zero, g.PresentationParameters.DeviceWindowHandle); }
    static void State(GraphicsDevice g)
    {
        if (clearDue) Now(g);
        if (g.currentBlend != g.nextBlend) { FNA3D.FNA3D_SetBlendState(g.GLDevice, ref g.nextBlend.state); g.currentBlend = g.nextBlend; }
        if (g.currentDepthStencil != g.nextDepthStencil) { FNA3D.FNA3D_SetDepthStencilState(g.GLDevice, ref g.nextDepthStencil.state); g.currentDepthStencil = g.nextDepthStencil; }
        FNA3D.FNA3D_ApplyRasterizerState(g.GLDevice, ref g.RasterizerState.state); g.ApplySamplers();
    }
    static void Targets(GraphicsDevice g, RenderTargetBinding[] to)
    {
        g.ApplySamplers(); int had = g.renderTargetCount; RenderTargetBinding[] now = g.renderTargetBindings; if (to == null && had == 0) return;
        if (to != null && to.Length == had) { bool same = true; for (int i = 0; i < had && same; i++) same = to[i].RenderTarget == now[i].RenderTarget && to[i].CubeMapFace == now[i].CubeMapFace; if (same) return; }
        if (clearDue) Now(g); int w, h; RenderTargetUsage usage; PresentationParameters screen = g.PresentationParameters;
        if (to == null || to.Length == 0)
        {
            usage = screen.RenderTargetUsage; FNA3D.FNA3D_SetRenderTargets(g.GLDevice, IntPtr.Zero, 0, IntPtr.Zero, DepthFormat.None, (byte)(usage != 0 ? 1 : 0)); w = screen.BackBufferWidth; h = screen.BackBufferHeight;
            for (int i = 0; i < had; i++) FNA3D.FNA3D_ResolveTarget(g.GLDevice, ref g.nativeTargetBindings[i]);
            Array.Clear(now, 0, now.Length); Array.Clear(g.nativeTargetBindings, 0, g.nativeTargetBindings.Length); g.renderTargetCount = 0;
        }
        else
        {
            var t = (IRenderTarget)to[0].RenderTarget; usage = t.RenderTargetUsage; w = t.Width; h = t.Height;
            fixed (FNA3D.FNA3D_RenderTargetBinding* p = &g.nativeTargetBindingsNext[0]) { GraphicsDevice.PrepareRenderTargetBindings(p, to); FNA3D.FNA3D_SetRenderTargets(g.GLDevice, p, to.Length, t.DepthStencilBuffer, t.DepthStencilFormat, (byte)(usage != 0 ? 1 : 0)); }
            for (int i = 0; i < had; i++) { bool kept = false; for (int k = 0; k < to.Length; k++) kept |= now[i].RenderTarget == to[k].RenderTarget; if (!kept) FNA3D.FNA3D_ResolveTarget(g.GLDevice, ref g.nativeTargetBindings[i]); }
            Array.Clear(now, 0, now.Length); Array.Copy(to, now, to.Length); Array.Clear(g.nativeTargetBindings, 0, g.nativeTargetBindings.Length); Array.Copy(g.nativeTargetBindingsNext, g.nativeTargetBindings, to.Length); g.renderTargetCount = to.Length;
        }
        g.Viewport = new Viewport(0, 0, w, h); g.ScissorRectangle = new Rectangle(0, 0, w, h); clearDue = usage == RenderTargetUsage.DiscardContents;
    }

    // ---- the glitch effect: nearly all of its shader depends on the row alone, so each row is a quad with those values (shaders/5a3537c0.glsl)
    static void Glitch_Apply(VirtualRenderTarget source, float timer, float seed, float amplitude)
    {
        if (!(Glitch.Value > 0f) || Settings.Instance.DisableFlashes) return;
        Glitch_Pass(source, GameplayBuffers.TempA, timer, seed, amplitude); Glitch_Pass(GameplayBuffers.TempA, source, timer, seed, amplitude);
    }
    static float Fract(float x) { return x - (float)Math.Floor(x); }
    static void Glitch_Pass(VirtualRenderTarget from, VirtualRenderTarget to, float timer, float seed, float amplitude)
    {
        GraphicsDevice g = Engine.Instance.GraphicsDevice; SpriteBatch b = Draw.SpriteBatch; Texture2D t = (RenderTarget2D)from; int w = to.Width, h = to.Height; g.SetRenderTarget(to); g.Clear(Color.Transparent);
        b.Begin(SpriteSortMode.Deferred, BlendState.AlphaBlend, SamplerState.PointClamp, DepthStencilState.Default, RasterizerState.CullNone, GFX.FxGlitch);
        for (int y = 0; y < h; y++)
        {
            float much = Math.Abs(Math.Max(-1f, (float)Math.Sin(timer + (y + 0.5f) / h * amplitude))) * Glitch.Value; int size = Math.Max(1, (int)(16f * much)), n = b.numSprites;
            float r = Fract((float)Math.Sin(seed * 12.9898f + size * 78.233f) * 43758.5453f), shift = (r * 0.1f - 0.05f) * much * w, add = 0.25f * much, u = shift / size, ur = (w + shift) / size, v = (y + 0.5f) / size;
            uint c = (uint)(r * add * 255f + 0.5f) | (uint)(Fract(r + 0.34f) * add * 255f + 0.5f) << 8 | (uint)(Fract(r + 0.66f) * add * 255f + 0.5f) << 16 | (uint)size << 24;
            fixed (void* at = &b.vertexInfo[n])
            {
                float* q = (float*)at; uint* k = (uint*)at;
                q[0] = 0f; q[1] = y; q[2] = 0f; k[3] = c; q[4] = u; q[5] = v; q[6] = w; q[7] = y; q[8] = 0f; k[9] = c; q[10] = ur; q[11] = v;
                q[12] = 0f; q[13] = y + 1; q[14] = 0f; k[15] = c; q[16] = u; q[17] = v; q[18] = w; q[19] = y + 1; q[20] = 0f; k[21] = c; q[22] = ur; q[23] = v;
            }
            b.textureInfo[n] = t; b.numSprites = n + 1;
        }
        b.End();
    }

    // ---- seeker barriers: an edge is a line of one pixel wide for each of its pixels, straight up, down or aside, so there is no angle to work out
    static readonly Dictionary<float, float[]> bows = new Dictionary<float, float[]>();
    static float[] Bow(float length)
    {
        float[] b; if (bows.TryGetValue(length, out b)) return b; b = new float[(int)length + 2];
        for (int i = 0; i <= length; i++) b[i] = i <= 1f || i >= length - 1f ? -1f : Ease.SineInOut(Calc.YoYo(i / length)); bows[length] = b; return b;
    }
    static void Barrier_Wave(SeekerBarrierRenderer.Edge e, float time)
    {
        float length = e.Length, flat = 1f - e.Parent.Solidify; if (e.Wave == null || e.Wave.Length <= length) e.Wave = new float[(int)length + 2]; float[] w = e.Wave, b = Bow(length);
        for (int i = 0; i <= length; i++) { if (b[i] < 0f || flat <= 0f) { w[i] = 0f; continue; } float a = time + i * 0.25f; w[i] = (1f + (Sin(a) * 2f + Sin(a * 0.25f)) * b[i]) * flat; }
    }
    static void Barrier_Edges(SeekerBarrierRenderer r)
    {
        var edges = r.edges; int n = edges.Count; if (n == 0) return; Scene s = r.Scene; Camera c = ((Level)s).Camera; float time = s.TimeActive;
        Rectangle view = new Rectangle((int)c.Left - 4, (int)c.Top - 4, (int)(c.Right - c.Left) + 8, (int)(c.Bottom - c.Top) + 8);
        for (int i = 0; i < n; i++)
        {
            var e = edges[i]; bool often = s.OnInterval(0.05f, i * 0.01f);
            if (e.Visible) { if (s.OnInterval(0.25f, i * 0.01f) && !e.InView(ref view)) e.Visible = false; } else if (often && e.InView(ref view)) e.Visible = true;
            if (e.Visible && (often || e.Wave == null)) Barrier_Wave(e, time * 3f);
        }
    }
    static void Barrier_Lines(SeekerBarrierRenderer r, Color color)
    {
        MTexture m = Draw.Pixel; Texture2D t = m.Texture.Texture; Rectangle q = m.ClipRect; SpriteBatch b = Draw.SpriteBatch; var edges = r.edges;
        for (int k = 0; k < edges.Count; k++)
        {
            var e = edges[k]; if (!e.Visible) continue; float x = e.Parent.X + e.A.X, y = e.Parent.Y + e.A.Y, nx = e.Normal.X, ny = e.Normal.Y, px = e.Perpendicular.X, py = e.Perpendicular.Y; float[] w = e.Wave;
            if (unit && b.beginCalled && b.sortMode == SpriteSortMode.Deferred && (px == 0f || py == 0f)) { Barrier_Runs(b, t, q, e, x, y, color); continue; }
            for (int i = 0; i <= e.Length; i++) { float l = w[i]; if (l > 0f) Line(b, t, q, x + nx * i, y + ny * i, px, py, l, color); else if (l < 0f) Line(b, t, q, x + nx * i, y + ny * i, -px, -py, -l, color); }
        }
    }
    // neighbouring lines that cover the same pixels of their columns (or rows) as one
    static void Barrier_Runs(SpriteBatch b, Texture2D t, Rectangle clip, SeekerBarrierRenderer.Edge e, float x, float y, Color color)
    {
        float nx = e.Normal.X, ny = e.Normal.Y, px = e.Perpendicular.X, py = e.Perpendicular.Y; float[] w = e.Wave; bool upright = px == 0f; int a0 = 0, a1 = 0, s0 = 0, s1 = 0; bool open = false;
        for (int i = 0; i <= e.Length; i++)
        {
            float l = w[i]; if (l == 0f) continue; float dx = px, dy = py; if (l < 0f) { l = -l; dx = -dx; dy = -dy; } float ax = x + nx * i, ay = y + ny * i, ex = dx * l * clip.Width, ey = dy * l * clip.Width, fx = -dy * clip.Height, fy = dx * clip.Height;
            float l0 = ax + Math.Min(0f, ex) + Math.Min(0f, fx), l1 = ax + Math.Max(0f, ex) + Math.Max(0f, fx), t0 = ay + Math.Min(0f, ey) + Math.Min(0f, fy), t1 = ay + Math.Max(0f, ey) + Math.Max(0f, fy); int c0, c1, r0, r1;
            if (!Span(l0, l1, out c0, out c1) || !Span(t0, t1, out r0, out r1)) { if (open) Run(b, t, clip, color, upright, a0, a1, s0, s1); open = false; Line(b, t, clip, ax, ay, dx, dy, l, color); continue; }
            if (c1 <= c0 || r1 <= r0) continue; int p0 = upright ? c0 : r0, p1 = upright ? c1 : r1, q0 = upright ? r0 : c0, q1 = upright ? r1 : c1;
            if (open && q0 == s0 && q1 == s1 && p0 == a1) { a1 = p1; continue; } if (open && q0 == s0 && q1 == s1 && p1 == a0) { a0 = p0; continue; }
            if (open) Run(b, t, clip, color, upright, a0, a1, s0, s1); open = true; a0 = p0; a1 = p1; s0 = q0; s1 = q1;
        }
        if (open) Run(b, t, clip, color, upright, a0, a1, s0, s1);
    }
    static void Run(SpriteBatch b, Texture2D t, Rectangle clip, Color c, bool upright, int a0, int a1, int s0, int s1) { if (upright) Put(b, t, clip.X, clip.Y, clip.Width, clip.Height, a0, s0, 0f, 0f, a1 - a0, s1 - s0, c, 0f, 0, 0f); else Put(b, t, clip.X, clip.Y, clip.Width, clip.Height, s0, a0, 0f, 0f, s1 - s0, a1 - a0, c, 0f, 0, 0f); }
    // Draw.Line from (x, y) in the direction (dx, dy), which has the length 1
    static void Line(SpriteBatch b, Texture2D t, Rectangle clip, float x, float y, float dx, float dy, float length, Color c)
    {
        int n = b.numSprites; if (!b.beginCalled || b.sortMode != SpriteSortMode.Deferred || n >= b.vertexInfo.Length) { Put(b, t, clip.X, clip.Y, clip.Width, clip.Height, x, y, 0f, 0f, clip.Width * length, clip.Height, c, (float)Math.Atan2(dy, dx), 0, 0f); return; }
        if ((object)t != (object)last) { perX = 1f / t.Width; perY = 1f / t.Height; last = t; }
        float w = clip.Width * length, h = clip.Height; if (cull && (x + w + h < left || x - w - h > right || y + w + h < top || y - w - h > bottom)) { skipped++; return; }
        float u = clip.X * perX, v = clip.Y * perY, ur = u + clip.Width * perX, vb = v + clip.Height * perY, ex = dx * w, ey = dy * w, fx = -dy * h, fy = dx * h;
        fixed (void* to = &b.vertexInfo[n])
        {
            float* q = (float*)to; uint color = c.packedValue; uint* k = (uint*)to;
            q[0] = x; q[1] = y; q[2] = 0f; k[3] = color; q[4] = u; q[5] = v;
            q[6] = x + ex; q[7] = y + ey; q[8] = 0f; k[9] = color; q[10] = ur; q[11] = v;
            q[12] = x + fx; q[13] = y + fy; q[14] = 0f; k[15] = color; q[16] = u; q[17] = vb;
            q[18] = x + ex + fx; q[19] = y + ey + fy; q[20] = 0f; k[21] = color; q[22] = ur; q[23] = vb;
        }
        Texture2D[] of = b.textureInfo; if ((object)of[n] != (object)t) of[n] = t; b.numSprites = n + 1; drawn++;
        if (check) Compare(b, n, t, clip.X, clip.Y, clip.Width, clip.Height, x, y, 0f, 0f, w, h, c, (float)Math.Atan2(dy, dx), 0, 0f);
    }
    static void Barrier_Bloom(SeekerBarrierRenderer r)
    {
        foreach (SeekerBarrier b in r.list) if (b.Visible) Draw.Rect(b.X, b.Y, b.Width, b.Height, Color.White);
        Barrier_Lines(r, Color.White);
    }
    static void Barrier_Render(SeekerBarrierRenderer r)
    {
        if (r.list.Count <= 0) return; Color color = Color.White * 0.15f;
        foreach (SeekerBarrier b in r.list) if (b.Visible) Draw.Rect(b.Collider, color);
        Barrier_Lines(r, color);
    }

    // ---- part 4194304: what a room of floating blocks and barriers does every frame
    [StructLayout(LayoutKind.Explicit)] struct PointView { [FieldOffset(0)] public List<Vector2> list; [FieldOffset(0)] public Items<Vector2> of; }
    static bool SamePoints() { var v = default(PointView); v.list = new List<Vector2>(8) { Vector2.One, Vector2.Zero, Vector2.One }; return v.of.size == 3 && v.of.items != null && v.of.items.Length == 8 && v.of.items[2] == Vector2.One; }

    // the room by its name: asked for many times a frame (Level.Bounds), nearly always the same one
    static MapData mapOf; static string nameOf; static int roomsOf; static LevelData roomOf;
    static LevelData Map_Get(MapData m, string name)
    {
        List<LevelData> all = m.Levels; if ((object)m == (object)mapOf && (object)name == (object)nameOf && all.Count == roomsOf && roomOf != null) return roomOf;
        for (int i = 0; i < all.Count; i++) if (all[i].Name.Equals(name)) { mapOf = m; nameOf = name; roomsOf = all.Count; return roomOf = all[i]; }
        return null;
    }

    // Solid.Update, not the update of the class derived from it; nothing to do for one at rest
    static readonly Action<Solid> solidUpdate = Plain<Solid>("Update");
    static Action<T> Plain<T>(string name)
    {
        var d = new System.Reflection.Emit.DynamicMethod("plain" + name, typeof(void), new[] { typeof(T) }, typeof(Fast), true); var il = d.GetILGenerator();
        il.Emit(System.Reflection.Emit.OpCodes.Ldarg_0); il.Emit(System.Reflection.Emit.OpCodes.Call, typeof(T).GetMethod(name, Any | BindingFlags.DeclaredOnly, null, Type.EmptyTypes, null)); il.Emit(System.Reflection.Emit.OpCodes.Ret); return (Action<T>)d.CreateDelegate(typeof(Action<T>));
    }
    static void Solid_Rest(Solid s)
    {
        if (s.shaking || s.Speed != Vector2.Zero || Math.Abs(s.movementCounter.X) > 0.5f || Math.Abs(s.movementCounter.Y) > 0.5f || s.EnableAssistModeChecks && SaveData.Instance != null && SaveData.Instance.Assists.Invincible) { solidUpdate(s); return; }
        Components_Update(s.Components); s.LiftSpeed = Vector2.Zero;
    }

    sealed class Moved { public Platform[] who; public Vector2[] from; }
    static readonly ConditionalWeakTable<FloatySpaceBlock, Moved> moved = new ConditionalWeakTable<FloatySpaceBlock, Moved>(); static bool[] ridden = new bool[16];
    static void Floaty_Update(FloatySpaceBlock b)
    {
        Solid_Rest(b);
        if (b.MasterOfGroup)
        {
            bool on = false; for (int i = 0; i < b.Group.Count && !on; i++) on = b.Group[i].HasPlayerRider(); for (int i = 0; i < b.Jumpthrus.Count && !on; i++) on = b.Jumpthrus[i].HasPlayerRider();
            float dt = Engine.DeltaTime; if (on) b.sinkTimer = 0.3f; else if (b.sinkTimer > 0f) b.sinkTimer -= dt;
            b.yLerp = Calc.Approach(b.yLerp, b.sinkTimer > 0f ? 1f : 0f, 1f * dt); b.sineWave += dt; b.dashEase = Calc.Approach(b.dashEase, 0f, dt * 1.5f); Floaty_Move(b);
        }
        b.LiftSpeed = Vector2.Zero;
    }
    static bool Ridden(Platform p) { var s = p as Solid; if (s != null) return s.HasRider(); var j = p as JumpThru; return j != null && j.HasRider(); }
    static void Floaty_Move(FloatySpaceBlock b)
    {
        Moved m; if (!moved.TryGetValue(b, out m) || m.who.Length != b.Moves.Count) { moved.Remove(b); m = new Moved { who = b.Moves.Keys.ToArray(), from = b.Moves.Values.ToArray() }; moved.Add(b, m); }
        float sine = (float)Math.Sin(b.sineWave) * 4f, ease = Ease.SineInOut(b.yLerp); Vector2 push = Calc.YoYo(Ease.QuadIn(b.dashEase)) * b.dashDirection * 8f; int n = m.who.Length; bool any = false;
        // those that carry somebody first, then the others; whether anybody stands on them can only change when one moves by a pixel
        for (int i = 0; i < n; i++) if (Ridden(m.who[i])) { any = true; Floaty_Step(m.who[i], m.from[i], ease, sine, push); }
        for (int i = 0; i < n; i++) if (!any || !Ridden(m.who[i])) any |= Floaty_Step(m.who[i], m.from[i], ease, sine, push);
    }
    static bool Floaty_Step(Platform p, Vector2 from, float ease, float sine, Vector2 push)
    {
        float y = MathHelper.Lerp(from.Y, from.Y + 12f, ease) + sine + push.Y, x = from.X + push.X, dt = Engine.DeltaTime; bool far = false;
        float d = y - (p.Position.Y + p.movementCounter.Y), c = p.movementCounter.Y + d; if (Math.Abs(c) > 0.5f) { p.MoveV(d); far = true; } else { p.LiftSpeed.Y = dt == 0f ? 0f : d / dt; p.movementCounter.Y = c; }
        d = x - (p.Position.X + p.movementCounter.X); c = p.movementCounter.X + d; if (Math.Abs(c) > 0.5f) { p.MoveH(d); far = true; } else { p.LiftSpeed.X = dt == 0f ? 0f : d / dt; p.movementCounter.X = c; }
        return far;
    }

    // the specks in a barrier
    static void Specks_Update(SeekerBarrier b)
    {
        float dt = Engine.DeltaTime;
        if (b.Flashing) { b.Flash = Calc.Approach(b.Flash, 0f, dt * 4f); if (b.Flash <= 0f) b.Flashing = false; } else if (b.solidifyDelay > 0f) b.solidifyDelay -= dt; else if (b.Solidify > 0f) b.Solidify = Calc.Approach(b.Solidify, 0f, dt);
        var v = default(PointView); v.list = b.particles; Vector2[] p = v.of.items; int n = v.of.size, k = 0; float[] speeds = b.speeds; float high = b.Height - 1f;
        for (int i = 0; i < n; i++) { float y = p[i].Y + speeds[k] * dt; if (++k == speeds.Length) k = 0; if (!(y < high && y >= 0f)) y %= high; p[i].Y = y; }
        Solid_Rest(b);
    }
    static void Specks_Render(SeekerBarrier b)
    {
        Color color = Color.White * 0.5f; var v = default(PointView); v.list = b.particles; Vector2[] p = v.of.items; int n = v.of.size; float x = b.Position.X, y = b.Position.Y; MTexture m = Draw.Pixel; Texture2D t = m.Texture.Texture; Rectangle r = m.ClipRect; Vector2 d = m.DrawOffset; SpriteBatch s = Draw.SpriteBatch;
        if (!cull || !(x + b.Width + 2f < left || x - 2f > right || y + b.Height + 2f < top || y - 2f > bottom)) for (int i = 0; i < n; i++) Put(s, t, r.X, r.Y, r.Width, r.Height, x + p[i].X, y + p[i].Y, d.X, d.Y, r.Width, r.Height, color, 0f, 0, 0f);
        if (b.Flashing) Draw.Rect(b.Collider, Color.White * b.Flash * 0.5f);
    }

    // ---- collisions: two boxes are compared at once, others only when their surroundings touch
    static int hits, wrongHits, wrongRings, wrongShown, wrongRiders; static ulong said;
    static void Tell() { if (Engine.FrameCounter < said + 600) return; said = Engine.FrameCounter; Console.Error.WriteLine("fast check 2: " + hits + " collisions, wrong " + wrongHits + ", particles missed " + wrongRings + ", backdrops " + wrongShown + ", riders " + wrongRiders); }
    static bool Hit(Entity a, Entity b)
    {
        if (!check) return Hit_(a, b);
        bool is_ = Hit_(a, b), was = a.collider != null && b.collider != null && a != b && b.Collidable && a.collider.Collide(b); hits++; if (is_ != was) wrongHits++; Tell(); return is_;
    }
    static bool Hit_(Entity a, Entity b)
    {
        Collider p = a.collider, q = b.collider; if (p == null || q == null || (object)a == (object)b || !b.Collidable) return false;
        var h = p as Hitbox; if (h == null || (object)h.Entity == null) return p.Collide(b);
        float x0 = h.Position.X + a.Position.X, y0 = h.Position.Y + a.Position.Y, x1 = h.Position.X + h.width + a.Position.X, y1 = h.Position.Y + h.height + a.Position.Y;
        var g = q as Hitbox; if (g != null) return (object)g.Entity == null ? p.Collide(b) : Boxes(x0, y0, x1, y1, g, b);
        var l = q as ColliderList; if (l == null) return p.Collide(b);
        Collider[] all = l.colliders;
        for (int i = 0; i < all.Length; i++)
        {
            Collider o = all[i]; var c = o as Circle; if ((object)o.Entity == null) return p.Collide(b);
            if (c != null) { float r = c.Radius + 0.01f, x = c.Position.X + b.Position.X, y = c.Position.Y + b.Position.Y; if (x + r < x0 || x - r > x1 || y + r < y0 || y - r > y1) continue; }
            else { g = o as Hitbox; if (g != null) { if (Boxes(x0, y0, x1, y1, g, b)) return true; continue; } }
            if (o.Collide(h)) return true;
        }
        return false;
    }
    [MethodImpl(MethodImplOptions.AggressiveInlining)]
    static bool Boxes(float x0, float y0, float x1, float y1, Hitbox g, Entity b)
    {
        float x = b.Position.X, y = b.Position.Y; return x0 < g.Position.X + g.width + x && x1 > g.Position.X + x && y1 > g.Position.Y + y && y0 < g.Position.Y + g.height + y;
    }
    static bool Hit_At(Entity a, Entity b, Vector2 at) { Vector2 p = a.Position; a.Position = at; bool hit = Hit(a, b); a.Position = p; return hit; }
    static Entity First_Hit(Entity a, IEnumerable<Entity> b)
    {
        var v = default(EntityView); v.list = b as List<Entity>; if (v.list == null) { foreach (Entity e in b) if (Hit(a, e)) return e; return null; }
        if (a.collider == null) return null; var o = v.of; for (int i = 0; i < o.size; i++) if (Hit(a, o.items[i])) return o.items[i]; return null;
    }
    static Entity First_HitAt(Entity a, IEnumerable<Entity> b, Vector2 at) { Vector2 p = a.Position; a.Position = at; Entity hit = First_Hit(a, b); a.Position = p; return hit; }
    static bool Any_Hit(Entity a, IEnumerable<Entity> b) { return First_Hit(a, b) != null; }
    static bool Any_HitAt(Entity a, IEnumerable<Entity> b, Vector2 at) { Vector2 p = a.Position; a.Position = at; bool hit = First_Hit(a, b) != null; a.Position = p; return hit; }
    static List<Entity> All_Hit(Entity a, IEnumerable<Entity> b, List<Entity> into)
    {
        var v = default(EntityView); v.list = b as List<Entity>; if (v.list == null || (object)b == (object)into) { foreach (Entity e in b) if (Hit(a, e)) into.Add(e); return into; }
        if (a.collider == null) return into; var o = v.of; for (int i = 0; i < o.size; i++) if (Hit(a, o.items[i])) into.Add(o.items[i]); return into;
    }
    static List<Entity> All_HitAt(Entity a, IEnumerable<Entity> b, List<Entity> into, Vector2 at) { Vector2 p = a.Position; a.Position = at; All_Hit(a, b, into); a.Position = p; return into; }

    // who stands on or holds on to a solid: IsRiding looks one pixel beside the actor, or (a bird, a door, a computer) within 4 around its position
    static Scene actorsOf, playersOf; static List<Entity> actors, playing;
    static bool Near(Solid s, Entity a)
    {
        var g = s.collider as Hitbox; if (g == null) return true; float x = s.Position.X + g.Position.X, y = s.Position.Y + g.Position.Y, x0 = a.Position.X - 6f, y0 = a.Position.Y - 6f, x1 = a.Position.X + 6f, y1 = a.Position.Y + 6f;
        if (a.collider != null) { var h = a.collider as Hitbox; if (h == null) return true; float l = a.Position.X + h.Position.X, t = a.Position.Y + h.Position.Y; x0 = Math.Min(x0, l - 3f); y0 = Math.Min(y0, t - 3f); x1 = Math.Max(x1, l + h.width + 3f); y1 = Math.Max(y1, t + h.height + 3f); }
        return x0 < x + g.width && x1 > x && y0 < y + g.height && y1 > y;
    }
    static bool Solid_HasRider(Solid s)
    {
        if (s.Scene != actorsOf) { actors = s.Scene.Tracker.Entities[typeof(Actor)]; actorsOf = s.Scene; } for (int i = 0; i < actors.Count; i++) { var a = (Actor)actors[i]; if (Near(s, a)) { if (a.IsRiding(s)) return true; } else if (check && a.IsRiding(s)) wrongRiders++; }
        return false;
    }
    static Player Solid_PlayerRider(Solid s)
    {
        if (s.Scene != playersOf) { playing = s.Scene.Tracker.Entities[typeof(Player)]; playersOf = s.Scene; } for (int i = 0; i < playing.Count; i++) { var a = (Player)playing[i]; if (Near(s, a) && a.IsRiding(s)) return a; }
        return null;
    }
}
