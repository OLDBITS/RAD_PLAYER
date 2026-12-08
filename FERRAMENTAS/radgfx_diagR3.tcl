# radgfx_diag.tcl - #69 diagnostico: PLAYER, Ctrl-C e depois ESC (controle), com esperas maiores e capturas em sequencia.
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
proc ctrlc {} { keymatrixdown 6 0x02; keymatrixdown 3 0x01; w 0.5; keymatrixup 3 0x01; keymatrixup 6 0x02; w 1 }
proc shot {name} { set ::throttle on; w 3; screenshot $::base/out/diagR3_$name.png; set ::throttle off; w 0.3 }
proc go {} {
    global base
    set ::throttle off
    catch {diskmanipulator mkdir hda1 /MTEST}
    diskmanipulator chdir hda1 /MTEST
    foreach f {RADGFX.COM RADGFX.HI RADGFX.UI HILLZONE.RAD} { catch {diskmanipulator delete hda1 $f} }
    foreach f {RADGFX.COM RADGFX.HI RADGFX.UI} { diskmanipulator import hda1 $base/RELEASES/R03_0.3/$f }
    diskmanipulator import hda1 $base/test/hd_stage/HILLZONE.RAD
    reset; w 30
    type_via_keybuf "cd \\mtest\r"; w 3
    type_via_keybuf "radgfx hillzone\r"; w 15
    shot 0_antes
    ctrlc; shot 1_depois_ctrlc
    ctrlc; shot 2_depois_ctrlc2
    keymatrixdown 7 0x04; w 0.2; keymatrixup 7 0x04; shot 3_depois_ESC
    set d [open $base/out/diag.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe