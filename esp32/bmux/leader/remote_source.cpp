#include <Arduino.h>
#include <Wire.h>
#include "remote_source.h"

remote_source::remote_source(uint8_t address) : i2c_address(address)
{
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
}

void remote_source::stop()
{
    vout("Stop");
}

void remote_source::next_track()
{
    vout("next_track");
}

void remote_source::prev_track()
{
    vout("prev_track");
}

void remote_source::volume_up()
{
    vout("volume_up");
}

void remote_source::volume_down()
{
    vout("volume_down");
}

void remote_source::disconnect()
{
    vout("disconnect");
}

void remote_source::connect()
{
    vout("connect");
//    a2dp_sink.set_output_active(true);
}

void remote_source::forget()
{
    vout("forget");
}

void remote_source::activate()
{
    vout("activate");
}

void remote_source::deactivate()
{
    vout("deactivate");
}

std::string remote_source::get_name()
{
    vout("get_name");
    return std::string("not set");
}

source::state_t remote_source::get_state()
{
    vout("get_state");
    state_t state = { STOPPED, DISCONNECTED };
    return state;
}
