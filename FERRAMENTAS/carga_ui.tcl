# carga_ui.tcl - mede o tempo EMULADO entre o Enter do "radgfx" e a 1a escrita no OPL (= fim da carga do RADGFX.UI + inicio da musica)
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
set ::t_first ""
proc go {} {
    global base
    set ::throttle off
    catch {diskmanipulator mkdir hda1 /RADTEST}
    diskmanipulator chdir hda1 /RADTEST
    foreach f {RADGFX.COM RADGFX.UI KABOOM.RAD} { catch {diskmanipulator delete hda1 $f} }
    diskmanipulator import hda1 $base/build/RADGFX.COM
    if {![info exists ::env(SEMUI)]} { diskmanipulator import hda1 $base/build/RADGFX.UI }
    diskmanipulator import hda1 $base/test/rad/KABOOM.RAD
    reset; w 30
    type_via_keybuf "cd \\radtest\r"; w 3
    set ::n_wr 0
    debug set_watchpoint write_io 0xC5 {} { incr ::n_wr; if {$::n_wr == 200 && $::t_first eq ""} { set ::t_first [machine_info time] } }
    set ::t_enter [machine_info time]
    type_via_keybuf "radgfx kaboom\r"
    w 12
    set o [open $base/out/carga_ui.txt w]
    puts $o "Enter em t=$::t_enter; a escrita no. 200 do OPL em t=$::t_first (a musica comeca ~poucas dezenas de ms antes); escritas em 12 s: $::n_wr"
    close $o
    set d [open $base/out/carga_ui.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
