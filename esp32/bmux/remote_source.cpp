#include "remote_source.h"
//#include <driver/gpio.h>
#include <HardwareSerial.h>

RemoteSource::RemoteSource(uint8_t _device_id) : device_id(_device_id)  
{
    Serial2.begin(115200);
}

void RemoteSource::play_pause()
{
    playing = !playing;
    char buffer[4] = { 0x02, device_id, playing ? CMD_PLAY : CMD_PAUSE, 0x03 };
    Serial2.write(buffer, 4);
}

void RemoteSource::volume_up()
{
    char buffer[4] = { 0x02, device_id, CMD_VOLUME_UP, 0x03 };
    Serial2.write(buffer, 4);
}

void RemoteSource::volume_down()
{
    char buffer[4] = { 0x02, device_id, CMD_VOLUME_DOWN, 0x03 };
    Serial2.write(buffer, 4);
}

void RemoteSource::next_track()
{
    char buffer[4] = { 0x02, device_id, CMD_NEXT_TRACK, 0x03 };
    Serial2.write(buffer, 4);
}

void RemoteSource::previous_track()
{
    char buffer[4] = { 0x02, device_id, CMD_PREVIOUS_TRACK, 0x03 };
    Serial2.write(buffer, 4);
}

void RemoteSource::activate()
{
    char buffer[4] = { 0x02, device_id, CMD_ACTIVATE, 0x03 };
    Serial2.write(buffer, 4);
}

void RemoteSource::deactivate()
{
    char buffer[4] = { 0x02, device_id, CMD_DEACTIVATE, 0x03 };
    Serial2.write(buffer, 4);
}

void RemoteSource::get_info()
{
}
