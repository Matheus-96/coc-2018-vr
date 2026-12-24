# Checks what runner\scripts\body.txt did in the game, by the positions read in
# it: scripts\check-body.ps1 -Result <folder of the result>. See docs/corpo.md.
param([Parameter(Mandatory)][string]$Result)
$ErrorActionPreference = 'Stop'
$culture = [Globalization.CultureInfo]::InvariantCulture

function Read-Numbers([string]$text) { [regex]::Matches($text, '(?<==)-?[\d.]+(e-?\d+)?') | ForEach-Object { [double]::Parse($_.Value, $culture) } }
function Get-Shortest([double]$angle) { [Math]::IEEERemainder($angle, 360) }
function Get-Size([double]$x, [double]$y) { [Math]::Sqrt($x * $x + $y * $y) }

$samples = [ordered]@{}
$states = @{}
$time = $null
foreach ($line in Get-Content -LiteralPath (Join-Path $Result 'explore.txt') -Encoding UTF8) {
    if ($line -match '^== ([\d.]+) s, line \d+: (.*)$') {
        $time = $Matches[1]
        $asked = $Matches[2]
        if (-not $samples.Contains($time)) { $samples[$time] = @{ time = [double]::Parse($time, $culture); eyes = @() } }
    }
    elseif ($line -match '^  eye ') { $samples[$time].eyes += , @(Read-Numbers $line) }
    elseif ($line -match 'ReturnValue = \{') { $samples[$time][$(if ($asked -match 'ActorLocation') { 'body' } elseif ($asked -match 'Camera') { 'camera' } else { 'aim' })] = @(Read-Numbers $line) }
    elseif ($line -match '^\s+\[\d+\] (\w+)') { $states[$time] = $Matches[1] } # the last one is on top
}

$all = foreach ($sample in $samples.Values) {
    if ($sample.eyes.Count -lt 2 -or -not $sample.body -or -not $sample.aim) { continue }
    $a, $b = $sample.eyes[0], $sample.eyes[1]
    $x, $y, $z = 0..2 | ForEach-Object { ($a[$_] + $b[$_]) / 2 }
    [pscustomobject]@{
        Time = $sample.time; EyeX = $x; EyeY = $y; X = $sample.body[0]; Y = $sample.body[1]; Aim = $sample.aim[1]
        GamePitch = $(if ($sample.camera) { Get-Shortest $sample.camera[0] }); Pitch = $a[3]; Yaw = $a[4]; Roll = $a[5]
        Height = $z - $sample.body[2]; Reach = Get-Size ($x - $sample.body[0]) ($y - $sample.body[1])
    }
}
function Get-Sample([double]$at) { $all | Sort-Object { [Math]::Abs($_.Time - $at) } | Select-Object -First 1 }
function Get-Distance($from, $to) { Get-Size ($to.X - $from.X) ($to.Y - $from.Y) }
function Get-Direction($from, $to) { [Math]::Atan2($to.Y - $from.Y, $to.X - $from.X) * 180 / [Math]::PI }

$script:failed = 0
function Confirm-Value([string]$what, [double]$value, [double]$least, [double]$most) {
    $good = $value -ge $least -and $value -le $most
    if (-not $good) { $script:failed++ }
    Write-Output ([string]::Format($culture, '{0}  {1}: {2:0.00} (from {3} to {4})', $(if ($good) { 'ok    ' } else { 'FAILED' }), $what, $value, $least, $most))
}

$start = Get-Sample 46.5
$door = $all | Where-Object { $_.Time -ge 47 -and $_.Time -le 49.7 }
Confirm-Value 'a door opens, and the camera of the game bends, degrees' ($door | ForEach-Object { [Math]::Abs($_.GamePitch) } | Measure-Object -Maximum).Maximum 20 90
Confirm-Value '  the view does not' ($door | ForEach-Object { [Math]::Abs($_.Pitch) } | Measure-Object -Maximum).Maximum 0 0.1
Confirm-Value '  nor does it turn' ($door | ForEach-Object { [Math]::Abs((Get-Shortest ($_.Yaw - $start.Yaw))) } | Measure-Object -Maximum).Maximum 0 0.1

