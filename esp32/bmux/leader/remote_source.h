#ifndef __REMOTESOURCE_H__
#define __REMOTESOURCE_H__   

#include "source.h"
#include <string>

class remote_source : public source {
public:
    uint8_t i2c_address;
#ifdef NOWIRE
    i2c_master_dev_handle_t master_handle;
    remote_source(uint8_t i2c_address, i2c_master_dev_handle_t master_handle);
#else // NOWIRE
    remote_source(uint8_t i2c_address);
#endif // NOWIRE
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
    const std::string & get_peer_name();
    state_t get_state();
    void handle_command(remote_command_t);
};


#endif // __REMOTESOURCE_H__
