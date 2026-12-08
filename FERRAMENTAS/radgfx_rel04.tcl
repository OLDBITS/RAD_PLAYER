# radgfx_rel.tcl - capturas da release: PLAYER (modo SEQ), ajuda F1, LOADER.
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
proc key {row mask {hold 0.15}} { keymatrixdown $row $mask; w $hold; keymatrixup $row $mask; w 0.5 }
proc shot {name} { set ::throttle on; w 1.5; screenshot $::base/out/rel_$name.png; set ::throttle off; w 0.2 }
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
    type_via_keybuf "radgfx hillzone\r"; w 12
    key 7 0x08; w 4; shot 3_loader                         ;# TAB: LOADER
    key 4 0x04; w 1; shot 3b_loader_modo                   ;# M
    key 7 0x04; w 3; shot 1_player_seq                     ;# ESC: PLAYER
    key 6 0x20; w 8; shot 2_ajuda; key 7 0x04; w 3; type_via_keybuf "n"; w 2; shot 4_pergunta_cancelada; key 7 0x04; w 2; type_via_keybuf "s"; w 4
    set d [open $base/out/rel.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe