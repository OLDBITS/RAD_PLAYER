# radgfx_f2_audio.tcl - verificacao do PAUSE (F2 = linha 6 mascara 40h) pelo som gravado.
# out\audio_f2_tocando.avi.wav (sem pausa), out\audio_f2_pausado.avi.wav (F2 ligado), out\audio_f2_volta.avi.wav (F2 de novo).
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
proc key {row mask {hold 0.15}} { keymatrixdown $row $mask; w $hold; keymatrixup $row $mask; w 0.5 }
proc go {} {
    global base
    set ::throttle on
    catch {diskmanipulator mkdir hda1 /MTEST}
    diskmanipulator chdir hda1 /MTEST
    foreach f {RADGFX.COM RADGFX.HI RADGFX.UI ELOU.RAD} { catch {diskmanipulator delete hda1 $f} }
    foreach f {RADGFX.COM RADGFX.HI RADGFX.UI} { diskmanipulator import hda1 $base/build/$f }
    diskmanipulator import hda1 $base/test/hd_stage/ELOU.RAD
    reset; w 30
    type_via_keybuf "cd \\mtest\r"; w 3
    type_via_keybuf "radgfx elou\r"; w 12
    record start -audioonly -stereo $base/out/audio_f2_tocando.avi
    w 6
    record stop
    key 6 0x40; w 2
    record start -audioonly -stereo $base/out/audio_f2_pausado.avi
    w 6
    record stop
    key 6 0x40; w 2
    record start -audioonly -stereo $base/out/audio_f2_volta.avi
    w 6
    record stop
    set d [open $base/out/f2.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
