using System;
using System.Collections.Generic;
using System.Runtime.CompilerServices;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Reflection.Emit;
using System.Runtime.InteropServices;
using HarmonyLib;
using Microsoft.Xna.Framework;
using Microsoft.Xna.Framework.Graphics;
using FMOD.Studio;
using Celeste;
using Monocle;

[assembly: IgnoresAccessChecksTo("Celeste")]
[assembly: IgnoresAccessChecksTo("Microsoft.Xna.Framework")]
public static class CelestePatches
{
    public static bool distortEnabled = false;
    public static bool bloomEnabled = false;
    public static byte lightingPreset = 0;
    public static bool particlesEnabled = false;
    public static bool dustEdgesEnabled = true;
    public static byte gaussianBlurPreset = 0;

    public static int gfxPreset = 1;
    public static bool pinedra = Environment.GetEnvironmentVariable("CEL_PLAIN") != "1";     // CEL_PLAIN=1: as the game draws it
    public static void Main()
    {
        Console.Out.WriteLine("Found CelestePatches, running...");
        try
        {
            FixHarmonyFlush();
            new Harmony("com.github.johnnyonflame.CelestePatches").PatchAll(Assembly.GetExecutingAssembly());
        }
        catch (Exception e) 
        {
            Console.Out.WriteLine($"Failed: {e.ToString()}");
            throw e;
        }

        if (pinedra) { Fast.Install(); if (Cost.on) Cost.Install(); Irq.Install(); Pace.Install(new Harmony("pinedra.pace")); Gc.Install(new Harmony("pinedra.gc")); }
        loadPreferences();
        Console.Out.WriteLine("Done.");
    }

    [DllImport("libc.so.6", EntryPoint = "syscall")]
    static extern int CacheFlush(int nr, IntPtr start, IntPtr end, int flags);

    // Harmony 2.x on 32-bit ARM never flushes the instruction cache: its code takes the size from r1, but the
    // delegate passes it as a ulong, in r2 and r3, so the kernel refuses the range and a patched method may go on
    // running its old code (or "the MonoMod.RuntimeDetour selftest failed"). Here is the same code with r2.
    // The array is large so that it lies in the large object heap, where it doesn't move after its own flush.
    static unsafe void FixHarmonyFlush()
    {
        const BindingFlags any = BindingFlags.Static | BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic;
        if (IntPtr.Size != 4) return;
        object n = typeof(Harmony).Assembly.GetType("MonoMod.RuntimeDetour.DetourHelper").GetProperty("Native", any).GetValue(null, null);
        while (n != null && n.GetType().Name != "DetourNativeARMPlatform")
            n = n.GetType().GetField("Inner", any)?.GetValue(n);
        if (n == null) return;
        uint[] code = { 0xe92d4080, 0xe1a03000, 0xe080c002, 0xe59fe014, 0xe1a00003, 0xe1a0100c, 0xe1a0700e, 0xe3a02000, 0xef000000, 0xe8bd8080, 0x000f0002 };
        byte[] b = new byte[16384];
        Buffer.BlockCopy(code, 0, b, 0, code.Length * 4);
        fixed (byte* p = b)
            if (CacheFlush(0xf0002, (IntPtr)p, (IntPtr)(p + code.Length * 4), 0) != 0) { Console.Out.WriteLine("Harmony's cache flush stays as it is"); return; }
        n.GetType().GetField("_FlushCache32", any).SetValue(n, b);
    }

    public static string GetCfgFilename()
    {
        return Path.Combine(UserIO.SavePath, "CelestePatches.dat");
    }

    public static void savePreferences()
    {
        using (FileStream fs = File.OpenWrite(GetCfgFilename()))
        {
            BinaryWriter wr = new BinaryWriter(fs);
            wr.Write(distortEnabled);
            wr.Write(bloomEnabled);
            wr.Write(lightingPreset);
            wr.Write(particlesEnabled);
            wr.Write(dustEdgesEnabled);
            wr.Write(gaussianBlurPreset);
            wr.Write(gfxPreset);
        }
    }

    public static void loadPreferences()
    {
        try
        {
            using (FileStream fs = File.OpenRead(GetCfgFilename()))
            {
                BinaryReader rd = new BinaryReader(fs);
                distortEnabled = rd.ReadBoolean();
                bloomEnabled = rd.ReadBoolean();
                lightingPreset = rd.ReadByte();
                particlesEnabled = rd.ReadBoolean();
                dustEdgesEnabled = rd.ReadBoolean();
                gaussianBlurPreset = rd.ReadByte();
                gfxPreset = rd.ReadInt32();
            }
        }
        catch (Exception e)
        {
            System.Console.WriteLine($"Unable to load mod config, {e.ToString()}");
        };
    }

    [HarmonyPatch(typeof(MenuOptions), nameof(MenuOptions.Create))]
    static class MenuOptions_Create
    {
        private static TextMenu.Option<int> gfxPresetItem;
        private static TextMenu.Option<bool> distortItem;
        private static TextMenu.Option<bool> bloomItem;
        private static TextMenu.Option<int> lightingItem;
        private static TextMenu.Option<bool> particlesItem;
        private static TextMenu.Option<bool> dustEdgesItem;
        private static TextMenu.Option<int> gaussianBlurItem;

        private static void setGfxPreset(int preset)
        {
            gfxPreset = preset;
            switch (gfxPreset) {
                case 0: //return "Custom";
                    break;
                case 1: //return "Very Low";
                    distortEnabled = false;
                    bloomEnabled = false;
                    lightingPreset = 0;
                    particlesEnabled = false;
                    dustEdgesEnabled = true;
                    gaussianBlurPreset = 0;
                    break;
                case 2: //return "Low";
                    distortEnabled = false;
                    bloomEnabled = false;
                    lightingPreset = 1;
                    particlesEnabled = true;
                    dustEdgesEnabled = true;
                    gaussianBlurPreset = 1;
                    break;
                case 3: //return "Normal";
                    distortEnabled = true;
                    bloomEnabled = true;
                    lightingPreset = 3;
                    particlesEnabled = true;
                    dustEdgesEnabled = true;
                    gaussianBlurPreset = 3;
                    break;
            }

            distortItem.Index = distortEnabled ? 1 : 0;
            bloomItem.Index = bloomEnabled ? 1 : 0;
            lightingItem.Index = lightingPreset;
            particlesItem.Index = particlesEnabled ? 1 : 0;
            dustEdgesItem.Index = dustEdgesEnabled ? 1 : 0;
            gaussianBlurItem.Index = gaussianBlurPreset;
            savePreferences();
        }

        public static void SetAndForceCustom<T>(ref T _out, T value)
        {
            _out = value;

            // Set preset to "Custom"
            gfxPreset = 0;
            gfxPresetItem.Index = 0;
            savePreferences();
        }

