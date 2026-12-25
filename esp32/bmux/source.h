#ifndef SOURCE_H
#define SOURCE_H
class Source
{
public:

    bool playing;

    typedef enum
    {
        CMD_PLAY,
        CMD_PAUSE,
        CMD_VOLUME_UP,
        CMD_VOLUME_DOWN,
        CMD_NEXT_TRACK,
        CMD_PREVIOUS_TRACK,
        CMD_ACTIVATE,
        CMD_DEACTIVATE,
        CMD_GET_INFO
    } command_t;

    Source() : playing(false) {}

    virtual void play_pause() = 0;
    virtual void volume_up() = 0;
    virtual void volume_down() = 0;
    virtual void next_track() = 0;
    virtual void previous_track() = 0;
    virtual void activate() = 0;
    virtual void deactivate() = 0;
    virtual void get_info() = 0;
};

#endif // SOURCE_H
