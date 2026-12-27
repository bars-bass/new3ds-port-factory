# Общие правила сборки портов в .3dsx. Порт задаёт NAME, TITLE, DESC и подключает этот файл.
# Один уровень make и полные пути: переменные окружения между Git Bash и msys2 теряются.
KIT ?= $(abspath $(dir $(abspath $(lastword $(MAKEFILE_LIST))))../../../devkitPro)
BIN := $(KIT)/tools/bin
# TMP задаём явно: без него gcc под Windows пишет временные файлы в C:/WINDOWS.
X := TMP=build TEMP=build TMPDIR=build $(KIT)/devkitARM/bin/arm-none-eabi-
CTRU := $(KIT)/libctru
ifeq ($(wildcard $(CTRU)/lib/libctru.a),)
$(error devkitPro не найден: $(KIT). Передай KIT=<папка devkitPro>)
endif
ARCH := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
FLAGS := -g -O2 -Wall -Wextra -Wno-psabi -mword-relocations -ffunction-sections $(ARCH) -D__3DS__ -Isource -Ibuild -isystem $(CTRU)/include
CXXSTD := -std=gnu++17 -fno-rtti -fno-exceptions
LIBS ?= -lcitro2d -lcitro3d -lctru -lm
SHADERS := $(patsubst source/%.v.pica,build/%_shbin.h,$(wildcard source/*.v.pica))
OBJ := $(patsubst source/%.cpp,build/%.o,$(wildcard source/*.cpp)) $(patsubst source/%.c,build/%.o,$(wildcard source/*.c)) $(SHADERS:_shbin.h=.shbin.o) $(EXTRA)
ROMFILES := $(shell find romfs -type f 2>/dev/null)

all: $(NAME).3dsx
$(NAME).3dsx: build/$(NAME).elf build/$(NAME).smdh $(ROMFILES)
	$(BIN)/3dsxtool.exe $< $@ --smdh=build/$(NAME).smdh --romfs=romfs
build/$(NAME).smdh: Makefile
	$(BIN)/smdhtool.exe --create "$(TITLE)" "$(DESC)" "new3ds-ports" $(CTRU)/default_icon.png $@
build/$(NAME).elf: $(OBJ)
	$(X)g++.exe -specs=3dsx.specs -g $(ARCH) -Wl,--gc-sections,-Map,build/$(NAME).map $(OBJ) -L$(CTRU)/lib $(LIBS) -o $@
build/%.shbin: source/%.v.pica | build
	$(BIN)/picasso.exe -o $@ $<
build/%_shbin.h: build/%.shbin
	$(BIN)/bin2s.exe -a 4 -H $@ $< > build/$*.shbin.s
build/%.shbin.o: build/%_shbin.h
	$(X)gcc.exe $(ARCH) -c build/$*.shbin.s -o $@
build/%.o: source/%.cpp $(SHADERS) | build
	$(X)g++.exe $(FLAGS) $(CXXSTD) -MMD -c $< -o $@
build/%.o: source/%.c | build
	$(X)gcc.exe $(FLAGS) -MMD -c $< -o $@
build:
	mkdir -p build
clean:
	rm -rf build $(NAME).3dsx
.PHONY: all clean
.SECONDARY:
-include $(wildcard build/*.d)
