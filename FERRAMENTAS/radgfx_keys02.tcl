# radgfx_keys02.tcl - RADGFX 0.2: tela, F1 (ajuda), F2 (pausa), F5 (mudo), LOADER (unidades, credito). Screenshots em out\k2_*.png; contagens em out\k2_fm.txt.
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
proc key {row mask {hold 0.15}} { keymatrixdown $row $mask; w $hold; keymatrixup $row $mask; w 0.5 }
proc shot {name} { set ::throttle on; w 1.5; screenshot $::base/out/k2_$name.png; set ::throttle off; w 0.2 }
set ::nwr 0; set ::lastreg 0; set ::keyon 0; set ::kcount 0
proc go {} {
    global base
    set ::throttle off
    catch {diskmanipulator mkdir hda1 /K2TEST}
    diskmanipulator chdir hda1 /K2TEST
    foreach f {RADGFX.COM RADGFX.HI RADGFX.UI HILLZONE.RAD KABOOM.RAD} { catch {diskmanipulator delete hda1 $f} }
    diskmanipulator import hda1 $base/build/RADGFX.COM; diskmanipulator import hda1 $base/build/RADGFX.HI; diskmanipulator import hda1 $base/build/RADGFX.UI
    foreach f {HILLZONE KABOOM} { diskmanipulator import hda1 $base/test/rad/$f.RAD }
    reset; w 30
    type_via_keybuf "cd \\k2test\r"; w 3
    debug set_watchpoint write_io 0xC4 {} {set ::lastreg $::wp_last_value}
    debug set_watchpoint write_io 0xC5 {} {incr ::nwr; if {$::lastreg >= 0xB0 && $::lastreg <= 0xB8 && ($::wp_last_value & 0x20)} { incr ::keyon }}
    type_via_keybuf "radgfx hillzone\r"
    w 12
    shot 1_player
    key 6 0x20; w 4; shot 2_ajuda               ;# F1 abre a ajuda
    key 6 0x20; w 6; shot 3_ajuda_fechada       ;# F1 fecha: rotulos de volta
    set a0 $::nwr; w 2; set a1 $::nwr
    key 6 0x40; w 1                              ;# F2 pausa
    set p0 $::nwr; w 2; set p1 $::nwr
    shot 4_pausa
    key 6 0x40; w 1                              ;# F2 volta
    set r0 $::nwr; w 2; set r1 $::nwr
    set k0 $::keyon; w 3; set k1 $::keyon        ;# key-ons em 3 s tocando normal
    key 7 0x02; w 1                              ;# F5 mudo
    set m0 $::keyon; set mw0 $::nwr; w 4; set m1 $::keyon; set mw1 $::nwr
    shot 5_mudo
    key 7 0x02; w 3                              ;# F5 desliga o mudo
    set u0 $::keyon; w 3; set u1 $::keyon
    key 7 0x08; w 3                              ;# TAB: LOADER
    shot 6_loader
    key 7 0x04; w 2                              ;# ESC volta
    key 7 0x04; w 3                              ;# ESC sai
    set o [open $base/out/k2_fm.txt w]
    puts $o "tocando: [expr {$a1 - $a0}] escritas FM em 2 s | PAUSA: [expr {$p1 - $p0}] em 2 s | de volta: [expr {$r1 - $r0}] em 2 s"
    puts $o "key-ons (B0-B8 com bit 5) em 3 s tocando: [expr {$k1 - $k0}] | MUDO: key-ons em 4 s = [expr {$m1 - $m0}] (escritas FM no mudo em 4 s: [expr {$mw1 - $mw0}]) | mudo desligado: key-ons em 3 s = [expr {$u1 - $u0}]"
    close $o
    set d [open $base/out/k2.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
