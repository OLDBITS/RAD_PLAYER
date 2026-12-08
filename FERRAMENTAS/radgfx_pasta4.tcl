# radgfx_pasta4.tcl - controle: binarios da R04_0.4 (antes do #73) partindo de \MTEST\SUB (com ELOU). Diz se o aborto e antigo.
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
    foreach f {RADGFX.COM RADGFX.HI RADGFX.UI} { diskmanipulator import hda1 $base/RELEASES/R04_0.4/$f }
    catch {diskmanipulator delete hda1 ELOU.RAD}
    diskmanipulator import hda1 $base/test/hd_stage/ELOU.RAD
    reset; w 30
    type_via_keybuf "cd \\mtest\r"; w 3
    type_via_keybuf "copy elou.rad sub\r"; w 4
    type_via_keybuf "cd \\mtest\\sub\r"; w 3
    type_via_keybuf "radgfx\r"; w 15
    screenshot $base/out/pasta4_r04_sub.png
    set d [open $base/out/pasta4.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
