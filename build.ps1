param([string]$Target = 'RADPLAY', [string]$Def = '')
# RAD_PLAYER - build com SDCC 4.6.4.
#   RADPLAY  (padrao) : programa final, no esquema do MSXgl (alvo TARGET_DOS2): crt0_dos do MSXgl, modulos dos/opl4/... do MSXgl em msxgl\src,
#                       mesma linha de comando que o build.js/compiler.js do MSXgl monta (que usa Node.js, nao instalado aqui):
#                         sdcc -c -mz80 -DTARGET=TARGET_DOS2 -DMSX_VERSION=MSX_2 -I<projeto> -I<msxgl>/src ...
#                         sdcc -mz80 --no-std-crt0 --code-loc 0x0100 --data-loc 0 crt0_dos.rel <rels> -o X.ihx
#   OPLTEST / RADINFO / PLAYTEST : ferramentas de desenvolvimento no esquema antigo (crt0.s proprio, .COM em 0100h/--code-loc 0x0140).
# ATENCAO: o SDCC nao devolve erro de forma confiavel; o script confere .rel/.ihx e o tamanho.
# NAO use "| Select-Object -First N" na saida deste script: isso interrompe o pipeline e mata o build no meio.
$ErrorActionPreference = 'Stop'
$b = 'C:\SDCC\bin'
$env:Path = "$b;$env:Path"
$root = $PSScriptRoot
$src = Join-Path $root 'src'
$mgl = Join-Path $root 'msxgl\src'
$out = Join-Path $root 'build'
New-Item -ItemType Directory -Force $out | Out-Null
Push-Location $out
try {
Remove-Item *.rel, *.ihx, *.asm, *.lst, *.sym, *.map, *.lk, *.noi, "$Target.COM", "$Target.HI" -ErrorAction SilentlyContinue

$msx = $false; $mglC = @(); $crt = 'crt0'; $incs = @("-I$src"); $optx = @(); $high = @()
switch ($Target) {
    'OPLTEST'  { $mods = @('opltest', 'opl');                                                  $asms = @() }
    'RADINFO'  { $mods = @('radinfo', 'rad_load', 'rdos');                                     $asms = @('dosio') }
    'PLAYTEST' { $mods = @('playtest', 'opl', 'rad_load', 'rad_play', 'timer', 'rdos');        $asms = @('dosio', 'aborth') }
    'RADGFX'   { $optx = @('--max-allocs-per-node', '100000')   # alocador de registradores mais caprichado: o codigo encolhe ~660 B (medido na etapa 3), e o limite de 8000h e apertado
                 $msx = $true     # estrutura em camadas (ajuste #29): core\ engines\rad\ chips\opl\ (copias; os arquivos planos de src\ seguem para o RADPLAY)
                 $incs = @("-I$src\core", "-I$src\engines\rad", "-I$src\chips\opl")
                 $mods = @('core\main', 'core\engine', 'core\store', 'core\gfx', 'core\ui', 'core\loader', 'core\timer', 'core\rdos', 'chips\opl\opl', 'engines\rad\rad_parse', 'engines\rad\rad_engine', 'engines\rad\rad_play')
                 $asms = @('core\dosio', 'core\aborth', 'core\vdp', 'core\dosx', 'core\dosdir')
                 $high = @('core\ui')    # modulos compilados na area HIGH = pagina 3 (C000h), carregada de RADGFX.HI na partida (ajuste #33)
                 $mglC = @('dos', 'dos_mapper', 'audio\opl4') }
    default    { $msx = $true
                 $mods = @('main', 'ui', 'opl', 'rad_load', 'rad_play', 'timer', 'rdos', 'flist');      $asms = @('dosio', 'aborth', 'uivram', 'dosx', 'dosdir')
                 $mglC = @('dos', 'dos_mapper', 'audio\opl4') }
}
$defa = @(); if ($Def) { $defa = @($Def -split '\s+') }
$cdef = @(); if ($msx) { $cdef = @('-DUSE_MSXGL', '-DTARGET=TARGET_DOS2', '-DMSX_VERSION=MSX_2', "-I$mgl") }
$codeLoc = '0x0140'

# ---- crt0
if ($msx) {
    # crt0_config.asm: o que o build do MSXgl geraria (setup/build.js). DOS_PARSEARG=1 -> main(argc, argv) com a linha de comando.
    Set-Content 'crt0_config.asm' "; crt0 config (gerado por build.ps1, equivalente ao do build.js do MSXgl)`nADDR_BOOT=0x0100`nDOS_PARSEARG=1`n.macro ROM_SIGN_MACRO`n.endm`n" -Encoding ASCII
    Copy-Item "$mgl\crt0\defines.asm", "$mgl\crt0\macros.asm" .
    & $b\sdasz80 -o crt0_dos.rel "$mgl\crt0\crt0_dos.asm"
    if (-not (Test-Path crt0_dos.rel)) { throw 'crt0_dos.rel nao gerado' }
    $crt = 'crt0_dos'; $codeLoc = '0x0100'
} else {
    & $b\sdasz80 -o crt0.rel "$src\crt0.s"
    if (-not (Test-Path crt0.rel)) { throw 'crt0.rel nao gerado' }
}
foreach ($a in $asms) {
    $an = Split-Path $a -Leaf
    & $b\sdasz80 -o "$an.rel" "$src\$a.s"
    if (-not (Test-Path "$an.rel")) { throw "$a.s nao gerou $an.rel" }
}

# ---- C
$ErrorActionPreference = 'Continue'   # avisos do SDCC saem em stderr
$relList = @()
foreach ($m in $mods) {
    $n = Split-Path $m -Leaf
    $hx = @(); if ($high -contains $m) { $hx = @('--codeseg', 'HIGH', '--constseg', 'HIGH') }
    & $b\sdcc -mz80 --opt-code-size @optx @hx @cdef @incs @defa -c "$src\$m.c" -o "$n.rel" 2>&1 | ForEach-Object { "$_" }
    if (-not (Test-Path "$n.rel")) { throw "$m.c nao gerou $n.rel (rode o sdcc a mao para ver o erro)" }
    $relList += "$n.rel"
}
foreach ($m in $mglC) {
    $n = Split-Path $m -Leaf
    & $b\sdcc -mz80 --opt-code-size @optx @cdef @incs @defa -c "$mgl\$m.c" -o "$n.rel" 2>&1 | ForEach-Object { "$_" }
    if (-not (Test-Path "$n.rel")) { throw "msxgl $m.c nao gerou $n.rel" }
    $relList += "$n.rel"
}
$relList += @($asms | ForEach-Object { (Split-Path $_ -Leaf) + '.rel' })
$lkx = @(); if ($high.Count) { $lkx = @('-Wl-a _HIGH = 0xC000') }
& $b\sdcc -mz80 --no-std-crt0 --code-loc $codeLoc --data-loc 0 @lkx "$crt.rel" @relList -o "$Target.ihx" 2>&1 | ForEach-Object { "$_" }
$ErrorActionPreference = 'Stop'
if (-not (Test-Path "$Target.ihx")) { throw 'link nao gerou o .ihx' }
if ($high.Count) {
    # a area HIGH mora em C000h: o ihex tem dois trechos. COM = trecho baixo (0100h..), RADGFX.HI = trecho alto (C000h..). O programa le o .HI para C000h na partida.
    $mem = New-Object byte[] 65536; $has = New-Object bool[] 65536
    foreach ($l in (Get-Content "$Target.ihx")) {
        if ($l.Length -lt 11 -or $l[0] -ne ':') { continue }
        $cnt = [Convert]::ToInt32($l.Substring(1,2),16); $ad = [Convert]::ToInt32($l.Substring(3,4),16); $ty = [Convert]::ToInt32($l.Substring(7,2),16)
        if ($ty -ne 0) { continue }
        for ($i = 0; $i -lt $cnt; $i++) { $mem[$ad + $i] = [Convert]::ToByte($l.Substring(9 + 2*$i, 2), 16); $has[$ad + $i] = $true }
    }
    $lowEnd = 0; $hiEnd = 0
    for ($a = 0x100; $a -lt 0xC000; $a++) { if ($has[$a]) { $lowEnd = $a } }
    for ($a = 0xC000; $a -lt 65536; $a++) { if ($has[$a]) { $hiEnd = $a } }
    [IO.File]::WriteAllBytes("$PWD\$Target.COM", [byte[]]$mem[0x100..$lowEnd])
    if ($hiEnd) { [IO.File]::WriteAllBytes("$PWD\$Target.HI", [byte[]]$mem[0xC000..$hiEnd]); '  {0}.HI = {1} bytes (area HIGH: C000h..{2:X4}h)' -f $Target, ($hiEnd - 0xC000 + 1), $hiEnd }
    if ($hiEnd -ge 0xD000) { throw 'area HIGH passa de D000h: sobra pouca pilha (o limite e C000h..CFFFh = 4 KB)' }
} else {
    & $b\sdobjcopy -I ihex -O binary --gap-fill 0 "$Target.ihx" "$Target.COM"
}
$len = (Get-Item "$Target.COM").Length
"$Target.COM = $len bytes" + $(if ($msx) { '  (esquema MSXgl: crt0_dos, DOS_PARSEARG)' } else { '  (esquema antigo)' })
if ($len -gt 0xB000) { throw 'COM grande demais para a TPA' }
$map = Get-Content "$Target.map" -Raw
foreach ($ar in '_CODE', '_DATA') { if ($map -match "(?m)^\s*$ar\s+([0-9A-F]{8})\s+([0-9A-F]{8})") { "  $ar = {0:X4}h + {1:X}h" -f [Convert]::ToInt32($Matches[1],16), [Convert]::ToInt32($Matches[2],16) } }
if ($map -match '(?m)^\s*_DATA\s+([0-9A-F]{8})\s+([0-9A-F]{8})') {
    $de = [Convert]::ToInt32($Matches[1],16) + [Convert]::ToInt32($Matches[2],16)
    "  dados terminam em {0:X4}h (a TPA do usuario termina em D806h; a pilha fica acima)" -f $de
    if ($de -gt 0xD000) { throw 'dados passam de D000h: sobra pouca pilha' }
    # RADPLAY: a pagina 2 (8000h-BFFFh) e a janela da mapper: nada nosso pode morar la (codigo, dados, buffer)
    if ($msx -and $de -gt 0x8000) { throw ("dados terminam em {0:X4}h: invadem a pagina 2 (janela da mapper em 8000h). Reduza BUFSIZE em main.c." -f $de) }
}
} finally { Pop-Location }