        public static void Postfix(bool inGame, EventInstance snapshot, ref TextMenu __result)
        {
            // Create a shallow copy of the original menu, then depopulate it
            List<TextMenu.Item> kept = MenuOptions.menu.items.ToList();
            MenuOptions.menu.Clear();

            // We're ridding ourselves of the header later, so recreate it
            MenuOptions.menu.Add(new TextMenu.Header(Dialog.Clean("options_title", null)));

            // Create our options first
            MenuOptions.menu.Add(new TextMenu.SubHeader("CelestePatches Options", true));
            MenuOptions.menu.Add(gfxPresetItem = new TextMenu.Slider("Graphics Preset", i => {
                switch (i) {
                    case 0: return "Custom";
                    case 1: return "Very Low";
                    case 2: return "Low";
                    case 3: return "Normal";
                    default: return "???";
                }
            }, 0, 3, gfxPreset).Change(i => { setGfxPreset(i); }));

            MenuOptions.menu.Add(distortItem   = new TextMenu.OnOff("Distort", distortEnabled).Change(i => { SetAndForceCustom(ref distortEnabled, i); }));
            MenuOptions.menu.Add(bloomItem     = new TextMenu.OnOff("Bloom", bloomEnabled).Change(i => { SetAndForceCustom(ref bloomEnabled, i); }));
            MenuOptions.menu.Add(lightingItem  = new TextMenu.Slider("Lighting", i => {
                switch (i) {
                    case 0: return "Off";
                    case 1: return "Very Low";
                    case 2: return "Low";
                    case 3: return "Normal";
                    default: return "???";
                };
            }, 0, 3, (int)lightingPreset).Change(i => { SetAndForceCustom(ref lightingPreset, (byte)i); }));
            MenuOptions.menu.Add(particlesItem = new TextMenu.OnOff("Particles", particlesEnabled).Change(i => { SetAndForceCustom(ref particlesEnabled, i); }));
            MenuOptions.menu.Add(dustEdgesItem = new TextMenu.OnOff("Dust Edges", dustEdgesEnabled).Change(i => { SetAndForceCustom(ref dustEdgesEnabled, i); }));
            MenuOptions.menu.Add(gaussianBlurItem = new TextMenu.Slider("Max. Gaussian Blur", i => {
                switch (i) {
                    case 0: return "Off";
                    case 1: return "3 Samples";
                    case 2: return "5 Samples";
                    case 3: return "9 Samples";
                    default: return "???";
                };
            }, 0, 3, (int)gaussianBlurPreset).Change(i => { SetAndForceCustom(ref gaussianBlurPreset, (byte)i); }));

            // Now copy the previous items back
            foreach (var item in kept.Skip(1))
            {
                MenuOptions.menu.Add(item);
            }
        }
    }

    // ----------------
    // Particle systems
    // ----------------
    [HarmonyPatch(typeof(ParticleSystem), nameof(ParticleSystem.Simulate))]
    static class ParticleSystem_Simulate
    {
        public static bool Prefix(ref ParticleSystem __instance, float duration, float interval, Action<ParticleSystem> emitter)
        {
            return particlesEnabled;
        }
    }

    [HarmonyPatch(typeof(ParticleSystem), nameof(ParticleSystem.Render))]
    [HarmonyPatch(new Type[] { })]
    static class ParticleSystem_Render1
    {
        public static bool Prefix(ref ParticleSystem __instance)
        {
            return particlesEnabled;
        }
    }

    [HarmonyPatch(typeof(ParticleSystem), nameof(ParticleSystem.Render))]
    [HarmonyPatch(new Type[] { typeof(float) })]
    static class ParticleSystem_Render2
    {
        public static bool Prefix(ref ParticleSystem __instance, float alpha)
        {
            return particlesEnabled;
        }
    }

    [HarmonyPatch(typeof(ParticleSystem), nameof(ParticleSystem.Update))]
    static class ParticleSystem_Update
    {
        public static bool Prefix(ref ParticleSystem __instance)
        {
            return particlesEnabled;
        }
    }

    [HarmonyPatch(typeof(LightingRenderer), nameof(LightingRenderer.BeforeRender))]
    static class LightingRenderer_BeforeRender
    {
        public static bool Prefix(ref LightingRenderer __instance, Scene scene)
        {
            return lightingPreset > 0;
        }

        public static void ApplyBlurPreset()
        {
            // Off: This isn't called
            // Very Low Preset: No blur
            // Low Preset: 3 samples
            // Normal Preset: 9 samples

            switch (lightingPreset)
            {
            case 3:
                GaussianBlur.Blur(GameplayBuffers.Light, GameplayBuffers.TempA, GameplayBuffers.Light, 0f, true, GaussianBlur.Samples.Nine, 1f, GaussianBlur.Direction.Both, 1f);
                break;
            case 2:
                GaussianBlur.Blur(GameplayBuffers.Light, GameplayBuffers.TempA, GameplayBuffers.Light, 0f, true, GaussianBlur.Samples.Three, 1f, GaussianBlur.Direction.Both, 1f);
                break;
            }
        }

        static IEnumerable<CodeInstruction> Transpiler(IEnumerable<CodeInstruction> instructions)
        {
            var codes = new List<CodeInstruction>(instructions);
            for (int i = 0; i < codes.Count; i++)
            {
                if (codes[i].opcode == OpCodes.Call && codes[i].operand.ToString().Contains("Texture2D Blur"))
                {
                    for (int j = 0; j < 11; j++)
                        codes[i-j].opcode = OpCodes.Nop;

                    codes[i+1].opcode = OpCodes.Nop;
                    codes[i-10].opcode = OpCodes.Call;
                    codes[i-10].operand = AccessTools.Method(typeof(LightingRenderer_BeforeRender), "ApplyBlurPreset", new Type[] {  });
                    break;
                }
            }

            return codes.AsEnumerable();
        }
    }

    [HarmonyPatch(typeof(LightingRenderer), nameof(LightingRenderer.Render))]
    static class LightingRenderer_Render
    {
        static Texture2D table;
        public static bool Prefix(ref LightingRenderer __instance, Scene scene, ref SamplerState __state)
        {
            if (lightingPreset > 0 && pinedra)
            {
                // the dither table of Dither.fx, for the shader that replaces it (shaders/aee0cc2c.glsl)
                GraphicsDevice g = Engine.Instance.GraphicsDevice; __state = g.SamplerStates[1];
                if (table == null || table.IsDisposed)
                {
                    int[] m = { 1, 13, 4, 16, 9, 5, 12, 8, 3, 15, 2, 14, 11, 7, 10, 6 };      // row y, column x
                    table = new Texture2D(g, 4, 4); table.SetData(m.Select(v => new Color(v * 15, v * 15, v * 15, 255)).ToArray());
                }
                g.Textures[1] = table; g.SamplerStates[1] = SamplerState.PointWrap;
                // as the original, but the shader gets the alpha in "size", as bright as a vertex colour would have it
                float alpha = (Color.White * MathHelper.Clamp(__instance.Alpha, 0f, 1f)).A / 255f;
                GFX.FxDither.CurrentTechnique = GFX.FxDither.Techniques["InvertDither"]; GFX.FxDither.Parameters["size"].SetValue(new Vector2(-alpha, alpha - 0.5f / 256f));
                Draw.SpriteBatch.Begin(SpriteSortMode.Deferred, GFX.DestinationTransparencySubtract, SamplerState.PointClamp, DepthStencilState.None, RasterizerState.CullNone, GFX.FxDither, Matrix.Identity);
                Draw.SpriteBatch.Draw((RenderTarget2D)GameplayBuffers.Light, Vector2.Zero, Color.White); Draw.SpriteBatch.End();
                return false;
            }
            return lightingPreset > 0;
        }
        public static void Postfix(SamplerState __state) { if (__state != null) Engine.Instance.GraphicsDevice.SamplerStates[1] = __state; }
    }

    [HarmonyPatch(typeof(LightingRenderer), nameof(LightingRenderer.Update))]
    static class LightingRenderer_Update
    {
        public static bool Prefix(ref LightingRenderer __instance, Scene scene)
        {
            __instance.Visible = lightingPreset > 0;
            return lightingPreset > 0;
        }
    }

