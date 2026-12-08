# radplay_tela.tcl - roda RADPLAY num arquivo e salva a tela do MSX (texto) em varios instantes; opcional "mode 80".
# env: PROG (caminho .COM, barras normais) NOME (.RAD sem extensao, em test\rad, ou "-" para sem argumento) COLS (40|80) TAG
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
set rad $::env(NOME); set cols $::env(COLS); set tag $::env(TAG)
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
proc dump {nome} {
    global base tag
    set o [open $base/out/${tag}_$nome.txt w]
    set n 0; foreach l [split [get_screen] "\n"] { puts $o [format "%2d|%s|" $n $l]; incr n }
    close $o
}
proc go {} {
    global base rad cols tag
    set ::throttle off
    catch {diskmanipulator mkdir hda1 /RADTEST}
    diskmanipulator chdir hda1 /RADTEST
    catch {diskmanipulator delete hda1 RADPLAY.COM}
    diskmanipulator import hda1 $::env(PROG)
    foreach f [glob -nocomplain -tails -directory $base/test/rad *.RAD] { catch {diskmanipulator delete hda1 $f}; diskmanipulator import hda1 $base/test/rad/$f }
    foreach f [glob -nocomplain -tails -directory $base/test/rad_neg *.RAD] { catch {diskmanipulator delete hda1 $f}; diskmanipulator import hda1 $base/test/rad_neg/$f }
    foreach f [glob -nocomplain -tails -directory $base/test/rad_big *.RAD] { catch {diskmanipulator delete hda1 $f}; diskmanipulator import hda1 $base/test/rad_big/$f }
    reset; w 30
    type_via_keybuf "cd \\radtest\r"; w 3
    if {$cols == 80} { type_via_keybuf "mode 80\r"; w 3 }
    if {$cols == 40} { type_via_keybuf "mode 40\r"; w 3 }
    type_via_keybuf "cls\r"; w 1
    if {$rad eq "-"} { type_via_keybuf "radplay\r"; w 4; dump fim; set d [open $base/out/$tag.done w]; puts $d ok; close $d; exit }
    type_via_keybuf "radplay $rad.rad [expr {[info exists ::env(OPCOES)] ? $::env(OPCOES) : {}}]\r"
    set t 0; while {$t < 400 && ![string match "*ESC*" [get_screen]] && ![string match "*RADPLAY:*" [get_screen]]} { w 0.1; incr t }
    w 2;  dump t2
    w 4;  dump t6
    keymatrixdown 7 0x04; w 0.3; keymatrixup 7 0x04; w 2
    dump depois_esc
    # o DOS continua vivo? (a pagina 2 original tem de ter voltado): comandos do DOS depois da saida, e uma 2a execucao
    type_via_keybuf "ver\r"; w 2
    dump dos_vivo
    if {[info exists ::env(SEGUNDA)] && $::env(SEGUNDA) == 1} {
        type_via_keybuf "cls\r"; w 1
        type_via_keybuf "radplay $rad.rad $::env(OPCOES)\r"
        set t 0; while {$t < 400 && ![string match "*ESC*" [get_screen]] && ![string match "*RADPLAY:*" [get_screen]]} { w 0.1; incr t }
        w 2; dump segunda
        keymatrixdown 7 0x04; w 0.3; keymatrixup 7 0x04; w 2
    }
    set d [open $base/out/$tag.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
