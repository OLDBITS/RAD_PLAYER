# radgfx_rep.tcl - execucoes SEGUIDAS do RADGFX em SCREEN 7 (entra e sai do modo varias vezes; segmentos da mapper; DOS vivo).
# Sem get_screen durante a musica (trava em SCREEN 7): conta as escritas no FM de cada execucao (0 = a execucao falhou) e le a tela de TEXTO so depois da saida.
# env: NOME (em test\rad_big), SEQ (lista de "esc" / "ctrlc"), TAG, SEMUI=1 (sem RADGFX.UI: testa o aviso e a musica em modo texto)
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
set rad $::env(NOME); set tag $::env(TAG); set seq $::env(SEQ)
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
set ::nwr 0
proc go {} {
    global base rad tag seq
    set ::throttle off
    catch {diskmanipulator mkdir hda1 /RADTEST}
    diskmanipulator chdir hda1 /RADTEST
    foreach f [list RADGFX.COM RADGFX.HI RADGFX.UI $rad.RAD] { catch {diskmanipulator delete hda1 $f} }
    diskmanipulator import hda1 $base/build/RADGFX.COM; diskmanipulator import hda1 $base/build/RADGFX.HI
    if {![info exists ::env(SEMUI)] || $::env(SEMUI) != 1} { diskmanipulator import hda1 $base/build/RADGFX.UI }
    diskmanipulator import hda1 $base/test/rad_big/$rad.RAD
    reset; w 30
    type_via_keybuf "cd \\radtest\r"; w 3
    debug set_watchpoint write_io 0xC5 {} {incr ::nwr}
    set o [open $base/out/${tag}.txt w]
    set i 0
    foreach how $seq {
        incr i
        type_via_keybuf "cls\r"; w 1
        set ::nwr 0
        type_via_keybuf "radgfx $rad\r"
        set t 0; while {$::nwr < 250 && $t < 900} { w 0.1; incr t }   ;# espera a musica COMECAR (a carga de BIG58 + RADGFX.UI leva varios s)
        set carga [expr {$t * 0.1}]; w 2
        set tocou $::nwr
        if {$how eq "ctrlc"} { keymatrixdown 6 0x02; keymatrixdown 3 0x01; w 0.4; keymatrixup 3 0x01; keymatrixup 6 0x02 } else { keymatrixdown 7 0x04; w 0.3; keymatrixup 7 0x04 }
        w 3
        type_via_keybuf "ver\r"; w 2
        set dos [expr {[string match "*C.P.U*" [get_screen]] ? "DOS vivo" : "DOS SEM RESPOSTA"}]
        set tela ""; foreach l [split [get_screen] "\n"] { if {[string match "*RADGFX*" $l] || [string match "*Playing*" $l] || [string match "*Stopped*" $l]} { append tela [string trim $l] " / " } }
        puts $o "execucao $i ($how): carga ~${carga} s, escritas FM 2 s depois = $tocou | $dos | $tela"
    }
    close $o
    set d [open $base/out/$tag.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe


