#include <ESP_I2S.h>
#include <BluetoothA2DPSink.h>
#include "local_source.h"
#include <string>

       //
local_source::local_source(BluetoothA2DPSink & sink, const char * device_name)
    :  a2dp_sink(sink)
{
    a2dp_sink.start(device_name, true);
}

void local_source::play()
{
    a2dp_sink.play();
}

void local_source::pause()
{
    a2dp_sink.pause();
}

void local_source::stop()
{
    a2dp_sink.stop();
}

void local_source::next_track()
{
    a2dp_sink.next();
}

void local_source::prev_track()
{
    a2dp_sink.previous();
}

void local_source::volume_up()
{
    a2dp_sink.volume_up();
}

void local_source::volume_down()
{
    a2dp_sink.volume_down();
}

void local_source::disconnect()
{
    a2dp_sink.set_output_active(false);
}

void local_source::connect()
{
    a2dp_sink.set_output_active(true);
}

void local_source::forget()
{
    a2dp_sink.set_output_active(false);
}

void local_source::activate()
{
}

void local_source::deactivate()
{
}

std::string local_source::get_name()
{
    return std::string("");
}

std::string local_source::get_status()
{
    return std::string("");
}
