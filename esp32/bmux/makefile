PROJ=bmux
PROJDIR=${PWD}
#PORT=/dev/cu.usbserial-01EA920A
PORT_LEADER=/dev/cu.usbserial-0254F464
#PORT=tty.usbserial-0254F464
#PORT=/dev/ttyS0
#PLATFORM=rp2040:rp2040:generic
#PLATFORM=arduino:avr:micro
PLATFORM="esp32:esp32:esp32doit-devkit-v1"
#PLATFORM=esp32:esp32:esp32_2432S028
IMAGE=${PROJ}.ino.bin
ACLI=arduino-cli
#BUILD_PROPERTY=--build-property compiler.cpp.extra_flags="-Wl,-Map=bmux.map"
LEADER_PROPERTY=--build-property build.extra_flags="-DLEADER"


LIBS=/Users/mattd/Library/Arduino15/packages/esp32/hardware/esp32/3.3.12/libraries /Users/mattd/Documents/Arduino/libraries 

all: lb lu s

l: lb lu ls
	
# Build
lb:
#	pushd leader
	cd leader && ${ACLI} compile ${LEADER_PROPERTY} leader.ino -b ${PLATFORM} --output-dir .

lbc:
	cd leader && ${ACLI} compile --clean ${LEADER_PROPERTY} leader.ino -b ${PLATFORM} --output-dir .
#	popd

# Container interactive
ci:
	${DOCKER} run -ti --rm --name ${DOCKERNAME} ${DOCKERNAME}:latest 
		
# Upload - remove and reinsert SS micro every  time
lu:
	cd leader && ${ACLI} upload -i leader.ino.bin -b ${PLATFORM} -p ${PORT_LEADER}
	#${ACLI} upload -i ${PROJDIR}/leader/leader.ino.bin -b ${PLATFORM} -p /dev/cu.usbserial-5B310105271

d:
	${ACLI} debug --input-dir ~/${PROJDIR} -b ${PLATFORM} -p ${PORT}

ur: 
	${ACLI} upload --log-level trace --log-file acli.log -b ${PLATFORM} -p ${PORT} -i /home/mattd/mnt/arduino/projv4/projv4.ino.uf2

a:
	docker attach acli

ls:
	screen -L ${PORT_LEADER} 115200

c:
	cat ${PORT} > serial.log

ctags:
	ctags -R . ${LIBS}