$from, $to = (Get-Sample 54.6), (Get-Sample 55.4)
Confirm-Value 'walked with the stick, cm' (Get-Distance $from $to) 50 1000
Confirm-Value 'direction of the walk, from the one of the head, degrees' (Get-Shortest ((Get-Direction $from $to) - $to.Yaw)) -3 3

Confirm-Value 'the head turned 20 degrees, and the view' (Get-Shortest ((Get-Sample 51.8).Yaw - $start.Yaw)) 19.5 20.5
Confirm-Value '  the body stays' (Get-Shortest ((Get-Sample 51.8).Aim - $start.Aim)) -0.5 0.5
Confirm-Value 'the head turned 153 degrees, and the view' (Get-Shortest ((Get-Sample 53.4).Yaw - $start.Yaw)) 152.5 153.5
Confirm-Value '  the body stays behind, degrees' (Get-Shortest ((Get-Sample 53.4).Yaw - (Get-Sample 53.4).Aim)) 29.5 30.5
$stick = $all | Where-Object { $_.Time -ge 54 -and $_.Time -le 59 }
Confirm-Value 'pitch of the view while walking and with the stick that looks up' ($stick | ForEach-Object { [Math]::Abs($_.Pitch) } | Measure-Object -Maximum).Maximum 0 0.1
Confirm-Value '  how far its direction went' ($stick | ForEach-Object { [Math]::Abs((Get-Shortest ($_.Yaw - $stick[0].Yaw))) } | Measure-Object -Maximum).Maximum 0 0.1

$from, $to = (Get-Sample 58.9), (Get-Sample 60.8)
Confirm-Value 'a step of 50 cm in the room, the body' (Get-Distance $from $to) 48 52
Confirm-Value '  its direction, from the one of the head' (Get-Shortest ((Get-Direction $from $to) - $from.Yaw)) -3 3
Confirm-Value '300 cm to the wall, the body' (Get-Distance $to (Get-Sample 64.9)) 20 280
Confirm-Value '  eyes beyond the body, at the wall' (Get-Sample 64.9).Reach 14 15.05
Confirm-Value '  and in every sample' ($all | Where-Object { $_.Time -gt 51 -and $_.Time -lt 71 } | Measure-Object Reach -Maximum).Maximum 0 15.05
# What the wall kept from the head is forgotten: going back counts at once.
$from, $to = (Get-Sample 64.9), (Get-Sample 65.9)
Confirm-Value '50 cm back, the eyes' (Get-Size ($to.EyeX - $from.EyeX) ($to.EyeY - $from.EyeY)) 49 51
Confirm-Value '  and the body is under them again' $to.Reach 0 10

Confirm-Value '15 cm taller, height of the eyes' ((Get-Sample 66.8).Height - $start.Height) 14.5 15.5
Confirm-Value '  recentred' ((Get-Sample 69.4).Height - $start.Height) -0.5 0.5
Confirm-Value '  the body with the head, degrees' (Get-Shortest ((Get-Sample 69.4).Yaw - (Get-Sample 69.4).Aim)) -0.5 0.5
# The stick that turns does turn the player.
$from, $to = (Get-Sample 69.4), (Get-Sample 70.4)
Confirm-Value 'turned with the stick, degrees' (Get-Shortest ($to.Yaw - $from.Yaw)) 20 120
Confirm-Value '  the body as much' (Get-Shortest (($to.Yaw - $from.Yaw) - ($to.Aim - $from.Aim))) -0.5 0.5
foreach ($expected in @('69.4', 'CyaStateInGame'), @('72.4', 'CyaStatePause')) {
    $good = $states[$expected[0]] -eq $expected[1]
    if (-not $good) { $script:failed++ }
    Write-Output "$(if ($good) { 'ok    ' } else { 'FAILED' })  state at $($expected[0]) s: $($states[$expected[0]])"
}
if ($script:failed) { throw "$($script:failed) checks failed." }
Write-Output 'check-body: OK'
