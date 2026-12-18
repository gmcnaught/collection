// Mtn.cs: part 8388608 of CEL_FAST, the overworld's 3D models (ObjModel: the mountain, its buildings, the core's wall,
// the moon, the bird). The game draws each model as a list of triangles, three vertices of their own each, so the
// ES2 profile's driver runs the vertex shader on the ARM for every corner of every triangle (135,000 a frame for the
// mountain and its buildings). Here each model gets, once, a buffer of its distinct vertices (in the order of their
// first use) and the triangles as indices into it, which the driver shades once each; and a model's meshes (the
// buildings' 33 objects) whose box lies outside the view are left out. The triangles drawn keep their order, so the
// picture is the same (checked to the bit on .62: 36 draws compared, no pixel differed). Models of 20,000 triangles
// or more (the buildings: 33,418) are drawn from a coarse copy (ObjLod), which costs a little detail.
using System; using System.Collections.Generic; using System.Runtime.CompilerServices;
using Microsoft.Xna.Framework; using Microsoft.Xna.Framework.Graphics; using Monocle; using Celeste;

public static unsafe partial class Fast
{
    sealed class ObjDraw
    {
        public VertexPositionTexture[] src; public VertexBuffer of;    // what it was made from
        public VertexBuffer vb; public IndexBuffer ib; public int distinct, triangles;
        public int[] start, count; public BoundingBox[] box; public bool[] always;   // the parts in the order of the triangles
        public IndexBuffer lodIb; public VertexBuffer lodVb; public int lodDistinct; public int[] lodStart, lodCount;   // the coarse copy: the same parts, vertices merged on a grid
    }
    sealed class Bits : IEqualityComparer<VertexPositionTexture>
    {
        public bool Equals(VertexPositionTexture a, VertexPositionTexture b) { return *(Five*)&a.Position == *(Five*)&b.Position; }
        public int GetHashCode(VertexPositionTexture v) { var f = (Five*)&v.Position; return (int)(f->a * 73856093u ^ f->b * 19349663u ^ f->c * 83492791u ^ f->d * 2654435761u ^ f->e); }
    }
    struct Five { public uint a, b, c, d, e; public static bool operator ==(Five x, Five y) { return x.a == y.a && x.b == y.b && x.c == y.c && x.d == y.d && x.e == y.e; } public static bool operator !=(Five x, Five y) { return !(x == y); } public override bool Equals(object o) { return o is Five && this == (Five)o; } public override int GetHashCode() { return (int)a; } }
    static readonly ConditionalWeakTable<ObjModel, ObjDraw> objDraws = new ConditionalWeakTable<ObjModel, ObjDraw>();

    // null: drawn as the game does (more distinct vertices than 16-bit indices reach)
    static ObjDraw ObjOf(ObjModel m)
    {
        ObjDraw d;
        if (objDraws.TryGetValue(m, out d))
        {
            if (d == null) return null;
            if (d.src == m.verts && d.of == m.Vertices && !d.vb.IsDisposed && !d.ib.IsDisposed) return d;
            objDraws.Remove(m); if (d.vb != null) d.vb.Dispose(); if (d.ib != null) d.ib.Dispose(); if (d.lodIb != null) d.lodIb.Dispose(); if (d.lodVb != null) d.lodVb.Dispose();
        }
        d = ObjBuild(m); objDraws.Add(m, d); return d;
    }

