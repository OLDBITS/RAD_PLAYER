# radgfx_f34.tcl - ajuste #64: F3/F4 anterior/proxima. Sem modo: sem efeito; SEQ: ordem da lista; SHUF: F3 volta a anterior.
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
proc key {row mask {hold 0.15}} { keymatrixdown $row $mask; w $hold; keymatrixup $row $mask; w 0.5 }
proc shot {name} { set ::throttle on; w 1.5; screenshot $::base/out/f34_$name.png; set ::throttle off; w 0.2 }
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
    key 7 0x01; w 2; shot 1_F4_sem_modo                  ;# F4 sem modo: continua HILLZONE
    key 7 0x08; w 2; key 4 0x04; w 1; key 7 0x04; w 3    ;# TAB, M (SEQ), ESC
    shot 2_seq
    key 7 0x01; w 12; shot 3_F4_seq                       ;# proxima: KABOOM
    key 6 0x80; w 12; shot 4_F3_seq                       ;# anterior: HILLZONE
    key 7 0x08; w 2; key 4 0x04; w 1; key 7 0x04; w 3    ;# TAB, M (SHUF), ESC
    key 7 0x01; w 12; shot 5_F4_shuf                      ;# sorteia outra
    key 6 0x80; w 12; shot 6_F3_shuf                      ;# volta a anterior (HILLZONE)
    set d [open $base/out/f34.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe