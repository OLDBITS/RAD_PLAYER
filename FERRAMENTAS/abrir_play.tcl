# abrir_play.tcl - para OUVIR e VER: importa o programa (RADPLAY ou PLAYTEST) e os .RAD na COPIA do HD e digita "<programa> <NOME>.rad"
# (tempo real, com som). env: NOME (arquivo .RAD sem extensao, em test\rad), PROGRAMA (RADPLAY|PLAYTEST)
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
set rad $::env(NOME)
set prog $::env(PROGRAMA)
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
proc go {} {
    global base rad prog
    catch {diskmanipulator mkdir hda1 /RADTEST}
    diskmanipulator chdir hda1 /RADTEST
    foreach p {PLAYTEST.COM RADPLAY.COM} { catch {diskmanipulator delete hda1 $p} }   ;# import nao sobrescreve
    diskmanipulator import hda1 $base/build/$prog.COM
    foreach f [glob -nocomplain -tails -directory $base/test/rad *.RAD] {
        catch {diskmanipulator delete hda1 $f}
        diskmanipulator import hda1 $base/test/rad/$f
    }
    reset; w 25
    type_via_keybuf "cd \\radtest\r"; w 2
    type_via_keybuf "[string tolower $prog] $rad.rad\r"
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err } }
coroutine goco gosafe
