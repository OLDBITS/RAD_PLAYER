# abrir_play.ps1 [-Nome HILLZONE] [-Programa RADPLAY|PLAYTEST] [-NoBuild]
# Abre o openMSX (CIEL_Expert-Turbo + ram1mb + moonsound + Nextor) numa janela normal, com som, usando a COPIA do HD
# (test\hd4gmsx_copia.dsk), importa o programa + os .RAD e toca o arquivo escolhido. ESC ou Ctrl-C param.
# Arquivos: 8LAME ADITUP_1 HILLZONE KABOOM PEVIL SUBWAVE TEMP2K.   Reconstroi o programa antes (-NoBuild para pular).
param([string]$Nome = 'HILLZONE', [string]$Programa = 'RADPLAY', [switch]$NoBuild)
$proj = Split-Path $PSScriptRoot -Parent
if (-not $NoBuild) { Push-Location $proj; try { $null = (& "$proj\build.ps1" -Target $Programa 2>&1) } finally { Pop-Location } }
if (-not (Test-Path "$proj\build\$Programa.COM")) { throw "build\$Programa.COM nao existe" }
$img = Join-Path $proj 'test\hd4gmsx_copia.dsk'
if (-not (Test-Path $img)) { Copy-Item 'C:\FTP\hd4gmsx.dsk' $img }
$emUso = Get-CimInstance Win32_Process -Filter "Name='openmsx.exe'" | Where-Object { $_.CommandLine -like "*$img*" }
if ($emUso) { throw "uma instancia (PID $($emUso.ProcessId)) ja usa ${img} - feche-a (e a COPIA, nao a sua imagem original)" }
$env:NOME = $Nome; $env:PROGRAMA = $Programa
Start-Process 'C:\Program Files\openMSX\openmsx.exe' -ArgumentList '-machine','CIEL_Expert-Turbo','-ext','ram1mb','-ext','moonsound','-ext','SunriseIDE_Nextor','-hda',"`"$img`"",'-script',(("$PSScriptRoot\abrir_play.tcl") -replace '\\','/')
"openMSX aberto: $Programa tocando $Nome.RAD em ~25 s (tempo de boot). Outro arquivo: .\FERRAMENTAS\abrir_play.ps1 -Nome KABOOM"
