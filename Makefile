# Thin wrapper around build.sh so `make` works in Codespaces and locally.
#   make                 build the default BlueSMiRF-v2 firmware -> build/BlueSMiRF-v2/
#   make all-targets     build every firmware target under Firmware/
#   make <target>        build one target (BlueSMiRF-v2, Buttons, HardwareTest, SerialToSerialBT, web)
#   make flash PORT=/dev/ttyUSB0 [TARGET=BlueSMiRF-v2]
#                        flash the merged image at 0x0 (needs a machine with the board on a serial port;
#                        a Codespace cannot see your USB ports)
#   make setup | list | clean

TARGET ?= BlueSMiRF-v2
PORT ?= /dev/ttyUSB0
BAUD ?= 921600
ESPTOOL = $(lastword $(sort $(wildcard $(HOME)/.arduino15/packages/esp32/tools/esptool_py/*/esptool.py)))

.PHONY: default all-targets setup list clean flash BlueSMiRF-v2 Buttons HardwareTest SerialToSerialBT web

default:
	./build.sh $(TARGET)

all-targets:
	./build.sh all

setup:
	./build.sh --setup

list:
	@./build.sh --list

clean:
	rm -rf build .build-cache dist

flash: default
	python3 $(ESPTOOL) --chip esp32 --port $(PORT) --baud $(BAUD) write_flash 0x0 $$(ls build/$(TARGET)/*_FULL.bin)

BlueSMiRF-v2 Buttons HardwareTest SerialToSerialBT web:
	./build.sh $@
