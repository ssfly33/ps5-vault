# PS5 Vault -- PS5 screenshots, videos and save data manager (see README.md)
#
#   make        -> build/ps5/PS5Vault.elf and build/ps5/PS5Vault-helper.elf
#                  PS5Vault.elf installs the Media-page web shortcut tile (/user/app/$(TITLE_ID)/sce_sys/) and
#                  then stays running as the helper that serves http://<console-ip>:8090/
#   make tile   -> build/app/$(TITLE_ID)/sce_sys/{param.json,icon0.png}, the files embedded into the installer
#
# Needs the ps5-payload-dev SDK with libcurl, libjpeg and the ps5-payload-dev bundle (libSceIpmi etc. are not
# linked: AppInstUtil is resolved at runtime) in $(PS5_PAYLOAD_SDK), plus clang/lld 18.
#
# Two steps:
#   1. build/ps5/PS5Vault-helper.elf  the helper alone (a payload; the installer embeds the same helper source)
#   2. build/ps5/PS5Vault.elf         installer + helper, with the tile files and jxrlib built in

PS5_PAYLOAD_SDK ?= /opt/ps5-payload-sdk
VERSION ?= 1.4.0
TITLE_ID ?= PSVL00001
APP_OUT := build/app/$(TITLE_ID)

.DEFAULT_GOAL := all

# the helper payload, and the installer (= helper + tile install)
HELPER_SRC := coreorbis/orbis-shims/orbis_paths.cpp coreorbis/orbis-shims/ProsperoNotify.cpp \
	coreorbis/orbis-shims/ProsperoHelper.cpp coreorbis/orbis-shims/ProsperoCrash.cpp \
	coreorbis/orbis-shims/VaultServer.cpp coreorbis/orbis-shims/JxrDecode.cpp coreorbis/orbis-shims/SaveArchive.cpp
CA_SRC := coreorbis/orbis-shims/vault_ca.S
TITLE_DB_SRC := coreorbis/orbis-shims/titledb.S
HELPER_DATA_SRC := coreorbis/orbis-shims/helper_data.S
INSTALLER_SRC := installer/installer_main.cpp $(HELPER_SRC) coreorbis/orbis-shims/ProsperoInstall.cpp

# JPEG XR decoder (jxrlib, New BSD). Only the 22 files used by the decoder are built; the encoder tests and x86
# assembly paths are not needed. __ANSI__ selects jxrlib's portable C path, DISABLE_PERF_MEASUREMENT drops timers.
JXR_DIR := deps/jxrlib
JXR_C_SRC := $(addprefix $(JXR_DIR)/, \
	image/sys/adapthuff.c image/sys/image.c image/sys/strcodec.c image/sys/strPredQuant.c \
	image/sys/strTransform.c image/sys/perfTimerANSI.c \
	image/decode/decode.c image/decode/postprocess.c image/decode/segdec.c image/decode/strdec.c \
	image/decode/strInvTransform.c image/decode/strPredQuantDec.c image/decode/JXRTranscode.c \
	image/encode/encode.c image/encode/segenc.c image/encode/strenc.c image/encode/strFwdTransform.c \
	image/encode/strPredQuantEnc.c \
	jxrgluelib/JXRGlue.c jxrgluelib/JXRGlueJxr.c jxrgluelib/JXRGluePFC.c jxrgluelib/JXRMeta.c)
JXR_DEFS := -D__ANSI__ -DDISABLE_PERF_MEASUREMENT
JXR_INCS := -I$(JXR_DIR) -I$(JXR_DIR)/common/include -I$(JXR_DIR)/image/sys -I$(JXR_DIR)/jxrgluelib

INCS := -Icoreorbis/include-orbis -Icoreorbis/orbis-shims -Ifrontend $(JXR_INCS)
DEFS := -DGENPLUS_PS5_VERSION='"$(VERSION)"' -DGENPLUS_TITLE_ID='"$(TITLE_ID)"'
WARN := -Wall -Wextra -Werror -Wno-unused-parameter -Wno-missing-field-initializers

PS5_CC  := $(PS5_PAYLOAD_SDK)/bin/prospero-clang
PS5_CXX := $(PS5_PAYLOAD_SDK)/bin/prospero-clang++
PS5_OUT := build/ps5
PS5_OPT := -O2 -fPIC -march=znver2 -fno-strict-aliasing
# libcurl, libjpeg and friends are not part of the bare SDK. The ps5-payload-dev bundle ships them under
# target/user/homebrew and a prospero-curl-config wrapper in bin/.
CURL_CONFIG := $(PS5_PAYLOAD_SDK)/bin/prospero-curl-config
CURL_CFLAGS := $(shell $(CURL_CONFIG) --cflags 2>/dev/null)
CURL_LIBS := $(shell $(CURL_CONFIG) --static-libs 2>/dev/null)
HOMEBREW_LIB := $(PS5_PAYLOAD_SDK)/target/user/homebrew/lib
PS5_PAYLOAD_LIBS := $(CURL_LIBS) -L$(HOMEBREW_LIB) -ljpeg -lz -lm -lkernel_sys -lSceNet -lSceNetCtl -lpthread -ldl

