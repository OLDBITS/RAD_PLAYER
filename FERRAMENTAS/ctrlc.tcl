# ctrlc.tcl - toca, pressiona CTRL+C no teclado do MSX e grava o audio DEPOIS: o chip tem de ficar mudo e o DOS tem de voltar ao prompt.
# env: PROG NOME TAG   (build normal: _DIRIO devolve 03h -> saida limpa; build -DSTATUS_LINE: _CONOUT detecta Ctrl-C -> abort -> _DEFAB)
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
set rad $::env(NOME); set tag $::env(TAG)
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
proc go {} {
    global base rad tag
    set ::throttle off
    catch {diskmanipulator mkdir hda1 /RADTEST}
    diskmanipulator chdir hda1 /RADTEST
    catch {diskmanipulator delete hda1 PLAYTEST.COM}; catch {diskmanipulator delete hda1 RADPLAY.COM}   ;# import NAO sobrescreve: apagar antes
    catch {diskmanipulator delete hda1 $rad.RAD}
    diskmanipulator import hda1 $::env(PROG)
    diskmanipulator import hda1 $base/test/rad/$rad.RAD
    reset; w 30
    type_via_keybuf "cd \\radtest\r"; w 3
    type_via_keybuf "cls\r"; w 1
    type_via_keybuf "[expr {[info exists ::env(CMD)] ? $::env(CMD) : "playtest"}] $rad.rad\r"
    set t 0; while {$t < 400 && ![string match "*ESC*" [get_screen]]} { w 0.1; incr t }
    w 4
    record start -audioonly $base/out/${tag}_before.wav
    w 1; record stop
    keymatrixdown 6 0x02; keymatrixdown 3 0x01; w 0.4; keymatrixup 3 0x01; keymatrixup 6 0x02; w 1.5
    record start -audioonly $base/out/${tag}_after.wav
    w 2; record stop
    set o [open $base/out/${tag}_screen.txt w]; foreach l [split [get_screen] "\n"] { if {[string trim $l] ne ""} { puts $o [string trim $l] } }; close $o
    set d [open $base/out/$tag.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
