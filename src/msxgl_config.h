// msxgl_config.h - configuracao do RADPLAY para os modulos do MSXgl que ele usa (dos, dos_mapper, system, audio/opl4).
// TARGET e MSX_VERSION chegam por -D (como no build do MSXgl). Valores = padrao do MSXgl, exceto os marcados [OFF] (nao usados: menos codigo).
#pragma once

#define BIOS_CALL_MAINROM          BIOS_CALL_DIRECT
#define BIOS_CALL_SUBROM           BIOS_CALL_INTERSLOT
#define BIOS_CALL_DISKROM          BIOS_CALL_INTERSLOT
#define VDP_VRAM_ADDR              VDP_VRAM_ADDR_17
#define VDP_UNIT                   VDP_UNIT_U8
#define VDP_USE_VRAM16K            TRUE
#define VDP_USE_SPRITE             TRUE
#define VDP_USE_COMMAND            TRUE
#define VDP_USE_CUSTOM_CMD         FALSE
#define VDP_AUTO_INIT              TRUE
#define VDP_INIT_50HZ              VDP_INIT_ON
#define VDP_USE_UNDOCUMENTED       TRUE
#define VDP_USE_VALIDATOR          TRUE
#define VDP_USE_DEFAULT_PALETTE    FALSE
#define VDP_USE_MSX1_PALETTE       FALSE
#define VDP_USE_DEFAULT_SETTINGS   TRUE
#define VDP_USE_16X16_SPRITE       TRUE
#define VDP_USE_RESTORE_S0         TRUE
#define VDP_ISR_SAFE_MODE          VDP_ISR_SAFE_DEFAULT
#define VDP_USE_PALETTE16          FALSE
#define INPUT_USE_JOYSTICK         TRUE
#define INPUT_USE_KEYBOARD         TRUE
#define INPUT_USE_MOUSE            FALSE
#define INPUT_USE_DETECT           FALSE
#define INPUT_USE_ISR_PROTECTION   TRUE
#define INPUT_JOY_UPDATE           FALSE
#define INPUT_HOLD_SIGNAL          TRUE
#define INPUT_KB_UPDATE            FALSE
#define INPUT_KB_AS_JOYSTICK       FALSE
#define PADDLE_USE_CALIB           FALSE
#define MEM_USE_VALIDATOR          FALSE
#define MEM_USE_FASTCOPY           FALSE
#define MEM_USE_FASTSET            FALSE
#define MEM_USE_DYNAMIC            FALSE
#define MEM_USE_BUILTIN            FALSE
#define PRINT_USE_VALIDATOR        FALSE
#define PRINT_USE_VRAM             FALSE
#define PRINT_USE_SPRITE           FALSE
#define PRINT_USE_FX_SHADOW        FALSE
#define PRINT_USE_FX_OUTLINE       FALSE
#define PRINT_USE_2_PASS_FX        FALSE
#define PRINT_USE_UNIT             FALSE
#define PRINT_WIDTH                PRINT_WIDTH_8
#define PRINT_HEIGHT               PRINT_HEIGHT_8
#define PRINT_COLOR_NUM            1
#define PRINT_SKIP_SPACE           FALSE
#define PRINT_USE_GRAPH            TRUE
#define PRINT_USE_FORMAT           TRUE
#define PRINT_USE_32B              FALSE
#define GAME_USE_STATE             TRUE
#define GAME_USE_VSYNC             TRUE
#define GAME_USE_LOOP              TRUE
#define STRING_USE_FORMAT          TRUE
#define STRING_USE_INT32           FALSE
#define STRING_USE_FROM_INT8       TRUE
#define STRING_USE_FROM_UINT8      TRUE
#define STRING_USE_FROM_INT16      TRUE
#define STRING_USE_FROM_UINT16     TRUE
#define RANDOM_8_METHOD            RANDOM_8_ION
#define RANDOM_16_METHOD           RANDOM_16_XORSHIFT
#define PCMENC_FREQ                PCMENC_11K
#define PT3_SKIP_HEADER            TRUE
#define PT3_AUTOPLAY               FALSE
#define PT3_EXTRA                  TRUE
#define TRILO_USE_SFXPLAY          TRUE
#define TRILO_USE_TREMOLO          TRUE
#define TRILO_USE_TAIL             FALSE
#define DEBUG_TOOL                 DEBUG_DISABLE
#define PROFILE_LEVEL              10
#define DOS_USE_FCB                FALSE   // [OFF] (padrao do MSXgl: TRUE)
#define DOS_USE_HANDLE             TRUE
#define DOS_USE_UTILITIES          FALSE   // [OFF] (padrao do MSXgl: TRUE)
#define DOS_USE_VALIDATOR          TRUE
#define DOS_USE_ERROR_HANDLER      FALSE   // [OFF] (padrao do MSXgl: TRUE)
#define DOS_USE_BIOSCALL           FALSE   // [OFF] (padrao do MSXgl: TRUE)
#define OPL4_USE_WAVE              FALSE   // [OFF] (padrao do MSXgl: TRUE)
#define OPL4_USE_RESUME            FALSE   // [OFF] (padrao do MSXgl: TRUE)
#define OPL4_USE_CHANNEL           FALSE   // [OFF] (padrao do MSXgl: TRUE)

