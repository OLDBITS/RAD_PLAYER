# radplay_keys.tcl - RADPLAY 0.3: layout (tela de texto), SPACE (pausa), setas (proximo/anterior) e ESC. env: COLS (32|40|80) TAG
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
set cols $::env(COLS); set tag $::env(TAG)
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
proc key {row mask {hold 0.15}} { keymatrixdown $row $mask; w $hold; keymatrixup $row $mask; w 0.5 }
proc dump {nome} { global base tag; set o [open $base/out/${tag}_$nome.txt w]; set n 0; foreach l [split [get_screen] "\n"] { puts $o [format "%2d|%s|" $n $l]; incr n }; close $o }
set ::nwr 0
proc go {} {
    global base cols tag
    set ::throttle off
    catch {diskmanipulator mkdir hda1 /KTEST}
    diskmanipulator chdir hda1 /KTEST
    foreach f {RADPLAY.COM 8LAME.RAD ADITUP_1.RAD HILLZONE.RAD KABOOM.RAD PEVIL.RAD SUBWAVE.RAD TEMP2K.RAD} { catch {diskmanipulator delete hda1 $f} }
    diskmanipulator import hda1 $base/build/RADPLAY.COM
    foreach f {8LAME ADITUP_1 HILLZONE KABOOM PEVIL SUBWAVE TEMP2K} { diskmanipulator import hda1 $base/test/rad/$f.RAD }
    reset; w 30
    type_via_keybuf "cd \\ktest\r"; w 3
    if {$cols == 80} { type_via_keybuf "mode 80\r"; w 3 }
    if {$cols == 40} { type_via_keybuf "mode 40\r"; w 3 }
    type_via_keybuf "cls\r"; w 1
    debug set_watchpoint write_io 0xC5 {} {incr ::nwr}
    type_via_keybuf "radplay hillzone.rad\r"
    set t 0; while {$t < 400 && ![string match "*ESC*" [get_screen]]} { w 0.1; incr t }
    w 4; dump 1_tocando
    set n0 $::nwr; w 2; set n1 $::nwr
    key 8 0x01; w 0.5                         ;# SPACE = pausa
    set p0 $::nwr; w 2; set p1 $::nwr
    dump 2_pausado
    key 8 0x01; w 0.5                         ;# SPACE = volta
    set r0 $::nwr; w 2; set r1 $::nwr
    key 8 0x80; w 9; dump 3_proximo           ;# seta direita: proximo (KABOOM)
    key 8 0x10; w 9; dump 4_anterior          ;# seta esquerda: anterior (HILLZONE)
    key 8 0x10; w 9; dump 5_anterior2         ;# ... ADITUP_1
    key 7 0x04; w 2                           ;# ESC
    type_via_keybuf "ver\r"; w 2; dump 6_dos
    set o [open $base/out/${tag}_fm.txt w]
    puts $o "tocando: [expr {$n1 - $n0}] escritas FM em 2 s | em PAUSA: [expr {$p1 - $p0}] em 2 s | depois de voltar: [expr {$r1 - $r0}] em 2 s"
    close $o
    set d [open $base/out/$tag.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
