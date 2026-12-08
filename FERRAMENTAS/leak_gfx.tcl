# leak.tcl - execucoes SEGUIDAS do RADGFX na mesma sessao do DOS: se os segmentos da mapper vazassem (ou a pagina 2 nao voltasse),
# uma execucao posterior falharia. env: PROG, NOME, SEQ = lista de "esc" ou "ctrlc" (como encerrar cada execucao), TAG
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
set rad $::env(NOME); set tag $::env(TAG); set seq $::env(SEQ)
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
proc go {} {
    global base rad tag seq
    set ::throttle off
    catch {diskmanipulator mkdir hda1 /RADTEST}
    diskmanipulator chdir hda1 /RADTEST
    catch {diskmanipulator delete hda1 RADGFX.COM}
    diskmanipulator import hda1 $::env(PROG)
    foreach f [glob -nocomplain -tails -directory $base/test/rad_big *.RAD] { catch {diskmanipulator delete hda1 $f}; diskmanipulator import hda1 $base/test/rad_big/$f }
    reset; w 30
    type_via_keybuf "cd \\radtest\r"; w 3
    set o [open $base/out/${tag}.txt w]
    set i 0
    foreach how $seq {
        incr i
        type_via_keybuf "cls\r"; w 1
        type_via_keybuf "radgfx $rad.rad\r"
        set t 0; while {$t < 400 && ![string match "*ESC*" [get_screen]] && ![string match "*RADGFX:*" [get_screen]]} { w 0.1; incr t }
        w 2
        set mem ""; foreach l [split [get_screen] "\n"] { if {[string match "*Mem*" $l] || [string match "*RAM mapper,*" $l] || [string match "*RADGFX:*" $l] || [string match "*mapper segments*" $l]} { append mem [string trim $l] " / " } }
        if {$how eq "ctrlc"} { keymatrixdown 6 0x02; keymatrixdown 3 0x01; w 0.4; keymatrixup 3 0x01; keymatrixup 6 0x02 } else { keymatrixdown 7 0x04; w 0.3; keymatrixup 7 0x04 }
        w 3
        type_via_keybuf "ver\r"; w 2
        set dos [expr {[string match "*C.P.U*" [get_screen]] ? "DOS vivo" : "DOS SEM RESPOSTA"}]
        set fim ""; foreach l [split [get_screen] "\n"] { if {[string match "*Stopped*" $l] || [string match "*Ctrl-C*" $l] || [string match "*Abort*" $l]} { append fim [string trim $l] " / " } }
        puts $o "execucao $i ($how): $mem | depois: $fim | $dos"
    }
    close $o
    set d [open $base/out/$tag.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe


