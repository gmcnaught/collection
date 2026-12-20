// Pace.cs: one update and one picture per refresh of the screen, timed by the core's own refresh counter instead of
// FNA's clock. Celeste asks FNA for a fixed step of 1/60 s: FNA sleeps on its own clock until a step is due, and the
// pictures reach the screen half a refresh early or late as the two clocks drift. Counted on .62 at 320 x 240 from
// the framebuffer the screen took at each refresh (control block 0x2008 [63:32]), 20 s of chase room 2/10 (five
// chasers): 137 refreshes showed the picture before again and 123 pictures were never shown; with this and the
// driver's thread at nice -20 (run.sh) 25 and 30; with the "in order" flag below too, 6 and 8.
//
// Before each update this waits until the core's counter (the control block, 0x31002008, as the driver reads it in
// mf_hw_vsync) has moved since the last one, at most 50 ms. In a level the update is one 1/60 s step, as before; where
// the game is slower than the screen (the overworld: 50 to 80 ms a picture) it is one step per refresh that went by,
// at most four, so that its animations keep their speed as FNA's catch-up kept it. Off (FNA's own fixed step) with
// PND_PACE=0, with PND_HZ or PND_VRR=1 (the driver's own pacing), without /dev/mem, or when the counter does not
// count about 60 refreshes a second.
//
// With it the core's "in order" flag (control block 0x30 [32], doc/CORE.md section 5): a finished picture whose
// predecessor the screen has not taken yet waits for that take instead of taking its place. The ES2 driver sets it
// only with its own vertical sync, which our SDL turns off (it waits for the refresh itself, SDL_pinedravideo.c), so
// no SDL game had it. A picture that takes about one refresh finishes now just before one, now just after: the
// screen shows one twice and never the next. Chase room 2/4 at 320 x 240, 20 s, the framebuffers the screen took
// (0x2008 [63:32]): 115 refreshes showed the picture before again and 125 pictures were never shown; with the flag
// 21 and 15. Cleared again when the game ends (the core keeps it for the next program). Set again before each
// update: the game's own vertical sync is off (run.sh's settings.celeste), and an ES2 driver that takes SDL's swap
// interval (pnd_es2_swap_interval) clears the flag at an interval of 0, as the GL core's driver does.
using System;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Threading;
using Celeste;
using HarmonyLib;
using Microsoft.Xna.Framework;
using Monocle;

public static class Pace
{
    [DllImport("libc", SetLastError = true)] static extern int open(string path, int flags);
    [DllImport("libc", SetLastError = true)] static extern IntPtr mmap(IntPtr addr, IntPtr length, int prot, int flags, int fd, int offset);
    [DllImport("libc")] static extern int nanosleep(int[] req, IntPtr rem);       // armhf: a 32-bit time_t and long

    static unsafe uint* counter;
    static unsafe uint* inOrder;
    static uint last;
    static readonly int[] poll = { 0, 200000 };
    static readonly long limit = Stopwatch.Frequency / 20;
    static readonly TimeSpan[] steps = { TimeSpan.FromTicks(166667), TimeSpan.FromTicks(333333), TimeSpan.FromTicks(500000), TimeSpan.FromTicks(666667) };

    public static unsafe void Install(Harmony h)
    {
        if (Environment.GetEnvironmentVariable("PND_PACE") == "0") return;
        /* a fixed frame rate or frames shown when finished (Pinedra Collection's Frame rate and VRR): the driver
           paces the pictures to the screen it set, and an update a refresh would run the game at the wrong speed */
        string hz = Environment.GetEnvironmentVariable("PND_HZ"), vrr = Environment.GetEnvironmentVariable("PND_VRR");
        if ((!string.IsNullOrEmpty(hz) && hz != "0") || vrr == "1")
        {
            Console.WriteLine("Pace: off, the driver paces to PND_HZ or PND_VRR");
            return;
        }
        int fd = open("/dev/mem", 0x101002);          // O_RDWR | O_SYNC
        IntPtr m = fd < 0 ? (IntPtr)(-1) : mmap(IntPtr.Zero, (IntPtr)4096, 1, 1, fd, 0x31002000);       // PROT_READ, MAP_SHARED
        if (m == (IntPtr)(-1)) { Console.WriteLine("Pace: no core's counter (/dev/mem), FNA's own step"); return; }
        counter = (uint*)((byte*)m + 8);
        uint a = *counter & 0xFFFF; Thread.Sleep(250); uint n = ((*counter & 0xFFFF) - a) & 0xFFFF;
        if (n < 13 || n > 17) { Console.WriteLine("Pace: " + n + " refreshes in 250 ms, not 60 a second: FNA's own step"); counter = null; return; }
        last = *counter & 0xFFFF;
        IntPtr c = mmap(IntPtr.Zero, (IntPtr)4096, 3, 1, fd, 0x31000000);        // PROT_READ | PROT_WRITE
        if (c != (IntPtr)(-1))
        {
            inOrder = (uint*)((byte*)c + 0x34);
            *inOrder = 1;
            AppDomain.CurrentDomain.ProcessExit += (o, e) => { *inOrder = 0; };
        }
        h.Patch(AccessTools.Method(typeof(Engine), "Update"), prefix: new HarmonyMethod(typeof(Pace), nameof(Before)));
        Console.WriteLine("Pace: an update a refresh, on the core's counter (" + n + " refreshes in 250 ms)" + (inOrder != null ? ", pictures shown in order" : ""));
    }

    static unsafe void Before(Engine __instance, ref GameTime gameTime)
    {
        if (__instance.IsFixedTimeStep) __instance.IsFixedTimeStep = false;
        if (inOrder != null) *inOrder = 1; /* each update: a driver that follows the swap interval clears it at 0 */
        uint r = *counter & 0xFFFF;
        if (r == last)
        {
            long t0 = Stopwatch.GetTimestamp();
            while ((r = *counter & 0xFFFF) == last && Stopwatch.GetTimestamp() - t0 < limit) nanosleep(poll, IntPtr.Zero);
        }
        uint k = (r - last) & 0xFFFF; last = r;
        int i = Engine.Scene is Level || k < 1 ? 0 : (int)Math.Min(k, 4u) - 1;
        gameTime = new GameTime(gameTime.TotalGameTime, steps[i]);
    }
}
