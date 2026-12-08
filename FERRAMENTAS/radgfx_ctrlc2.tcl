# radgfx_ctrlc2.tcl - #69: Ctrl-C (PLAYER e LOADER) pergunta "Quit? (S/N)"; outra tecla cancela; S sai.
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
proc ctrlc {} { keymatrixdown 6 0x02; keymatrixdown 3 0x01; w 0.4; keymatrixup 3 0x01; keymatrixup 6 0x02; w 0.6 }
proc shot {name} { set ::throttle on; w 1.5; screenshot $::base/out/c2_$name.png; set ::throttle off; w 0.2 }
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
    ctrlc; shot 1_player_pergunta
    type_via_keybuf "n"; w 2; shot 2_player_cancelou
    ctrlc; w 1
    type_via_keybuf "y"; w 4; shot 3_player_saiu
    type_via_keybuf "cls\r"; w 2
    type_via_keybuf "radgfx\r"; w 10
    ctrlc; shot 4_loader_pergunta
    type_via_keybuf "n"; w 2; shot 5_loader_cancelou
    ctrlc; w 1
    type_via_keybuf "y"; w 4; shot 6_loader_saiu
    set d [open $base/out/c2.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