    static ObjDraw ObjBuild(ObjModel m)
    {
        var v = m.verts; int n = m.Vertices.VertexCount;
        var at = new Dictionary<VertexPositionTexture, int>(n / 2, new Bits()); var list = new List<VertexPositionTexture>(n / 2); var idx = new ushort[n];
        for (int i = 0; i < n; i++)
        {
            int k; if (!at.TryGetValue(v[i], out k)) { k = list.Count; if (k > 65535) { Console.WriteLine("Fast: a model of more than 65536 vertices, drawn as it is"); return null; } at.Add(v[i], k); list.Add(v[i]); }
            idx[i] = (ushort)k;
        }
        var d = new ObjDraw { src = v, of = m.Vertices, distinct = list.Count, triangles = v.Length / 3 };
        // the parts: the meshes, and what lies between them (drawn always)
        var s = new List<int>(); var c = new List<int>(); var b = new List<BoundingBox>(); var al = new List<bool>();
        var ms = new List<ObjModel.Mesh>(m.Meshes); ms.Sort((x, y) => x.VertexStart.CompareTo(y.VertexStart));
        int pos = 0;
        foreach (var me in ms)
        {
            if (me.VertexCount <= 0 || me.VertexStart < pos || me.VertexStart + me.VertexCount > n || me.VertexStart % 3 != 0 || me.VertexCount % 3 != 0) { s.Clear(); c.Clear(); b.Clear(); al.Clear(); pos = 0; break; }
            if (me.VertexStart > pos) { s.Add(pos); c.Add(me.VertexStart - pos); b.Add(default(BoundingBox)); al.Add(true); }
            Vector3 lo = v[me.VertexStart].Position, hi = lo;
            for (int i = me.VertexStart; i < me.VertexStart + me.VertexCount; i++) { lo = Vector3.Min(lo, v[i].Position); hi = Vector3.Max(hi, v[i].Position); }
            s.Add(me.VertexStart); c.Add(me.VertexCount); b.Add(new BoundingBox(lo, hi)); al.Add(false); pos = me.VertexStart + me.VertexCount;
        }
        if (pos < n) { s.Add(pos); c.Add(n - pos); b.Add(default(BoundingBox)); al.Add(true); }
        d.start = s.ToArray(); d.count = c.ToArray(); d.box = b.ToArray(); d.always = al.ToArray();
        var g = Engine.Graphics.GraphicsDevice;
        d.vb = new VertexBuffer(g, typeof(VertexPositionTexture), list.Count, BufferUsage.WriteOnly); d.vb.SetData(list.ToArray());
        d.ib = new IndexBuffer(g, IndexElementSize.SixteenBits, n, BufferUsage.WriteOnly); d.ib.SetData(idx);
        Console.WriteLine("Fast: model of " + n / 3 + " triangles, " + list.Count + " distinct vertices of " + n + ", " + ms.Count + " meshes");
        if (mtnLod > 0 && n / 3 >= 20000) ObjLod(d, list, idx, mtnLod);
        return d;
    }

    // The coarse copy of a big model (the buildings), drawn in its place: each vertex moved to the first vertex of its
    // grid cell (0.03 model units; the buildings are 14.4 x 12.5 x 11.4 across), triangles that collapse left out.
    // Vertices merge only within a part and only when their texture coordinates agree to 1/32: without that the
    // textures turn to noise. On .62 at 320x240 (chapter select): full detail 69 ms a frame, cell 0.03 46 ms, 0.05
    // 40 ms; 0.03 (20,307 triangles) is near the full picture, 0.05 thins the smallest spikes and loses a few specks. CEL_MTNLOD=CELL sets the
    // cell, 0 draws the full model.
    static float mtnLod = float.Parse(Environment.GetEnvironmentVariable("CEL_MTNLOD") ?? "0.03", System.Globalization.CultureInfo.InvariantCulture);
    static void ObjLod(ObjDraw d, List<VertexPositionTexture> list, ushort[] idx, float cell)
    {
        const float uq = 32;
        var cells = new Dictionary<long, int>();
        Vector3 lo = list[0].Position, hi = lo; foreach (var q in list) { lo = Vector3.Min(lo, q.Position); hi = Vector3.Max(hi, q.Position); }
        Func<int, int, int> rep = (k, i) => {
            var p = (list[i].Position - lo) / cell; long key = ((long)(int)p.X * 73856093L) ^ ((long)(int)p.Y * 19349663L) ^ ((long)(int)p.Z * 83492791L) ^ ((long)k << 50);
            key ^= ((long)(int)Math.Floor(list[i].TextureCoordinate.X * uq) * 2654435761L) ^ ((long)(int)Math.Floor(list[i].TextureCoordinate.Y * uq) * 40503L << 20);
            int r; if (!cells.TryGetValue(key, out r)) { r = i; cells.Add(key, i); } return r; };
        // the vertices again, numbered part by part in the order of their first use, so a part's draw shades a
        // short range of them (the driver shades lo..hi of a draw's indices)
        var lv = new List<VertexPositionTexture>(); var num = new Dictionary<long, int>();
        Func<int, int, int> Num = (k, i) => { long key = ((long)k << 32) | (uint)i; int r; if (!num.TryGetValue(key, out r)) { r = lv.Count; num.Add(key, r); lv.Add(list[i]); } return r; };
        var o = new List<ushort>(idx.Length); var st = new int[d.start.Length]; var ct = new int[d.start.Length];
        for (int k = 0; k < d.start.Length; k++)
        {
            st[k] = o.Count;
            for (int i = d.start[k]; i < d.start[k] + d.count[k]; i += 3)
            {
                int a = rep(k, idx[i]), b = rep(k, idx[i + 1]), c = rep(k, idx[i + 2]);
                if (a == b || b == c || a == c) continue;
                o.Add((ushort)Num(k, a)); o.Add((ushort)Num(k, b)); o.Add((ushort)Num(k, c));
            }
            ct[k] = o.Count - st[k];
        }
        d.lodVb = new VertexBuffer(Engine.Graphics.GraphicsDevice, typeof(VertexPositionTexture), Math.Max(lv.Count, 1), BufferUsage.WriteOnly); d.lodVb.SetData(lv.ToArray()); d.lodDistinct = lv.Count;
        d.lodStart = st; d.lodCount = ct;
        d.lodIb = new IndexBuffer(Engine.Graphics.GraphicsDevice, IndexElementSize.SixteenBits, Math.Max(o.Count, 3), BufferUsage.WriteOnly); d.lodIb.SetData(o.ToArray());
        Console.WriteLine("Fast: coarse copy, cell " + cell + " of a model " + (hi - lo) + " across: " + o.Count / 3 + " triangles of " + idx.Length / 3 + ", " + cells.Count + " vertices of " + list.Count + " (" + lv.Count + " as drawn), uv 1/" + uq);
    }

