# radgfx_s7.tcl - RADGFX em SCREEN 7: importa RADGFX.COM, RADGFX.UI e um .RAD, toca, tira capturas de tela (screenshot; get_screen trava em SCREEN 7),
# captura as escritas no FM (C4h/C5h -> out\cap_<NOME>.txt), sai com ESC, confere a tela de texto e o DOS depois.
# env: NOME (sem extensao, em test\rad), OPCOES (ex. /T), TAG (prefixo das saidas), SEMUI=1 (nao importa o RADGFX.UI: testa o aviso)
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
set rad $::env(NOME); set tag $::env(TAG)
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
set ::cap {}
proc go {} {
    global base rad tag
    set ::throttle off
    catch {diskmanipulator mkdir hda1 /RADTEST}
    diskmanipulator chdir hda1 /RADTEST
    foreach f [list RADGFX.COM RADGFX.HI RADGFX.UI $rad.RAD] { catch {diskmanipulator delete hda1 $f} }
    diskmanipulator import hda1 $base/build/RADGFX.COM; diskmanipulator import hda1 $base/build/RADGFX.HI
    if {![info exists ::env(SEMUI)] || $::env(SEMUI) != 1} { diskmanipulator import hda1 $base/build/RADGFX.UI }
    diskmanipulator import hda1 $base/test/rad/$rad.RAD
    reset; w 30
    type_via_keybuf "cd \\radtest\r"; w 3
    debug set_watchpoint write_io 0xC4 {} {lappend ::cap [format "A %02X" $::wp_last_value]}
    debug set_watchpoint write_io 0xC5 {} {lappend ::cap [format "D %02X" $::wp_last_value]}
    type_via_keybuf "radgfx $rad [expr {[info exists ::env(OPCOES)] ? $::env(OPCOES) : {}}]\r"
    w 12                                  ;# carga do RADGFX.UI (~1,6 s) e musica (~9 s: o modelo cobre 445 ticks)
    set ::throttle on; w 3                ;# velocidade real: o screenshot pega um quadro atual
    screenshot $base/out/${tag}_tocando.png
    if {[info exists ::env(F4)]} {                       ;# F4 (matriz: linha 7, bit 0) = proximo canal; depois F3 (linha 6, bit 7) = canal anterior
        keymatrixdown 7 0x01; w 0.3; keymatrixup 7 0x01; w 1; screenshot $base/out/${tag}_f4.png
        keymatrixdown 7 0x01; w 0.3; keymatrixup 7 0x01; w 1; screenshot $base/out/${tag}_f4b.png
    }
    w 1
    set ::throttle off; w 4
    keymatrixdown 7 0x04; w 0.3; keymatrixup 7 0x04     ;# ESC
    w 3
    set o [open $base/out/cap_$rad.txt w]; foreach l $::cap { puts $o $l }; close $o
    set ::throttle on; w 2
    screenshot $base/out/${tag}_depois_esc.png
    set ::throttle off
    type_via_keybuf "ver\r"; w 2
    set o [open $base/out/${tag}_dos.txt w]
    foreach l [split [get_screen] "\n"] { if {[string trim $l] ne ""} { puts $o [string trim $l] } }
    close $o
    set d [open $base/out/$tag.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe


