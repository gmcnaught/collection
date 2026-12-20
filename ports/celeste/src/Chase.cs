// Chase.cs: part 33554432 of CEL_FAST, where Badeline's chasers in Old Site find the player of a moment ago. The player
// keeps 4 s of its states (Player.ChaserStates, one each frame, oldest first, ~130 bytes each), and each chaser looks for
// the first one at most 1.55 s + 0.4 s per chaser old by walking from the oldest, a copy of each state on the way. The time
// stamps only grow (Scene.TimeActive), so the first state young enough is found by halving: the same state, the same
// answer. CEL_CHASECHECK=1 asks the game's own walk as well, every time, and counts the answers that differ.
using System;
using System.Collections.Generic;
using Celeste;

public static unsafe partial class Fast
{
    static readonly bool chaseCheck = Environment.GetEnvironmentVariable("CEL_CHASECHECK") == "1"; static int chaseAsked, chaseDiffer;

    static void InstallChase()
    {
        if ((parts & 33554432) == 0) return;
        Swap(typeof(Player), "GetChasePosition", nameof(Chase_Get), typeof(float), typeof(float), typeof(Player.ChaserState).MakeByRefType());
    }

    static bool Chase_Get(Player p, float sceneTime, float timeAgo, out Player.ChaserState chaseState)
    {
        bool found = false; chaseState = default(Player.ChaserState);
        if (!p.Dead)
        {
            List<Player.ChaserState> l = p.ChaserStates; int lo = 0, hi = l.Count;
            while (lo < hi) { int mid = (lo + hi) >> 1; if (sceneTime - l[mid].TimeStamp <= timeAgo) hi = mid; else lo = mid + 1; }
            if (lo < l.Count && (lo > 0 || timeAgo - (sceneTime - l[lo].TimeStamp) < 0.02f)) { chaseState = l[lo]; found = true; }
            if (chaseCheck) ChaseCheck(p, sceneTime, timeAgo, found, found ? lo : -1);
        }
        return found;
    }

    // the game's walk (Player.GetChasePosition), by index
    static void ChaseCheck(Player p, float sceneTime, float timeAgo, bool found, int at)
    {
        int want = -1; bool flag = false; List<Player.ChaserState> l = p.ChaserStates;
        for (int i = 0; i < l.Count; i++)
        {
            float num = sceneTime - l[i].TimeStamp;
            if (num <= timeAgo) { if (flag || timeAgo - num < 0.02f) want = i; break; }
            flag = true;
        }
        chaseAsked++; if (want != at || found != (want >= 0)) chaseDiffer++;
        if (chaseAsked % 3000 == 0) Console.Out.WriteLine("Chase check: " + chaseAsked + " asked, " + chaseDiffer + " answered otherwise than the game");
    }
}
