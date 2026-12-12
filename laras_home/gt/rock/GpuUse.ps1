# The game's GPU use (3D engine utilization, percent) and CPU use over a few seconds, from the Windows performance
# counters: a measure of what a frame costs that needs no change to the game's settings. Usage: GpuUse.ps1 [-Seconds 6]
param([int]$Seconds = 6)
$p = Get-Process tomb123 -ErrorAction Stop
$pat = "pid_$($p.Id)_*engtype_3D"
$samples = @()
$cpu0 = $p.TotalProcessorTime.TotalMilliseconds
$t0 = Get-Date
for ($i = 0; $i -lt $Seconds; $i++) {
    $c = Get-Counter '\GPU Engine(*engtype_3D)\Utilization Percentage' -ErrorAction SilentlyContinue
    $sum = 0.0
    foreach ($s in $c.CounterSamples) { if ($s.InstanceName -like $pat) { $sum += $s.CookedValue } }
    $samples += $sum
}
$p.Refresh()
$cpu = ($p.TotalProcessorTime.TotalMilliseconds - $cpu0) / ((Get-Date) - $t0).TotalMilliseconds * 100.0
$avg = ($samples | Measure-Object -Average).Average
"gpu 3D {0:N1}% (samples {1})  cpu {2:N0}% of one core" -f $avg, (($samples | ForEach-Object { "{0:N0}" -f $_ }) -join ' '), $cpu
