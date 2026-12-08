# diag_opl.tcl - roda OPLTEST e amostra PC/SP em intervalos curtos (sem watchpoints), confere o .COM em memoria
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
proc go {} {
    global base
    set ::throttle off
    set log [open $base/out/diag_opl.txt w]; fconfigure $log -buffering line
    catch {diskmanipulator mkdir hda1 /RADTEST}
    diskmanipulator chdir hda1 /RADTEST
    catch {diskmanipulator delete hda1 OPLTEST.COM}
    diskmanipulator import hda1 $base/build/OPLTEST.COM
    reset; w 30
    type_via_keybuf "cd \\radtest\r"; w 3
    type_via_keybuf "opltest\r"
    w 25
    puts $log "---- tela apos 25 s"; puts $log [get_screen]
    for {set i 0} {$i < 10} {incr i} {
        w 0.05
        set sp [reg sp]
        puts $log [format "t=%5.2f PC=%04X SP=%04X  top: %02X%02X %02X%02X" [expr {($i+1)*0.05}] [reg pc] $sp [debug read memory [expr {($sp+1) & 0xFFFF}]] [debug read memory $sp] [debug read memory [expr {($sp+3) & 0xFFFF}]] [debug read memory [expr {($sp+2) & 0xFFFF}]]]
    }
    set b {}; for {set a 0x100} {$a < 0x120} {incr a} { lappend b [format %02X [debug read memory $a]] }
    puts $log "mem 0100: $b"
    puts $log "---- tela"; puts $log [get_screen]
    close $log
    set d [open $base/out/diag_opl.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
