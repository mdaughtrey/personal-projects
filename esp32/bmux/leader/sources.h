#ifndef __SOURCES_H__
#define __SOURCES_H__

#include <Arduino.h>

class source {
public:
    virtual void play() = 0;
    virtual void pause() = 0;
    virtual void stop() = 0;
    virtual void next_track() = 0;
    virtual void prev_track() = 0;
    virtual void volume_up() = 0;
    virtual void volume_down() = 0;
    virtual void disconnect() = 0;
    virtual void forget() = 0;
};

#endif // __SOURCES_H__
