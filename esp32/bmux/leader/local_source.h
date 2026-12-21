#ifndef __LOCALSOURCE_H__
#define __LOCALSOURCE_H__   

#include <ESP_I2S.h>
#include <BluetoothA2DPSink.h>
#include "source.h"

class local_source : public source {
public:
    inline static local_source * instance = nullptr;
    I2SClass i2s;
    BluetoothA2DPSink a2dp_sink;

    static void on_peer_name(char * name)
    {
        if (instance && name)
        {
            instance->set_peer_name(name);
        }
    }

    // local_source(HardwareSerial & _uart, const char * device_name);
    local_source(const char * device_name);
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
    state_t & get_state();
};


#endif // __LOCALSOURCE_H__
