# radinfo.tcl - importa RADINFO.COM e os .RAD na COPIA do HD, roda RADINFO em cada um e salva a tela em out\radinfo_<arq>.txt
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
set files {8LAME ADITUP_1 HILLZONE KABOOM PEVIL SUBWAVE TEMP2K}
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
proc go {} {
    global base files
    set ::throttle off
    set log [open $base/out/radinfo_log.txt w]
    catch {diskmanipulator mkdir hda1 /RADTEST}
    diskmanipulator chdir hda1 /RADTEST
    catch {diskmanipulator delete hda1 RADINFO.COM}
    puts $log "import COM: [catch {diskmanipulator import hda1 $base/build/RADINFO.COM} e] $e"
    foreach f $files {
        catch {diskmanipulator delete hda1 $f.RAD}
        puts $log "import $f: [catch {diskmanipulator import hda1 $base/test/rad/$f.RAD} e] $e"
    }
    reset; w 30
    type_via_keybuf "cd \\radtest\r"; w 3
    foreach f $files {
        type_via_keybuf "cls\r"; w 1
        type_via_keybuf "radinfo $f.rad\r"
        set t 0
        while {$t < 120 && ![string match "*OK*" [get_screen]] && ![string match "*Error*" [get_screen]]} { w 0.5; incr t }
        w 1
        set o [open $base/out/radinfo_$f.txt w]
        foreach l [split [get_screen] "\n"] { if {[string trim $l] ne ""} { puts $o [string trim $l] } }
        close $o
    }
    close $log
    set d [open $base/out/radinfo.done w]; puts $d ok; close $d
    exit
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef; exit } }
coroutine goco gosafe
