# Checks what runner\scripts\body.txt did in the game, by the positions read in
# it: scripts\check-body.ps1 -Result <folder of the result>. See docs/corpo.md.
param([Parameter(Mandatory)][string]$Result)
. (Join-Path $PSScriptRoot 'samples.ps1')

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
Confirm-State '69.4' 'CyaStateInGame'
Confirm-State '72.4' 'CyaStatePause'
if ($script:failed) { throw "$($script:failed) checks failed." }
Write-Output 'check-body: OK'
