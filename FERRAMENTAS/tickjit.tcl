# tickjit.tcl - instante (tempo emulado) de cada chamada a play_tick durante SECS segundos; saida out\jit_<TAG>.txt
# env: PROG NOME SECS TAG A_TICK (hex do mapa)
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
set rad $::env(NOME); set secs $::env(SECS); set tag $::env(TAG)
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
set ::times {}; set ::on 0
proc go {} {
    global base rad secs tag
    set ::throttle off
    catch {diskmanipulator mkdir hda1 /RADTEST}
    diskmanipulator chdir hda1 /RADTEST
    catch {diskmanipulator delete hda1 PLAYTEST.COM}; catch {diskmanipulator delete hda1 RADPLAY.COM}   ;# import NAO sobrescreve: apagar antes
    catch {diskmanipulator delete hda1 $rad.RAD}
    diskmanipulator import hda1 $::env(PROG)
    diskmanipulator import hda1 $base/test/rad/$rad.RAD
    reset; w 30
    type_via_keybuf "cd \\radtest\r"; w 3
    debug set_bp 0x$::env(A_TICK) {} {if {$::on} { lappend ::times [machine_info time] }}
    type_via_keybuf "[expr {[info exists ::env(CMD)] ? $::env(CMD) : "playtest"}] $rad.rad\r"
    set t 0; while {$t < 600 && [llength $::times] == 0 && !$::on} { w 0.1; incr t; if {[debug read memory 0x$::env(A_TICKS)] != 0xFF || $t > 40} { set ::on 1 } }
    w $secs
    set o [open $base/out/jit_$tag.txt w]; foreach x $::times { puts $o $x }; close $o
    set d [open $base/out/jit_$tag.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
