# radgfx_nav.tcl - navegacao do LOADER: RET em "..", paginacao (LEFT/RIGHT), BS, entrar numa subpasta (SUB) e voltar, tecla de unidade invalida (B).
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
proc key {row mask {hold 0.15}} { keymatrixdown $row $mask; w $hold; keymatrixup $row $mask; w 0.4 }
proc shot {name} { set ::throttle on; w 1.5; screenshot $::base/out/nav_$name.png; set ::throttle off; w 0.2 }
proc go {} {
    global base
    set ::throttle off
    catch {diskmanipulator mkdir hda1 /LDTEST}
    diskmanipulator chdir hda1 /LDTEST
    foreach f {RADGFX.COM RADGFX.HI RADGFX.UI KABOOM.RAD HILLZONE.RAD 8LAME.RAD CYBERNET.RAD BADSIG.RAD} { catch {diskmanipulator delete hda1 $f} }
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
    type_via_keybuf "radgfx\r"
    w 8
    key 8 0x40                            ;# DOWN -> SUB
    key 7 0x80; w 2; shot 1_dentro_SUB    ;# RET entra em SUB
    key 7 0x20; w 2; shot 2_voltou        ;# BS volta para \LDTEST
    key 7 0x80                            ;# RET em ".." -> raiz do HD
    w 2; shot 3_raiz
    key 8 0x80; w 2; shot 4_pagina_seguinte   ;# RIGHT = pagina seguinte
    key 8 0x10; w 2; shot 5_pagina_anterior   ;# LEFT = pagina anterior
    type_via_keybuf "b"; w 2; shot 6_unidade_B    ;# unidade B inexistente
    key 7 0x04; w 3                       ;# ESC (sem musica: sai)
    type_via_keybuf "ver\r"; w 2
    set o [open $base/out/nav_dos.txt w]
    foreach l [split [get_screen] "\n"] { if {[string trim $l] ne ""} { puts $o [string trim $l] } }
    close $o
    set d [open $base/out/nav.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
