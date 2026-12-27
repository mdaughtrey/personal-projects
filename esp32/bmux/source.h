#ifndef SOURCE_H
#define SOURCE_H

#include <BluetoothA2DPSink.h>

class Source
{
public:

    typedef enum
    {
        CMD_PLAY_PAUSE,
        CMD_VOLUME_UP,
        CMD_VOLUME_DOWN,
        CMD_NEXT_TRACK,
        CMD_PREVIOUS_TRACK,
        CMD_ACTIVATE,
        CMD_DEACTIVATE,
        CMD_GET_INFO
    } command_t;

    struct __attribute__((packed)) state_t
    {
        char peer_name[64] = {"Not Connected"};
        esp_a2d_connection_state_t connection_state;
        esp_a2d_audio_state_t audio_state;
    };
    state_t state;

    virtual void play_pause() = 0;
    virtual void volume_up() = 0;
    virtual void volume_down() = 0;
    virtual void next_track() = 0;
    virtual void previous_track() = 0;
    virtual void activate() = 0;
    virtual void deactivate() = 0;
    virtual state_t & get_info() = 0;
};

#endif // SOURCE_H
