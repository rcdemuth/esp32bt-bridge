# Convenience wrapper around build.sh. Examples:
#   make                         build the BlueSMiRF v2 firmware
#   make TARGET=esp32c3-devkit   build one board
#   make boards                  build every board
#   make all                     boards + BlueSMiRF test sketches + host tests
#   make test                    host tests
#   make flash PORT=/dev/ttyUSB0 [TARGET=...]   flash bootloader, partitions and app (keeps settings in NVS)
TARGET ?= bluesmirf-v2
PORT ?= /dev/ttyUSB0

.PHONY: firmware boards all tools test web setup clean flash

firmware:
	./build.sh $(TARGET)

boards:
	./build.sh boards

all:
	./build.sh all

tools:
	./build.sh tools

test:
	./build.sh test

web:
	./build.sh web

setup:
	./build.sh --setup

clean:
	rm -rf build .build-cache

# Writes the app image at 0x10000 plus bootloader/partitions (keeps NVS settings and Bluetooth bonds)
flash:
	cd build/$(TARGET) && python3 $$(ls -d $$HOME/.arduino15/packages/esp32/tools/esptool_py/*/ | sort -V | tail -1)esptool.py \
		--port $(PORT) --baud 921600 write_flash $$(grep -v '^#' flash_args.txt | tr '\n' ' ')
