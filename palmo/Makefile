# Palmo — build con zig cc (eseguibile ARM statico, musl) per Kindle PW3 (i.MX6SL, Cortex-A9).
# Uso:  make            -> build/palmo
#       make deploy     -> copia sul Kindle via SSH (USBNetwork)
#       make clean

ROOT     := ..
TP       := $(ROOT)/terze-parti
LVGL     := $(TP)/lvgl
FBINK    := $(TP)/FBInk
OUT      := $(ROOT)/build
VERSION  := $(shell cat VERSION)

CC       := zig cc -target arm-linux-musleabihf -mcpu=cortex_a9
AR       := zig ar
CFLAGS   := -O2 -g0 -std=gnu11 -D_GNU_SOURCE -ffunction-sections -fdata-sections \
            -DLV_CONF_INCLUDE_SIMPLE -I src -I $(LVGL) -I $(FBINK) \
            -DPALMO_VERSION=\"$(VERSION)\" -Wno-unknown-warning-option
LDFLAGS  := -static -Wl,--gc-sections

LVGL_SRC  := $(shell find $(LVGL)/src -name '*.c' -not -path '*/thorvg/*')
LVGL_OBJ  := $(patsubst $(LVGL)/%.c,$(OUT)/lvgl/%.o,$(LVGL_SRC))
FBINK_SRC := fbink.c cutef8/utf8.c cutef8/dfa.c
FBINK_OBJ := $(patsubst %.c,$(OUT)/fbink/%.o,$(FBINK_SRC))
FBINK_DEF := -DFBINK_FOR_KINDLE -DFBINK_MINIMAL -DFBINK_WITH_DRAW
APP_SRC   := $(wildcard src/*.c)
APP_OBJ   := $(patsubst src/%.c,$(OUT)/obj/%.o,$(APP_SRC))

.PHONY: all clean deploy
all: $(OUT)/palmo

$(OUT)/liblvgl.a: $(LVGL_OBJ)
	@rm -f $@; $(AR) rcs $@ $^

$(OUT)/libfbink.a: $(FBINK_OBJ)
	@rm -f $@; $(AR) rcs $@ $^

$(OUT)/lvgl/%.o: $(LVGL)/%.c src/lv_conf.h
	@mkdir -p $(dir $@); $(CC) $(CFLAGS) -c $< -o $@

$(OUT)/fbink/%.o: $(FBINK)/%.c
	@mkdir -p $(dir $@); $(CC) -O2 -std=gnu11 -D_GNU_SOURCE $(FBINK_DEF) -I $(FBINK) -Wno-unknown-warning-option -c $< -o $@

$(OUT)/obj/%.o: src/%.c $(wildcard src/*.h) src/lv_conf.h VERSION
	@mkdir -p $(dir $@); $(CC) $(CFLAGS) $(FBINK_DEF) -Wall -Wextra -Wno-unused-parameter -c $< -o $@

$(OUT)/palmo: $(APP_OBJ) $(OUT)/liblvgl.a $(OUT)/libfbink.a
	$(CC) $(LDFLAGS) -o $@ $(APP_OBJ) $(OUT)/liblvgl.a $(OUT)/libfbink.a -lm
	@ls -la $@

# deploy: installa la build come versione $(VERSION) e la rende quella in uso
deploy: $(OUT)/palmo
	../strumenti/ks 'mkdir -p /mnt/us/palmo/versioni/$(VERSION)/bin'
	cat $(OUT)/palmo | ../strumenti/ks 'D=/mnt/us/palmo/versioni/$(VERSION); cat > $$D/bin/palmo.new && chmod +x $$D/bin/palmo.new && mv $$D/bin/palmo.new $$D/bin/palmo && echo $(VERSION) > /mnt/us/palmo/versioni/attuale'
	COPYFILE_DISABLE=1 tar --no-mac-metadata -cf /tmp/palmo-deploy.tar --exclude '._*' sistema catalogo.json
	cat /tmp/palmo-deploy.tar | ../strumenti/ks 'cat > /tmp/d.tar && tar -C /mnt/us/palmo -xf /tmp/d.tar && tar -C /mnt/us/palmo/versioni/$(VERSION) -xf /tmp/d.tar && rm /tmp/d.tar'

clean:
	rm -rf $(OUT)/obj $(OUT)/palmo
