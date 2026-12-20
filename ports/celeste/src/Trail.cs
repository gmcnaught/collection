// Trail.cs: part 16777216 of CEL_FAST, the trails (TrailManager: the copies a dash leaves, and the copies Badeline's
// chasers in Old Site leave every 0.1 s each, a second long). The game draws each new copy into a 64 x 64 cell of a 512 x
// 512 target, then turns the whole target into white of its own alpha (MaxBlendState: colour = alpha), and each copy on
// the screen draws its whole cell, mostly empty. Five chasers keep some 50 copies on the screen: 50 cells of 64 x 64
// blended into the 320 x 180 picture every frame, almost four times its pixels, and the whole target whitened 10 times a
// second (2/10: 14.3 ms a frame, 12.7 without the chasers' trails).
// Here the batch's own corners say where each copy drew: the white pass covers the cells drawn now and whatever reached
// out of them (it changes nothing it has changed before: colour = alpha twice is colour = alpha once), and a copy on the
// screen draws only the part of its cell that was drawn into (the rest of a cell is cleared, 0 in all four channels, and
// adds nothing when blended). CEL_TRAILCHECK=1 reads the target back after each pass and counts the pixels of the cells
// in use that break either rule.
using System;
using System.Collections.Generic;
using Microsoft.Xna.Framework;
using Microsoft.Xna.Framework.Graphics;
using Celeste;
using Monocle;

public static unsafe partial class Fast
{
    static readonly Rectangle[] trailPart = new Rectangle[64];     // what was drawn into each cell, from its corner
    static TrailManager trailOf;                                     // the manager trailPart belongs to
    static readonly List<Rectangle> trailQuads = new List<Rectangle>(); static readonly bool[] trailNew = new bool[64];
    static readonly bool trailCheck = Environment.GetEnvironmentVariable("CEL_TRAILCHECK") == "1";
    static int trailPasses, trailBad, trailBadFlipped; static Color[] trailData;

    static void InstallTrails()
    {
        if ((parts & 16777218) != 16777218) return;
        Swap(typeof(TrailManager), "BeforeRender", nameof(Trail_Before)); Swap(typeof(TrailManager.Snapshot), "Render", nameof(Trail_Render));
    }

    static void Trail_Before(TrailManager m)
    {
        if (!m.dirty) return;
        if (m.buffer == null) m.buffer = VirtualContent.CreateRenderTarget("trail-manager", 512, 512);
        if (trailOf != m) { trailOf = m; for (int i = 0; i < 64; i++) trailPart[i] = new Rectangle(0, 0, 64, 64); }
        Engine.Graphics.GraphicsDevice.SetRenderTarget(m.buffer);
        TrailManager.Snapshot[] s = m.snapshots;
        Draw.SpriteBatch.Begin(SpriteSortMode.Deferred, LightingRenderer.OccludeBlendState);
        for (int i = 0; i < s.Length; i++)
        {
            trailNew[i] = s[i] != null && !s[i].Drawn;
            if (trailNew[i]) { Draw.Rect(i % 8 * 64, i / 8 * 64, 64f, 64f, Color.Transparent); trailPart[i] = Rectangle.Empty; }
        }
        Draw.SpriteBatch.End();
        SpriteBatch b = Draw.SpriteBatch; bool lost = false; trailQuads.Clear();
        b.Begin(SpriteSortMode.Deferred, BlendState.AlphaBlend, SamplerState.PointClamp, null, RasterizerState.CullNone);
        for (int j = 0; j < s.Length; j++)
        {
            if (!trailNew[j]) continue;
            TrailManager.Snapshot snapshot = s[j]; int n0 = b.numSprites;
            // as the game draws it
            Vector2 vector = new Vector2(((float)(j % 8) + 0.5f) * 64f, ((float)(j / 8) + 0.5f) * 64f) - snapshot.Position;
            if (snapshot.Hair != null)
            {
                for (int k = 0; k < snapshot.Hair.Nodes.Count; k++) snapshot.Hair.Nodes[k] += vector;
                snapshot.Hair.Render();
                for (int k = 0; k < snapshot.Hair.Nodes.Count; k++) snapshot.Hair.Nodes[k] -= vector;
            }
            Vector2 scale = snapshot.Sprite.Scale;
            snapshot.Sprite.Scale = snapshot.SpriteScale; snapshot.Sprite.Position += vector;
            snapshot.Sprite.Render();
            snapshot.Sprite.Scale = scale; snapshot.Sprite.Position -= vector;
            snapshot.Drawn = true;
            // where it drew: every pixel whose centre a quad may cover, and one more around (the GPU's rounding)
            int n1 = b.numSprites;
            if (n1 < n0) lost = true;                                   // the batch was sent on the way: corners gone
            else for (int k = n0; k < n1; k++) trailQuads.Add(Corners(b, k));
        }
        b.End();
        Draw.SpriteBatch.Begin(SpriteSortMode.Deferred, TrailManager.MaxBlendState);
        if (lost)
        {
            for (int i = 0; i < 64; i++) trailPart[i] = new Rectangle(0, 0, 64, 64);
            Draw.Rect(0f, 0f, 512f, 512f, new Color(1f, 1f, 1f, 1f));
        }
        else
        {
            for (int i = 0; i < 64; i++) if (trailNew[i]) Draw.Rect(i % 8 * 64, i / 8 * 64, 64f, 64f, new Color(1f, 1f, 1f, 1f));
            foreach (Rectangle q in trailQuads)
            {
                bool inNew = false;
                for (int cy = q.Top >> 6; cy <= (q.Bottom - 1) >> 6; cy++)
                    for (int cx = q.Left >> 6; cx <= (q.Right - 1) >> 6; cx++)
                    {
                        int c = cy * 8 + cx; var cell = new Rectangle(cx * 64, cy * 64, 64, 64); Rectangle part = Rectangle.Intersect(q, cell);
                        part.X -= cell.X; part.Y -= cell.Y;
                        trailPart[c] = trailPart[c].Width <= 0 ? part : Rectangle.Union(trailPart[c], part);
                        if (trailNew[c] && cell.Contains(q)) inNew = true;
                    }
                if (!inNew) Draw.Rect(q.X, q.Y, q.Width, q.Height, new Color(1f, 1f, 1f, 1f));   // out of the cells whitened above
            }
        }
        Draw.SpriteBatch.End();
        m.dirty = false;
        if (trailCheck) TrailCheck(m);
    }

