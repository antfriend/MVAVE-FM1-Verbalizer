# SPDX-License-Identifier: MIT
# Ask a connected FM-1 for its audio counters over USB MIDI (Windows only).
#
#   powershell -ExecutionPolicy Bypass -File tools\fm1_stats.ps1 [-Commands 19] [-Repeat n] [-GapMs ms]
#
# Uses the firmware's transfer protocol: F0 7D 'F' 'M' 02 cmd token checksum F7.
#   19  audio interrupt: blocks, short intervals, overruns, peak ticks, and
#       (newer builds) the battery's raw ADC reading, smoothed, 0..1023
#   20  (builds from 2026-12-11) MIDI system messages received on each input,
#       DIN, USB and Bluetooth: clock, start, continue, stop, song position
#       and active sensing since start-up, and the shortest and longest gap
#       between two clocks (ms) since the previous request
# Overruns is the number to watch: it goes up whenever a block of audio is
# dropped, which is heard as a crackle. Peak ticks is not reliable on the
# device (it reads longer than a block while nothing drops). Close the
# workbench page first: it holds the MIDI port.
param([int[]]$Commands = @(19), [int]$Repeat = 1, [int]$GapMs = 1000)
$ErrorActionPreference = 'Stop'
Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Threading;
public static class Fm1Midi {
    [StructLayout(LayoutKind.Sequential)] public struct MIDIHDR {
        public IntPtr lpData; public int dwBufferLength; public int dwBytesRecorded; public IntPtr dwUser;
        public int dwFlags; public IntPtr lpNext; public IntPtr reserved; public int dwOffset;
        [MarshalAs(UnmanagedType.ByValArray, SizeConst = 4)] public IntPtr[] dwReserved; }
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] public struct MIDIINCAPS {
        public ushort wMid, wPid; public uint vDriverVersion;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string szPname; public uint dwSupport; }
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] public struct MIDIOUTCAPS {
        public ushort wMid, wPid; public uint vDriverVersion;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string szPname;
        public ushort wTechnology, wVoices, wNotes, wChannelMask; public uint dwSupport; }
    public delegate void MidiProc(IntPtr h, int msg, IntPtr inst, IntPtr p1, IntPtr p2);
    [DllImport("winmm.dll")] static extern int midiInGetNumDevs();
    [DllImport("winmm.dll")] static extern int midiOutGetNumDevs();
    [DllImport("winmm.dll", CharSet = CharSet.Unicode)] static extern int midiInGetDevCapsW(IntPtr id, ref MIDIINCAPS c, int sz);
    [DllImport("winmm.dll", CharSet = CharSet.Unicode)] static extern int midiOutGetDevCapsW(IntPtr id, ref MIDIOUTCAPS c, int sz);
    [DllImport("winmm.dll")] static extern int midiInOpen(out IntPtr h, int id, MidiProc cb, IntPtr inst, int flags);
    [DllImport("winmm.dll")] static extern int midiOutOpen(out IntPtr h, int id, IntPtr cb, IntPtr inst, int flags);
    [DllImport("winmm.dll")] static extern int midiInPrepareHeader(IntPtr h, IntPtr hdr, int sz);
    [DllImport("winmm.dll")] static extern int midiInUnprepareHeader(IntPtr h, IntPtr hdr, int sz);
    [DllImport("winmm.dll")] static extern int midiInAddBuffer(IntPtr h, IntPtr hdr, int sz);
    [DllImport("winmm.dll")] static extern int midiInStart(IntPtr h);
    [DllImport("winmm.dll")] static extern int midiInReset(IntPtr h);
    [DllImport("winmm.dll")] static extern int midiInClose(IntPtr h);
    [DllImport("winmm.dll")] static extern int midiOutPrepareHeader(IntPtr h, IntPtr hdr, int sz);
    [DllImport("winmm.dll")] static extern int midiOutUnprepareHeader(IntPtr h, IntPtr hdr, int sz);
    [DllImport("winmm.dll")] static extern int midiOutLongMsg(IntPtr h, IntPtr hdr, int sz);
    [DllImport("winmm.dll")] static extern int midiOutClose(IntPtr h);
    static MidiProc keep; static List<byte[]> got = new List<byte[]>(); static IntPtr hin;
    public static List<string> Ports() {
        var r = new List<string>();
        for (int i = 0; i < midiInGetNumDevs(); i++) { var c = new MIDIINCAPS(); midiInGetDevCapsW((IntPtr)i, ref c, Marshal.SizeOf(c)); r.Add("in " + i + ": " + c.szPname); }
        for (int i = 0; i < midiOutGetNumDevs(); i++) { var c = new MIDIOUTCAPS(); midiOutGetDevCapsW((IntPtr)i, ref c, Marshal.SizeOf(c)); r.Add("out " + i + ": " + c.szPname); }
        return r; }
    static int Find(bool input, string[] names) {
        int n = input ? midiInGetNumDevs() : midiOutGetNumDevs();
        for (int i = 0; i < n; i++) {
            string p;
            if (input) { var c = new MIDIINCAPS(); midiInGetDevCapsW((IntPtr)i, ref c, Marshal.SizeOf(c)); p = c.szPname; }
            else { var c = new MIDIOUTCAPS(); midiOutGetDevCapsW((IntPtr)i, ref c, Marshal.SizeOf(c)); p = c.szPname; }
            foreach (var s in names) if (p.IndexOf(s, StringComparison.OrdinalIgnoreCase) >= 0) return i; }
        return -1; }
    static IntPtr Hdr(byte[] data, int len) {
        IntPtr buf = Marshal.AllocHGlobal(len); if (data != null) Marshal.Copy(data, 0, buf, data.Length);
        var h = new MIDIHDR(); h.lpData = buf; h.dwBufferLength = len; h.dwBytesRecorded = data != null ? data.Length : 0; h.dwReserved = new IntPtr[4];
        IntPtr p = Marshal.AllocHGlobal(Marshal.SizeOf(h)); Marshal.StructureToPtr(h, p, false); return p; }
    public static List<byte[]> Exchange(byte[][] requests, int waitMs) {
        string[] names = { "USB-Midi", "FM-1", "FM1" };
        int ii = Find(true, names), oi = Find(false, names);
        if (ii < 0 || oi < 0) throw new Exception("FM-1 MIDI port not found");
        int sz = Marshal.SizeOf(typeof(MIDIHDR));
        keep = (h, msg, inst, p1, p2) => {
            if (msg != 0x3C4) return; // MIM_LONGDATA
            var hd = (MIDIHDR)Marshal.PtrToStructure(p1, typeof(MIDIHDR));
            if (hd.dwBytesRecorded > 0) { var b = new byte[hd.dwBytesRecorded]; Marshal.Copy(hd.lpData, b, 0, b.Length); lock (got) got.Add(b); }
        };
        int e = midiInOpen(out hin, ii, keep, IntPtr.Zero, 0x30000);
        if (e != 0) throw new Exception("midiInOpen failed " + e + " (is the workbench page or another app holding the port?)");
        var bufs = new List<IntPtr>();
        for (int k = 0; k < 160; k++) { var p = Hdr(null, 512); midiInPrepareHeader(hin, p, sz); midiInAddBuffer(hin, p, sz); bufs.Add(p); }
        midiInStart(hin);
        IntPtr hout; e = midiOutOpen(out hout, oi, IntPtr.Zero, IntPtr.Zero, 0);
        if (e != 0) { midiInReset(hin); midiInClose(hin); throw new Exception("midiOutOpen failed " + e); }
        foreach (var r in requests) {
            var p = Hdr(r, r.Length); midiOutPrepareHeader(hout, p, sz); midiOutLongMsg(hout, p, sz);
            Thread.Sleep(waitMs); midiOutUnprepareHeader(hout, p, sz); }
        Thread.Sleep(waitMs);
        midiOutClose(hout); midiInReset(hin);
        foreach (var p in bufs) midiInUnprepareHeader(hin, p, sz);
        midiInClose(hin);
        lock (got) return new List<byte[]>(got);
    }
}
'@
function New-Request([int]$cmd, [int]$token) {
    $b = [byte[]](0xF0, 0x7D, 0x46, 0x4D, 0x02, $cmd, ($token -band 127), (($token -shr 7) -band 127), 0, 0xF7)
    $sum = 0; for ($i = 1; $i -le 7; $i++) { $sum += $b[$i] }
    $b[8] = [byte]((128 - ($sum % 128)) % 128); return ,$b
}
function Unpack([byte[]]$m) {
    $out = New-Object System.Collections.Generic.List[byte]; $v = 0; $bits = 0
    for ($i = 8; $i -lt $m.Length - 2; $i++) { $v = $v -bor ([int]$m[$i] -shl $bits); $bits += 7
        if ($bits -ge 8) { $out.Add([byte]($v -band 255)); $v = $v -shr 8; $bits -= 8 } }
    return ,$out.ToArray()
}
"MIDI ports:"; [Fm1Midi]::Ports() | ForEach-Object { "  $_" }
$reqs = @(); $t = 1
for ($r = 0; $r -lt $Repeat; $r++) { foreach ($c in $Commands) { $reqs += ,(New-Request $c $t); $t++ } }
$replies = [Fm1Midi]::Exchange($reqs, [Math]::Max(150, [int]($GapMs / [Math]::Max(1,$Commands.Count))))
foreach ($m in $replies) {
    $hex = ($m | ForEach-Object { $_.ToString('X2') }) -join ' '
    if ($m.Length -lt 10 -or $m[1] -ne 0x7D -or $m[2] -ne 0x46) { "other: $hex"; continue }
    $cmd = $m[5] -band 63; $d = Unpack $m; $status = $d[0]
    $w = @(); for ($i = 1; $i + 3 -lt $d.Length + 0; $i += 4) { $w += [BitConverter]::ToUInt32($d, $i) }
    switch ($cmd) {
        19 { $b = if ($w.Count -gt 4) { " battery_adc=$($w[4])" } else { "" }
             "cmd19 audio irq: status=$status blocks=$($w[0]) short_intervals=$($w[1]) overruns=$($w[2]) peak_ticks=$($w[3])$b" }
        20 { $names = 'DIN', 'USB', 'BLE'
             "cmd20 MIDI system messages: status=$status"
             for ($s = 0; $s -lt 3 -and $s * 7 + 6 -lt $w.Count; $s++) {
                 $o = $s * 7; $lo = $w[$o + 6] -band 0xFFFF; $hi = $w[$o + 6] -shr 16
                 $gap = if ($lo -eq 0xFFFF) { 'none' } else { "$lo..$hi ms" }
                 "  $($names[$s]): clock=$($w[$o]) start=$($w[$o+1]) continue=$($w[$o+2]) stop=$($w[$o+3]) songpos=$($w[$o+4]) active_sensing=$($w[$o+5]) clock_gap=$gap" } }
        default { "cmd$cmd status=$status words=$($w -join ',')" }
    }
}
if (-not $replies.Count) { "no replies" }
