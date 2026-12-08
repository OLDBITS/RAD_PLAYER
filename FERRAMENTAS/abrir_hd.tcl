# abrir_hd.tcl - HD PADRAO do usuario (hda1): cria \RADPLAY se faltar, copia RADPLAY.COM (so o proprio programa e substituido) e os .RAD que
# AINDA NAO existem la (NUNCA apaga nem sobrescreve nada do usuario), grava o resultado em out\abrir_hd_log.txt e toca o arquivo escolhido.
# env: FILES (caminhos com barras normais, separados por ;), PROG (RADPLAY.COM), PLAY (nome sem extensao)
set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
foreach id [after info] { catch {after cancel $id} }
proc w {t} { after time $t [info coroutine]; yield }
proc nomes {listagem} { set r {}; foreach l [split $listagem "\n"] { set t [string tolower [lindex [string trim $l] 0]]; if {$t ne ""} { lappend r $t } }; return $r }
proc go {} {
    global base
    set log [open $base/out/abrir_hd_log.txt w]; fconfigure $log -buffering line
    diskmanipulator chdir hda1 /
    set raiz [nomes [diskmanipulator dir hda1]]
    if {[lsearch $raiz radplay] < 0} { puts $log "mkdir /RADPLAY: [catch {diskmanipulator mkdir hda1 /RADPLAY} e] $e" } else { puts $log "pasta /RADPLAY ja existia (nada dentro dela e apagado)" }
    diskmanipulator chdir hda1 /RADPLAY
    set cur [nomes [diskmanipulator dir hda1]]
    # o programa: substitui o RADPLAY.COM anterior (e o proprio arquivo deste projeto)
    if {[lsearch $cur radplay.com] >= 0} { catch {diskmanipulator delete hda1 RADPLAY.COM} }
    puts $log "RADPLAY.COM: [catch {diskmanipulator import hda1 $::env(PROG)} e] $e"
    set copiados 0; set pulados 0
    foreach f [split $::env(FILES) ";"] {
        set n [string tolower [file tail $f]]
        if {[lsearch $cur $n] >= 0} { puts $log "pulado (ja existe): $n"; incr pulados; continue }
        set r [catch {diskmanipulator import hda1 $f} e]
        if {$r} { puts $log "ERRO $n: $e" } else { incr copiados }
    }
    puts $log "copiados: $copiados   pulados (ja existiam): $pulados"
    puts $log "--- conteudo de \\RADPLAY depois:"
    puts $log [diskmanipulator dir hda1]
    close $log
    set d [open $base/out/abrir_hd.done w]; puts $d ok; close $d
    reset; w 25
    type_via_keybuf "cd \\radplay\r"; w 2
    type_via_keybuf "radplay $::env(PLAY).rad\r"
}
proc gosafe {} { if {[catch {go} err]} { set ef [open $::base/out/tcl_error.txt w]; puts $ef $err; close $ef } }
coroutine goco gosafe
