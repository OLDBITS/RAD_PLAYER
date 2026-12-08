# radgfx_modes.tcl - RADGFX 0.3: PHASE=pause (musica pausa no LOADER) | seq | shuf | lat (latencia da seta no LOADER). env: PHASE SRC (pasta dos binarios; padrao build)
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
set phase $::env(PHASE); set src [expr {[info exists ::env(SRC)] ? $::env(SRC) : "build"}]
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
proc key {row mask {hold 0.12}} { keymatrixdown $row $mask; w $hold; keymatrixup $row $mask; w 0.4 }
proc shot {name} { set ::throttle on; w 1.5; screenshot $::base/out/md_${::phase}_$name.png; set ::throttle off; w 0.2 }
set ::nwr 0; set ::lastreg 0; set ::keyon 0
proc go {} {
    global base phase src
    set ::throttle off
    catch {diskmanipulator mkdir hda1 /MTEST}
    diskmanipulator chdir hda1 /MTEST
    foreach f {RADGFX.COM RADGFX.HI RADGFX.UI ELOU.RAD HILLZONE.RAD KABOOM.RAD} { catch {diskmanipulator delete hda1 $f} }
    foreach f {RADGFX.COM RADGFX.HI RADGFX.UI} { diskmanipulator import hda1 $base/$src/$f }
    foreach f {ELOU HILLZONE KABOOM} { diskmanipulator import hda1 $base/test/hd_stage/$f.RAD }
    reset; w 30
    type_via_keybuf "cd \\mtest\r"; w 3
    debug set_watchpoint write_io 0xC4 {} {set ::lastreg $::wp_last_value}
    debug set_watchpoint write_io 0xC5 {} {incr ::nwr; if {$::lastreg >= 0xB0 && $::lastreg <= 0xB8 && ($::wp_last_value & 0x20)} { incr ::keyon }}
    set o [open $base/out/md_$phase.txt w]
    if {$phase eq "pause"} {
        type_via_keybuf "radgfx elou\r"; w 12
        shot 1_tocando
        set a0 $::nwr; set k0 $::keyon; w 2; set a1 $::nwr; set k1 $::keyon
        key 7 0x08; w 2                                  ;# TAB -> LOADER (pausa)
        set b0 $::nwr; set kb0 $::keyon; w 3; set b1 $::nwr; set kb1 $::keyon
        shot 2_loader
        key 7 0x04; w 3                                  ;# ESC -> volta
        set c0 $::nwr; set kc0 $::keyon; w 3; set c1 $::nwr; set kc1 $::keyon
        shot 3_voltou
        puts $o "tocando 2 s: escritas [expr {$a1-$a0}], key-ons [expr {$k1-$k0}] | no LOADER (3 s): escritas [expr {$b1-$b0}], key-ons [expr {$kb1-$kb0}] | de volta (3 s): escritas [expr {$c1-$c0}], key-ons [expr {$kc1-$kc0}]"
    } elseif {$phase eq "seq" || $phase eq "shuf"} {
        type_via_keybuf "radgfx elou\r"; w 12
        key 7 0x08; w 2                                  ;# TAB
        key 4 0x04                                       ;# M (matriz linha 4, bit 2): NONE -> SEQ
        if {$phase eq "shuf"} { key 4 0x04 }             ;# M de novo: SEQ -> SHUF
        w 1
        shot 1_loader_modo
        key 7 0x04; w 3                                  ;# ESC volta
        shot 2_player_modo
        puts $o "modo definido; esperando o fim da musica (84 s)"
        for {set i 0} {$i < 18} {incr i} { w 6 }         ;# ~108 s
        shot 3_depois_do_fim
    } else {
        type_via_keybuf "radgfx elou\r"; w 12
        key 7 0x08; w 6                                  ;# TAB; lista pronta
        set row 1
        for {set n 0} {$n < 3} {incr n} {
            set y [expr {40 + 9 * $row + 2}]
            set addr [expr {0x10000 + $y * 256 + 120}]
            set t0 [machine_info time]
            keymatrixdown 8 0x40; w 0.04; keymatrixup 8 0x40
            set tt 0
            while {$tt < 400 && [debug read "VRAM" $addr] != 0x55} { w 0.005; incr tt }
            set t1 [machine_info time]
            puts $o "seta baixo #[expr {$n+1}]: barra da selecao pintada apos [format %.0f [expr {($t1 - $t0) * 1000}]] ms (emulados)"
            incr row
            w 1.0
        }
    }
    close $o
    set d [open $base/out/md_$phase.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