    // --------------
    // Bloom Renderer
    // --------------
    [HarmonyPatch(typeof(BloomRenderer), nameof(BloomRenderer.Apply))]
    static class BloomRenderer_Apply
    {
        public static bool Prefix(ref BloomRenderer __instance, VirtualRenderTarget target, Scene scene)
        {
            return bloomEnabled;
        }
    }

    // ------------------
    // Distortion Effects
    // ------------------
    [HarmonyPatch(typeof(Distort), nameof(Distort.Render))]
    static class Distort_Render
    {
        public static bool Prefix(Texture2D source, Texture2D map, bool hasDistortion)
        {
            if (!distortEnabled) {
                Draw.SpriteBatch.Begin(SpriteSortMode.Deferred, BlendState.AlphaBlend, SamplerState.PointClamp, DepthStencilState.Default, RasterizerState.CullNone, null);
                Draw.SpriteBatch.Draw(source, Vector2.Zero, Color.White);
                Draw.SpriteBatch.End();
            }

            return distortEnabled;
        }
    }

    // -------------------
    // DustEdge Processing
    // -------------------
    [HarmonyPatch(typeof(DustEdges), nameof(DustEdges.BeforeRender))]
    static class DustEdges_BeforeRender
    {
        public static bool Prefix(ref DustEdges __instance)
        {
            if (!dustEdgesEnabled || !pinedra) return dustEdgesEnabled;
            // as the game does it, but for the parts; where all the dust is out of sight nothing is drawn at all
            DustEdges d = __instance; List<Component> edges = d.Scene.Tracker.GetComponents<DustEdge>(); Vector2 camera = d.FlooredCamera(); d.hasDust = edges.Count > 0; if (!d.hasDust) return false;
            Dust.Find(edges, camera); if (Dust.parts.Count == 0) { d.hasDust = false; return false; }
            GraphicsDevice g = Engine.Instance.GraphicsDevice; g.SetRenderTarget(GameplayBuffers.TempA); g.Clear(Color.Transparent);
            Draw.SpriteBatch.Begin(SpriteSortMode.Deferred, BlendState.AlphaBlend, SamplerState.PointClamp, DepthStencilState.None, RasterizerState.CullNone, null, (d.Scene as Level).Camera.Matrix);
            foreach (Component e in edges) { var edge = (DustEdge)e; if (edge.Visible && edge.Entity.Visible) edge.RenderDust(); }
            Draw.SpriteBatch.End();
            if (d.DustNoiseFrom == null || d.DustNoiseFrom.IsDisposed) d.CreateTextures();
            g.SetRenderTarget(GameplayBuffers.ResortDust); g.Clear(Color.Transparent); g.Textures[1] = d.DustNoiseFrom.Texture; g.Textures[2] = d.DustNoiseTo.Texture;
            Effect fx = GFX.FxDust; Vector2 from = d.noiseFromPos + new Vector2(camera.X / 320f, camera.Y / 180f), to = d.noiseToPos + new Vector2(camera.X / 320f, camera.Y / 180f);
            fx.Parameters["colors"].SetValue(DustStyles.Get(d.Scene).EdgeColors); fx.Parameters["noiseEase"].SetValue(d.noiseEase); fx.Parameters["pixel"].SetValue(new Vector2(1f / 320f, 1f / 180f));
            fx.Parameters["noiseFromPos"].SetValue(from - from.Floor()); fx.Parameters["noiseToPos"].SetValue(to - to.Floor());
            Draw.SpriteBatch.Begin(SpriteSortMode.Deferred, BlendState.AlphaBlend, SamplerState.PointClamp, DepthStencilState.None, RasterizerState.CullNone, fx, Matrix.Identity);
            foreach (Rectangle r in Dust.parts) Draw.SpriteBatch.Draw((RenderTarget2D)GameplayBuffers.TempA, new Vector2(r.X, r.Y), r, Color.White);
            Draw.SpriteBatch.End(); return false;
        }
    }

    [HarmonyPatch(typeof(DustEdges), nameof(DustEdges.Render))]
    static class DustEdges_Render
    {
        public static bool Prefix(ref DustEdges __instance)
        {
            if (!dustEdgesEnabled || !pinedra) return dustEdgesEnabled;
            if (__instance.hasDust) { Vector2 camera = __instance.FlooredCamera(); foreach (Rectangle r in Dust.parts) Draw.SpriteBatch.Draw((RenderTarget2D)GameplayBuffers.ResortDust, camera + new Vector2(r.X, r.Y), r, Color.White); }
            return false;
        }
    }

    [HarmonyPatch(typeof(DustEdges), nameof(DustEdges.Update))]
    static class DustEdges_Update
    {
        public static bool Prefix(ref DustEdges __instance)
        {
            __instance.Visible = dustEdgesEnabled;
            return dustEdgesEnabled;
        }
    }

    // ------------------
    // Gaussian Blur Pass
    // ------------------
    [HarmonyPatch(typeof(GaussianBlur), nameof(GaussianBlur.Blur))]
    static class GaussianBlur_Blur
    {
        public static bool Prefix(Texture2D texture, VirtualRenderTarget temp, VirtualRenderTarget output, float fade, bool clear,
            ref GaussianBlur.Samples samples, float sampleScale, GaussianBlur.Direction direction, float alpha, ref Texture2D __result)
        {
            samples = (GaussianBlur.Samples)Math.Min((int)gaussianBlurPreset - 1, (int)samples);
            if (samples < 0)
            {
                Engine.Instance.GraphicsDevice.SetRenderTarget(output);
                if (clear)
                    Engine.Instance.GraphicsDevice.Clear(Color.Transparent);

                __result = (Texture2D)output;
                return false;
            }
            if (!pinedra || samples != GaussianBlur.Samples.Nine) return true;

            // as the game does it, with a linear filter: the shader that replaces the blur reads two pixels at a time (shaders/4ab5daef.glsl)
            Effect fx = GFX.FxGaussianBlur; GraphicsDevice g = Engine.Instance.GraphicsDevice; if (fx == null) return true;
            fx.CurrentTechnique = fx.Techniques["GaussianBlur9"];
            fx.Parameters["fade"].SetValue(fade);
            for (int k = 0; k < 2; k++)
            {
                VirtualRenderTarget to = k == 0 ? temp : output;
                fx.Parameters["pixel"].SetValue((k == 0 ? new Vector2(1f / temp.Width, 0f) : new Vector2(0f, 1f / output.Height)) * sampleScale);
                g.SetRenderTarget(to);
                if (clear) g.Clear(Color.Transparent);
                Draw.SpriteBatch.Begin(SpriteSortMode.Deferred, BlendState.AlphaBlend, SamplerState.LinearClamp, DepthStencilState.Default, RasterizerState.CullNone, direction != (k == 0 ? GaussianBlur.Direction.Vertical : GaussianBlur.Direction.Horizontal) ? fx : null);
                Draw.SpriteBatch.Draw(k == 0 ? texture : (RenderTarget2D)temp, new Rectangle(0, 0, to.Width, to.Height), Color.White);
                Draw.SpriteBatch.End();
            }
            __result = (RenderTarget2D)output;
            return false;
        }
    }

    // ---------------------------------------------------------------------------------------------
    // Pinedra: the same picture with less work for the GPU (added to PortMaster's patches)
    // ---------------------------------------------------------------------------------------------

