# trace_radplay.tcl - sequencia de funcoes exportadas que o RADPLAY executa (breakpoints sem pausar) + PC/SP finais + tela
# env: PROG NOME OPCOES A_<nome> (hex) para cada simbolo em SIMBOLOS="nome:addr,nome:addr,..."
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
set rad $::env(NOME)
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
set ::seq {}
set ::nb 0
proc hit {n} { if {$n eq "bdos"} { incr ::nb; return }; if {[llength $::seq] < 80} { lappend ::seq $n } }
proc go {} {
    global base rad
    set ::throttle off
    set log [open $base/out/trace_radplay.txt w]
    catch {diskmanipulator mkdir hda1 /RADTEST}
    diskmanipulator chdir hda1 /RADTEST
    foreach p {PLAYTEST.COM RADPLAY.COM} { catch {diskmanipulator delete hda1 $p} }
    catch {diskmanipulator delete hda1 $rad.RAD}
    diskmanipulator import hda1 $::env(PROG)
    diskmanipulator import hda1 $base/test/rad/$rad.RAD
    reset; w 30
    type_via_keybuf "cd \\radtest\r"; w 3
    foreach pair [split $::env(SIMBOLOS) ,] {
        lassign [split $pair :] n a
        debug set_bp 0x$a {} "hit $n"
    }
    type_via_keybuf "radplay $rad.rad $::env(OPCOES)\r"
    w 12
    puts $log "PC=[format %04X [reg pc]] SP=[format %04X [reg sp]]"
    puts $log "seq: $::seq"; puts $log "chamadas ao BDOS: $::nb"
    set n 0; foreach l [split [get_screen] "\n"] { puts $log [format "%2d|%s|" $n $l]; incr n }
    close $log
    set d [open $base/out/trace_radplay.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
