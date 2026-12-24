# What check-body.ps1, check-turn.ps1 and check-screens.ps1 share: reads the positions that the
# exploration tool wrote during a run, into $all and $states. Needs $Result.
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

function Confirm-State([string]$at, [string]$expected) {
    $good = $states[$at] -eq $expected
    if (-not $good) { $script:failed++ }
    Write-Output "$(if ($good) { 'ok    ' } else { 'FAILED' })  state at $at s: $($states[$at])"
}
