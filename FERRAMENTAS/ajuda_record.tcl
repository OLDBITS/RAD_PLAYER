set base C:/FTP/MSX2_SDCC/PROJETOS/RAD_PLAYER
set f [open $base/out/ajuda_record.txt w]
puts $f [help record]
puts $f "---"
puts $f [help record start]
close $f
exit
