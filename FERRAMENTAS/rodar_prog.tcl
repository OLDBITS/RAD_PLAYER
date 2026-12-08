# rodar_prog.tcl - importa um .COM (env PROG = caminho, env NOME = nome sem extensao) em \RADTEST da COPIA do HD,
# executa e salva a tela SEM filtro em out\prog_<nome>.txt (+ PC/SP finais). Controle de metodo: HELLO vs OPLTEST.
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
set prog $::env(PROG)
set nome $::env(NOME)
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
proc go {} {
    global base prog nome
    set ::throttle off
    set log [open $base/out/prog_$nome.txt w]
    catch {diskmanipulator mkdir hda1 /RADTEST}
    diskmanipulator chdir hda1 /RADTEST
    catch {diskmanipulator delete hda1 [string toupper $nome].COM}
    puts $log "import: [catch {diskmanipulator import hda1 $prog} e] $e"
    puts $log "dir: [diskmanipulator dir hda1]"
    reset; w 30
    type_via_keybuf "cd \\radtest\r"; w 3
    type_via_keybuf "$nome\r"; w 15
    puts $log "PC=[format %04X [reg pc]] SP=[format %04X [reg sp]]"
    set n 0; foreach l [split [get_screen] "\n"] { puts $log [format "%2d|%s|" $n $l]; incr n }
    close $log
    set d [open $base/out/prog_$nome.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
