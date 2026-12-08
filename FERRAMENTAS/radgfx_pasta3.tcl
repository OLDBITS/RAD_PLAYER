# radgfx_pasta3.tcl - #73 decisivo: partida em \MTEST\SUB (com ELOU), LOADER, RET em ".." (sobe para \MTEST), Ctrl-C + y.
# O prompt do DOS deve voltar para A:\MTEST\SUB (pasta de partida), nao A:\MTEST.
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
    catch {diskmanipulator delete hda1 ELOU.RAD}
    diskmanipulator import hda1 $base/test/hd_stage/ELOU.RAD
    diskmanipulator chdir hda1 /MTEST/SUB
    foreach f {RADGFX.COM RADGFX.HI RADGFX.UI} { catch {diskmanipulator delete hda1 $f} }
    foreach f {RADGFX.COM RADGFX.HI RADGFX.UI} { diskmanipulator import hda1 $base/build/$f }
    diskmanipulator chdir hda1 /MTEST
    reset; w 30
    type_via_keybuf "cd \\mtest\r"; w 3
    type_via_keybuf "copy elou.rad sub\r"; w 4
    type_via_keybuf "cd \\mtest\\sub\r"; w 3
    type_via_keybuf "radgfx\r"; w 15
    key 7 0x80; w 4
    screenshot $base/out/pasta3_1_apos_RET.png
    keymatrixdown 6 0x02; w 0.15; keymatrixdown 3 0x01; w 0.15; keymatrixup 3 0x01; keymatrixup 6 0x02; w 3
    type_via_keybuf "y"; w 4
    screenshot $base/out/pasta3_2_prompt.png
    set d [open $base/out/pasta3.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
