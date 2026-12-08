# radgfx_f5b.tcl - ajuste #71 (cenario 2): F5 mute, depois F4 (proxima musica, com modo SEQ), depois F5 de novo.
# Cenario 3 (no fim): F5 mute, TAB (LOADER), ESC (volta), F5 de novo.
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
proc key {row mask {hold 0.15}} { keymatrixdown $row $mask; w $hold; keymatrixup $row $mask; w 0.5 }
proc shot {name} { set ::throttle on; w 1.5; screenshot $::base/out/f5b_$name.png; set ::throttle off; w 0.2 }
proc go {} {
    global base
    set ::throttle off
    catch {diskmanipulator mkdir hda1 /MTEST}
    diskmanipulator chdir hda1 /MTEST
    foreach f {RADGFX.COM RADGFX.HI RADGFX.UI ELOU.RAD HILLZONE.RAD KABOOM.RAD} { catch {diskmanipulator delete hda1 $f} }
    foreach f {RADGFX.COM RADGFX.HI RADGFX.UI} { diskmanipulator import hda1 $base/build/$f }
    foreach f {ELOU HILLZONE KABOOM} { diskmanipulator import hda1 $base/test/hd_stage/$f.RAD }
    reset; w 30
    type_via_keybuf "cd \\mtest\r"; w 3
    type_via_keybuf "radgfx elou\r"; w 12
    key 7 0x08; w 2; key 4 0x04; w 1; key 7 0x04; w 3   ;# TAB, M (SEQ), ESC
    key 7 0x02; w 2; shot 1_mute_seq
    key 7 0x01; w 12; shot 2_F4_mudo
    key 7 0x02; w 2; shot 3_F5_desliga
    key 7 0x08; w 3; shot 4_TAB_loader
    key 7 0x04; w 3; key 7 0x02; w 2; shot 5_ESC_F5_liga
    set d [open $base/out/f5b.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
