PROJ=bmux
PROJDIR=${PWD}
PORT_LEADER=/dev/cu.usbserial-5B310105271
PORT_FOLLOWER0=/dev/cu.usbserial-5B310120361
PORT_FOLLOWER1=/dev/cu.usbserial-5B340386671
PORT_FOLLOWER2=/dev/cu.usbserial-0254F464
PLATFORM="esp32:esp32:esp32:PartitionScheme=huge_app"
IMAGE=${PROJ}.ino.bin
ACLI=arduino-cli
#SPEED=921600
SPEED=460800
#SPEED=230400
#SPEED=38400

LEADER_PROPERTY=--build-property "build.defines=-DLEADER -DDEVICE_NAME=\"cmux0\" -DDEVICE_ADDRESS_BASE=0x50"
FOLLOWER0_PROPERTY=--build-property "build.defines=-DDEVICE_NAME=\"cmux1\" -DDEVICE_ADDRESS=0x50"
FOLLOWER1_PROPERTY=--build-property "build.defines=-DDEVICE_NAME=\"cmux2\" -DDEVICE_ADDRESS=0x51"
FOLLOWER2_PROPERTY=--build-property "build.defines=-DDEVICE_NAME=\"cmux3\" -DDEVICE_ADDRESS=0x52"


# LIBS=/Users/mattd/Library/Arduino15/packages/esp32/hardware/esp32/3.3.12/libraries /Users/mattd/Documents/Arduino/libraries 
LIBS=/Users/mattd/Library/Arduino15/packages/esp32 /Users/mattd/Documents/Arduino/libraries 

l: lb lu ls
f0: fb0 fu0 fs0
f1: fb1 fu1 fs1
f2: fb2 fu2 fs2


bub: lb lu fb0 fu0
	
# Build
lb:
	cd leader && ${ACLI} compile --clean ${LEADER_PROPERTY} leader.ino -b ${PLATFORM} --output-dir .

fb0:
	cd leader && ${ACLI} compile --clean ${FOLLOWER0_PROPERTY} leader.ino -b ${PLATFORM} --output-dir .

fb1:
	cd leader && ${ACLI} compile --clean ${FOLLOWER1_PROPERTY} leader.ino -b ${PLATFORM} --output-dir .

fb2:
	cd leader && ${ACLI} compile --clean ${FOLLOWER2_PROPERTY} leader.ino -b ${PLATFORM} --output-dir .

lu:
	cd leader && ${ACLI} upload -i leader.ino.bin -b ${PLATFORM} -p ${PORT_LEADER} --upload-property upload.speed=${SPEED}

fu0:
	cd leader && ${ACLI} upload -i leader.ino.bin -b ${PLATFORM} -p ${PORT_FOLLOWER0} --upload-property upload.speed=${SPEED}

fu1:
	cd leader && ${ACLI} upload -i leader.ino.bin -b ${PLATFORM} -p ${PORT_FOLLOWER1} --upload-property upload.speed=${SPEED}

fu2:
	cd leader && ${ACLI} upload -i leader.ino.bin -b ${PLATFORM} -p ${PORT_FOLLOWER2} --upload-property upload.speed=${SPEED}

ls:
	-rm leader.log
	screen -c screenrc.leader ${PORT_LEADER} 115200

fs0:
	-rm follower.log
	screen -c screenrc.follower ${PORT_FOLLOWER0} 115200


ctags:
	ctags -R . ${LIBS}
