# wrt_time.tcl - instante (emulado) de cada escrita de DADO no FM (porta C5h) para RADNOUI/RADGFX/RADPLAY; saida out\wt_<TAG>.txt. env: CMD NOME SECS TAG
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
set rad $::env(NOME); set secs $::env(SECS); set tag $::env(TAG); set cmd $::env(CMD)
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
set ::times {}
proc go {} {
    global base rad secs tag cmd
    set ::throttle off
    catch {diskmanipulator mkdir hda1 /RADTEST}
    diskmanipulator chdir hda1 /RADTEST
    foreach f [list RADGFX.COM RADPLAY.COM RADNOUI.COM RADGFX.UI $rad.RAD] { catch {diskmanipulator delete hda1 $f} }
    diskmanipulator import hda1 $base/build/[string toupper $cmd].COM
    if {$cmd ne "radplay"} { diskmanipulator import hda1 $base/build/RADGFX.UI }
    diskmanipulator import hda1 $base/test/rad/$rad.RAD
    reset; w 30
    type_via_keybuf "cd \\radtest\r"; w 3
    debug set_watchpoint write_io 0xC5 {} { lappend ::times [machine_info time] }
    type_via_keybuf "$cmd $rad.rad\r"
    set t 0; while {[llength $::times] == 0 && $t < 900} { w 0.1; incr t }
    w $secs
    set o [open $base/out/wt_$tag.txt w]; foreach x $::times { puts $o $x }; close $o
    set d [open $base/out/wt_$tag.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
