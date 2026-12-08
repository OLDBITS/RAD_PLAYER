# radgfx_loader.tcl - testa o LOADER do RADGFX no openMSX: abre sem argumento, navega, toca, volta ao LOADER (TAB), troca de musica, sai.
# Capturas de tela (screenshot; get_screen nao funciona em SCREEN 7) em out\ld_*.png; escritas FM em out\ld_fm.txt (para ver a musica tocando/trocando).
# Pasta de teste \RADTEST: RADGFX.COM/.HI/.UI, alguns .RAD (KABOOM, HILLZONE, 8LAME), CYBERNET.RAD (v2.1: nao toca), BADSIG.RAD (invalido) e a subpasta SUB com PEVIL.RAD.
# env: SEQ = lista de passos (ver o switch); sem SEQ roda o roteiro padrao.
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
set ::nwr 0
proc key {row mask {hold 0.15}} { keymatrixdown $row $mask; w $hold; keymatrixup $row $mask; w 0.35 }
proc shot {name} { set ::throttle on; w 1.5; screenshot $::base/out/ld_$name.png; set ::throttle off; w 0.2 }
proc go {} {
    global base
    set ::throttle off
    catch {diskmanipulator mkdir hda1 /LDTEST}
    diskmanipulator chdir hda1 /LDTEST
    foreach f {RADGFX.COM RADGFX.HI RADGFX.UI KABOOM.RAD HILLZONE.RAD 8LAME.RAD CYBERNET.RAD BADSIG.RAD} { catch {diskmanipulator delete hda1 $f} }   ;# pasta propria deste teste: so o necessario
    diskmanipulator import hda1 $base/build/RADGFX.COM; diskmanipulator import hda1 $base/build/RADGFX.HI; diskmanipulator import hda1 $base/build/RADGFX.UI
    foreach f {KABOOM HILLZONE 8LAME} { diskmanipulator import hda1 $base/test/rad/$f.RAD }
    diskmanipulator import hda1 $base/test/hd_stage/CYBERNET.RAD
    diskmanipulator import hda1 $base/test/rad_neg/BADSIG.RAD
    catch {diskmanipulator mkdir hda1 /LDTEST/SUB}
    diskmanipulator chdir hda1 /LDTEST/SUB
    catch {diskmanipulator delete hda1 PEVIL.RAD}
    diskmanipulator import hda1 $base/test/rad/PEVIL.RAD
    diskmanipulator chdir hda1 /LDTEST
    reset; w 30
    type_via_keybuf "cd \\ldtest\r"; w 3
    debug set_watchpoint write_io 0xC5 {} {incr ::nwr}
    type_via_keybuf "radgfx\r"
    w 8                                   ;# RADGFX.HI + RADGFX.UI (2 paginas, ~3,3 s) + leitura da pasta
    shot 1_loader
    key 8 0x40                            ;# DOWN
    key 8 0x40
    key 8 0x40
    shot 2_desce
    # a lista (ordenada): .. , SUB, 8LAME, BADSIG, CYBERNET, HILLZONE, KABOOM  -> o cursor esta no 4o item (BADSIG.RAD): invalido
    key 8 0x40                            ;# CYBERNET (v2.1)
    w 1.5; shot 3_v21
    key 8 0x40                            ;# HILLZONE
    key 8 0x40                            ;# KABOOM
    w 1.5
    set ::nwr 0
    key 7 0x80                            ;# RET -> carrega e toca
    w 6
    set n1 $::nwr
    shot 4_player
    key 7 0x08                            ;# TAB -> LOADER com a musica tocando
    w 3
    set n2 $::nwr
    shot 5_loader_tocando
    key 7 0x04                            ;# ESC -> volta ao PLAYER
    w 2
    shot 6_player_de_volta
    key 7 0x08                            ;# TAB
    w 2
    key 8 0x40; key 8 0x40; key 8 0x40; key 8 0x40; key 8 0x40    ;# DOWN x5 -> HILLZONE (o LOADER reabre na primeira linha: "..")
    set ::nwr 0
    key 7 0x80                            ;# RET -> troca de musica
    w 6
    set n3 $::nwr
    shot 7_outra_musica
    set o [open $base/out/ld_fm.txt w]
    puts $o "escritas FM: 1a musica (6 s) = $n1; durante o LOADER (3 s) = [expr {$n2 - $n1}] (acumulado $n2); 2a musica (6 s) = $n3"
    close $o
    key 7 0x04                            ;# ESC (sai)
    w 3
    shot 8_saiu
    type_via_keybuf "ver\r"; w 2
    set o [open $base/out/ld_dos.txt w]
    foreach l [split [get_screen] "\n"] { if {[string trim $l] ne ""} { puts $o [string trim $l] } }
    close $o
    set d [open $base/out/ld.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
