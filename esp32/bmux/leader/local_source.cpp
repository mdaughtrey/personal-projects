#include <ESP_I2S.h>
#include <BluetoothA2DPSink.h>
#include "local_source.h"
#include <string>


//local_source * local_source::instance = nullptr;
local_source::local_source(BluetoothA2DPSink & sink,
    const char * device_name,
    bool output_to_i2s,
    void (*stream_reader_cb)(const uint8_t *, uint32_t))
    :  a2dp_sink(sink)
{
    Serial.printf("Starting with %s\r\n", device_name);
    if (stream_reader_cb)
    {
        a2dp_sink.set_stream_reader(stream_reader_cb, output_to_i2s);
    }
    a2dp_sink.start(device_name, true);
    a2dp_sink.set_peer_name_callback(&local_source::on_peer_name);
    Serial.printf("Started\r\n");
    local_source::instance = this;
    peer_name = "local source, unset";
}

void local_source::vout(const char * fmt, ...)
{
    if (!verbose)
    {
        return;
    }
    char buffer[256];
    std::string format = "local_source: ";
    format += fmt;
    va_list args;
    va_start(args, fmt);
    vsnprintf(buffer, 255, format.c_str(), args);
    va_end(args);
    Serial.println(buffer);
}

void local_source::set_peer_name(const char * name)
{
    peer_name.clear();
    int len = strnlen(name, 20);
    peer_name.assign(name, len == 20 ? 20 : len);
    vout("set_peer_name %s\r\n", peer_name.c_str());
}

void local_source::play()
{
    vout("play");
    a2dp_sink.play();
}

void local_source::pause()
{
    vout("pause");
    a2dp_sink.pause();
}

void local_source::stop()
{
    vout("stop");
    a2dp_sink.stop();
}

void local_source::next_track()
{
    vout("next_track");
    a2dp_sink.next();
}

void local_source::prev_track()
{
    vout("prev_track");
    a2dp_sink.previous();
}

void local_source::volume_up()
{
    vout("volume_up");
    a2dp_sink.volume_up();
}

void local_source::volume_down()
{
    vout("volume_down");
    a2dp_sink.volume_down();
}

void local_source::disconnect()
{
    vout("disconnect");
    a2dp_sink.disconnect();
}

void local_source::connect()
{
    vout("connect");
//    a2dp_sink.connect();
}

void local_source::forget()
{
    vout("forget");
//    a2dp_sink.forget();
}

void local_source::activate()
{
    vout("activate");
    a2dp_sink.set_output_active(true);
}

void local_source::deactivate()
{
    vout("deactivate");
    a2dp_sink.set_output_active(false);
}

const std::string & local_source::get_peer_name()
{
//    vout("get_peer_name, peer name is [%s]\r\n", peer_name.c_str());
    return peer_name;
}

source::state_t & local_source::get_state()
{
    vout("get_state");
    state_t state = {
        static_cast<uint8_t>(a2dp_sink.get_audio_state()),
        static_cast<uint8_t>(a2dp_sink.get_connection_state())
    };
    vout("get_state: audio_state_t %02x connection_state_t %02x\r\n", state.audio, state.connection);
    return state;
}