    // The engine clears the screen and then draws the level to other targets first; the level clears the screen again before it draws to it
    [HarmonyPatch(typeof(Engine), "RenderCore")]
    static class Engine_RenderCore
    {
        public static bool Prefix(Engine __instance)
        {
            Scene scene = __instance.scene;
            if (!pinedra || !(scene is Level)) return true;
            scene.BeforeRender();
            scene.Render();
            scene.AfterRender();
            return false;
        }
    }

    // Rectangles that cover the marked squares of a grid. Transparent pixels cost the GPU as much as others, about 2 clocks with the simplest shader, and a rectangle about 400
    public static class Cover
    {
        public const int Cell = 16;
        public static void Find(bool[] mark, int nx, int ny, int w, int h, int perPixel, List<Rectangle> to)
        {
            to.Clear(); int cost = 0, x0 = nx, x1 = 0, y0 = ny, y1 = 0;
            for (int y = 0; y < ny; y++) for (int x = 0; x < nx; x++) if (mark[y * nx + x])
            {
                int ex = x + 1, ey = y + 1; while (ex < nx && mark[y * nx + ex]) ex++;
                for (bool full = true; ey < ny; ey++) { for (int k = x; k < ex && full; k++) full = mark[ey * nx + k]; if (!full) break; }
                for (int j = y; j < ey; j++) for (int k = x; k < ex; k++) mark[j * nx + k] = false;
                var r = new Rectangle(x * Cell, y * Cell, Math.Min(ex * Cell, w) - x * Cell, Math.Min(ey * Cell, h) - y * Cell); to.Add(r); cost += 400 + r.Width * r.Height * perPixel;
                x0 = Math.Min(x0, x); x1 = Math.Max(x1, ex); y0 = Math.Min(y0, y); y1 = Math.Max(y1, ey);
            }
            if (to.Count < 2) return;
            var all = new Rectangle(x0 * Cell, y0 * Cell, Math.Min(x1 * Cell, w) - x0 * Cell, Math.Min(y1 * Cell, h) - y0 * Cell); if (all.Width * all.Height * perPixel + 400 <= cost) { to.Clear(); to.Add(all); }
        }
    }

    // The two large tile layers of a level, about 1,000 sprites a frame, are kept as pictures. A picture is a ring in both directions: when the camera reaches new tiles, only those are drawn, over the ones that have left
    public class TileLayer
    {
        const int W = 64, H = 32, NX = 41, NY = 24;         // tiles: the picture, the most that the 320x180 pixels show
        RenderTarget2D picture; TileGrid grid; int x, y; bool good; readonly bool[] mark = new bool[21 * 12]; readonly List<Rectangle> parts = new List<Rectangle>();
        public static readonly TileLayer Back = new TileLayer(), Front = new TileLayer();
        static int Mod(int a, int n) { a %= n; return a < 0 ? a + n : a; }

        public void Prepare(TileGrid tiles, Camera camera)
        {
            good = false; if (tiles == null || tiles.Entity == null || !tiles.Visible || !tiles.Entity.Visible || tiles.ClipCamera != camera || tiles.TileWidth != 8 || tiles.TileHeight != 8 || camera.Zoom != 1f || camera.Angle != 0f || camera.Origin != Vector2.Zero) return;
            Vector2 at = camera.Position - tiles.Entity.Position - tiles.Position; int px = (int)at.X, py = (int)at.Y; if (px != at.X || py != at.Y) return;
            int nx = (px - Mod(px, 8)) / 8, ny = (py - Mod(py, 8)) / 8; bool all = grid != tiles || picture == null || picture.IsDisposed || picture.IsContentLost || Math.Abs(nx - x) >= NX || Math.Abs(ny - y) >= NY;
            if (picture == null || picture.IsDisposed) picture = new RenderTarget2D(Engine.Instance.GraphicsDevice, W * 8, H * 8, false, SurfaceFormat.Color, DepthFormat.None, 0, RenderTargetUsage.PreserveContents);
            if (all || nx != x || ny != y)
            {
                Engine.Instance.GraphicsDevice.SetRenderTarget(picture);
                Draw.SpriteBatch.Begin(SpriteSortMode.Deferred, BlendState.Opaque, SamplerState.PointClamp, DepthStencilState.None, RasterizerState.CullNone, null);
                if (all) Fill(tiles, nx, ny, NX, NY);
                else
                {
                    int dx = nx - x, dy = ny - y;
                    if (dx != 0) Fill(tiles, dx > 0 ? x + NX : nx, ny, Math.Abs(dx), NY);
                    if (dy != 0) Fill(tiles, nx, dy > 0 ? y + NY : ny, NX, Math.Abs(dy));
                }
                Draw.SpriteBatch.End(); grid = tiles; x = nx; y = ny;
                Array.Clear(mark, 0, mark.Length); for (int i = Math.Max(0, -nx); i < NX && nx + i < tiles.TilesX; i++) for (int j = Math.Max(0, -ny); j < NY && ny + j < tiles.TilesY; j++) if (tiles.Tiles[nx + i, ny + j] != null) mark[j / 2 * 21 + i / 2] = true;
                Cover.Find(mark, 21, 12, NX * 8, NY * 8, 2, parts);
            }
            good = true;
        }

        static void Fill(TileGrid tiles, int x0, int y0, int nx, int ny)
        {
            int ax = Mod(x0, W), ay = Mod(y0, H), bx = Math.Min(nx, W - ax), by = Math.Min(ny, H - ay);
            Clear(ax, ay, bx, by); Clear(0, ay, nx - bx, by); Clear(ax, 0, bx, ny - by); Clear(0, 0, nx - bx, ny - by);
            for (int i = Math.Max(x0, 0); i < Math.Min(x0 + nx, tiles.TilesX); i++) for (int j = Math.Max(y0, 0); j < Math.Min(y0 + ny, tiles.TilesY); j++)
                tiles.Tiles[i, j]?.Draw(new Vector2(Mod(i, W) * 8, Mod(j, H) * 8), Vector2.Zero, Color.White);
        }
        static void Clear(int x, int y, int nx, int ny) { if (nx > 0 && ny > 0) Draw.SpriteBatch.Draw(Draw.Pixel.Texture.Texture, new Rectangle(x * 8, y * 8, nx * 8, ny * 8), Draw.Pixel.ClipRect, Color.Transparent); }

        // in the gameplay pass, whose sampler repeats the texture
        public bool Show(TileGrid tiles, Vector2 position)
        {
            if (!good || tiles != grid || position != tiles.Entity.Position + tiles.Position) return false;
            Color color = tiles.Color * tiles.Alpha; int ax = Mod(x, W) * 8, ay = Mod(y, H) * 8;
            foreach (Rectangle r in parts) Draw.SpriteBatch.Draw(picture, position + new Vector2(x * 8 + r.X, y * 8 + r.Y), new Rectangle(ax + r.X, ay + r.Y, r.Width, r.Height), color);
            return true;
        }
        public void Done() { good = false; }
    }

    [HarmonyPatch(typeof(Level), nameof(Level.BeforeRender))]
    static class Level_BeforeRender
    {
        public static void Postfix(Level __instance)
        {
            if (!pinedra || Environment.GetEnvironmentVariable("CEL_TILES") == "0") return;
            TileLayer.Back.Prepare(__instance.BgTiles?.Tiles, __instance.Camera); TileLayer.Front.Prepare(__instance.SolidTiles?.Tiles, __instance.Camera);
            Layers.Prepare(__instance.Background); Layers.Prepare(__instance.Foreground);
        }
    }

