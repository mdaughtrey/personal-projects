#ifndef __SOURCES_H__
#define __SOURCES_H__

#include <Arduino.h>
#include <string>

class source {
public:
    typedef enum
    {
        PLAY = 0,
        PAUSE,
        STOP,
        NEXT_TRACK,
        PREV_TRACK,
        VOLUME_UP,
        VOLUME_DOWN,
        DISCONNECT,
        CONNECT,
        FORGET,
        ACTIVATE,
        DEACTIVATE,
        GET_NAME,
        GET_STATUS
    } remote_command_t;

    remote_command_t remote_command;
    
    virtual void play() = 0;
    virtual void pause() = 0;
    virtual void stop() = 0;
    virtual void next_track() = 0;
    virtual void prev_track() = 0;
    virtual void volume_up() = 0;
    virtual void volume_down() = 0;
    virtual void disconnect() = 0;
    virtual void connect() = 0;
    virtual void forget() = 0;
    virtual void activate() = 0;
    virtual void deactivate() = 0;
    virtual std::string get_name() = 0;
    virtual std::string get_status() = 0;
};

#endif // __SOURCES_H__
