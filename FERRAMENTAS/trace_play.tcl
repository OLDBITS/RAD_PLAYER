# trace_play.tcl - breakpoints em timer_install / timer_remove / isr_entry / play_tick: contagem por segundo emulado e H.TIMI na entrada de install.
# env: NOME + A_INSTALL A_REMOVE A_ISR A_TICK A_CHAIN (hex do mapa)
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
set rad $::env(NOME)
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
proc mem5 {a} { set s {}; for {set i 0} {$i < 5} {incr i} { append s [format %02X [debug read memory [expr {$a + $i}]]] }; return $s }
set ::ev {}
set ::cnt_isr 0; set ::cnt_tick 0
proc ev {txt} { if {[llength $::ev] < 40} { lappend ::ev [format "%.3f %s" [machine_info time] $txt] } }
proc go {} {
    global base rad
    set ::throttle off
    set log [open $base/out/trace_play.txt w]; fconfigure $log -buffering line
    catch {diskmanipulator mkdir hda1 /RADTEST}
    diskmanipulator chdir hda1 /RADTEST
    catch {diskmanipulator delete hda1 PLAYTEST.COM}
    catch {diskmanipulator delete hda1 $rad.RAD}
    diskmanipulator import hda1 $base/build/PLAYTEST.COM
    diskmanipulator import hda1 $base/test/rad/$rad.RAD
    reset; w 30
    type_via_keybuf "cd \\radtest\r"; w 3
    debug set_bp 0x$::env(A_INSTALL) {} {ev "INSTALL H.TIMI=[mem5 0xFD9F] SP=[format %04X [reg sp]]"}
    debug set_bp 0x$::env(A_REMOVE)  {} {ev "REMOVE  H.TIMI=[mem5 0xFD9F] chain=[mem5 0x$::env(A_CHAIN)]"}
    debug set_bp 0x$::env(A_ISR)     {} {incr ::cnt_isr}
    debug set_bp 0x$::env(A_TICK)    {} {incr ::cnt_tick}
    type_via_keybuf "playtest $rad.rad\r"
    set t0 0
    for {set s 0} {$s < 14} {incr s} {
        set a $::cnt_isr; set b $::cnt_tick
        w 1
        puts $log [format "t=%5.2f  isr/s=%5d  play_tick/s=%5d  H.TIMI=%s chain=%s" [machine_info time] [expr {$::cnt_isr - $a}] [expr {$::cnt_tick - $b}] [mem5 0xFD9F] [mem5 0x$::env(A_CHAIN)]]
    }
    puts $log "--- eventos"; foreach e $::ev { puts $log $e }
    close $log
    set d [open $base/out/trace_play.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
