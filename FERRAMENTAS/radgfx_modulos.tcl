# radgfx_modulos.tcl - gera as capturas de RELEASES\R04_0.4\MODULOS com o build atual: PLAYER, pergunta de saida, ajuda F1, LOADER.
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
proc key {row mask {hold 0.15}} { keymatrixdown $row $mask; w $hold; keymatrixup $row $mask; w 0.6 }
proc shot {name} { set ::throttle on; w 1.5; screenshot $::base/out/mod_$name.png; set ::throttle off; w 0.2 }
proc go {} {
    global base
    set ::throttle off
    catch {diskmanipulator mkdir hda1 /MTEST}
    diskmanipulator chdir hda1 /MTEST
    foreach f {RADGFX.COM RADGFX.HI RADGFX.UI ELOU.RAD} { catch {diskmanipulator delete hda1 $f} }
    foreach f {RADGFX.COM RADGFX.HI RADGFX.UI} { diskmanipulator import hda1 $base/build/$f }
    diskmanipulator import hda1 $base/test/hd_stage/ELOU.RAD
    reset; w 30
    type_via_keybuf "cd \\mtest\r"; w 3
    type_via_keybuf "radgfx elou\r"; w 12
    shot 1_player
    key 7 0x04; w 2; shot 2_pergunta_sair
    key 7 0x20; w 2
    key 6 0x20; w 3; shot 3_ajuda_F1
    key 6 0x20; w 2
    key 7 0x08; w 3; shot 4_loader
    set d [open $base/out/mod.done w]; puts $d ok; close $d
    exit
}
proc gosafe { } { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
