# radgfx_pasta.tcl - ajuste #73: RADGFX deve voltar a pasta de partida (A:\MTEST\SUB) ao sair.
# Partida em \MTEST\SUB sem arquivo (LOADER), RET em ".." (sobe para \MTEST), captura, Ctrl-C + y (saida), captura do prompt.
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
proc key {row mask {hold 0.15}} { keymatrixdown $row $mask; w $hold; keymatrixup $row $mask; w 0.5 }
proc go {} {
    global base
    set ::throttle on
    catch {diskmanipulator mkdir hda1 /MTEST}
    catch {diskmanipulator mkdir hda1 /MTEST/SUB}
    diskmanipulator chdir hda1 /MTEST
    foreach f {RADGFX.COM RADGFX.HI RADGFX.UI} { catch {diskmanipulator delete hda1 $f} }
    foreach f {RADGFX.COM RADGFX.HI RADGFX.UI} { diskmanipulator import hda1 $base/build/$f }
    reset; w 30
    type_via_keybuf "cd \\mtest\\sub\r"; w 3
    type_via_keybuf "radgfx\r"; w 15
    screenshot $base/out/pasta_1_loader.png
    key 7 0x80; w 4
    screenshot $base/out/pasta_2_depois_RET.png
    keymatrixdown 6 0x02; w 0.15; keymatrixdown 3 0x01; w 0.15; keymatrixup 3 0x01; keymatrixup 6 0x02; w 3
    type_via_keybuf "y"; w 4
    screenshot $base/out/pasta_3_prompt.png
    set d [open $base/out/pasta.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
