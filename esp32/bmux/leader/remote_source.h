#ifndef __REMOTESOURCE_H__
#define __REMOTESOURCE_H__   

#include "sources.h"

class remote_source : public source {
public:
    remote_source(uint8_t i2c_address);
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


#endif // __REMOTESOURCE_H__
