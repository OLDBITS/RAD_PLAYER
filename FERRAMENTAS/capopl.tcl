# capopl.tcl - captura TODAS as escritas no FM banco 1 (C4h/C5h) enquanto o PLAYTEST toca; salva em out\cap_<NOME>.txt ("A xx" = registrador, "D xx" = dado)
# env: PROG NOME SECS
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
set rad $::env(NOME); set secs $::env(SECS)
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
set ::cap {}
proc go {} {
    global base rad secs
    set ::throttle off
    catch {diskmanipulator mkdir hda1 /RADTEST}
    diskmanipulator chdir hda1 /RADTEST
    catch {diskmanipulator delete hda1 PLAYTEST.COM}; catch {diskmanipulator delete hda1 RADPLAY.COM}; catch {diskmanipulator delete hda1 RADGFX.COM}   ;# import NAO sobrescreve: apagar antes
    catch {diskmanipulator delete hda1 $rad.RAD}
    diskmanipulator import hda1 $::env(PROG)
    diskmanipulator import hda1 $base/test/[expr {[info exists ::env(DIR)] ? $::env(DIR) : "rad"}]/$rad.RAD
    reset; w 30
    type_via_keybuf "cd \\radtest\r"; w 3
    debug set_watchpoint write_io 0xC4 {} {lappend ::cap [format "A %02X" $::wp_last_value]}
    debug set_watchpoint write_io 0xC5 {} {lappend ::cap [format "D %02X" $::wp_last_value]}
    type_via_keybuf "[expr {[info exists ::env(CMD)] ? $::env(CMD) : "playtest"}] $rad.rad [expr {[info exists ::env(OPCOES)] ? $::env(OPCOES) : {}}]\r"
    set t 0; while {$t < 400 && ![string match "*ESC*" [get_screen]]} { w 0.1; incr t }
    w $secs
    set o [open $base/out/cap_$rad.txt w]; foreach l $::cap { puts $o $l }; close $o
    set d [open $base/out/cap_$rad.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
