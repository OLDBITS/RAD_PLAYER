# opltest.tcl - importa OPLTEST.COM na copia do HD de teste, roda no MSX, grava o audio (WAV), salva a tela e a lista de debuggables.
# Saidas em out\: opltest_screen.txt, opltest_debug.txt, opltest.wav, opltest.done / tcl_error.txt
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
proc go {} {
    global base
    set ::throttle off
    set log [open $base/out/opltest_log.txt w]; fconfigure $log -buffering line
    catch {diskmanipulator mkdir hda1 /RADTEST}
    diskmanipulator chdir hda1 /RADTEST
    catch {diskmanipulator delete hda1 OPLTEST.COM}
    puts $log "import: [catch {diskmanipulator import hda1 $base/build/OPLTEST.COM} e] $e"
    reset; w 30
    set f [open $base/out/opltest_dos.txt w]; puts $f [get_screen]; close $f
    type_via_keybuf "cd \\radtest\r"; w 3
    puts $log "record: [catch {record start -audioonly $base/out/opltest.wav} e] $e"
    type_via_keybuf "opltest\r"; w 10
    puts $log "record stop: [catch {record stop} e] $e"
    set f [open $base/out/opltest_screen.txt w]; puts $f [get_screen]; close $f
    set f [open $base/out/opltest_debug.txt w]; puts $f [debug list]; close $f
    close $log
    set d [open $base/out/opltest.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
