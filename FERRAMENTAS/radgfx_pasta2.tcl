# radgfx_pasta2.tcl - diagnostico #73: "radgfx" sem arquivo em \MTEST (com ELOU) e depois em \MTEST\SUB (sem musica). Captura cada uma.
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
proc go {} {
    global base
    set ::throttle on
    catch {diskmanipulator mkdir hda1 /MTEST}
    catch {diskmanipulator mkdir hda1 /MTEST/SUB}
    diskmanipulator chdir hda1 /MTEST
    foreach f {RADGFX.COM RADGFX.HI RADGFX.UI} { catch {diskmanipulator delete hda1 $f} }
    foreach f {RADGFX.COM RADGFX.HI RADGFX.UI} { diskmanipulator import hda1 $base/build/$f }
    diskmanipulator import hda1 $base/test/hd_stage/ELOU.RAD
    reset; w 30
    type_via_keybuf "cd \\mtest\r"; w 3
    type_via_keybuf "radgfx\r"; w 15
    screenshot $base/out/pasta2_a_mtest.png
    type_via_keybuf "\x03"; w 1
    type_via_keybuf "y"; w 4
    type_via_keybuf "cd \\mtest\\sub\r"; w 3
    type_via_keybuf "radgfx\r"; w 15
    screenshot $base/out/pasta2_b_sub.png
    set d [open $base/out/pasta2.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
