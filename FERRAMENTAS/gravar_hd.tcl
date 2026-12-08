# gravar_hd.tcl - grava RADGFX.COM, RADGFX.HI e RADGFX.UI em \RADPLAY do HD PADRAO. So substitui os PROPRIOS arquivos RADGFX.*; nada do usuario e apagado ou sobrescrito.
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
foreach id [after info] { catch {after cancel $id} }
proc nomes {l} { set r {}; foreach x [split $l "\n"] { set t [string tolower [lindex [string trim $x] 0]]; if {$t ne ""} { lappend r $t } }; return $r }
set log [open $base/out/gravar_hd_log.txt w]
if {[catch {
    diskmanipulator chdir hda1 /RADPLAY
    set antes [nomes [diskmanipulator dir hda1]]
    puts $log "arquivos antes: [llength $antes]"
    foreach f {RADGFX.COM RADGFX.HI RADGFX.UI} {
        if {[lsearch $antes [string tolower $f]] >= 0} { catch {diskmanipulator delete hda1 $f}; puts $log "substituindo $f" }
        puts $log "$f: [catch {diskmanipulator import hda1 $base/build/$f} e] $e"
    }
    set depois [nomes [diskmanipulator dir hda1]]
    puts $log "arquivos depois: [llength $depois]"
    puts $log [diskmanipulator dir hda1]
} err]} { puts $log "ERRO: $err" }
close $log
set d [open $base/out/gravar_hd.done w]; puts $d ok; close $d
exit
