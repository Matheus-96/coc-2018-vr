# Checks what runner\scripts\turn.txt did in the game, by the positions read in
# it and by its captures: scripts\check-turn.ps1 -Result <folder of the result>.
# See docs/corpo.md.
param([Parameter(Mandatory)][string]$Result)
. (Join-Path $PSScriptRoot 'samples.ps1')
Add-Type -AssemblyName System.Drawing

function Get-Turn([double]$from, [double]$to) { Get-Shortest ((Get-Sample $to).Yaw - (Get-Sample $from).Yaw) }
# The furthest that the point between the eyes went from where it was.
function Get-Drift([double]$from, [double]$to) {
    $start = Get-Sample $from
    ($all | Where-Object { $_.Time -ge $from -and $_.Time -le $to } | ForEach-Object { Get-Size ($_.EyeX - $start.EyeX) ($_.EyeY - $start.EyeY) } | Measure-Object -Maximum).Maximum
}
# Mean brightness, from 0 to 255, of what is more than 47 degrees from straight
# ahead, or less than 25. The edges are those of the simulated headset.
function Get-Light([string]$capture, [string]$eye) {
    $edges = if ($eye -eq 'left') { -1.1503683, 1.0 } else { -1.0, 1.1503683 }
    $image = [Drawing.Bitmap]::FromFile((Join-Path (Resolve-Path -LiteralPath $Result).ProviderPath "$capture-$eye.png"))
    $sum = @{ far = 0.0; near = 0.0 }; $count = @{ far = 0; near = 0 }
    for ($y = 2; $y -lt $image.Height; $y += 6) {
        $up = 1.1106125 - ($y + 0.5) / $image.Height * (1.1106125 + 1.1917536)
        for ($x = 2; $x -lt $image.Width; $x += 6) {
            $aside = $edges[0] + ($x + 0.5) / $image.Width * ($edges[1] - $edges[0])
            $angle = [Math]::Atan((Get-Size $aside $up)) * 180 / [Math]::PI
            $where = if ($angle -gt 47) { 'far' } elseif ($angle -lt 25) { 'near' } else { continue }
            $pixel = $image.GetPixel($x, $y)
            $sum[$where] += ($pixel.R + $pixel.G + $pixel.B) / 3
            $count[$where]++
        }
    }
    $image.Dispose()
    [pscustomobject]@{ Far = $sum.far / $count.far; Near = $sum.near / $count.near }
}
function Confirm-Vignette([string]$capture, [bool]$expected) {
    foreach ($eye in 'left', 'right') {
        $light = Get-Light $capture $eye
        if ($expected) { Confirm-Value "$capture, $eye eye, light at the edges" $light.Far 0 0.05 } else { Confirm-Value "$capture, $eye eye, light at the edges" $light.Far 0.5 255 }
        Confirm-Value '  and in the middle' $light.Near 0.5 255
    }
}

Confirm-Value 'smooth, 1 s at 150 degrees per second' (Get-Turn 46.8 48.5) 145 155
Confirm-Value '  the eyes went, cm' (Get-Drift 46.8 48.5) 0 1
Confirm-Value '  the body went around them, cm' (Get-Distance (Get-Sample 46.8) (Get-Sample 48.5)) 5 40
Confirm-Value 'to the left, 1 s at 60 degrees per second' (Get-Turn 50.8 52.5) -62.5 -57.5
Confirm-Value '  the eyes went, cm' (Get-Drift 50.8 52.5) 0 1

Confirm-Value 'a step of 45, held for 1 s: after 0.3 s' (Get-Turn 59.8 60.3) 44.9 45.1
Confirm-Value '  and before the stick is released' (Get-Turn 59.8 60.9) 44.9 45.1
Confirm-Value '  the eyes went, cm' (Get-Drift 59.8 61.3) 0 1
Confirm-Value 'to the left' (Get-Turn 61.3 61.9) -45.1 -44.9
Confirm-Value '  and again' (Get-Turn 61.3 62.5) -90.1 -89.9
Confirm-State '65.5' 'CyaStatePause'
Confirm-Value 'the stick pushed in the pause, after it' (Get-Turn 63.5 67.3) -0.1 0.1
Confirm-State '68.5' 'CyaStateInGame'
Confirm-Value 'a step of 30' (Get-Turn 67.8 68.5) 29.9 30.1

Confirm-Vignette 'turn-plain' $false
Confirm-Vignette 'turn-vignette' $true
Confirm-Vignette 'turn-still' $false
Confirm-Vignette 'turn-stepped' $false
Confirm-Vignette 'turn-walking' $true
Confirm-Vignette 'turn-stopped' $false
Confirm-Vignette 'turn-step' $true
Confirm-Vignette 'turn-stepped-left' $false
if ($script:failed) { throw "$($script:failed) checks failed." }
Write-Output 'check-turn: OK'
