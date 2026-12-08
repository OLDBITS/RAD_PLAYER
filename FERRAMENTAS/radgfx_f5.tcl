# radgfx_f5.tcl - ajuste #71: F5 MUTE no PLAYER. F5 = linha 7 mascara 0x02. Liga, mute, desliga; tela mostra MUTED.
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
proc key {row mask {hold 0.15}} { keymatrixdown $row $mask; w $hold; keymatrixup $row $mask; w 0.5 }
proc shot {name} { set ::throttle on; w 1.5; screenshot $::base/out/f5_$name.png; set ::throttle off; w 0.2 }
proc go {} {
    global base
    set ::throttle off
    catch {diskmanipulator mkdir hda1 /MTEST}
    diskmanipulator chdir hda1 /MTEST
    foreach f {RADGFX.COM RADGFX.HI RADGFX.UI ELOU.RAD} { catch {diskmanipulator delete hda1 $f} }
    foreach f {RADGFX.COM RADGFX.HI RADGFX.UI} { diskmanipulator import hda1 $base/build/$f }
    diskmanipulator import hda1 $base/test/hd_stage/ELOU.RAD
    reset; w 30
    type_via_keybuf "cd \\mtest\r"; w 3
    type_via_keybuf "radgfx elou\r"; w 12
    shot 1_antes
    key 7 0x02; w 2; shot 2_F5_liga
    key 7 0x02; w 2; shot 3_F5_desliga
    set d [open $base/out/f5.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
