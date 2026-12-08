# radplay_chars.tcl - confere os BYTES gravados na tabela de nomes (linhas 10 e 16, barras) e tira um screenshot. env: COLS
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
set cols $::env(COLS)
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
proc go {} {
    global base cols
    set ::throttle off
    catch {diskmanipulator mkdir hda1 /KTEST}
    diskmanipulator chdir hda1 /KTEST
    foreach f {RADPLAY.COM HILLZONE.RAD} { catch {diskmanipulator delete hda1 $f} }
    diskmanipulator import hda1 $base/build/RADPLAY.COM; diskmanipulator import hda1 $base/test/rad/HILLZONE.RAD
    reset; w 30
    type_via_keybuf "cd \\ktest\r"; w 3
    if {$cols == 80} { type_via_keybuf "mode 80\r"; w 3 }
    if {$cols == 40} { type_via_keybuf "mode 40\r"; w 3 }
    type_via_keybuf "cls\r"; w 1
    type_via_keybuf "radplay hillzone.rad\r"
    set t 0; while {$t < 400 && ![string match "*ESC*" [get_screen]]} { w 0.1; incr t }
    w 5
    set W [expr {$cols == 80 ? 80 : 40}]
    set o [open $base/out/chars_$cols.txt w]
    foreach r {10 12 16} {
        set s ""; for {set c 0} {$c < $W} {incr c} { append s [format %02X [debug read "physical VRAM" [expr {$r * $W + $c}]]] " " }
        puts $o "linha $r: $s"
    }
    close $o
    set ::throttle on; w 2; screenshot $base/out/chars_$cols.png; set ::throttle off
    keymatrixdown 7 0x04; w 0.3; keymatrixup 7 0x04; w 2
    set d [open $base/out/chars.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
