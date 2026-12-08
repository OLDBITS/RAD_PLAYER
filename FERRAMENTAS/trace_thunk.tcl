# trace_thunk.tcl - compara o endereco de retorno que o thunk rd_open recebe (topo da pilha na entrada) com o operando do JP remendado
# env: PROG NOME OPCOES A_ENTRY (rd_open, hex) A_RET (open_ret, hex)
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
set rad $::env(NOME)
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
proc rd16 {a} { expr {[debug read memory $a] | ([debug read memory [expr {$a + 1}]] << 8)} }
set ::log {}
proc go {} {
    global base rad
    set ::throttle off
    set log [open $base/out/trace_thunk.txt w]
    catch {diskmanipulator mkdir hda1 /RADTEST}
    diskmanipulator chdir hda1 /RADTEST
    foreach p {PLAYTEST.COM RADPLAY.COM} { catch {diskmanipulator delete hda1 $p} }
    catch {diskmanipulator delete hda1 $rad.RAD}
    diskmanipulator import hda1 $::env(PROG)
    diskmanipulator import hda1 $base/test/rad/$rad.RAD
    reset; w 30
    type_via_keybuf "cd \\radtest\r"; w 3
    set e 0x$::env(A_ENTRY); set r 0x$::env(A_RET)
    debug set_bp $e {} {set s ""; for {set i 0} {$i < 20} {incr i} { set c [debug read memory [expr {[reg hl] + $i}]]; if {$c == 0} break; append s [format %c $c] }; lappend ::log [format "ENTRADA rd_open: HL(path)=%04X \"%s\"  modo(pilha+2)=%02X  A=%02X" [reg hl] $s [debug read memory [expr {[reg sp] + 2}]] [reg a]]}
    debug set_bp $r {} {lappend ::log [format "g_DOS_LastError (7DF2)=%02X" [debug read memory 0x$::env(A_ERR)]]; lappend ::log [format "open_ret: operando do JP remendado=%04X  IX=%04X IY=%04X SP=%04X A=%02X  bytes@ret: %02X %02X %02X" [rd16 [expr {$::r + 1}]] [reg ix] [reg iy] [reg sp] [reg a] [debug read memory $::r] [debug read memory [expr {$::r+1}]] [debug read memory [expr {$::r+2}]]]}
    set ::r $r
    type_via_keybuf "radplay $rad.rad $::env(OPCOES)\r"
    w 8
    foreach l $::log { puts $log $l }
    puts $log "PC=[format %04X [reg pc]] SP=[format %04X [reg sp]]"
    close $log
    set d [open $base/out/trace_thunk.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