# headers and defines for the web server and the JPEG XR wrapper
%/orbis-shims/VaultServer.o: EXTRA_FLAGS = $(CURL_CFLAGS)
%/orbis-shims/VaultServer.o: coreorbis/orbis-shims/vault_page.inc
%/orbis-shims/JxrDecode.o: EXTRA_FLAGS = $(CURL_CFLAGS) $(JXR_DEFS)
$(PS5_OUT)/orbis-shims/vault_ca.o: coreorbis/orbis-shims/vault_ca.S coreorbis/orbis-shims/vault_ca.pem
# the helper alone is installer_main.cpp without the install step
$(PS5_OUT)/installer/helper_main.o: EXTRA_FLAGS = -DGENPLUS_HELPER_ONLY

JXR_OBJ := $(patsubst %.c,$(PS5_OUT)/%.o,$(JXR_C_SRC))
TITLE_DB_OBJ := $(patsubst %.S,$(PS5_OUT)/%.o,$(TITLE_DB_SRC))
HELPER_OBJ := $(PS5_OUT)/installer/helper_main.o $(patsubst %.cpp,$(PS5_OUT)/%.o,$(HELPER_SRC))
CA_OBJ := $(patsubst %.S,$(PS5_OUT)/%.o,$(CA_SRC))
HELPER_OBJ += $(CA_OBJ) $(JXR_OBJ) $(TITLE_DB_OBJ)
INSTALLER_OBJ := $(patsubst %.cpp,$(PS5_OUT)/%.o,$(INSTALLER_SRC)) $(CA_OBJ) $(JXR_OBJ) $(TITLE_DB_OBJ)
HELPER_DATA_OBJ := $(patsubst %.S,$(PS5_OUT)/%.o,$(HELPER_DATA_SRC))
INSTALLER_OBJ += $(HELPER_DATA_OBJ)

$(TITLE_DB_OBJ): deps/titledb/ps5_titles.tsv
$(HELPER_DATA_OBJ): build/ps5/PS5Vault-helper.elf

all: $(PS5_OUT)/PS5Vault.elf $(PS5_OUT)/PS5Vault-helper.elf

$(PS5_OUT)/%.o: %.c
	@mkdir -p $(dir $@)
	$(PS5_CC) $(PS5_OPT) $(INCS) $(JXR_DEFS) -w -c -o $@ $<

$(PS5_OUT)/%.o: %.S
	@mkdir -p $(dir $@)
	$(PS5_CC) -c -o $@ $<

$(PS5_OUT)/%.o: %.cpp coreorbis/include-orbis/*.h coreorbis/orbis-shims/*.h frontend/*.h
	@mkdir -p $(dir $@)
	$(PS5_CXX) -std=c++17 $(PS5_OPT) $(DEFS) $(INCS) $(WARN) $(EXTRA_FLAGS) -c -o $@ $<

$(PS5_OUT)/installer/helper_main.o: installer/installer_main.cpp coreorbis/include-orbis/*.h coreorbis/orbis-shims/*.h
	@mkdir -p $(dir $@)
	$(PS5_CXX) -std=c++17 $(PS5_OPT) $(DEFS) $(INCS) $(WARN) $(EXTRA_FLAGS) -c -o $@ $<

# 1. the helper
$(PS5_OUT)/PS5Vault-helper.elf: $(HELPER_OBJ)
	$(PS5_CXX) -o $@ $^ $(PS5_PAYLOAD_LIBS)

# 2. the installer + helper, with the two tile files inside
APP_FILES := $(APP_OUT)/sce_sys/param.json $(APP_OUT)/sce_sys/icon0.png
APP_DATA_DEFS := -DAPP_PARAM='"$(abspath $(APP_OUT)/sce_sys/param.json)"' \
	-DAPP_ICON0='"$(abspath $(APP_OUT)/sce_sys/icon0.png)"'

$(PS5_OUT)/install_data.o: coreorbis/orbis-shims/install_data.cpp coreorbis/orbis-shims/ProsperoInstall.h $(APP_FILES)
	$(PS5_CXX) -std=c++17 $(PS5_OPT) $(DEFS) $(INCS) $(WARN) $(APP_DATA_DEFS) -c -o $@ $<

$(PS5_OUT)/PS5Vault.elf: $(INSTALLER_OBJ) $(PS5_OUT)/install_data.o
	$(PS5_CXX) -o $@ $^ $(PS5_PAYLOAD_LIBS)
	@echo "built $@ ($$(stat -c %s $@) bytes)"

tile: $(APP_FILES)
app: tile

$(APP_OUT)/sce_sys/param.json: app/sce_sys/param.json
	@mkdir -p $(dir $@)
	sed -E 's/PPSA99232|PPSA99188|PSVL00001/$(TITLE_ID)/g' $< > $@

$(APP_OUT)/sce_sys/%: app/sce_sys/%
	@mkdir -p $(dir $@)
	cp $< $@

clean:
	rm -rf build

.PHONY: all tile app clean
.SECONDARY:
