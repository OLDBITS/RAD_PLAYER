# trace_opl.tcl - breakpoints nos simbolos do OPLTEST.map; registra a sequencia de chamadas (sem pausar) e o BDOS (0005h, reg C)
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
set ::seq {}
proc hit {nome} { if {[llength $::seq] < 120} { lappend ::seq $nome } ; incr ::cnt($nome) }
proc go {} {
    global base
    set ::throttle off
    set log [open $base/out/trace_opl.txt w]
    catch {diskmanipulator mkdir hda1 /RADTEST}
    diskmanipulator chdir hda1 /RADTEST
    catch {diskmanipulator delete hda1 OPLTEST.COM}
    diskmanipulator import hda1 $base/build/OPLTEST.COM
    reset; w 30
    type_via_keybuf "cd \\radtest\r"; w 3
    foreach {a n} {0x014E main 0x025E write 0x026F write2 0x0280 detect 0x0334 reset 0x045A setinst 0x0540 setvol 0x05E5 keyon 0x0643 keyoff 0x0669 noteon 0x06DC gsinit} {
        debug set_bp $a {} "hit $n"
    }
    debug set_bp 0x0005 {} {hit "bdos(C=[format %02X [reg C]] DE=[format %04X [reg DE]])"}
    type_via_keybuf "opltest\r"; w 6
    puts $log "PC=[format %04X [reg pc]] SP=[format %04X [reg sp]]"
    puts $log "seq ([llength $::seq]): $::seq"
    foreach k [lsort [array names ::cnt]] { puts $log "  $k : $::cnt($k)" }
    set n 0; foreach l [split [get_screen] "\n"] { puts $log [format "%2d|%s|" $n $l]; incr n }
    close $log
    set d [open $base/out/trace_opl.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
