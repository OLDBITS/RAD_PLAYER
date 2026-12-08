# radgfx_f5_audio.tcl - ajuste #71: grava a saida de SOM do openMSX (record startaudio) em dois trechos:
# out\audio_sem_mute.wav (musica tocando) e out\audio_mute.wav (F5 ligado). Depois o python mede o nivel de cada um.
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
    record start -audioonly -stereo $base/out/audio_sem_mute.avi
    w 6
    record stop
    key 7 0x02; w 2
    record start -audioonly -stereo $base/out/audio_mute.avi
    w 6
    record stop
    key 7 0x02; w 2
    record start -audioonly -stereo $base/out/audio_volta.avi
    w 6
    record stop
    set d [open $base/out/audio.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
