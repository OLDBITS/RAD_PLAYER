# playtest.tcl - toca um .RAD no openMSX gravando o audio; amostra a cada segundo EMULADO o estado do player
# (enderecos vindos do .map via env), aperta ESC e confere a saida limpa.
# env: PROG NOME SECS TAG  +  A_TICKS A_ORDER A_ROW A_SPEED A_LOOPS (hex, do mapa)
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
set rad $::env(NOME); set secs $::env(SECS); set tag $::env(TAG)
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
proc rd16 {a} { expr {[debug read memory $a] | ([debug read memory [expr {$a + 1}]] << 8)} }
proc go {} {
    global base rad secs tag
    set ::throttle off
    set aT 0x$::env(A_TICKS); set aO 0x$::env(A_ORDER); set aR 0x$::env(A_ROW); set aS 0x$::env(A_SPEED); set aL 0x$::env(A_LOOPS)
    set log [open $base/out/${tag}_log.txt w]; fconfigure $log -buffering line
    catch {diskmanipulator mkdir hda1 /RADTEST}
    diskmanipulator chdir hda1 /RADTEST
    catch {diskmanipulator delete hda1 PLAYTEST.COM}; catch {diskmanipulator delete hda1 RADPLAY.COM}   ;# import NAO sobrescreve: apagar antes
    catch {diskmanipulator delete hda1 $rad.RAD}
    puts $log "import COM: [catch {diskmanipulator import hda1 $::env(PROG)} e] $e"
    puts $log "import RAD: [catch {diskmanipulator import hda1 $base/test/rad/$rad.RAD} e] $e"
    reset; w 30
    type_via_keybuf "cd \\radtest\r"; w 3
    puts $log "RG9SAV=[format %02X [debug read memory 0xFFE8]] (bit1=1 -> 50 Hz)"
    type_via_keybuf "cls\r"; w 1
    type_via_keybuf "[expr {[info exists ::env(CMD)] ? $::env(CMD) : "playtest"}] $rad.rad\r"
    set t 0; while {$t < 400 && ![string match "*ESC*" [get_screen]]} { w 0.1; incr t }   ;# "(ESC = quit)" is printed right before the loop starts
    record start -audioonly $base/out/$tag.wav
    set tk0 [rd16 $aT]; set t0 [machine_info time]; set j0 [rd16 0xFC9E]
    for {set s 1} {$s <= $secs} {incr s} {
        w 1
        puts $log [format "t=%5.2fs  ticks=%5d  jiffy=%5d  order=%2d row=%2d speed=%d loops=%d" [expr {[machine_info time] - $t0}] [expr {[rd16 $aT] - $tk0}] [expr {([rd16 0xFC9E] - $j0) & 0xFFFF}] [debug read memory $aO] [debug read memory $aR] [debug read memory $aS] [rd16 $aL]]
    }
    set tk1 [rd16 $aT]; set t1 [machine_info time]; set j1 [rd16 0xFC9E]
    puts $log [format "RESULTADO: %d ticks em %.3f s emulados = %.2f Hz | JIFFY: %d em %.3f s = %.2f Hz | ticks/jiffy = %.4f (esperado %.4f)" [expr {$tk1 - $tk0}] [expr {$t1 - $t0}] [expr {($tk1 - $tk0) / ($t1 - $t0)}] [expr {($j1 - $j0) & 0xFFFF}] [expr {$t1 - $t0}] [expr {(($j1 - $j0) & 0xFFFF) / ($t1 - $t0)}] [expr {double($tk1 - $tk0) / (($j1 - $j0) & 0xFFFF)}] [expr {50.0 / 60.0}]]
    record stop
    set sc [get_screen]
    set o [open $base/out/${tag}_screen.txt w]; foreach l [split $sc "\n"] { if {[string trim $l] ne ""} { puts $o [string trim $l] } }; close $o
    keymatrixdown 7 0x04; w 0.3; keymatrixup 7 0x04; w 1
    record start -audioonly $base/out/${tag}_after.wav
    w 2
    record stop
    set o [open $base/out/${tag}_after.txt w]; foreach l [split [get_screen] "\n"] { if {[string trim $l] ne ""} { puts $o [string trim $l] } }; close $o
    close $log
    set d [open $base/out/$tag.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
