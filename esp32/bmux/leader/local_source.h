#ifndef __LOCALSOURCE_H__
#define __LOCALSOURCE_H__   

#include <ESP_I2S.h>
#include <BluetoothA2DPSink.h>
#include "sources.h"

class local_source : public source {
public:
// Create Bluetooth A2DP sink
    I2SClass i2s;
    BluetoothA2DPSink a2dp_sink;

    local_source(const char * device_name);
    void play();
    void pause();
    void stop();
    void next_track();
    void prev_track();
    void volume_up();
    void volume_down();
    void disconnect();
    void forget();
};


#endif // __LOCALSOURCE_H__
