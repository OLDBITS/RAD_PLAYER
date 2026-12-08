# gravar_radplay.tcl - substitui SO o RADPLAY.COM em \RADPLAY do HD padrao (o proprio programa do projeto); nada do usuario e apagado.
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
foreach id [after info] { catch {after cancel $id} }
proc nomes {l} { set r {}; foreach x [split $l "\n"] { set t [string tolower [lindex [string trim $x] 0]]; if {$t ne ""} { lappend r $t } }; return $r }
set log [open $base/out/gravar_radplay_log.txt w]
if {[catch {
    diskmanipulator chdir hda1 /RADPLAY
    set antes [nomes [diskmanipulator dir hda1]]
    puts $log "arquivos antes: [llength $antes]"
    if {[lsearch $antes radplay.com] >= 0} { catch {diskmanipulator delete hda1 RADPLAY.COM}; puts $log "substituindo RADPLAY.COM" }
    puts $log "RADPLAY.COM: [catch {diskmanipulator import hda1 $base/build/RADPLAY.COM} e] $e"
    puts $log "arquivos depois: [llength [nomes [diskmanipulator dir hda1]]]"
    foreach l [split [diskmanipulator dir hda1] "\n"] { if {[string match -nocase "*radplay*" $l] || [string match -nocase "*radgfx*" $l]} { puts $log $l } }
} err]} { puts $log "ERRO: $err" }
close $log
set d [open $base/out/gravar_radplay.done w]; puts $d ok; close $d
exit
