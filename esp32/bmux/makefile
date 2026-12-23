ARDUINO_CLI ?= arduino-cli
FQBN ?= esp32:esp32:esp32
UPLOAD_SPEED ?= 460800
PORT ?= /dev/cu.usbserial-0254F464
BUILD_DIR ?= .build

BOARD = $(FQBN):UploadSpeed=$(UPLOAD_SPEED)

.PHONY: compile upload

c:
	$(ARDUINO_CLI) compile --fqbn "$(BOARD)" --build-path "$(BUILD_DIR)" .

u: compile
	$(ARDUINO_CLI) upload --fqbn "$(BOARD)" --build-path "$(BUILD_DIR)" --port "$(PORT)" .

s:
	screen -L ${PORT} 115200

ctags:
	ctags -R . ~/Library/Arduino15/* ~/Documents/Arduino/*
