[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$ShownDirectory,
    [Parameter(Mandatory)][string]$HiddenDirectory,
    [string[]]$IgnoreFile = @()
)

$ErrorActionPreference = 'Stop'
Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;

public static class WaffleCapturePixels
{
    public static long CountDifferences(string shown, string hidden)
    {
        using (var a = new Bitmap(shown))
        using (var b = new Bitmap(hidden))
        {
            if (a.Size != b.Size) throw new ArgumentException("Capture dimensions differ for " + shown);
            var bounds = new Rectangle(Point.Empty, a.Size);
            var first = a.LockBits(bounds, ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
            try
            {
                var second = b.LockBits(bounds, ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
                try
                {
                    long different = 0;
                    var rowA = new int[a.Width];
                    var rowB = new int[a.Width];
                    for (int y = 0; y < a.Height; y++)
                    {
                        Marshal.Copy(IntPtr.Add(first.Scan0, y * first.Stride), rowA, 0, a.Width);
                        Marshal.Copy(IntPtr.Add(second.Scan0, y * second.Stride), rowB, 0, a.Width);
                        for (int x = 0; x < a.Width; x++)
                            if (rowA[x] != rowB[x]) different++;
                    }
                    return different;
                }
                finally { b.UnlockBits(second); }
            }
            finally { a.UnlockBits(first); }
        }
    }
}
'@

$shown = @(Get-ChildItem -LiteralPath $ShownDirectory -Filter '*.png' -File |
    Where-Object Name -notin $IgnoreFile | Sort-Object Name)
$hidden = @(Get-ChildItem -LiteralPath $HiddenDirectory -Filter '*.png' -File |
    Where-Object Name -notin $IgnoreFile | Sort-Object Name)
if (!$shown.Count -or !$hidden.Count -or (Compare-Object $shown.Name $hidden.Name -CaseSensitive)) {
    throw 'The capture directories must contain matching PNG filenames.'
}

$different = 0L
for ($index = 0; $index -lt $shown.Count; $index++) {
    $changed = [WaffleCapturePixels]::CountDifferences($shown[$index].FullName, $hidden[$index].FullName)
    $different += $changed
    Write-Output "$($shown[$index].Name): $changed differing pixels"
}
Write-Output "$($shown.Count) screenshots, $different differing pixels."
if ($different) { exit 1 }
exit 0