    // the pixels a sprite of the batch may cover, in the target (the batch draws the trails with no matrix), within it
    static Rectangle Corners(SpriteBatch b, int k)
    {
        float x0, y0, x1, y1;
        fixed (void* at = &b.vertexInfo[k])
        {
            float* q = (float*)at;
            x0 = Math.Min(Math.Min(q[0], q[6]), Math.Min(q[12], q[18])); x1 = Math.Max(Math.Max(q[0], q[6]), Math.Max(q[12], q[18]));
            y0 = Math.Min(Math.Min(q[1], q[7]), Math.Min(q[13], q[19])); y1 = Math.Max(Math.Max(q[1], q[7]), Math.Max(q[13], q[19]));
        }
        int l = Math.Max(0, (int)Math.Floor(x0) - 1), t = Math.Max(0, (int)Math.Floor(y0) - 1);
        int r = Math.Min(512, (int)Math.Ceiling(x1) + 1), d = Math.Min(512, (int)Math.Ceiling(y1) + 1);
        return r > l && d > t ? new Rectangle(l, t, r - l, d - t) : Rectangle.Empty;
    }

    static void Trail_Render(TrailManager.Snapshot s)
    {
        VirtualRenderTarget buffer = s.Manager.buffer;
        if (buffer == null) return;
        float num = (s.Duration > 0f) ? (0.75f * (1f - Ease.CubeOut(s.Percent))) : 1f;
        int cx = s.Index % 8 * 64, cy = s.Index / 8 * 64;
        if (!s.Drawn || trailOf != s.Manager)                          // as the game does it
        {
            Draw.SpriteBatch.Draw((RenderTarget2D)buffer, s.Position, new Rectangle(cx, cy, 64, 64), s.Color * num, 0f, new Vector2(32f, 32f), Vector2.One, SpriteEffects.None, 0f);
            return;
        }
        Rectangle r = trailPart[s.Index];
        if (r.Width <= 0 || r.Height <= 0) return;                     // nothing was drawn into the cell
        Draw.SpriteBatch.Draw((RenderTarget2D)buffer, s.Position, new Rectangle(cx + r.X, cy + r.Y, r.Width, r.Height), s.Color * num, 0f, new Vector2(32f - r.X, 32f - r.Y), Vector2.One, SpriteEffects.None, 0f);
    }

    // CEL_TRAILCHECK: in every cell in use, colour = alpha everywhere (the white pass reached it), alpha 0 outside its part
    static void TrailCheck(TrailManager m)
    {
        if (trailData == null) trailData = new Color[512 * 512];
        ((RenderTarget2D)m.buffer).GetData(trailData);
        for (int flip = 0; flip < 2; flip++)
        {
            int bad = 0;
            for (int i = 0; i < 64; i++)
            {
                if (m.snapshots[i] == null || !m.snapshots[i].Drawn) continue;
                Rectangle part = trailPart[i];
                for (int y = 0; y < 64; y++)
                    for (int x = 0; x < 64; x++)
                    {
                        int py = i / 8 * 64 + y; Color c = trailData[(flip == 0 ? py : 511 - py) * 512 + i % 8 * 64 + x];
                        bool inside = part.Width > 0 && part.Contains(x, y);
                        if (c.R != c.A || c.G != c.A || c.B != c.A || (!inside && c.A != 0)) bad++;
                    }
            }
            if (flip == 0) trailBad += bad; else trailBadFlipped += bad;
        }
        if (++trailPasses % 100 == 0) Console.Out.WriteLine("Trail check: " + trailPasses + " passes, pixels not as the game's " + trailBad + " (read back upside down: " + trailBadFlipped + ")");
    }
}
