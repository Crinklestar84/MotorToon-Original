# Starts the application for a few seconds and saves a picture of its own window only.
param([string]$Disc, [int]$Seconds = 12, [string]$Out = "$PSScriptRoot\..\work\window.png")
Add-Type -AssemblyName System.Drawing
Add-Type 'using System;using System.Runtime.InteropServices;public struct RC{public int l,t,r,b;}public class W{[DllImport("user32.dll")]public static extern bool PrintWindow(IntPtr h,IntPtr d,uint f);[DllImport("user32.dll")]public static extern bool GetWindowRect(IntPtr h,out RC r);[DllImport("user32.dll")]public static extern bool SetProcessDPIAware();}'
[void][W]::SetProcessDPIAware()
$p = Start-Process "$PSScriptRoot\..\play\MotorToon.exe" -ArgumentList ('"' + $Disc + '"') -PassThru
Start-Sleep $Seconds; $p.Refresh()
if ($p.HasExited) { "exited early, code $($p.ExitCode)"; exit 1 }
$r = New-Object RC; [void][W]::GetWindowRect($p.MainWindowHandle, [ref]$r); $b = New-Object Drawing.Bitmap ($r.r-$r.l), ($r.b-$r.t); $g = [Drawing.Graphics]::FromImage($b); $h = $g.GetHdc()
[void][W]::PrintWindow($p.MainWindowHandle, $h, 2); $g.ReleaseHdc($h); $b.Save($Out); "running, cpu $([math]::Round($p.TotalProcessorTime.TotalSeconds,1)) s in $Seconds s, memory $([int]($p.WorkingSet64/1MB)) MB"
[void]$p.CloseMainWindow(); if (-not $p.WaitForExit(3000)) { Stop-Process -Id $p.Id; "had to be stopped" }
