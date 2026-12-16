BOARD ?= xiao_ble/nrf52840/sense
BUILD_DIR ?= $(CURDIR)/../../build/$(subst /,-,$(BOARD))
NRFUTIL ?= adafruit-nrfutil
APP_HEX := $(BUILD_DIR)/nordic-nrf52840/zephyr/zephyr.hex
DFU_ZIP := $(BUILD_DIR)/anchor-dfu.zip
ifeq ($(BOARD),xiao_nrf54lm20a/nrf54lm20a/cpuapp)
EXTRA_CONF_FILE ?= $(CURDIR)/conf/sci-bench.conf;$(CURDIR)/conf/xiao-nrf54lm20a.conf
BUILD_MODE := --no-sysbuild
BOARD_EXTRA_ARGS := -DBOARD_ROOT="$(SEEED_BOARD_ROOT)" -DDTC_OVERLAY_FILE=$(CURDIR)/boards/xiao_nrf54lm20a_nrf54lm20a_cpuapp.overlay
else ifeq ($(BOARD),xiao_nrf54l15/nrf54l15/cpuapp)
EXTRA_CONF_FILE ?= $(CURDIR)/conf/sci-bench.conf;$(CURDIR)/conf/xiao-nrf54l15.conf
BUILD_MODE := --no-sysbuild
BOARD_EXTRA_ARGS := -DDTC_OVERLAY_FILE=$(CURDIR)/boards/xiao_nrf54l15_nrf54l15_cpuapp.overlay
else
EXTRA_CONF_FILE ?= $(CURDIR)/conf/control.conf;$(CURDIR)/conf/sci-bench.conf
endif
ifeq ($(BOARD),xiao_ble/nrf52840/sense)
BOARD_EXTRA_ARGS := -DDTC_OVERLAY_FILE=$(CURDIR)/boards/xiao_ble_nrf52840_sense.overlay
else ifeq ($(BOARD),xiao_ble/nrf52840)
BOARD_EXTRA_ARGS := -DDTC_OVERLAY_FILE=$(CURDIR)/boards/xiao_ble_nrf52840.overlay
endif

.PHONY: build dfu-package test clean

build:
	$(if $(filter xiao_nrf54lm20a/nrf54lm20a/cpuapp,$(BOARD)),$(if $(wildcard $(SEEED_BOARD_ROOT)/boards/seeed/xiao_nrf54lm20a/board.yml),,$(error Set SEEED_BOARD_ROOT to platform-seeedboards/zephyr/nrf)))
	west build $(BUILD_MODE) -p always -b $(BOARD) $(CURDIR) -d $(BUILD_DIR) -- -DEXTRA_CONF_FILE="$(EXTRA_CONF_FILE)" $(BOARD_EXTRA_ARGS)

dfu-package:
	$(if $(BUILD_MODE),$(error This target uses CMSIS-DAP instead of nRF52840 DFU))
	$(NRFUTIL) dfu genpkg --dev-type 0x0052 --dev-revision 52840 --application "$(APP_HEX)" "$(DFU_ZIP)"
	python3 tests/check_dfu_package.py "$(DFU_ZIP)"

test:
	mkdir -p $(CURDIR)/build-host
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror tests/trainer_test.c -o $(CURDIR)/build-host/trainer-test
	$(CURDIR)/build-host/trainer-test

clean:
	rm -rf $(CURDIR)/build-host $(BUILD_DIR)
