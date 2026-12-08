# abrir_hd.ps1 [-Nome KABOOM] - abre o openMSX com o HD PADRAO (C:\FTP\hd4gmsx.dsk), cria \RADPLAY nele, copia o RADPLAY.COM e TODOS os
# .RAD de "RAD Files\" (sem duplicatas exatas, com nomes 8.3 validos) e toca o escolhido. NUNCA apaga nem sobrescreve arquivos do usuario.
# RECUSA se a imagem estiver aberta em outro openMSX (feche-o antes).
param([string]$Nome = 'KABOOM', [switch]$NoBuild)
$proj = Split-Path $PSScriptRoot -Parent
$img = 'C:\FTP\hd4gmsx.dsk'
$uso = Get-CimInstance Win32_Process -Filter "Name='openmsx.exe'" | Where-Object { $_.CommandLine -like "*$img*" }
if ($uso) { throw "o openMSX (PID $($uso.ProcessId)) esta com $img aberta: feche-o antes" }
if (-not $NoBuild) { Push-Location $proj; try { $null = (& "$proj\build.ps1" -Target RADPLAY 2>&1) } finally { Pop-Location } }
$com = "$proj\build\RADPLAY.COM"; if (-not (Test-Path $com)) { throw "falta $com" }

# staging: copias com nomes 8.3 validos, sem duplicatas exatas (os originais em "RAD Files" nao sao tocados)
$stage = "$proj\test\hd_stage"; New-Item -ItemType Directory -Force $stage | Out-Null
$src = Get-ChildItem "$proj\RAD Files" -File | Where-Object { $_.Extension -ieq '.rad' } | Sort-Object Name
$byHash = $src | Group-Object { (Get-FileHash $_.FullName -Algorithm SHA256).Hash }
$uniq = foreach ($g in $byHash) { ($g.Group | Sort-Object { $_.Name -match '[\(\) ]' }, Name | Select-Object -First 1) }
$uniq = $uniq | Sort-Object Name
$used = @{}; $mapa = @()
foreach ($f in $uniq) {
    $b = ([IO.Path]::GetFileNameWithoutExtension($f.Name).ToUpper() -replace '[^A-Z0-9_\-]', ''); if (-not $b) { $b = 'RAD' }
    $n = $b.Substring(0, [Math]::Min(8, $b.Length)); $i = 1
    while ($used.ContainsKey($n)) { $s = "$i"; $n = $b.Substring(0, [Math]::Min(8 - $s.Length, $b.Length)) + $s; $i++ }
    $used[$n] = 1
    Copy-Item $f.FullName (Join-Path $stage "$n.RAD") -Force
    $mapa += [pscustomobject]@{ Original = $f.Name; NoHD = "$n.RAD"; KB = [math]::Round($f.Length / 1KB, 1) }
}
$dup = $src | Where-Object { $uniq.FullName -notcontains $_.FullName } | ForEach-Object { $_.Name }
$mapa | Format-Table -AutoSize | Out-String -Width 120
if ($dup) { "duplicatas exatas NAO copiadas: " + ($dup -join ', ') }
$mapa | Export-Csv "$stage\_nomes.csv" -NoTypeInformation -Encoding UTF8

$env:FILES = (($mapa | ForEach-Object { ("$stage\" + $_.NoHD) -replace '\\', '/' }) -join ';')
$env:PROG = $com -replace '\\', '/'; $env:PLAY = $Nome
Remove-Item "$proj\out\abrir_hd.done", "$proj\out\abrir_hd_log.txt", "$proj\out\tcl_error.txt" -ErrorAction SilentlyContinue
Start-Process 'C:\Program Files\openMSX\openmsx.exe' -ArgumentList '-machine','CIEL_Expert-Turbo','-ext','ram1mb','-ext','moonsound','-ext','SunriseIDE_Nextor','-hda',"`"$img`"",'-script',(("$PSScriptRoot\abrir_hd.tcl") -replace '\\','/')
$t = 0; while (-not (Test-Path "$proj\out\abrir_hd.done") -and -not (Test-Path "$proj\out\tcl_error.txt") -and $t -lt 120) { Start-Sleep 1; $t++ }
if (Test-Path "$proj\out\tcl_error.txt") { 'ERRO TCL: ' + (Get-Content "$proj\out\tcl_error.txt") }
if (Test-Path "$proj\out\abrir_hd_log.txt") { Get-Content "$proj\out\abrir_hd_log.txt" } else { 'sem log (timeout)' }
