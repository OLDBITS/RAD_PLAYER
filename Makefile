# RAD_PLAYER - Makefile (SDCC 4.6.4). Espelha o build.ps1.
# *** NAO EXECUTADO: nao ha GNU make nesta maquina. O build testado e o build.ps1 (.\build.ps1 -Target RADPLAY). ***
#
# Uso:  make                  -> build/RADPLAY.COM   (esquema MSXgl, alvo TARGET_DOS2)
#       make TARGET=PLAYTEST  -> ferramentas de desenvolvimento (esquema antigo: crt0.s proprio)
#       make clean
# Esquema MSXgl (o build.js/compiler.js do MSXgl usa Node.js; aqui reproduzimos a linha de comando dele):
#   compilar: sdcc -c -mz80 -DTARGET=TARGET_DOS2 -DMSX_VERSION=MSX_2 -I<projeto>/src -I<msxgl>/src
#   ligar   : sdcc -mz80 --no-std-crt0 --code-loc 0x0100 --data-loc 0 crt0_dos.rel <rels> -o X.ihx ; sdobjcopy -I ihex -O binary
SDCC_BIN ?= C:/SDCC/bin
SDCC     := $(SDCC_BIN)/sdcc
SDAS     := $(SDCC_BIN)/sdasz80
OBJCOPY  := $(SDCC_BIN)/sdobjcopy
TARGET   ?= RADPLAY
SRC      := src
MGL      := msxgl/src
OUT      := build

ifeq ($(TARGET),OPLTEST)
MODS := opltest opl
ASMS :=
else ifeq ($(TARGET),RADINFO)
MODS := radinfo rad_load rdos
ASMS := dosio
else ifeq ($(TARGET),PLAYTEST)
MODS := playtest opl rad_load rad_play timer rdos
ASMS := dosio aborth
else
MSXGL := 1
MODS  := main ui opl rad_load rad_play timer rdos
ASMS  := dosio aborth uivram dosx
endif

ifdef MSXGL
CDEF    := -DUSE_MSXGL -DTARGET=TARGET_DOS2 -DMSX_VERSION=MSX_2 -I$(SRC) -I$(MGL)
CODELOC := 0x0100
CRT     := $(OUT)/crt0_dos.rel
MGLRELS := $(OUT)/dos.rel $(OUT)/dos_mapper.rel $(OUT)/opl4.rel
else
CDEF    :=
CODELOC := 0x0140
CRT     := $(OUT)/crt0.rel
MGLRELS :=
endif
RELS := $(addprefix $(OUT)/,$(addsuffix .rel,$(MODS) $(ASMS)))

all: $(OUT)/$(TARGET).COM

$(OUT):
	mkdir -p $(OUT)

# crt0 do MSXgl (precisa de crt0_config.asm, defines.asm e macros.asm na pasta de saida)
$(OUT)/crt0_config.asm: | $(OUT)
	printf '; crt0 config\nADDR_BOOT=0x0100\nDOS_PARSEARG=1\n.macro ROM_SIGN_MACRO\n.endm\n' > $@
$(OUT)/crt0_dos.rel: $(MGL)/crt0/crt0_dos.asm $(OUT)/crt0_config.asm
	cp $(MGL)/crt0/defines.asm $(MGL)/crt0/macros.asm $(OUT)/
	cd $(OUT) && $(SDAS) -o crt0_dos.rel ../$(MGL)/crt0/crt0_dos.asm
$(OUT)/crt0.rel: $(SRC)/crt0.s | $(OUT)
	$(SDAS) -o $@ $<

$(OUT)/%.rel: $(SRC)/%.c $(wildcard $(SRC)/*.h) | $(OUT)
	$(SDCC) -mz80 --opt-code-size $(CDEF) -c $< -o $@
$(OUT)/%.rel: $(SRC)/%.s | $(OUT)
	$(SDAS) -o $@ $<
$(OUT)/dos.rel: $(MGL)/dos.c | $(OUT)
	$(SDCC) -mz80 --opt-code-size $(CDEF) -c $< -o $@
$(OUT)/dos_mapper.rel: $(MGL)/dos_mapper.c | $(OUT)
	$(SDCC) -mz80 --opt-code-size $(CDEF) -c $< -o $@
$(OUT)/opl4.rel: $(MGL)/audio/opl4.c | $(OUT)
	$(SDCC) -mz80 --opt-code-size $(CDEF) -c $< -o $@

$(OUT)/$(TARGET).ihx: $(CRT) $(RELS) $(MGLRELS)
	$(SDCC) -mz80 --no-std-crt0 --code-loc $(CODELOC) --data-loc 0 $^ -o $@
$(OUT)/$(TARGET).COM: $(OUT)/$(TARGET).ihx
	$(OBJCOPY) -I ihex -O binary --gap-fill 0 $< $@

clean:
	rm -f $(OUT)/*

.PHONY: all clean
