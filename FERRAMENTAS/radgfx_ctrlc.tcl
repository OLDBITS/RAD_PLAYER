# radgfx_ctrlc.tcl - #69 (medicao): Ctrl-C na PLAYER e na LOADER. Captura a tela logo depois (sem get_screen: SCREEN 7).
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
proc ctrlc {} { keymatrixdown 6 0x02; keymatrixdown 3 0x01; w 0.4; keymatrixup 3 0x01; keymatrixup 6 0x02; w 0.5 }
proc shot {name} { set ::throttle on; w 1.5; screenshot $::base/out/cc_$name.png; set ::throttle off; w 0.2 }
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
    ctrlc; shot 1_player
    type_via_keybuf "cls\r"; w 2
    type_via_keybuf "radgfx\r"; w 10
    ctrlc; shot 2_loader
    set d [open $base/out/cc.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe