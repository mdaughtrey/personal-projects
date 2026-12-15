#include <Arduino.h>
#ifdef NOWIRE
#include "driver/i2c_master.h"
#else // NOWIRE
#include <Wire.h>
#endif // NOWIRE
#include "remote_source.h"

#ifdef NOWIRE
remote_source::remote_source(
	uint8_t address,
	i2c_master_dev_handle_t _master_handle
) : i2c_address(address), master_handle(_master_handle)
{
    peer_name = "remote source, unset";
}
#else // NOWIRE
remote_source::remote_source(
	uint8_t address
) : i2c_address(address)
{
    peer_name = "remote source, unset";
}
#endif // NOWIRe

void remote_source::vout(const char * fmt, ...)
{
    if (!verbose)
    {
        return;
    }
    char buffer[256];
    std::string format = "remote_source ";
    format += fmt;
    va_list args;
    va_start(args, fmt);
    vsnprintf(buffer, 255, format.c_str(), args);
    va_end(args);
    Serial.print(buffer);
}

void remote_source::play()
{
    vout("Play");
#ifdef NOWIRE
#else // NOWIRE
    Wire.beginTransmission(i2c_address);
    Wire.write(PLAY);
    Wire.endTransmission();
#endif // NOWIRE
}

void remote_source::pause()
{
    vout("Pause");
#ifdef NOWIRE
#else // NOWIRE
    Wire.beginTransmission(i2c_address);
    Wire.write(PAUSE);
    Wire.endTransmission();
#endif // NOWIRE
}

void remote_source::stop()
{
    vout("Stop");
#ifdef NOWIRE
#else // NOWIRE
    Wire.beginTransmission(i2c_address);
    Wire.write(STOP);
    Wire.endTransmission();
#endif // NOWIRE
}

void remote_source::next_track()
{
    vout("next_track");
#ifdef NOWIRE
#else // NOWIRE
    Wire.beginTransmission(i2c_address);
    Wire.write(NEXT_TRACK);
    Wire.endTransmission();
#endif // NOWIRE
}

void remote_source::prev_track()
{
    vout("prev_track");
#ifdef NOWIRE
#else // NOWIRE
    Wire.beginTransmission(i2c_address);
    Wire.write(PREV_TRACK);
    Wire.endTransmission();
#endif // NOWIRE
}

void remote_source::volume_up()
{
    vout("volume_up");
#ifdef NOWIRE
#else // NOWIRE
    Wire.beginTransmission(i2c_address);
    Wire.write(VOLUME_UP);
    Wire.endTransmission();
#endif // NOWIRE
}

void remote_source::volume_down()
{
    vout("volume_down");
#ifdef NOWIRE
#else // NOWIRE
    Wire.beginTransmission(i2c_address);
    Wire.write(VOLUME_DOWN);
    Wire.endTransmission();
#endif // NOWIRE
}

void remote_source::disconnect()
{
    vout("disconnect");
#ifdef NOWIRE
#else // NOWIRE
    Wire.beginTransmission(i2c_address);
    Wire.write(DISCONNECT);
    Wire.endTransmission();
#endif // NOWIRE
}

void remote_source::connect()
{
    vout("connect");
#ifdef NOWIRE
#else // NOWIRE
    Wire.beginTransmission(i2c_address);
    Wire.write(CONNECT);
    Wire.endTransmission();
#endif // NOWIRE
}

void remote_source::forget()
{
    vout("forget");
#ifdef NOWIRE
#else // NOWIRE
    Wire.beginTransmission(i2c_address);
    Wire.write(FORGET);
    Wire.endTransmission();
#endif // NOWIRE
}

void remote_source::activate()
{
    vout("activate");
#ifdef NOWIRE
#else // NOWIRE
    Wire.beginTransmission(i2c_address);
    Wire.write(ACTIVATE);
    Wire.endTransmission();
#endif // NOWIRE
}

void remote_source::deactivate()
{
    vout("deactivate");
#ifdef NOWIRE
#else // NOWIRE
    Wire.beginTransmission(i2c_address);
    Wire.write(DEACTIVATE);
    Wire.endTransmission();
#endif // NOWIRE
}

#ifdef NOWIRE
const std::string & remote_source::get_peer_name()
{
    vout("get_name: remote address %02x\r\n", i2c_address);
    uint8_t command[] = {i2c_address, GET_NAME};
    uint8_t response[21];

    i2c_master_transmit(master_handle, command, sizeof(command), 1000);

//    ESP_ERROR_CHECK(
//        i2c_master_transmit_receive(
//            slave_dev,
//            &command,
//            1,
//            response,
//            sizeof(response),
//            1000));
//    peer_name = reinterpret_cast<char *>(response);
//    vout("Returning peer name %s\r\n", peer_name.c_str());
    return peer_name;
}

#else // NOWIRE
const std::string & remote_source::get_peer_name()
{
    vout("get_name: remote address %02x\r\n", i2c_address);
    Wire.beginTransmission(i2c_address);
    Wire.write(GET_NAME);
    Wire.endTransmission();
    uint8_t received = Wire.requestFrom(i2c_address, 20);
    vout("received %d bytes \r\n", received);
    peer_name.clear();
//    while (!Wire.available())
//    {
//        vout("wait\r\n");
//        delay(10);
//    }       
    while (Wire.available())
    {
        vout("peer_name.length() %d\r\n", peer_name.length());
        char ch = Wire.read();
        vout("Read char %02x\r\n", ch);
        peer_name += ch;
    }
    vout("Returning peer name %s\r\n", peer_name.c_str());
    return peer_name;
}
#endif // NOWIRE

source::state_t remote_source::get_state()
{
    vout("get_state");
#ifdef NOWIRE
#else // NOWIRE
    Wire.beginTransmission(i2c_address);
    Wire.write(GET_STATE);
    Wire.endTransmission();
    delay(50);
    uint8_t received = Wire.requestFrom(i2c_address, sizeof(state_t));
    vout("received %d bytes \r\n", received);
    std::vector<uint8_t> rx;
    while (rx.size() < 20)
    {
        vout("size %d\r\n", rx.size());
        rx.push_back(static_cast<uint8_t>(Wire.read()));
    }
    vout("get_state: got %d bytes\r\n", rx.size());
    memcpy(&state, rx.data(), sizeof(state_t));
    vout("get_state: audio_state_t %02x connection_state_t %02x\r\n", state.audio, state.connection);
#endif // NOWIRE
    return state;
}
