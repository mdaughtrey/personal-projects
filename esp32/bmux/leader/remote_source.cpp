#include <Arduino.h>
#include <Wire.h>
#include "remote_source.h"

remote_source::remote_source(uint8_t address) : i2c_address(address)
{
    peer_name = "remote source, unset";
}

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
    Wire.beginTransmission(i2c_address);
    Wire.write(PLAY);
    Wire.endTransmission();
}

void remote_source::pause()
{
    vout("Pause");
    Wire.beginTransmission(i2c_address);
    Wire.write(PAUSE);
    Wire.endTransmission();
}

void remote_source::stop()
{
    vout("Stop");
    Wire.beginTransmission(i2c_address);
    Wire.write(STOP);
    Wire.endTransmission();
}

void remote_source::next_track()
{
    vout("next_track");
    Wire.beginTransmission(i2c_address);
    Wire.write(NEXT_TRACK);
    Wire.endTransmission();
}

void remote_source::prev_track()
{
    vout("prev_track");
    Wire.beginTransmission(i2c_address);
    Wire.write(PREV_TRACK);
    Wire.endTransmission();
}

void remote_source::volume_up()
{
    vout("volume_up");
    Wire.beginTransmission(i2c_address);
    Wire.write(VOLUME_UP);
    Wire.endTransmission();
}

void remote_source::volume_down()
{
    vout("volume_down");
    Wire.beginTransmission(i2c_address);
    Wire.write(VOLUME_DOWN);
    Wire.endTransmission();
}

void remote_source::disconnect()
{
    vout("disconnect");
    Wire.beginTransmission(i2c_address);
    Wire.write(DISCONNECT);
    Wire.endTransmission();
}

void remote_source::connect()
{
    vout("connect");
    Wire.beginTransmission(i2c_address);
    Wire.write(CONNECT);
    Wire.endTransmission();
}

void remote_source::forget()
{
    vout("forget");
    Wire.beginTransmission(i2c_address);
    Wire.write(FORGET);
    Wire.endTransmission();
}

void remote_source::activate()
{
    vout("activate");
    Wire.beginTransmission(i2c_address);
    Wire.write(ACTIVATE);
    Wire.endTransmission();
}

void remote_source::deactivate()
{
    vout("deactivate");
    Wire.beginTransmission(i2c_address);
    Wire.write(DEACTIVATE);
    Wire.endTransmission();
}

const std::string & remote_source::get_peer_name()
{
    vout("get_name: remote address %02x\r\n", i2c_address);
    Wire.beginTransmission(i2c_address);
    Wire.write(GET_NAME);
    Wire.endTransmission();
    delay(50);
    Wire.requestFrom(i2c_address, 20);
    peer_name.clear();
    while (Wire.available())
    {
        char ch = Wire.read();
        vout("Read char %02x\r\n", ch);
        peer_name += ch;
    }
    vout("Returning peer name %s\r\n", peer_name.c_str());
    return peer_name;
}

source::state_t remote_source::get_state()
{
    vout("get_state");
    Wire.beginTransmission(i2c_address);
    Wire.write(GET_STATE);
    Wire.endTransmission();
    delay(50);
    Wire.requestFrom(i2c_address, sizeof(state_t));
    std::vector<uint8_t> rx;
    while (Wire.available())
    {
        rx.push_back(static_cast<uint8_t>(Wire.read()));
    }
    vout("get_state: got %d bytes\r\n", rx.size());
    memcpy(&state, rx.data(), sizeof(state_t));
    vout("get_state: audio_state_t %02x connection_state_t %02x\r\n", state.audio, state.connection);
    return state;
}
