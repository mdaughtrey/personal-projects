#include "remote_source.h"
#include "vout.h"
#include <HardwareSerial.h>

RemoteSource::RemoteSource(uint8_t _device_id) : device_id(_device_id)  
{
}

size_t RemoteSource::serial_write(char * data, size_t size)
{
    size_t wrote = Serial2.write(data, size);
    vout("serial_write size %d wrote %d\r\n", size, wrote);
    return wrote;
}

void RemoteSource::play_pause()
{
    char buffer[4] = { 0x02, device_id, CMD_PLAY_PAUSE, 0x03 };
    vout("Device %d: play_pause\r\n", device_id);
    size_t wrote = serial_write(buffer, sizeof(buffer));
    vout("Device %d: wrote %d bytes\r\n", device_id, wrote);
}

void RemoteSource::volume_up()
{
    char buffer[4] = { 0x02, device_id, CMD_VOLUME_UP, 0x03 };
    vout("Device %d: volume_up\r\n", device_id);
    size_t wrote = serial_write(buffer, sizeof(buffer));
    vout("Device %d: wrote %d bytes\r\n", device_id, wrote);
}

void RemoteSource::volume_down()
{
    char buffer[4] = { 0x02, device_id, CMD_VOLUME_DOWN, 0x03 };
    vout("Device %d: volume_down\r\n", device_id);
    size_t wrote = serial_write(buffer, sizeof(buffer));
    vout("Device %d: wrote %d bytes\r\n", device_id, wrote);
}

void RemoteSource::next_track()
{
    char buffer[4] = { 0x02, device_id, CMD_NEXT_TRACK, 0x03 };
    vout("Device %d: next_track\r\n", device_id);
    size_t wrote = serial_write(buffer, sizeof(buffer));
    vout("Device %d: wrote %d bytes\r\n", device_id, wrote);
}

void RemoteSource::previous_track()
{
    char buffer[4] = { 0x02, device_id, CMD_PREVIOUS_TRACK, 0x03 };
    vout("Device %d: prev_track\r\n", device_id);
    size_t wrote = serial_write(buffer, sizeof(buffer));
    vout("Device %d: wrote %d bytes\r\n", device_id, wrote);
}

void RemoteSource::activate()
{
    char buffer[4] = { 0x02, device_id, CMD_ACTIVATE, 0x03 };
    vout("Device %d: activate\r\n", device_id);
    size_t wrote = serial_write(buffer, sizeof(buffer));
    vout("Device %d: wrote %d bytes\r\n", device_id, wrote);
}

void RemoteSource::deactivate()
{
    char buffer[4] = { 0x02, device_id, CMD_DEACTIVATE, 0x03 };
    vout("Device %d: deactivate\r\n", device_id);
    size_t wrote = serial_write(buffer, sizeof(buffer));
    vout("Device %d: wrote %d bytes\r\n", device_id, wrote);
}

Source::state_t & RemoteSource::get_info()
{
    vout("Device %d: get_info\r\n", device_id);
    char buffer[4] = { 0x02, device_id, CMD_GET_INFO, 0x03 };
    while (Serial2.available())
    {
        char ch = Serial2.read();
        vout("Dumped %02x\r\n", ch);
    }
    serial_write(buffer, sizeof(buffer));
    size_t num_read = Serial2.readBytes(reinterpret_cast<char *>(&remote_state), sizeof(remote_state));
    vout("get_info read %d bytes\r\n", num_read);
    vout("get_info read state [%s]\r\n", remote_state.peer_name);

    return remote_state;
}
