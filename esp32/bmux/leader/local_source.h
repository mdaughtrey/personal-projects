#ifndef __LOCALSOURCE_H__
#define __LOCALSOURCE_H__   

#include <ESP_I2S.h>
#include <BluetoothA2DPSink.h>
#include "source.h"

class local_source : public source {
public:
    inline static local_source * instance = nullptr;
    BluetoothA2DPSink & a2dp_sink;

    static void on_peer_name(char * name)
    {
        instance->set_peer_name(name);
    }

    local_source(BluetoothA2DPSink & a2dp_sink,
        const char * device_name,
        bool output_to_i2s = true,
        void (*stream_reader_cb)(const uint8_t *, uint32_t) = nullptr);
    void vout(const char * fmt, ...);
    void play();
    void pause();
    void stop();
    void next_track();
    void prev_track();
    void volume_up();
    void volume_down();
    void connect();
    void disconnect();
    void forget();
    void activate();
    void deactivate();
    void set_peer_name(const char * name);
    const std::string & get_peer_name();
    state_t & get_state();
};


#endif // __LOCALSOURCE_H__
