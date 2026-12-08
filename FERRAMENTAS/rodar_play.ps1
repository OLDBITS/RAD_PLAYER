# rodar_play.ps1 <NOME do .RAD sem extensao> [secs] [tag] [defs] - reconstroi o PLAYTEST (opcional -defs), le os enderecos do .map e roda playtest.tcl
param([string]$Nome = 'HILLZONE', [int]$Secs = 10, [string]$Tag = '', [string]$Def = '')
$proj = Split-Path $PSScriptRoot -Parent
if (-not $Tag) { $Tag = "play_$($Nome.ToLower())" }
Push-Location $proj; try { & "$proj\build.ps1" -Target PLAYTEST -Def $Def 2>&1 | Select-Object -Last 4 } finally { Pop-Location }
$map = Get-Content "$proj\build\PLAYTEST.map" -Raw
function Addr($n) { if ($map -match "(?m)^\s+([0-9A-F]{8})\s+$n\b") { $Matches[1].Substring(4) } else { throw "$n nao esta no mapa" } }
$env:PROG = "$proj\build\PLAYTEST.COM" -replace '\\', '/'
$env:NOME = $Nome; $env:SECS = "$Secs"; $env:TAG = $Tag
$env:A_TICKS = Addr '_timer_ticks'; $env:A_ORDER = Addr '_pl_order'; $env:A_ROW = Addr '_pl_row'
$env:A_SPEED = Addr '_pl_speed'; $env:A_LOOPS = Addr '_pl_loops'
Remove-Item "$proj\out\$Tag*" -ErrorAction SilentlyContinue
& "$PSScriptRoot\rodar_teste.ps1" -Script (("$PSScriptRoot\playtest.tcl") -replace '\\', '/') -Done "$Tag.done" -Timeout 300
if (Test-Path "$proj\out\tcl_error.txt") { 'ERRO TCL: ' + (Get-Content "$proj\out\tcl_error.txt") }
Get-Content "$proj\out\${Tag}_log.txt"
"--- tela durante:"; Get-Content "$proj\out\${Tag}_screen.txt"
"--- tela depois do ESC:"; Get-Content "$proj\out\${Tag}_after.txt"
