# diag_hd.tcl - lista a raiz de hda1..3 e a tela apos o boot (sem importar nada)
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
proc go {} {
    global base
    set ::throttle off
    set f [open $base/out/diag_hd.txt w]
    foreach p {hda1 hda2 hda3} {
        puts $f "== $p root"; puts $f [catch {diskmanipulator dir $p} e]; puts $f $e
    }
    w 60
    puts $f "== tela apos 60 s"; puts $f [get_screen]
    close $f
    set d [open $base/out/diag_hd.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
