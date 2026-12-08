# radgfx_esc.tcl - ajuste #68: ESC no PLAYER pergunta "Quit? (S/N)"; outra tecla volta; S sai. Teclas por buffer (type_via_keybuf), sem matriz.
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
proc key {row mask {hold 0.15}} { keymatrixdown $row $mask; w $hold; keymatrixup $row $mask; w 0.5 }
proc shot {name} { set ::throttle on; w 1.5; screenshot $::base/out/esc_$name.png; set ::throttle off; w 0.2 }
proc go {} {
    global base
    set ::throttle off
    catch {diskmanipulator mkdir hda1 /MTEST}
    diskmanipulator chdir hda1 /MTEST
    foreach f {RADGFX.COM RADGFX.HI RADGFX.UI HILLZONE.RAD} { catch {diskmanipulator delete hda1 $f} }
    foreach f {RADGFX.COM RADGFX.HI RADGFX.UI} { diskmanipulator import hda1 $base/build/$f }
    diskmanipulator import hda1 $base/test/hd_stage/HILLZONE.RAD
    reset; w 30
    type_via_keybuf "cd \\mtest\r"; w 3
    type_via_keybuf "radgfx hillzone\r"; w 12
    key 7 0x04; w 1.5; shot 1_pergunta                     ;# ESC: pergunta
    type_via_keybuf "n"; w 2; shot 2_N_volta               ;# outra tecla: volta
    key 7 0x04; w 1.5                                      ;# ESC de novo: pergunta
    type_via_keybuf "s"; w 4; set ::throttle on; w 1; screenshot $::base/out/esc_3_S_sai.png; set ::throttle off
    set ::throttle on; w 1
    set d [open $base/out/esc.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe