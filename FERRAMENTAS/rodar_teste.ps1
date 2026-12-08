# rodar_teste.ps1 <script.tcl> <arquivo.done> [timeout] - instancia PROPRIA do openMSX (CIEL_Expert-Turbo + ram1mb + moonsound + Nextor)
# com uma COPIA do HD de teste do OPL4_SAMPLER (out\testhd.dsk -> test\testhd.dsk). Nunca usa o HD do usuario.
param([string]$Script, [string]$Done, [int]$Timeout = 240)
$proj = Split-Path $PSScriptRoot -Parent
$out = Join-Path $proj 'out'; $test = Join-Path $proj 'test'
New-Item -ItemType Directory -Force $out, $test | Out-Null
# COPIA do HD do usuario (4 GB): so ela e gravada; o original nunca e aberto pelo openMSX daqui.
# (a copia do testhd.dsk do OPL4_SAMPLER sobe no Nextor BASIC, nao no DOS - medido)
$img = Join-Path $test 'hd4gmsx_copia.dsk'
if (-not (Test-Path $img)) { Copy-Item 'C:\FTP\hd4gmsx.dsk' $img }
# Se a copia 1 estiver aberta (por ex. na janela em que o usuario esta ouvindo), usa a copia 2 em vez de fechar a janela dele.
$emUso = Get-CimInstance Win32_Process -Filter "Name='openmsx.exe'" | Where-Object { $_.CommandLine -like "*$img*" }
if ($emUso) {
    $img = Join-Path $test 'hd4gmsx_copia2.dsk'
    if (-not (Test-Path $img)) { Copy-Item 'C:\FTP\hd4gmsx.dsk' $img }
    $emUso2 = Get-CimInstance Win32_Process -Filter "Name='openmsx.exe'" | Where-Object { $_.CommandLine -like "*$img*" }
    if ($emUso2) { throw "as duas copias do HD estao em uso (PID $($emUso2.ProcessId))" }
}
Remove-Item (Join-Path $out $Done), (Join-Path $out 'tcl_error.txt') -ErrorAction SilentlyContinue
# SEMRAM=1: sem a extensao ram1mb (para testar poucos segmentos livres na mapper)
$exts = if ($env:SEMRAM -eq '1') { @('-ext','moonsound','-ext','SunriseIDE_Nextor') } else { @('-ext','ram1mb','-ext','moonsound','-ext','SunriseIDE_Nextor') }
# MACHINE=<nome>: outra maquina do openMSX (ex.: Sanyo_PHC-70FD2, 128 KB). Padrao: CIEL_Expert-Turbo.
$mach = if ($env:MACHINE) { $env:MACHINE } else { 'CIEL_Expert-Turbo' }
$p = Start-Process 'C:\Program Files\openMSX\openmsx.exe' -ArgumentList (@('-machine',$mach) + $exts + @('-hda',"`"$img`"",'-script',($Script -replace '\\','/'))) -PassThru
$t = 0
while (-not (Test-Path (Join-Path $out $Done)) -and -not (Test-Path (Join-Path $out 'tcl_error.txt')) -and $t -lt $Timeout -and -not $p.HasExited) { Start-Sleep 1; $t++ }
"fim apos ${t}s; openMSX encerrou sozinho: $($p.HasExited)"
if (-not $p.HasExited) { Stop-Process $p -Force }
