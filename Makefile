#---------------------------------------------------------------------------------
# Makefile para Ajedrez 3DS (Nintendo 3DS Homebrew - C++17 / citro2d / libctru)
#---------------------------------------------------------------------------------
.SUFFIXES:

ifeq ($(strip $(DEVKITARM)),)
$(error "Por favor define DEVKITARM en tu entorno. export DEVKITARM=<ruta a>devkitARM")
endif

TOPDIR ?= $(CURDIR)
include $(DEVKITARM)/3ds_rules

#---------------------------------------------------------------------------------
# Configuracion general del ejecutable y metadatos de la app en 3DS
#---------------------------------------------------------------------------------
TARGET      := chess_3ds
BUILD       := build
SOURCES     := source \
               source/nucleo \
               source/ajedrez \
               source/analisis \
               source/conectividad \
               source/oponentes \
               source/graficos \
               source/interfaz \
               source/entrada \
               source/audio \
               source/modos \
               third_party/qrcodegen \
               third_party/quirc \
               third_party/stockfish11
DATA        := data
INCLUDES    := include third_party/qrcodegen third_party/quirc third_party/stockfish11
GRAPHICS    := gfx
ROMFS       := romfs

APP_TITLE       := Ajedrez 3DS
APP_DESCRIPTION := Ajedrez nativo con tactil DS, IA Stockfish 11 y Lichess
APP_AUTHOR      := Jose Samuel Arroyo
APP_ICON        := $(if $(EN_DIRECTORIO_BUILD),../icon.png,icon.png)

#---------------------------------------------------------------------------------
# Banderas de compilacion optimizadas para Old 3DS y New 3DS (ARM11 MPCore)
#---------------------------------------------------------------------------------
ARCH    := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft

CFLAGS  := -g -Wall -Wextra -Os -mword-relocations \
           -ffunction-sections -fdata-sections \
           $(ARCH)

CFLAGS  += $(INCLUDE) -D__3DS__

# -Os por defecto para UI/menu/conectividad (mejor cache L1 en Old 3DS);
# el nucleo caliente (Stockfish 11, ajedrez y oponentes IA) se eleva a -O3 abajo.
CXXFLAGS := $(CFLAGS) -fno-rtti -fno-exceptions -std=gnu++17 -DNDEBUG -DNO_PREFETCH

ASFLAGS := -g $(ARCH)
LDFLAGS := -specs=3dsx.specs -g $(ARCH) -Wl,--gc-sections -Wl,-Map,$(notdir $*.map)

# Librerias nativas de Nintendo 3DS + portlibs HTTPS (3ds-curl y 3ds-mbedtls)
LIBS    := -lcitro2d -lcitro3d -lcurl -lmbedtls -lmbedx509 -lmbedcrypto -lz -lctru -lm

LIBDIRS := $(CTRULIB) $(PORTLIBS)

#---------------------------------------------------------------------------------
# Compilacion automatica de atlas de sprites (.t3s -> romfs/gfx/*.t3x)
# Se usan rutas relativas (..) para soportar carpetas con espacios en el nombre.
#---------------------------------------------------------------------------------
ifneq ($(EN_DIRECTORIO_BUILD),1)

export OUTPUT   := ../$(TARGET)
export TOPDIR   := ..
export VPATH    := $(foreach dir,$(SOURCES),../$(dir)) \
                   $(foreach dir,$(DATA),../$(dir)) \
                   $(foreach dir,$(GRAPHICS),../$(dir))

export DEPSDIR  := .

