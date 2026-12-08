# radgfx_err.tcl - mensagens de erro do radgfx: sem argumento, arquivo inexistente e arquivos corrompidos (test\rad_neg).
# env: PROG (RADGFX.COM, barras normais). Saida: out\err_<nome>.txt (tela depois do comando)
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
proc go {} {
    global base
    set ::throttle off
    catch {diskmanipulator mkdir hda1 /RADTEST}
    diskmanipulator chdir hda1 /RADTEST
    catch {diskmanipulator delete hda1 RADGFX.COM}
    diskmanipulator import hda1 $::env(PROG)
    foreach f [glob -nocomplain -tails -directory $base/test/rad_neg *.RAD] { catch {diskmanipulator delete hda1 $f}; diskmanipulator import hda1 $base/test/rad_neg/$f }
    reset; w 30
    type_via_keybuf "cd \\radtest\r"; w 3
    foreach {nome cmd} {NOARG "radgfx" HELP "radgfx /?" NOEXT "radgfx badsig" BADEXT "radgfx x.foo" NOFILE "radgfx nofile.rad" BADSIG "radgfx badsig.rad" BADVER "radgfx badver.rad" TRUNC1 "radgfx trunc1.rad" TRUNC2 "radgfx trunc2.rad" EMPTY "radgfx empty.rad"} {
        type_via_keybuf "cls\r"; w 1
        type_via_keybuf "$cmd\r"
        set t 0; while {$t < 100 && ![string match "*radgfx:*" [get_screen]] && ![string match "*Usage*" [get_screen]]} { w 0.1; incr t }
        w 1
        set o [open $base/out/err_$nome.txt w]
        foreach l [split [get_screen] "\n"] { if {[string trim $l] ne ""} { puts $o [string trim $l] } }
        close $o
    }
    set d [open $base/out/err.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe

