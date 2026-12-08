# radgfx_pausa_tela.tcl - diagnostico #72: tela depois de F2 (PAUSED) e som por janela.
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
proc key {row mask {hold 0.15}} { keymatrixdown $row $mask; w $hold; keymatrixup $row $mask; w 0.5 }
proc go {} {
    global base
    set ::throttle on
    catch {diskmanipulator mkdir hda1 /MTEST}
    diskmanipulator chdir hda1 /MTEST
    foreach f {RADGFX.COM RADGFX.HI RADGFX.UI ELOU.RAD} { catch {diskmanipulator delete hda1 $f} }
    foreach f {RADGFX.COM RADGFX.HI RADGFX.UI} { diskmanipulator import hda1 $base/build/$f }
    diskmanipulator import hda1 $base/test/hd_stage/ELOU.RAD
    reset; w 30
    type_via_keybuf "cd \\mtest\r"; w 3
    type_via_keybuf "radgfx elou\r"; w 12
    key 6 0x20; w 2
    screenshot $base/out/pausa_tela.png
    set d [open $base/out/pausa.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
