# jit_loader.tcl - jitter dos ticks (play_tick) ENQUANTO o LOADER trabalha: toca HILLZONE, depois de 9 s aperta TAB (LOADER abre e le a pasta), desce 8 vezes pela lista,
# volta com ESC. Saida: out\jl_ticks.txt (instantes de cada play_tick) e out\jl_marks.txt (instantes das acoes). env: A_TICK
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
proc key {row mask {hold 0.12}} { keymatrixdown $row $mask; w $hold; keymatrixup $row $mask; w 0.4 }
set ::times {}; set ::marks {}
proc go {} {
    global base
    set ::throttle off
    catch {diskmanipulator mkdir hda1 /JLTEST}
    diskmanipulator chdir hda1 /JLTEST
    foreach f {RADGFX.COM RADGFX.HI RADGFX.UI HILLZONE.RAD KABOOM.RAD 8LAME.RAD PEVIL.RAD SUBWAVE.RAD TEMP2K.RAD} { catch {diskmanipulator delete hda1 $f} }
    diskmanipulator import hda1 $base/build/RADGFX.COM; diskmanipulator import hda1 $base/build/RADGFX.HI; diskmanipulator import hda1 $base/build/RADGFX.UI
    foreach f {HILLZONE KABOOM 8LAME PEVIL SUBWAVE TEMP2K} { diskmanipulator import hda1 $base/test/rad/$f.RAD }
    reset; w 30
    type_via_keybuf "cd \\jltest\r"; w 3
    set ::pa [expr {"0x$::env(A_TICK)"}]; debug set_bp $::pa {[peek $::pa] == $::env(A_B0) && [peek [expr {$::pa + 1}]] == $::env(A_B1)} { lappend ::times [machine_info time] }   ;# so conta com a TPA do programa mapeada (o kernel do DOS, paginado na pagina 0 em chamadas, tambem passa por este endereco)
    type_via_keybuf "radgfx hillzone\r"
    w 12
    lappend ::marks "player_estavel [machine_info time]"
    w 3
    lappend ::marks "TAB [machine_info time]"
    key 7 0x08
    w 3
    for {set i 0} {$i < 8} {incr i} { key 8 0x40 }
    lappend ::marks "volta (ESC) [machine_info time]"
    key 7 0x04
    w 5
    lappend ::marks "fim [machine_info time]"
    set o [open $base/out/jl_ticks.txt w]; foreach x $::times { puts $o $x }; close $o
    set o [open $base/out/jl_marks.txt w]; foreach x $::marks { puts $o $x }; close $o
    set d [open $base/out/jl.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
