# radgfx_f10.tcl - SHIFT+F5 (= F10) abre o LOADER e NAO liga o mudo. Conta key-ons depois de voltar.
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
set ::lastreg 0; set ::keyon 0
proc go {} {
    global base
    set ::throttle off
    catch {diskmanipulator mkdir hda1 /K2TEST}
    diskmanipulator chdir hda1 /K2TEST
    foreach f {RADGFX.COM RADGFX.HI RADGFX.UI HILLZONE.RAD KABOOM.RAD} { catch {diskmanipulator delete hda1 $f} }
    diskmanipulator import hda1 $base/build/RADGFX.COM; diskmanipulator import hda1 $base/build/RADGFX.HI; diskmanipulator import hda1 $base/build/RADGFX.UI
    foreach f {HILLZONE KABOOM} { diskmanipulator import hda1 $base/test/rad/$f.RAD }
    reset; w 30
    type_via_keybuf "cd \\k2test\r"; w 3
    debug set_watchpoint write_io 0xC4 {} {set ::lastreg $::wp_last_value}
    debug set_watchpoint write_io 0xC5 {} {if {$::lastreg >= 0xB0 && $::lastreg <= 0xB8 && ($::wp_last_value & 0x20)} { incr ::keyon }}
    type_via_keybuf "radgfx hillzone\r"
    w 12
    keymatrixdown 6 0x01; keymatrixdown 7 0x02; w 0.3; keymatrixup 7 0x02; keymatrixup 6 0x01; w 1    ;# SHIFT + F5
    set ::throttle on; w 1.5; screenshot $base/out/f10_loader.png; set ::throttle off
    keymatrixdown 7 0x04; w 0.12; keymatrixup 7 0x04; w 1     ;# ESC volta ao PLAYER
    set mu0 [debug read memory 0x7CC4]; set k0 $::keyon; set w0 0; w 4; set k1 $::keyon; set mu1 [debug read memory 0x7CC4]
    set ::throttle on; w 1.5; screenshot $base/out/f10_voltou.png; set ::throttle off
    set o [open $base/out/f10.txt w]; puts $o "key-ons em 4 s depois de voltar do LOADER (F10): [expr {$k1 - $k0}] (se fosse mudo seria 0); opl_muted logo apos voltar = $mu0, 4 s depois = $mu1"; close $o
    keymatrixdown 7 0x04; w 0.3; keymatrixup 7 0x04; w 2
    set d [open $base/out/f10.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
