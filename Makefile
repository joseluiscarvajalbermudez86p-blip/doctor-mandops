TITLE      := Doctor del Mando
VERSION    := 1.00
TITLE_ID   := DMDO00001
CONTENT_ID := IV0000-DMDO00001_00-DOCTORMANDO00000

TOOLCHAIN  := $(OO_PS4_TOOLCHAIN)
BIN        := $(TOOLCHAIN)/bin/linux
LIBS       := -lc -lkernel -lc++ -lSceVideoOut -lScePad -lSceUserService -lSceSystemService
CXXFLAGS   := --target=x86_64-pc-freebsd12-elf -fPIC -funwind-tables -O2 -isysroot $(TOOLCHAIN) -isystem $(TOOLCHAIN)/include -isystem $(TOOLCHAIN)/include/c++/v1
LDFLAGS    := -m elf_x86_64 -pie --script $(TOOLCHAIN)/link.x --eh-frame-hdr -L$(TOOLCHAIN)/lib $(LIBS) $(TOOLCHAIN)/lib/crt1.o
# Modulos de sistema que vienen con el kit; se copian al compilar
MODULES    := sce_module/libc.prx sce_module/libSceFios2.prx sce_sys/about/right.sprx
FILES      := eboot.bin sce_sys/param.sfo sce_sys/icon0.png $(MODULES)
SFO        := $(BIN)/PkgTool.Core sfo_setentry sce_sys/param.sfo

all: $(CONTENT_ID).pkg

build/main.o: src/main.cpp src/ui.h
	mkdir -p build
	clang++ $(CXXFLAGS) -c -o $@ $<

eboot.bin: build/main.o
	ld.lld $< -o build/app.elf $(LDFLAGS)
	$(BIN)/create-fself -in=build/app.elf -out=build/app.oelf --eboot eboot.bin --paid 0x3800000000000011

$(MODULES):
	mkdir -p $(dir $@)
	cp $(TOOLCHAIN)/samples/hello_world/$@ $@

sce_sys/param.sfo: Makefile
	$(BIN)/PkgTool.Core sfo_new $@
	$(SFO) APP_TYPE --type Integer --maxsize 4 --value 1
	$(SFO) APP_VER --type Utf8 --maxsize 8 --value '$(VERSION)'
	$(SFO) ATTRIBUTE --type Integer --maxsize 4 --value 0
	$(SFO) CATEGORY --type Utf8 --maxsize 4 --value 'gd'
	$(SFO) CONTENT_ID --type Utf8 --maxsize 48 --value '$(CONTENT_ID)'
	$(SFO) DOWNLOAD_DATA_SIZE --type Integer --maxsize 4 --value 0
	$(SFO) SYSTEM_VER --type Integer --maxsize 4 --value 0
	$(SFO) TITLE --type Utf8 --maxsize 128 --value '$(TITLE)'
	$(SFO) TITLE_ID --type Utf8 --maxsize 12 --value '$(TITLE_ID)'
	$(SFO) VERSION --type Utf8 --maxsize 8 --value '$(VERSION)'

pkg.gp4: $(FILES)
	$(BIN)/create-gp4 -out $@ --content-id=$(CONTENT_ID) --files "$(FILES)"

$(CONTENT_ID).pkg: pkg.gp4
	$(BIN)/PkgTool.Core pkg_build $< .

clean:
	rm -rf build sce_module sce_sys/about sce_sys/param.sfo eboot.bin pkg.gp4 *.pkg
