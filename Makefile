.PHONY: build dfu-package test clean

build dfu-package test clean:
	$(MAKE) -C platforms/nordic-nrf52840 $@
