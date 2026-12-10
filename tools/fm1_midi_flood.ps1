# SPDX-License-Identifier: MIT
# Stress the FM-1's MIDI queue over USB (Windows only).
#
#   powershell -ExecutionPolicy Bypass -File tools\fm1_midi_flood.ps1 [-Phase 0]
#
# Sends only notes (20-83), pitch bend and the sustain pedal: never CC 102-119,
# so the knobs, the mode and the saved sound are left alone. Phases:
#   1  dense play (-Seconds, 20): four-note chords changing every -ChordMs (10),
#      bend sweeping every -BendMs (2); 0 leaves either out. Fast, but slower
#      than the queue drains. Stops if the port is lost (the FM-1 restarted).
#   2  flood (10 s): notes and bends sent as fast as the port takes them.
#      "MIDI FULL - MESSAGES LOST" on the screen is expected here.
#   3  clean-up and check: every note released one at a time, bend centred,
#      pedal up; after it the FM-1 should be silent. Then a slow C major
#      scale, C4 to C5, which should sound as written.
# Each phase ends with every note released one by one, at a pace the queue
# keeps up with, so a note still sounding afterwards is a real fault, not a
# lost message. Close the workbench page first: it holds the MIDI port.
param([int]$Phase = 0, [int]$Seconds = 20, [double]$ChordMs = 10, [double]$BendMs = 2)
$ErrorActionPreference = 'Stop'
Add-Type -TypeDefinition @'
using System;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Threading;
public static class Fm1Flood {
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] public struct MIDIOUTCAPS {
        public ushort wMid, wPid; public uint vDriverVersion;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string szPname;
        public ushort wTechnology, wVoices, wNotes, wChannelMask; public uint dwSupport; }
    [DllImport("winmm.dll")] static extern int midiOutGetNumDevs();
    [DllImport("winmm.dll", CharSet = CharSet.Unicode)] static extern int midiOutGetDevCapsW(IntPtr id, ref MIDIOUTCAPS c, int sz);
    [DllImport("winmm.dll")] static extern int midiOutOpen(out IntPtr h, int id, IntPtr cb, IntPtr inst, int flags);
    [DllImport("winmm.dll")] static extern int midiOutShortMsg(IntPtr h, int msg);
    [DllImport("winmm.dll")] static extern int midiOutClose(IntPtr h);
    static IntPtr h; static long sent, failed; static Random rnd = new Random(1);
    public static string Open() {
        string[] names = { "USB-Midi", "FM-1", "FM1" };
        for (int i = 0; i < midiOutGetNumDevs(); i++) {
            var c = new MIDIOUTCAPS(); midiOutGetDevCapsW((IntPtr)i, ref c, Marshal.SizeOf(c));
            foreach (var s in names) if (c.szPname.IndexOf(s, StringComparison.OrdinalIgnoreCase) >= 0) {
                int e = midiOutOpen(out h, i, IntPtr.Zero, IntPtr.Zero, 0);
                if (e != 0) throw new Exception("midiOutOpen failed " + e + " (is the workbench page holding the port?)");
                return c.szPname; } }
        throw new Exception("FM-1 MIDI port not found"); }
    public static void Close() { midiOutClose(h); }
    static void Send(int st, int a, int b) { if (midiOutShortMsg(h, st | (a << 8) | (b << 16)) != 0) failed++; else sent++; }
    static void Bend(int v) { Send(0xE0, v & 127, (v >> 7) & 127); }
    static void Wait(Stopwatch w, double ms) { while (w.Elapsed.TotalMilliseconds < ms) Thread.SpinWait(50); }
    // Release every note one at a time, 5 ms apart, then centre and pedal up.
    public static void ReleaseAll() {
        for (int n = 20; n <= 83; n++) { Send(0x80, n, 0); Thread.Sleep(5); }
        Bend(8192); Thread.Sleep(5); Send(0xB0, 64, 0); Thread.Sleep(5); }
    // Chords every chordMs and a bend every bendMs (0 leaves either out).
    // Stops at the first refused message: the port is gone, the FM-1 restarted.
    public static string Dense(int seconds, double chordMs, double bendMs) {
        sent = failed = 0; var w = Stopwatch.StartNew(); int[] held = new int[4];
        double nextChord = 0, nextBend = 0, end = seconds * 1000.0; int k = 0;
        while (failed == 0) {
            double t = Math.Min(chordMs > 0 ? nextChord : end, bendMs > 0 ? nextBend : end);
            if (t >= end) break;
            Wait(w, t);
            if (chordMs > 0 && t >= nextChord) {
                for (int i = 0; i < 4; i++) if (held[i] != 0) Send(0x80, held[i], 0);
                for (int i = 0; i < 4; i++) { held[i] = 20 + rnd.Next(64); Send(0x90, held[i], 40 + rnd.Next(88)); }
                nextChord += chordMs; }
            if (bendMs > 0 && t >= nextBend) { Bend(8192 + (int)(4000 * Math.Sin(k++ * 0.01))); nextBend += bendMs; } }
        double s = w.Elapsed.TotalSeconds;
        if (failed != 0) return string.Format("dense: PORT LOST after {0} messages, {1:F1} s ({2:F0}/s)", sent, s, sent / s);
        ReleaseAll();
        return string.Format("dense: {0} messages in {1:F1} s ({2:F0}/s), none refused", sent, s, sent / s); }
    public static string Flood(int seconds) {
        sent = failed = 0; var w = Stopwatch.StartNew(); int k = 0;
        while (w.Elapsed.TotalSeconds < seconds) {
            int n = 20 + rnd.Next(64);
            Send(0x90, n, 1 + rnd.Next(127)); Bend(rnd.Next(16384));
            if ((k++ & 1) == 0) Send(0xB0, 64, rnd.Next(2) * 127);
            Send(0x80, 20 + rnd.Next(64), 0); }
        double s = w.Elapsed.TotalSeconds; Thread.Sleep(500); ReleaseAll();
        return string.Format("flood: {0} messages in {1:F1} s ({2:F0}/s), {3} refused", sent, s, sent / s, failed); }
    public static string Scale() {
        int[] notes = { 60, 62, 64, 65, 67, 69, 71, 72 };
        foreach (var n in notes) { Send(0x90, n, 100); Thread.Sleep(300); Send(0x80, n, 0); Thread.Sleep(100); }
        return "scale: C4 D4 E4 F4 G4 A4 B4 C5"; }
}
'@
$port = [Fm1Flood]::Open()
"port: $port"
try {
    if ($Phase -eq 0 -or $Phase -eq 1) { "$(Get-Date -Format HH:mm:ss) phase 1"; [Fm1Flood]::Dense($Seconds, $ChordMs, $BendMs); Start-Sleep 3 }
    if ($Phase -eq 0 -or $Phase -eq 2) { "$(Get-Date -Format HH:mm:ss) phase 2"; [Fm1Flood]::Flood(10); Start-Sleep 3 }
    if ($Phase -eq 0 -or $Phase -eq 3) { "$(Get-Date -Format HH:mm:ss) phase 3"; [Fm1Flood]::ReleaseAll(); Start-Sleep 2; [Fm1Flood]::Scale() }
    "$(Get-Date -Format HH:mm:ss) done"
} finally { [Fm1Flood]::Close() }