CFILES      := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
CPPFILES    := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
SFILES      := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))
BINFILES    := $(foreach dir,$(DATA),$(notdir $(wildcard $(dir)/*.*)))
T3SFILES    := $(foreach dir,$(GRAPHICS),$(notdir $(wildcard $(dir)/*.t3s)))

ifeq ($(strip $(CPPFILES)),)
export LD := $(CC)
else
export LD := $(CXX)
endif

export OFILES_BIN     := $(addsuffix .o,$(BINFILES))
export OFILES_SOURCES := $(CPPFILES:.cpp=.o) $(CFILES:.c=.o) $(SFILES:.s=.o)
export OFILES         := $(OFILES_BIN) $(OFILES_SOURCES)

export HFILES_BIN     := $(addsuffix .h,$(subst .,_,$(BINFILES)))
export T3XFILES       := $(foreach f,$(T3SFILES),../$(ROMFS)/gfx/$(f:.t3s=.t3x))

export INCLUDE        := $(foreach dir,$(INCLUDES),-I../$(dir)) \
                         $(foreach dir,$(LIBDIRS),-I$(dir)/include) \
                         -I.

export LIBPATHS       := $(foreach dir,$(LIBDIRS),-L$(dir)/lib)

export _3DSXDEPS      := $(if $(NO_SMDH),,$(OUTPUT).smdh)

export _3DSXFLAGS     := $(if $(NO_SMDH),,--smdh=$(OUTPUT).smdh) $(if $(strip $(ROMFS)),--romfs=../$(ROMFS),)

.PHONY: $(BUILD) clean all cia

all: $(BUILD)

# Herramienta makerom (en PATH suele venir devkitPro v0.19.0; probado tambien con jakcron/Project_CTR v0.18.3)
MAKEROM ?= makerom

cia: all
	@command -v bannertool >/dev/null 2>&1 || { echo "Error: 'bannertool' no encontrado en PATH. Consulta README.md."; exit 1; }
	@command -v $(MAKEROM) >/dev/null 2>&1 || { echo "Error: '$(MAKEROM)' no encontrado en PATH. Consulta README.md."; exit 1; }
	@echo "Generando banner HOME Menu (bannertool makebanner)..."
	@bannertool makebanner -i gfx/sistema/banner.png -a gfx/sistema/banner.wav -o $(BUILD)/banner.bin
	@echo "Generando icono SMDH (bannertool makesmdh)..."
	@bannertool makesmdh -s "$(APP_TITLE)" -l "$(APP_DESCRIPTION)" -p "$(APP_AUTHOR)" -i icon.png -o $(BUILD)/icon.bin
	@echo "Paso 1/2: Generando $(BUILD)/$(TARGET).cxi con $(MAKEROM) (cia_workaround.rsf + -exefslogo)..."
	$(MAKEROM) -f cxi -target t -exefslogo -o $(BUILD)/$(TARGET).cxi -elf $(TARGET).elf -rsf meta/cia_workaround.rsf -icon $(BUILD)/icon.bin -banner $(BUILD)/banner.bin -DAPP_TITLE="$(APP_TITLE)" -DAPP_PRODUCT_CODE="CTR-P-AJ3D" -DAPP_UNIQUE_ID=0xF7A12 -DAPP_ROMFS=$(ROMFS) -DAPP_CATEGORY=Application -DAPP_USE_ON_SD=true -DAPP_ENCRYPTED=false -DAPP_MEMORY_TYPE=Application -DAPP_SYSTEM_MODE=64MB -DAPP_SYSTEM_MODE_EXT=124MB -DAPP_CPU_SPEED=804MHz -DAPP_ENABLE_L2_CACHE=true -DAPP_VERSION_MAJOR=1
	@echo "Paso 2/2: Empaquetando $(TARGET).cia desde $(BUILD)/$(TARGET).cxi..."
	$(MAKEROM) -f cia -o $(TARGET).cia -content $(BUILD)/$(TARGET).cxi:0:0
	@echo "Paquete generado correctamente: $(TARGET).cia"

$(BUILD):
	@[ -d $@ ] || mkdir -p $@
	@[ -d $(ROMFS)/gfx ] || mkdir -p $(ROMFS)/gfx
	@$(MAKE) --no-print-directory -C $(BUILD) -f ../Makefile EN_DIRECTORIO_BUILD=1

clean:
	@echo Limpiando archivos compilados...
	@rm -fr $(BUILD) $(TARGET).3dsx $(TARGET).smdh $(TARGET).elf $(TARGET).cia $(ROMFS)/gfx/*.t3x

else

.PHONY: all

DEPENDS := $(OFILES:.o=.d)

all: $(OUTPUT).3dsx

$(OUTPUT).3dsx: $(OUTPUT).elf $(_3DSXDEPS) $(T3XFILES)

$(OFILES_SOURCES): $(HFILES_BIN) $(T3XFILES)

# Nucleo caliente a -O3 -fomit-frame-pointer: motor Stockfish 11, generador de jugadas y Analizador
HOT_CORE_OBJS := Tablero.o ValidadorReglas.o AnalizadorPartida.o OponenteMotorPropio.o OponenteStockfish.o PuenteStockfish.o \
                 benchmark.o bitbase.o bitboard.o endgame.o evaluate.o material.o misc.o \
                 movegen.o movepick.o pawns.o position.o psqt.o search.o thread.o timeman.o \
                 tt.o uci.o ucioption.o
$(HOT_CORE_OBJS): CXXFLAGS += -O3 -fomit-frame-pointer

$(OUTPUT).elf: $(OFILES)

# Regla para compilar hojas de sprites con tex3ds hacia romfs/gfx/
../$(ROMFS)/gfx/%.t3x: %.t3s
	@echo "Empaquetando atlas grafico: $(notdir $<) -> $(notdir $@)"
	@tex3ds -i $< -o $@ -H $*.h -d $*.d

-include $(DEPENDS)

endif
