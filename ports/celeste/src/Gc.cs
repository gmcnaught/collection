// Gc.cs: no full garbage collection in the middle of play. The game asks for one (GC.Collect()) at every room
// transition (Level.TransitionRoutine, while the camera scrolls) and at every respawn (Level.Reload, under the wipe).
// On a PC that is a few milliseconds; on the MiSTer, with Celeste's heap of about 115 MB, it is a frame of 175 to
// 265 ms: chapter 2's chase, rooms 3 to 10 and 2 one after the other on .62, every one of the eight transitions
// had that frame, and the major collections counted one more each time. Here both ask for the nursery's only
// (GC.Collect(0)), which takes what the room's loading left behind; SGen does a major collection when its own
// accounting asks for one. Scene changes (Engine.OnSceneTransition, behind a loading screen) keep theirs.
// PND_GC_FULL=1: the game's own.
using System;
using System.Collections.Generic;
using System.Reflection;
using Celeste;
using HarmonyLib;

public static class Gc
{
    static int replaced;

    public static void Install(Harmony h)
    {
        if (Environment.GetEnvironmentVariable("PND_GC_FULL") == "1") return;
        var t = new HarmonyMethod(typeof(Gc), nameof(Nursery));
        h.Patch(AccessTools.EnumeratorMoveNext(AccessTools.Method(typeof(Level), "TransitionRoutine")), transpiler: t);
        h.Patch(AccessTools.Method(typeof(Level), "Reload"), transpiler: t);
        Console.WriteLine("Gc: " + replaced + " full collections of the game's play the nursery's only");
    }

    static IEnumerable<CodeInstruction> Nursery(IEnumerable<CodeInstruction> code)
    {
        MethodInfo full = AccessTools.Method(typeof(GC), "Collect", Type.EmptyTypes), wait = AccessTools.Method(typeof(GC), "WaitForPendingFinalizers"),
            mine = AccessTools.Method(typeof(Gc), nameof(Young)), none = AccessTools.Method(typeof(Gc), nameof(Nothing));
        foreach (var c in code)
        {
            if (c.Calls(full)) { c.operand = mine; replaced++; }
            else if (c.Calls(wait)) c.operand = none;          // nothing to wait for that the next frame needs
            yield return c;
        }
    }

    static void Young() { GC.Collect(0); }
    static void Nothing() { }
}