    // The pictures of the background and the foreground, as large as the screen and mostly transparent: only the parts with something in them
    public static class Layers
    {
        static readonly Dictionary<MTexture, Rectangle[]> known = new Dictionary<MTexture, Rectangle[]>();      // within ClipRect
        public static void Prepare(BackdropRenderer r)
        {
            if (r == null) return;
            for (int i = 0; i < r.Backdrops.Count; i++)
            {
                Parallax p = r.Backdrops[i] as Parallax; if (p == null || !p.Visible || p.Texture == null) continue;
                if (!known.ContainsKey(p.Texture)) known[p.Texture] = Look(p.Texture);
                int n = 1; while (Same(p, r.Backdrops, i + n)) n++;
                if (n > 1) { if (!stacks.ContainsKey(Tuple.Create(p.Texture, n))) stacks[Tuple.Create(p.Texture, n)] = Pile(p.Texture, n); i += n - 1; }
            }
        }
        // The same picture several times at the same place (the mist in front of Farewell's black hole, three times): one picture that does the same to what is behind it
        static readonly Dictionary<Tuple<MTexture, int>, RenderTarget2D> stacks = new Dictionary<Tuple<MTexture, int>, RenderTarget2D>();
        static bool Plain(Parallax p) { return p.BlendState == BlendState.AlphaBlend && p.Color.A == 255 && p.Alpha >= 1f && p.fadeIn >= 1f && p.FadeAlphaMultiplier >= 1f && p.FadeX == null && p.FadeY == null; }
        static bool Same(Parallax p, List<Backdrop> l, int i)
        {
            Parallax q = i >= 0 && i < l.Count ? l[i] as Parallax : null;
            return q != null && q.Visible && q.Texture == p.Texture && q.Color == p.Color && q.Position == p.Position && q.Scroll == p.Scroll && q.CameraOffset == p.CameraOffset && q.LoopX == p.LoopX && q.LoopY == p.LoopY && q.FlipX == p.FlipX && q.FlipY == p.FlipY && Plain(p) && Plain(q);
        }
        // 0: another one draws this layer too; 1: by itself; more: so many at once, with the picture
        public static int Count(Parallax p, out RenderTarget2D pile)
        {
            pile = null; List<Backdrop> l = p.Renderer?.Backdrops; int i = l == null ? -1 : l.IndexOf(p), n = 1; if (i < 0) return 1;
            int first = i; while (Same(p, l, first - 1)) first--;
            while (Same(p, l, first + n)) n++;
            if (n == 1 || !stacks.TryGetValue(Tuple.Create(p.Texture, n), out pile) || pile.IsDisposed || pile.IsContentLost) { pile = null; return 1; }
            return i == first ? n : 0;
        }
        static RenderTarget2D Pile(MTexture t, int n)
        {
            GraphicsDevice g = Engine.Instance.GraphicsDevice; var to = new RenderTarget2D(g, t.ClipRect.Width, t.ClipRect.Height, false, SurfaceFormat.Color, DepthFormat.None, 0, RenderTargetUsage.PreserveContents);
            g.SetRenderTarget(to); g.Clear(Color.Transparent);
            Draw.SpriteBatch.Begin(SpriteSortMode.Deferred, BlendState.AlphaBlend, SamplerState.PointClamp, DepthStencilState.None, RasterizerState.CullNone, null); for (int k = 0; k < n; k++) Draw.SpriteBatch.Draw(t.Texture.Texture, Vector2.Zero, t.ClipRect, Color.White); Draw.SpriteBatch.End();
            g.SetRenderTarget(null); return to;
        }
        public static Rectangle[] Parts(MTexture t) { Rectangle[] r; return known.TryGetValue(t, out r) ? r : null; }
        static Rectangle[] Look(MTexture t)
        {
            int w = t.ClipRect.Width, h = t.ClipRect.Height, nx = (w + Cover.Cell - 1) / Cover.Cell, ny = (h + Cover.Cell - 1) / Cover.Cell; if (w * h < 2048 || w > 2048 || h > 2048) return new[] { new Rectangle(0, 0, w, h) };
            GraphicsDevice g = Engine.Instance.GraphicsDevice; var pixels = new Color[w * h]; var mark = new bool[nx * ny]; var to = new List<Rectangle>();
            using (var copy = new RenderTarget2D(g, w, h, false, SurfaceFormat.Color, DepthFormat.None, 0, RenderTargetUsage.PreserveContents))
            {
                g.SetRenderTarget(copy); g.Clear(Color.Transparent);
                Draw.SpriteBatch.Begin(SpriteSortMode.Deferred, BlendState.Opaque, SamplerState.PointClamp, DepthStencilState.None, RasterizerState.CullNone, null); Draw.SpriteBatch.Draw(t.Texture.Texture, Vector2.Zero, t.ClipRect, Color.White); Draw.SpriteBatch.End();
                g.SetRenderTarget(null); copy.GetData(pixels);
            }
            for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) if (pixels[y * w + x].PackedValue != 0) mark[y / Cover.Cell * nx + x / Cover.Cell] = true;
            Cover.Find(mark, nx, ny, w, h, 2, to); return to.ToArray();
        }
    }

    [HarmonyPatch(typeof(Parallax), nameof(Parallax.Render))]
    static class Parallax_Render
    {
        // as the game's, but for the last loop
        public static bool Prefix(Parallax __instance, Scene scene)
        {
            Parallax p = __instance; MTexture t = p.Texture; Rectangle[] parts = pinedra && t != null ? Layers.Parts(t) : null; if (parts == null) return true;
            Vector2 camera = ((scene as Level).Camera.Position + p.CameraOffset).Floor(), at = (p.Position - camera * p.Scroll).Floor(); float alpha = p.fadeIn * p.Alpha * p.FadeAlphaMultiplier;
            if (p.FadeX != null) alpha *= p.FadeX.Value(camera.X + 160f);
            if (p.FadeY != null) alpha *= p.FadeY.Value(camera.Y + 90f);
            Color color = p.Color; if (alpha < 1f) color *= alpha;
            if (color.A <= 1) return false;
            RenderTarget2D pile; if (Layers.Count(p, out pile) == 0) return false;
            Texture2D from = pile ?? t.Texture.Texture; int cx = pile == null ? t.ClipRect.X : 0, cy = pile == null ? t.ClipRect.Y : 0;
            if (p.LoopX) { while (at.X < 0f) at.X += t.Width; while (at.X > 0f) at.X -= t.Width; }
            if (p.LoopY) { while (at.Y < 0f) at.Y += t.Height; while (at.Y > 0f) at.Y -= t.Height; }
            SpriteEffects flip = (p.FlipX ? SpriteEffects.FlipHorizontally : SpriteEffects.None) | (p.FlipY ? SpriteEffects.FlipVertically : SpriteEffects.None); Rectangle c = t.ClipRect;
            for (float x = at.X; x < 320f; x += t.Width)
            {
                for (float y = at.Y; y < 180f; y += t.Height)
                {
                    foreach (Rectangle r in parts) Draw.SpriteBatch.Draw(from, new Vector2(x + t.DrawOffset.X + (p.FlipX ? c.Width - r.X - r.Width : r.X), y + t.DrawOffset.Y + (p.FlipY ? c.Height - r.Y - r.Height : r.Y)), new Rectangle(cx + r.X, cy + r.Y, r.Width, r.Height), color, 0f, Vector2.Zero, 1f, flip, 0f);
                    if (!p.LoopY) break;
                }
                if (!p.LoopX) break;
            }
            return false;
        }
    }

    // Farewell's black hole: 20 pictures with a hole, each larger than the one before and turned by 18 degrees, cover the screen 17 times. Of each only the band between its hole and the next one's is seen
    [HarmonyPatch(typeof(BlackholeBG), nameof(BlackholeBG.BeforeRender))]
    public static class Blackhole_BeforeRender
    {
        const int N = 20; static float[] hole, full, cosines, sines; static float co, si; static float widest; static readonly VertexPositionColorTexture[] v = new VertexPositionColorTexture[20 * N * 6];
        static readonly bool check = Environment.GetEnvironmentVariable("CEL_HOLECHECK") == "1"; static int checks;
        // directly into the level's picture instead of the buffer, when the buffer would cover it whole
        public static bool straight; public static bool Can(BlackholeBG b) { MTexture t = b.bgTexture; return pinedra && !check && b.Scale == 1f && b.FadeAlphaMultiplier * b.Alpha >= 1f && t.ClipRect.Width == t.ClipRect.Height && t.Width == t.ClipRect.Width && t.Height == t.ClipRect.Height && hole != null; }
        // per corner of the 20-sided ring, in the picture's pixels: up to where nothing is drawn, from where on all is opaque
        static void Look(MTexture t)
        {
            int w = t.ClipRect.Width, h = t.ClipRect.Height; GraphicsDevice g = Engine.Instance.GraphicsDevice; var pixels = new Color[w * h];
            using (var copy = new RenderTarget2D(g, w, h, false, SurfaceFormat.Color, DepthFormat.None, 0, RenderTargetUsage.PreserveContents))
            {
                g.SetRenderTarget(copy); g.Clear(Color.Transparent);
                Draw.SpriteBatch.Begin(SpriteSortMode.Deferred, BlendState.Opaque, SamplerState.PointClamp, DepthStencilState.None, RasterizerState.CullNone, null); Draw.SpriteBatch.Draw(t.Texture.Texture, Vector2.Zero, t.ClipRect, Color.White); Draw.SpriteBatch.End();
                g.SetRenderTarget(null); copy.GetData(pixels);
            }
            var lo = new float[N]; var hi = new float[N]; for (int k = 0; k < N; k++) lo[k] = w / 2f;
            for (int y = 0; y < h; y++) for (int x = 0; x < w; x++)
            {
                float dx = x + 0.5f - w / 2f, dy = y + 0.5f - h / 2f, r = (float)Math.Sqrt(dx * dx + dy * dy), at = (float)(Math.Atan2(dy, dx) / (Math.PI * 2) * N) + N, wide = 1.5f / Math.Max(r, 1f) * N / 6.2832f;
                for (int k = (int)Math.Floor(at - wide); k <= (int)Math.Floor(at + wide); k++) { if (pixels[y * w + x].A > 0) lo[k % N] = Math.Min(lo[k % N], r); if (pixels[y * w + x].A < 255) hi[k % N] = Math.Max(hi[k % N], r); }
            }
            hole = new float[N]; full = new float[N]; widest = 0f; float bow = 1f / (float)Math.Cos(Math.PI / N);
            for (int k = 0; k < N; k++) { hole[k] = Math.Max(0f, Math.Min(lo[k], lo[(k + N - 1) % N]) - 1.5f); widest = Math.Max(widest, full[k] = (Math.Max(hi[k], hi[(k + N - 1) % N]) + 1.5f) * bow); }
        }
        static int Bands(BlackholeBG b, Color outer, int n)
        {
            if (cosines == null) { cosines = new float[N]; sines = new float[N]; for (int k = 0; k < N; k++) { cosines[k] = (float)Math.Cos(k * Math.PI * 2 / N); sines[k] = (float)Math.Sin(k * Math.PI * 2 / N); } }
            MTexture t = b.bgTexture; float half = t.ClipRect.Width / 2f - 2f, tw = t.Texture.Texture.Width, th = t.Texture.Texture.Height; var c = new Vector2[20]; var s = new float[20]; var num = new float[20]; var whole = new bool[21];
            for (int i = 0; i < 20; i++) { num[i] = (1f - b.spinTime % 1f) * 0.05f + i / 20f; s[i] = Calc.ClampedMap(num[i], 0f, 1f, 0.1f, 4f); c[i] = b.offset * num[i] + b.shake * (1f - num[i]); }
            Vector2 far = new Vector2(Math.Max(Math.Abs(b.center.X), Math.Abs(320f - b.center.X)), Math.Max(Math.Abs(b.center.Y), Math.Abs(180f - b.center.Y)));
            // whole[i]: from i on every picture's edge lies on the next one's opaque part, so that nothing shows behind it
            for (int i = 19; i >= 0; i--) whole[i] = i == 19 ? half * s[i] > far.Length() + c[i].Length() : whole[i + 1] && half * s[i] > widest * s[i + 1] + (c[i + 1] - c[i]).Length();
            for (int i = 0; i < 20; i++)
            {
                Color color = Color.Lerp(b.bgColorInner, outer, Ease.SineOut(num[i])); bool ring = i < 19 && whole[i + 1]; float turn = (float)Math.PI * 2f * num[i], off = i < 19 ? (c[i + 1] - c[i]).Length() : 0f; bool seen = false;
                co = (float)Math.Cos(turn); si = (float)Math.Sin(turn); for (int k = 0; k < N; k++) seen |= hole[k] * 0.95f * s[i] < far.Length() + c[i].Length(); if (!seen) continue;
                if (!ring)
                {
                    float h = t.ClipRect.Width / 2f; Corner(n, t, tw, th, c[i], s[i], turn, -h, -h, color); Corner(n + 1, t, tw, th, c[i], s[i], turn, h, -h, color); Corner(n + 2, t, tw, th, c[i], s[i], turn, h, h, color); v[n + 3] = v[n]; v[n + 4] = v[n + 2]; Corner(n + 5, t, tw, th, c[i], s[i], turn, -h, h, color); n += 6; continue;
                }
                int first = n;
                for (int k = 0; k < N; k++, n += 6)
                {
                    float x = cosines[k], y = sines[k], r0 = hole[k];
                    // the next picture is turned by one corner, and its centre may lie a little beside this one's
                    float r1 = Math.Max(r0, (Math.Max(full[k], Math.Max(full[(k + N - 1) % N], full[(k + N - 2) % N])) * s[i + 1] + off) / s[i]), m = half / Math.Max(Math.Abs(x), Math.Abs(y)); r1 = Math.Min(r1, m);
                    Corner(n, t, tw, th, c[i], s[i], turn, x * r0, y * r0, color); Corner(n + 1, t, tw, th, c[i], s[i], turn, x * r1, y * r1, color);
                }
                for (int k = 0; k < N; k++) { int at = first + k * 6, next = first + (k + 1) % N * 6; v[at + 2] = v[next + 1]; v[at + 3] = v[at]; v[at + 4] = v[next + 1]; v[at + 5] = v[next]; }
            }
            return n;
        }
        static void Corner(int n, MTexture t, float tw, float th, Vector2 c, float s, float turn, float x, float y, Color color)
        {
            Vector2 m = new Vector2(t.ClipRect.Width, t.ClipRect.Height) / 2f;
            v[n].Position = new Vector3(c.X + (x * co - y * si) * s, c.Y + (x * si + y * co) * s, 0f); v[n].Color = color; v[n].TextureCoordinate = new Vector2((t.ClipRect.X + m.X + x) / tw, (t.ClipRect.Y + m.Y + y) / th);
        }
        static void Old(BlackholeBG b, Color outer)
        {
            Draw.SpriteBatch.Begin();
            for (int i = 0; i < 20; i++) { float num = (1f - b.spinTime % 1f) * 0.05f + i / 20f; b.bgTexture.DrawCentered(b.center + b.offset * num + b.shake * (1f - num), Color.Lerp(b.bgColorInner, outer, Ease.SineOut(num)), Calc.ClampedMap(num, 0f, 1f, 0.1f, 4f), (float)Math.PI * 2f * num); }
            Draw.SpriteBatch.End();
        }
        // as the game's, but for the pictures at the beginning
        public static bool Prefix(BlackholeBG __instance)
        {
            BlackholeBG b = __instance; MTexture t = b.bgTexture; if (!pinedra || t.ClipRect.Width != t.ClipRect.Height || t.Width != t.ClipRect.Width || t.Height != t.ClipRect.Height) return true;
            if (hole == null) Look(t);
            GraphicsDevice g = Engine.Instance.GraphicsDevice; if (!straight && (b.buffer == null || b.buffer.IsDisposed)) b.buffer = VirtualContent.CreateRenderTarget("Black Hole", 320, 180);
            Color outer = Color.Lerp(b.bgColorOuterMild, b.bgColorOuterWild, (b.StrengthMultiplier - 1f) / 3f); Matrix at = Matrix.CreateTranslation(b.center.X, b.center.Y, 0f); Color[] old = null;
            if (check && checks < 400) { b.strength = (BlackholeBG.Strengths)(checks / 10 % 4); b.StrengthMultiplier = 1f + checks / 10 % 4; b.offset = Calc.AngleToVector(checks, checks % 3 * 60f); outer = Color.Lerp(b.bgColorOuterMild, b.bgColorOuterWild, (b.StrengthMultiplier - 1f) / 3f); g.SetRenderTarget(b.buffer); g.Clear(b.bgColorInner); Old(b, outer); g.SetRenderTarget(null); old = new Color[320 * 180]; b.buffer.Target.GetData(old); }
            if (!straight) g.SetRenderTarget(b.buffer); g.Clear(b.bgColorInner); g.DepthStencilState = DepthStencilState.None; g.SamplerStates[0] = SamplerState.LinearClamp;
            int n = Bands(b, outer, 0); g.Textures[0] = t.Texture.Texture; GFX.DrawVertices(at, v, n, GFX.FxTexture);
            if (old != null)
            {
                g.SetRenderTarget(null); var now = new Color[320 * 180]; b.buffer.Target.GetData(now); int most = 0, some = 0, many = 0, p = 0;
                for (int i = 0; i < now.Length; i++) { int d = Math.Max(Math.Abs(now[i].R - old[i].R), Math.Max(Math.Abs(now[i].G - old[i].G), Math.Abs(now[i].B - old[i].B))); if (d > most) { most = d; p = i; } if (d > 0) some++; if (d > 8) many++; }
                Console.WriteLine($"hole check {checks++}: largest {most} at {p % 320},{p / 320}, different {some}, by more than 8 {many}, corners {n}, strength {b.StrengthMultiplier}, shake {b.shake.Length()}, offset {b.offset.Length()}");
                g.SetRenderTarget(b.buffer); g.DepthStencilState = DepthStencilState.None; g.SamplerStates[0] = SamplerState.LinearClamp;
            }
            if (b.SpiralCount > 0) { g.Textures[0] = GFX.Game.Sources[0].Texture; GFX.DrawVertices(at, b.spiralVerts, b.SpiralCount * 12 * 6, GFX.FxTexture); }
            if (b.StreamCount > 0) { g.Textures[0] = GFX.Game.Sources[0].Texture; GFX.DrawVertices(at, b.streamVerts, b.StreamCount * 6, GFX.FxTexture); }
            Draw.SpriteBatch.Begin();
            for (int j = 0, count = b.ParticleCount; j < count; j++)
            {
                float f = Ease.CubeIn(Calc.Clamp(b.particles[j].Percent, 0f, 1f)), size = 1f + (1f - f) * 1.5f; Vector2 where = b.center + b.particles[j].Normal * Calc.ClampedMap(f, 1f, 0f, 8f, 220f);
                Draw.Rect(where - new Vector2(size, size) / 2f, size, size, b.colorsLerpTransparent[b.particles[j].Color, (int)(f * 19f)]);
            }
            Draw.SpriteBatch.End(); return false;
        }
    }

    // The outlines of dust: the game looks for them at every pixel of the screen, this only around the dust
    static class Dust
    {
        const int NX = 20, NY = 12; static readonly bool[] mark = new bool[NX * NY]; public static readonly List<Rectangle> parts = new List<Rectangle>(); static float reach = -1f;
        static float Reach()
        {
            if (reach < 0f) foreach (string n in new[] { "center", "base", "overlay" }) foreach (MTexture t in GFX.Game.GetAtlasSubtextures("danger/dustcreature/" + n)) reach = Math.Max(reach, new Vector2(t.Width, t.Height).Length() / 2f);
            return reach;
        }
        static void Mark(float x0, float y0, float x1, float y1, Vector2 camera)
        {
            int a = Math.Max(0, (int)Math.Floor((x0 - camera.X) / 16f)), b = Math.Max(0, (int)Math.Floor((y0 - camera.Y) / 16f)), c = Math.Min(NX - 1, (int)Math.Floor((x1 - camera.X) / 16f)), d = Math.Min(NY - 1, (int)Math.Floor((y1 - camera.Y) / 16f));
            for (int y = b; y <= d; y++) for (int x = a; x <= c; x++) mark[y * NX + x] = true;
        }
        public static void Find(List<Component> edges, Vector2 camera)
        {
            Array.Clear(mark, 0, mark.Length);
            foreach (Component e in edges)
            {
                var edge = (DustEdge)e; if (!edge.Visible || !edge.Entity.Visible) continue;
                var dust = edge.RenderDust.Target as DustGraphic; var spikes = edge.RenderDust.Target as TriggerSpikes;
                if (dust != null) { if (dust.InView) { float r = (Reach() + 4f) * Math.Max(dust.Scale, 1f) + 2f; Vector2 p = dust.RenderPosition; Mark(p.X - r, p.Y - r, p.X + r, p.Y + r, camera); } }
                else if (spikes != null) { float r = Reach() + 10f; Vector2 p = spikes.Position, q = p + new Vector2(Math.Abs(spikes.outwards.Y), Math.Abs(spikes.outwards.X)) * spikes.size; Mark(p.X - r, p.Y - r, q.X + r, q.Y + r, camera); }
                else { parts.Clear(); parts.Add(new Rectangle(0, 0, 320, 180)); return; }
            }
            Cover.Find(mark, NX, NY, 320, 180, 10, parts);
        }
    }

    [HarmonyPatch(typeof(GameplayRenderer), nameof(GameplayRenderer.Render))]
    static class GameplayRenderer_Render { public static void Postfix() { TileLayer.Back.Done(); TileLayer.Front.Done(); } }

    [HarmonyPatch(typeof(TileGrid), nameof(TileGrid.RenderAt))]
    static class TileGrid_RenderAt
    {
        public static bool Prefix(TileGrid __instance, Vector2 position) { return __instance.ClipCamera == null || __instance.Alpha <= 0f || !(TileLayer.Back.Show(__instance, position) || TileLayer.Front.Show(__instance, position)); }
    }

    // Colour grading of the 320x180 picture instead of the enlarged one. The enlargement takes the nearest pixel, so the result is the same.
    // The table "none" is not neutral: it leaves red as it is and multiplies green and blue by 16/15. A shader for just that is as fast as none and goes with the enlargement (shaders/6b39db8b.glsl, in place of a technique the game does not use).
    [HarmonyPatch(typeof(Level), nameof(Level.Render))]
    static class Level_Render
    {
        static bool plain;
        static readonly Dictionary<MTexture, Texture2D> tables = new Dictionary<MTexture, Texture2D>();
        // The game's table is 16 pictures side by side of 16 by 16 pixels, for red and green, and blue lies between two of them. This one has a picture for each of blue's 256 values: one read of the texture instead of two (shaders/99fc5fd5.glsl)
        static Texture2D Table(MTexture grade)
        {
            Texture2D t; if (tables.TryGetValue(grade, out t) && !t.IsDisposed) return t;
            GraphicsDevice g = Engine.Instance.GraphicsDevice; var from = new Color[256 * 16]; var to = new Color[256 * 256];
            using (var copy = new RenderTarget2D(g, 256, 16, false, SurfaceFormat.Color, DepthFormat.None, 0, RenderTargetUsage.PreserveContents))
            {
                g.SetRenderTarget(copy); g.Clear(Color.Transparent); Draw.SpriteBatch.Begin(SpriteSortMode.Deferred, BlendState.Opaque, SamplerState.PointClamp, DepthStencilState.None, RasterizerState.CullNone, null);
                Draw.SpriteBatch.Draw(grade.Texture.Texture, Vector2.Zero, grade.ClipRect, Color.White); Draw.SpriteBatch.End(); g.SetRenderTarget(null); copy.GetData(from);
            }
            for (int b = 0; b < 256; b++)
            {
                float z = b / 255f * 16f; int z0 = Math.Min((int)z, 15), z1 = Math.Min((int)z + 1, 15); z -= (int)z;
                for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++)
                {
                    Color p = from[y * 256 + z0 * 16 + x], q = from[y * 256 + z1 * 16 + x];
                    to[(b / 16 * 16 + y) * 256 + b % 16 * 16 + x] = new Color((int)(p.R + (q.R - p.R) * z + 0.5f), (int)(p.G + (q.G - p.G) * z + 0.5f), (int)(p.B + (q.B - p.B) * z + 0.5f), 255);
                }
            }
            t = new Texture2D(g, 256, 256); t.SetData(to); tables[grade] = t; return t;
        }
        public static void Grade(Level level)
        {
            if (!pinedra) return;
            MTexture none = GFX.ColorGrades["none"], from = GFX.ColorGrades.GetOrDefault(level.lastColorGrade, none), to = GFX.ColorGrades.GetOrDefault(level.Session.ColorGrade, none);
            bool fading = level.colorGradeEase > 0f && from != to; plain = !ColorGrade.Enabled || (!fading && to == none);
            tinted = plain && scaler && Tint(); if (plain) return;
            if (fading) ColorGrade.Set(from, to, level.colorGradeEase); else { ColorGrade.Set(to); Engine.Instance.GraphicsDevice.Textures[1] = Table(to); }
            Engine.Instance.GraphicsDevice.SetRenderTarget(GameplayBuffers.TempA);
            Engine.Instance.GraphicsDevice.Clear(Color.Black);      // or the GPU reads what was there first
            Draw.SpriteBatch.Begin(SpriteSortMode.Deferred, BlendState.Opaque, SamplerState.PointClamp, DepthStencilState.None, RasterizerState.CullNone, ColorGrade.Effect);
            Draw.SpriteBatch.Draw((RenderTarget2D)GameplayBuffers.Level, Vector2.Zero, Color.White);
            Draw.SpriteBatch.End();
        }
        // With PND_ES2_SCALER the driver leaves a last draw that only enlarges the picture to the core's scaler. So the factor 16/15 goes into the small picture: a rectangle of the colour (0, 17, 17) / 255, times what is there, added to it
        static readonly bool scaler = (Environment.GetEnvironmentVariable("PND_ES2_SCALER") ?? "0") != "0"; static bool tinted;
        static readonly BlendState more = new BlendState { ColorSourceBlend = Blend.DestinationColor, ColorDestinationBlend = Blend.One, AlphaSourceBlend = Blend.Zero, AlphaDestinationBlend = Blend.One };
        static readonly VertexPositionColor[] all = Array.ConvertAll(new[] { 0, 1, 3, 0, 3, 2 }, k => new VertexPositionColor(new Vector3(k % 2 * 320f, k / 2 * 180f, 0f), new Color(0, 17, 17, 0)));
        static bool Tint()
        {
            GraphicsDevice g = Engine.Instance.GraphicsDevice; if (g.renderTargetCount != 1 || !ReferenceEquals(g.renderTargetBindings[0].RenderTarget, GameplayBuffers.Level.Target) || GameplayBuffers.Level.Width != 320 || GameplayBuffers.Level.Height != 180) return false;
            GFX.DrawVertices(Matrix.Identity, all, 6, null, more); return true;
        }
        public static Effect GradeEffect()
        {
            if (!pinedra) return ColorGrade.Effect;
            if (!plain || tinted) return null;
            GFX.FxDither.CurrentTechnique = GFX.FxDither.Techniques["Dither"]; return GFX.FxDither;
        }
        public static VirtualRenderTarget Graded() { return pinedra && !plain ? GameplayBuffers.TempA : GameplayBuffers.Level; }

        static IEnumerable<CodeInstruction> Transpiler(IEnumerable<CodeInstruction> instructions)
        {
            var codes = new List<CodeInstruction>(instructions);
            MethodInfo instance = AccessTools.PropertyGetter(typeof(Engine), nameof(Engine.Instance)), effect = AccessTools.PropertyGetter(typeof(ColorGrade), nameof(ColorGrade.Effect));
            FieldInfo target = AccessTools.Field(typeof(GameplayBuffers), nameof(GameplayBuffers.Level));
            int at = codes.FindIndex(c => c.opcode == OpCodes.Call && (c.operand as MethodInfo) == effect), screen = -1, level = -1;
            for (int i = 0; i + 3 < at; i++) if ((codes[i].operand as MethodInfo) == instance && codes[i + 2].opcode == OpCodes.Ldnull) screen = i;
            for (int i = at; i < codes.Count && level < 0 && at >= 0; i++) if (codes[i].opcode == OpCodes.Ldsfld && (codes[i].operand as FieldInfo) == target) level = i;
            if (screen < 0 || level < 0) throw new Exception("Level.Render is not as expected");
            codes[at].operand = AccessTools.Method(typeof(Level_Render), nameof(GradeEffect));
            codes[level].opcode = OpCodes.Call; codes[level].operand = AccessTools.Method(typeof(Level_Render), nameof(Graded));
            var first = new CodeInstruction(OpCodes.Ldarg_0); first.labels.AddRange(codes[screen].labels); codes[screen].labels.Clear();
            codes.InsertRange(screen, new[] { first, new CodeInstruction(OpCodes.Call, AccessTools.Method(typeof(Level_Render), nameof(Grade))) });
            return codes;
        }
    }

}

namespace System.Runtime.CompilerServices
{
    [AttributeUsage(AttributeTargets.Assembly, AllowMultiple = true)]
    public class IgnoresAccessChecksToAttribute : Attribute
    {
        public IgnoresAccessChecksToAttribute(string assemblyName)
        {
            AssemblyName = assemblyName;
        }

        public string AssemblyName { get; }
    }
}
