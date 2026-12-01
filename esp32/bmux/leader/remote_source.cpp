#include <Arduino.h>
#include <Wire.h>
#include "remote_source.h"

remote_source::remote_source(uint8_t address) : i2c_address(address)
{
}


void remote_source::play()
{
    Wire.beginTransmission(i2c_address);
    Wire.write(PLAY);
    Wire.endTransmission();
}

void remote_source::pause()
{
}

void remote_source::stop()
{
}

void remote_source::next_track()
{
}

void remote_source::prev_track()
{
}

void remote_source::volume_up()
{
}

void remote_source::volume_down()
{
}

void remote_source::disconnect()
{
}

void remote_source::connect()
{
//    a2dp_sink.set_output_active(true);
}

void remote_source::forget()
{
}

void remote_source::activate()
{
}

void remote_source::deactivate()
{
}

std::string remote_source::get_name()
{
    return std::string("");
}

std::string remote_source::get_status()
{
    return std::string("");
}
