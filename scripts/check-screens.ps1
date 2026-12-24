# Checks a run of runner\scripts\screens.txt in the game, by the log and the
# positions read in it: scripts\check-screens.ps1 -Result <folder of the result>.
# See docs/painel.md.
param([Parameter(Mandatory)][string]$Result)

. (Join-Path $PSScriptRoot 'samples.ps1')

function Get-View([double]$at) {
    $sample = $samples.Values | Where-Object { $_.eyes.Count -ge 2 } | Sort-Object { [Math]::Abs($_.time - $at) } | Select-Object -First 1
    if (-not $sample -or [Math]::Abs($sample.time - $at) -gt 0.5) { throw "No view at $at s." }
    $a, $b = $sample.eyes[0], $sample.eyes[1]
    [pscustomobject]@{ X = ($a[0] + $b[0]) / 2; Y = ($a[1] + $b[1]) / 2; Yaw = $a[4] }
}
function Get-Turned([double]$from, [double]$to) { Get-Shortest ((Get-View $to).Yaw - (Get-View $from).Yaw) }

# Each has to come after the one before it. There may be others between them.
$seen = @(Get-Content -LiteralPath (Join-Path $Result 'uevr-log.txt') -Encoding UTF8 | ForEach-Object { if ($_ -match '\[coc2018vr\] screen: (\w+)$') { $Matches[1] } })
$at = 0
foreach ($screen in 'menu', 'loading', 'scene', 'dialogue', 'game', 'inventory', 'document', 'inventory', 'game', 'menu', 'game') {
    $found = -1
    for ($i = $at; $i -lt $seen.Count; $i++) { if ($seen[$i] -eq $screen) { $found = $i; break } }
    if ($found -lt 0) { $script:failed++; Write-Output "FAILED  screen: $screen" } else { $at = $found + 1; Write-Output "ok      screen: $screen" }
}
Write-Output "        all of them: $($seen -join ', ')"

# The world behind the panel does not turn when it opens, is brought back or closes.
Confirm-Value 'opening the file of the investigation, degrees' (Get-Turned 115.4 117.8) -0.1 0.1
Confirm-Value 'opening the pause' (Get-Turned 138.3 140.3) -0.1 0.1
Confirm-Value 'the head, 40 to the left' (Get-Turned 140.3 142.3) -40.1 -39.9
Confirm-Value 'bringing the panel back' (Get-Turned 142.3 145.3) -0.1 0.1
Confirm-Value 'closing the pause' (Get-Turned 145.3 148.3) -0.1 0.1
Confirm-Value '  the eyes went, cm' (Get-Distance (Get-View 145.3) (Get-View 148.3)) 0 2

if ($script:failed) { throw "$($script:failed) checks failed." }
Write-Output 'check-screens: OK'
