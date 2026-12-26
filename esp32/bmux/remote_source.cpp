#include "remote_source.h"
//#include <driver/gpio.h>
#include <HardwareSerial.h>

RemoteSource::RemoteSource(uint8_t _device_id) : device_id(_device_id)  
{
}

void RemoteSource::play_pause()
{
    char buffer[4] = { 0x02, device_id, CMD_PLAY_PAUSE, 0x03 };
    Serial.printf("Device %d: play_pause\r\n", device_id);
    size_t wrote = Serial2.write(buffer, 4);
    Serial.printf("Device %d: wrote %d bytes\r\n", device_id, wrote);
}

void RemoteSource::volume_up()
{
    char buffer[4] = { 0x02, device_id, CMD_VOLUME_UP, 0x03 };
    Serial.printf("Device %d: volume_up\r\n", device_id);
    size_t wrote = Serial2.write(buffer, 4);
    Serial.printf("Device %d: wrote %d bytes\r\n", device_id, wrote);
}

void RemoteSource::volume_down()
{
    char buffer[4] = { 0x02, device_id, CMD_VOLUME_DOWN, 0x03 };
    Serial.printf("Device %d: volume_down\r\n", device_id);
    size_t wrote = Serial2.write(buffer, 4);
    Serial.printf("Device %d: wrote %d bytes\r\n", device_id, wrote);
}

void RemoteSource::next_track()
{
    char buffer[4] = { 0x02, device_id, CMD_NEXT_TRACK, 0x03 };
    Serial.printf("Device %d: next_track\r\n", device_id);
    size_t wrote = Serial2.write(buffer, 4);
    Serial.printf("Device %d: wrote %d bytes\r\n", device_id, wrote);
}

void RemoteSource::previous_track()
{
    char buffer[4] = { 0x02, device_id, CMD_PREVIOUS_TRACK, 0x03 };
    Serial.printf("Device %d: prev_track\r\n", device_id);
    size_t wrote = Serial2.write(buffer, 4);
    Serial.printf("Device %d: wrote %d bytes\r\n", device_id, wrote);
}

void RemoteSource::activate()
{
    char buffer[4] = { 0x02, device_id, CMD_ACTIVATE, 0x03 };
    Serial.printf("Device %d: activate\r\n", device_id);
    size_t wrote = Serial2.write(buffer, 4);
    Serial.printf("Device %d: wrote %d bytes\r\n", device_id, wrote);
}

void RemoteSource::deactivate()
{
    char buffer[4] = { 0x02, device_id, CMD_DEACTIVATE, 0x03 };
    Serial.printf("Device %d: deactivate\r\n", device_id);
    size_t wrote = Serial2.write(buffer, 4);
    Serial.printf("Device %d: wrote %d bytes\r\n", device_id, wrote);
}

Source::state_t & RemoteSource::get_info()
{
    Serial.printf("Device %d: get_info\r\n", device_id);
    char buffer[4] = { 0x02, device_id, CMD_GET_INFO, 0x03 };
    //char buffer[2] = { 0x02, device_id };
    Serial2.write(buffer, 4);
   // Serial2.write(reinterpret_cast<char *>(&state), sizeof(state));
    //Serial2.write(0x03);
    size_t num_read = Serial2.readBytes(reinterpret_cast<char *>(&remote_state), sizeof(remote_state));
    Serial.printf("get_info read %d bytes\r\n", num_read);
    Serial.printf("get_info read state [%s]\r\n", remote_state.peer_name);

    return remote_state;
}
