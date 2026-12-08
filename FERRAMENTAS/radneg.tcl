# radneg.tcl - testes negativos do carregador: arquivos corrompidos/inexistente. Saida em out\radneg_<nome>.txt
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
set files {BADSIG BADVER TRUNC1 TRUNC2 EMPTY}
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
proc go {} {
    global base files
    set ::throttle off
    catch {diskmanipulator mkdir hda1 /RADTEST}
    diskmanipulator chdir hda1 /RADTEST
    catch {diskmanipulator delete hda1 RADINFO.COM}
    diskmanipulator import hda1 $base/build/RADINFO.COM
    foreach f $files {
        catch {diskmanipulator delete hda1 $f.RAD}
        catch {diskmanipulator import hda1 $base/test/rad_neg/$f.RAD}
    }
    reset; w 30
    type_via_keybuf "cd \\radtest\r"; w 3
    foreach f [concat $files NOFILE] {
        type_via_keybuf "cls\r"; w 1
        type_via_keybuf "radinfo $f.rad\r"
        set t 0
        while {$t < 60 && ![string match "*OK*" [get_screen]] && ![string match "*Error*" [get_screen]]} { w 0.5; incr t }
        w 1
        set o [open $base/out/radneg_$f.txt w]
        foreach l [split [get_screen] "\n"] { if {[string trim $l] ne "" && ![string match "A:*" [string trim $l]]} { puts $o [string trim $l] } }
        close $o
    }
    set d [open $base/out/radneg.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
