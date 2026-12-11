# SPDX-License-Identifier: MIT
# Send MIDI clock and transport to a connected FM-1 over USB (Windows only).
# Step 0 of docs/arranger-plan.md: does clock reach the firmware? And step 3:
# does the arranger follow it?
#
#   powershell -ExecutionPolicy Bypass -File tools\fm1_clock_send.ps1 [-Bpm 120] [-Seconds 10] [-ClockOnly]
#
# Sends, in order: start (FA); clock (F8) at 24 to the beat for -Seconds;
# stop (FC); song position (F2) to beat 16; continue (FB); one more second of
# clock; stop. Nothing else, so the knobs are left alone. From step 3 on
# the FM-1 sings the hymn in time from the start (unless the Clock page's
# SYNC is INT), stops, and after the continue sings a second of it from
# beat 16; its Clock page shows the tempo.
# -ClockOnly sends just the clock, so that the gaps the FM-1 reports are
# the clock's alone (the full sequence pauses about 600 ms around the stop).
# Read the FM-1's counts before and after with
#   powershell -ExecutionPolicy Bypass -File tools\fm1_stats.ps1 -Commands 20
# Its USB counts should go up by exactly what this prints, and the clock gap
# should be close to 60000 / (24 * Bpm) ms (20.8 at 120 BPM). While clock
# arrives the FM-1's screen says CLOCK IN - USB with the tempo.
# Close the workbench page first: it holds the MIDI port.
param([double]$Bpm = 120, [int]$Seconds = 10, [switch]$ClockOnly)
$ErrorActionPreference = 'Stop'
Add-Type -TypeDefinition @'
using System;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Threading;
public static class Fm1Clock {
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] public struct MIDIOUTCAPS {
        public ushort wMid, wPid; public uint vDriverVersion;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string szPname;
        public ushort wTechnology, wVoices, wNotes, wChannelMask; public uint dwSupport; }
    [DllImport("winmm.dll")] static extern int midiOutGetNumDevs();
    [DllImport("winmm.dll", CharSet = CharSet.Unicode)] static extern int midiOutGetDevCapsW(IntPtr id, ref MIDIOUTCAPS c, int sz);
    [DllImport("winmm.dll")] static extern int midiOutOpen(out IntPtr h, int id, IntPtr cb, IntPtr inst, int flags);
    [DllImport("winmm.dll")] static extern int midiOutShortMsg(IntPtr h, int msg);
    [DllImport("winmm.dll")] static extern int midiOutClose(IntPtr h);
    static IntPtr h;
    public static long Clocks, Starts, Continues, Stops, SongPositions, Refused;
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
    static bool Send(int msg) { if (midiOutShortMsg(h, msg) != 0) { Refused++; return false; } return true; }
    // Clock for `ms` at `gap` ms per clock, timed from one stopwatch so it does not drift.
    static double Run(double ms, double gap) {
        var w = Stopwatch.StartNew(); double next = 0; double worst = 0;
        while (next < ms) {
            while (w.Elapsed.TotalMilliseconds < next) Thread.SpinWait(50);
            worst = Math.Max(worst, w.Elapsed.TotalMilliseconds - next);
            if (Send(0xF8)) Clocks++;
            next += gap; }
        return worst; }
    public static double ClockOnly(double bpm, int seconds) {
        return Run(seconds * 1000.0, 60000.0 / (24.0 * bpm)); }
    public static double Sequence(double bpm, int seconds) {
        double gap = 60000.0 / (24.0 * bpm), late;
        if (Send(0xFA)) Starts++;
        late = Run(seconds * 1000.0, gap);
        if (Send(0xFC)) Stops++;
        Thread.Sleep(500);
        // song position: beat 16 is 64 sixteenths, sent as two 7-bit bytes
        if (Send(0xF2 | (64 << 8) | (0 << 16))) SongPositions++;
        Thread.Sleep(100);
        if (Send(0xFB)) Continues++;
        late = Math.Max(late, Run(1000.0, gap));
        if (Send(0xFC)) Stops++;
        return late; }
}
'@
$port = [Fm1Clock]::Open()
"port: $port"
"sending: $Bpm BPM, clock every {0:F2} ms, for $Seconds s{1}" -f (60000.0 / (24.0 * $Bpm)), $(if ($ClockOnly) { ', clock only' } else { ' plus 1 s after continue' })
try { $late = if ($ClockOnly) { [Fm1Clock]::ClockOnly($Bpm, $Seconds) } else { [Fm1Clock]::Sequence($Bpm, $Seconds) } } finally { [Fm1Clock]::Close() }
"sent: clock=$([Fm1Clock]::Clocks) start=$([Fm1Clock]::Starts) continue=$([Fm1Clock]::Continues) stop=$([Fm1Clock]::Stops) songpos=$([Fm1Clock]::SongPositions) refused=$([Fm1Clock]::Refused)"
"worst lateness of a clock on this PC: {0:F2} ms" -f $late
