# jit_gfx.tcl - instante (tempo emulado) de CADA chamada a play_tick, para RADPLAY (texto) ou RADGFX (SCREEN 7), por SECS segundos apos o 1o tick. Saida: out\jit_<TAG>.txt
# env: CMD (radgfx|radplay) NOME SECS TAG A_TICK A_FLAG (hex de _play_tick e de _pl_playing no .map)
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
    debug set_bp 0x$::env(A_TICK) {[debug read memory 0x$::env(A_FLAG)] == 1} { lappend ::times [machine_info time] }   ;# so conta o play_tick do PROGRAMA (pl_playing = 1), nao o codigo do DOS que passa pelo mesmo endereco
    type_via_keybuf "$cmd $rad.rad\r"
    set t 0; while {[llength $::times] == 0 && $t < 900} { w 0.1; incr t }
    w $secs
    set o [open $base/out/jit_$tag.txt w]; foreach x $::times { puts $o $x }; close $o
    set d [open $base/out/jit_$tag.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe


