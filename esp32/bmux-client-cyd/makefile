ARDUINO_CLI ?= arduino-cli
FQBN ?= esp32:esp32:esp32
UPLOAD_SPEED ?= 460800
PARTITION_SCHEME ?= huge_app
PORT ?= /dev/cu.usbserial-31330
BUILD_DIR ?= .build

BOARD = $(FQBN):UploadSpeed=$(UPLOAD_SPEED),PartitionScheme=$(PARTITION_SCHEME)

.PHONY: b u s ctags

TFT_FLAGS = -DUSER_SETUP_LOADED -DILI9341_DRIVER -DTFT_RGB_ORDER=TFT_RGB -DTFT_MISO=12 -DTFT_MOSI=13 \
	-DTFT_SCLK=14 -DTFT_CS=15 -DTFT_DC=2 -DTFT_RST=-1 -DLOAD_GLCD -DLOAD_GFXFF \
	-DSPI_FREQUENCY=20000000 -DSPI_READ_FREQUENCY=16000000 -DSUPPORT_TRANSACTIONS

b:
	$(ARDUINO_CLI) compile --fqbn "$(BOARD)" --build-path "$(BUILD_DIR)" \
		--build-property "compiler.cpp.extra_flags=$(TFT_FLAGS)"

u: b
	$(ARDUINO_CLI) upload --fqbn "$(BOARD)" --build-path "$(BUILD_DIR)" --port "$(PORT)" .

s:
	-rm client.log
	screen -c screenrc -L ${PORT} 115200

ctags:
	ctags -R . ~/Library/Arduino15/* ~/Documents/Arduino/*
