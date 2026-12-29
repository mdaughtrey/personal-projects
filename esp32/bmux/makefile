ARDUINO_CLI ?= arduino-cli
FQBN ?= esp32:esp32:esp32
UPLOAD_SPEED ?= 460800
PARTITION_SCHEME ?= huge_app
#LEADER_PORT ?= /dev/cu.usbserial-0254F464
LEADER_PORT ?= /dev/cu.usbserial-0001
FOLLOWER1_PORT=/dev/cu.usbserial-5B310120361
FOLLOWER2_PORT=/dev/cu.usbserial-5B340386671
FOLLOWER3_PORT=/dev/cu.usbserial-5B310105271
BUILD_DIR ?= .build

BOARD = $(FQBN):UploadSpeed=$(UPLOAD_SPEED),PartitionScheme=$(PARTITION_SCHEME)

#.PHONY: compile upload

LEADER_BP=--build-path .leader --build-property "compiler.cpp.extra_flags=-DLEADER -DBT_NAME=\"MultiSpeaker_1\"" .
FOLLOWER1_BP=--build-path .follower1 --build-property "compiler.cpp.extra_flags=-DDEVICE_ID=1 -DBT_NAME=\"MultiSpeaker_2\"" .
FOLLOWER2_BP=--build-path .follower2 --build-property "compiler.cpp.extra_flags=-DDEVICE_ID=2 -DBT_NAME=\"MultiSpeaker_3\"" .
FOLLOWER3_BP=--build-path .follower3 --build-property "compiler.cpp.extra_flags=-DDEVICE_ID=3 -DBT_NAME=\"MultiSpeaker_4\"" .

ba: lb fb1 fb2 fb3
ua: lu fu1 fu2 fu3

lb:
	$(ARDUINO_CLI) compile --fqbn "$(BOARD)" $(LEADER_BP)

fb1:
	$(ARDUINO_CLI) compile --fqbn "$(BOARD)" $(FOLLOWER1_BP)

fb2:
	$(ARDUINO_CLI) compile --fqbn "$(BOARD)" $(FOLLOWER2_BP)

fb3:
	$(ARDUINO_CLI) compile --fqbn "$(BOARD)" $(FOLLOWER3_BP)

lu: lb
	$(ARDUINO_CLI) upload --fqbn "$(BOARD)" --build-path .leader --port "$(LEADER_PORT)" .

fu1: fb1
	$(ARDUINO_CLI) upload --fqbn "$(BOARD)" --build-path .follower1 --port "$(FOLLOWER1_PORT)" .

fu2: fb2
	$(ARDUINO_CLI) upload --fqbn "$(BOARD)" --build-path .follower2 --port "$(FOLLOWER2_PORT)" .

fu3: fb3
	$(ARDUINO_CLI) upload --fqbn "$(BOARD)" --build-path .follower3 --port "$(FOLLOWER3_PORT)" .

ls:
	-rm leader.log
	screen -c screenrc.leader -L ${LEADER_PORT} 115200

fs1:
	-rm follower1.log
	screen -c screenrc.follower1 -L ${FOLLOWER1_PORT} 115200

fs2:
	-rm follower2.log
	screen -c screenrc.follower2 -L ${FOLLOWER2_PORT} 115200

fs3:
	-rm follower3.log
	screen -c screenrc.follower3 -L ${FOLLOWER3_PORT} 115200

sa:
	left=$(tmux new-window -d -n bmux -P -F '#{pane_id}' screen "$LEADER_PORT" "$baud") && \
	right=$(tmux split-window -h -d -t "$left" -P -F '#{pane_id}' screen "$FOLLOWER1_PORT" "$baud") && \
	tmux split-window -v -d -t "$left" screen "$FOLLOWER2_PORT" "$baud" && \ 
	tmux split-window -v -d -t "$right" screen "$FOLLOWER3_PORT "$baud" && \
	tmux select-window -t "$left"

ctags:
	ctags -R . ~/Library/Arduino15/* ~/Documents/Arduino/*
