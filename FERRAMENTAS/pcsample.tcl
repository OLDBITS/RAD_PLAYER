# pcsample.tcl - amostra o PC a cada 0,05 s (tempo emulado) a partir do 1o play_tick, para ver ONDE o RADGFX gasta tempo nas lacunas. env: A_TICK NOME SECS
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
set rad $::env(NOME); set secs $::env(SECS)
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
set ::n 0
proc go {} {
    global base rad secs
    set ::throttle off
    catch {diskmanipulator mkdir hda1 /RADTEST}
    diskmanipulator chdir hda1 /RADTEST
    foreach f [list RADGFX.COM RADGFX.UI $rad.RAD] { catch {diskmanipulator delete hda1 $f} }
    diskmanipulator import hda1 $base/build/RADGFX.COM
    diskmanipulator import hda1 $base/build/RADGFX.UI
    diskmanipulator import hda1 $base/test/rad/$rad.RAD
    reset; w 30
    type_via_keybuf "cd \\radtest\r"; w 3
    debug set_bp 0x$::env(A_TICK) {[debug read memory 0x$::env(A_FLAG)] == 1} { incr ::n }
    type_via_keybuf "radgfx $rad.rad\r"
    
    set o [open $base/out/pcsample.txt w]
    set k 0
    while {$k < $secs * 100} { puts $o "[format %.2f [expr {$k * 0.01}]] [format %04X [reg PC]] ticks=$::n"; w 0.01; incr k }
    close $o
    set d [open $base/out/pcsample.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe


