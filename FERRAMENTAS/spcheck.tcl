# spcheck.tcl - menor SP observado (pilha mais funda) durante a execucao do RADGFX. env: NOME CMDARGS. Saida out\spcheck.txt
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
set rad $::env(NOME)
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
proc go {} {
    global base rad
    set ::throttle off
    catch {diskmanipulator mkdir hda1 /RADTEST}
    diskmanipulator chdir hda1 /RADTEST
    foreach f [list RADGFX.COM RADGFX.HI RADGFX.UI $rad.RAD] { catch {diskmanipulator delete hda1 $f} }
    diskmanipulator import hda1 $base/build/RADGFX.COM; diskmanipulator import hda1 $base/build/RADGFX.HI
    diskmanipulator import hda1 $base/build/RADGFX.UI
    diskmanipulator import hda1 $base/test/rad/$rad.RAD
    reset; w 30
    type_via_keybuf "cd \\radtest\r"; w 3
    type_via_keybuf "radgfx $::env(CMDARGS)\r"
    w 10
    set min 65535; set max 0; set n 0
    for {set i 0} {$i < 1500} {incr i} { set sp [reg SP]; if {$sp < $min && $sp > 0x8000} { set min $sp }; if {$sp > $max} { set max $sp }; w 0.003 }
    set o [open $base/out/spcheck.txt w]; puts $o "SP minimo observado (acima de 8000h): [format %04X $min]; SP maximo: [format %04X $max]"; close $o
    set d [open $base/out/spcheck.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
