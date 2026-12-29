#ifndef REMOTE_SOURCE_H
#define REMOTE_SOURCE_H
#include <Arduino.h>
#include "source.h"

class RemoteSource : public Source
{
public:
    uint8_t device_id;
    Source::state_t remote_state;
    RemoteSource(uint8_t _device_id);
    void play_pause() override;
    void volume_up() override;
    void volume_down() override;
    void next_track() override;
    void previous_track() override;
    void activate() override;
    void deactivate() override;
    Source::state_t & get_info() override;
#ifdef LEADER
    bool get_info(state_t & snapshot);
#endif
    size_t serial_write(char *, size_t);
};

#endif // REMOTE_SOURCE_H