    static void Obj_Draw(ObjModel m, Effect effect)
    {
        m.ResetVertexBuffer();
        var d = ObjOf(m);
        if (d == null) { Obj_Plain(m, effect); return; }
        Obj_Indexed(d, effect);
    }

    static void Obj_Plain(ObjModel m, Effect effect)
    {
        var g = Engine.Graphics.GraphicsDevice; g.SetVertexBuffer(m.Vertices);
        foreach (EffectPass pass in effect.CurrentTechnique.Passes) { pass.Apply(); g.DrawPrimitives(PrimitiveType.TriangleList, 0, m.Vertices.VertexCount / 3); }
    }

    static void Obj_Indexed(ObjDraw d, Effect effect)
    {
        var g = Engine.Graphics.GraphicsDevice;
        // the view: the effect's WorldViewProj (the mountain's effect; without one, everything is drawn)
        var p = effect.Parameters["WorldViewProj"]; BoundingFrustum f = p != null ? new BoundingFrustum(p.GetValueMatrix()) : null;
        bool lod = d.lodIb != null; int[] dstart = lod ? d.lodStart : d.start, dcount = lod ? d.lodCount : d.count;
        g.SetVertexBuffer(lod ? d.lodVb : d.vb); g.Indices = lod ? d.lodIb : d.ib; int nv = lod ? d.lodDistinct : d.distinct;
        foreach (EffectPass pass in effect.CurrentTechnique.Passes)
        {
            pass.Apply();
            // the parts in view, neighbours drawn together
            int from = -1, to = 0;
            for (int i = 0; i < dstart.Length; i++)
            {
                bool seen = (d.always[i] || f == null || f.Intersects(d.box[i])) && dcount[i] > 0;
                if (seen && from >= 0 && dstart[i] == to) { to += dcount[i]; continue; }
                if (from >= 0) g.DrawIndexedPrimitives(PrimitiveType.TriangleList, 0, 0, nv, from, (to - from) / 3);
                from = -1;
                if (seen) { from = dstart[i]; to = from + dcount[i]; }
            }
            if (from >= 0) g.DrawIndexedPrimitives(PrimitiveType.TriangleList, 0, 0, nv, from, (to - from) / 3);
        }
    }
}
