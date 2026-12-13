[CmdletBinding()]
param(
    [int]$ParentId,
    [string]$LogPath
)

$ErrorActionPreference = 'Stop'
if (!$ParentId) {
    $ParentId = (Get-CimInstance Win32_Process -Filter "ProcessId=$PID").ParentProcessId
}
if ($LogPath) { $LogPath = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($LogPath) }

Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;

public static class WaffleTestWindows
{
    [StructLayout(LayoutKind.Sequential)]
    private struct Rect { public int Left, Top, Right, Bottom; }

    public sealed class Window
    {
        public string Key, Title, Bounds;
        public uint ProcessId;
    }

    private delegate bool WindowCallback(IntPtr window, IntPtr data);
    private delegate bool ConsoleCallback(uint controlType);
    private static readonly ConsoleCallback onControl = OnControl;
    public static volatile bool Cancelled;

    [DllImport("user32.dll")] private static extern bool EnumWindows(WindowCallback callback, IntPtr data);
    [DllImport("user32.dll")] private static extern bool IsWindowVisible(IntPtr window);
    [DllImport("user32.dll")] private static extern uint GetWindowThreadProcessId(IntPtr window, out uint pid);
    [DllImport("user32.dll")] private static extern bool GetWindowRect(IntPtr window, out Rect rect);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    private static extern int GetWindowText(IntPtr window, StringBuilder text, int capacity);
    [DllImport("kernel32.dll")] private static extern bool SetConsoleCtrlHandler(ConsoleCallback callback, bool add);

    private static bool OnControl(uint controlType)
    {
        if (controlType > 1) return false;
        Cancelled = true;
        return true;
    }

    public static void WatchConsole(bool start) { SetConsoleCtrlHandler(onControl, start); }

    public static List<Window> Sample(uint[] processIds)
    {
        var windows = new List<Window>();
        var gameIds = new HashSet<uint>(processIds);
        if (gameIds.Count == 0) return windows;
        EnumWindows((handle, _) =>
        {
            uint pid;
            GetWindowThreadProcessId(handle, out pid);
            if (!gameIds.Contains(pid) || !IsWindowVisible(handle)) return true;
            Rect rect;
            if (!GetWindowRect(handle, out rect)) return true;
            var title = new StringBuilder(512);
            GetWindowText(handle, title, title.Capacity);
            windows.Add(new Window {
                Key = pid + ":" + handle.ToInt64(), Title = title.ToString(), ProcessId = pid,
                Bounds = String.Format("({0},{1})-({2},{3})", rect.Left, rect.Top, rect.Right, rect.Bottom)
            });
            return true;
        }, IntPtr.Zero);
        return windows;
    }
}
'@

function Write-WatchLine([string]$Line) {
    if ($LogPath) { [IO.File]::AppendAllText($LogPath, $Line + [Environment]::NewLine) }
    [Console]::WriteLine($Line)
}

$parent = Get-Process -Id $ParentId -ErrorAction SilentlyContinue
$seen = [Collections.Generic.HashSet[string]]::new()
[WaffleTestWindows]::WatchConsole($true)
try {
    Write-WatchLine "Watching waffle_native_game windows until PID $ParentId exits."
    while ($parent -and !$parent.HasExited -and ![WaffleTestWindows]::Cancelled) {
        $games = @(Get-Process -Name waffle_native_game -ErrorAction SilentlyContinue)
        $ids = [uint32[]]@($games | ForEach-Object { $_.Id; $_.Dispose() })
        foreach ($window in [WaffleTestWindows]::Sample($ids)) {
            if ($seen.Add($window.Key)) {
                Write-WatchLine ('{0:o} pid={1} rect={2} title="{3}"' -f [DateTime]::UtcNow,
                    $window.ProcessId, $window.Bounds, $window.Title)
            }
        }
        Start-Sleep -Milliseconds 250
    }
} finally {
    [WaffleTestWindows]::WatchConsole($false)
    if ($parent) { $parent.Dispose() }
    Write-WatchLine "$($seen.Count) visible waffle_native_game windows."
}
exit $seen.Count
