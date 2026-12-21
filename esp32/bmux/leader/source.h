#ifndef __SOURCES_H__
#define __SOURCES_H__

#include <Arduino.h>
#include <string>

class source {
public:
    static constexpr uint8_t I2S_DOUT = 25;
    static constexpr uint8_t I2S_BCLK = 26;
    static constexpr uint8_t I2S_LRC = 32;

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
        GET_STATE
    } remote_command_t;

    enum audio_state_t
    {
        SUSPENDED = 0,
        STARTED,
        STOPPED,
        REMOTE_SUSPEND
    };
    enum connection_state_t
    {
        DISCONNECTED = 0,
        CONNECTING,
        CONNECTED,
        DISCONNECTING
    };

    typedef struct __attribute__((packed))
    {
        uint8_t audio;
        uint8_t connection;
        char peer_name[64];
    } state_t;

    state_t state;
    bool verbose;
//    HardwareSerial & uart;
    std::vector<std::string> audio_text = { "Suspended", "Started", "Stopped", "Remote Suspend" };
    std::vector<std::string> connection_text = { "Disconnected", "Connecting", "Connected", "Disconnecting" };
    std::vector<std::string> _command_text = {
        "Play", "Pause", "Stop", "Next Track", "Prev Track", "Volume_Up", "Volume_Down", "Disconnect",
        "Connect", "Forget", "Activate", "Deactivate", "Get State" };

    void set_verbose(bool v) { verbose = v; }

    //source(HardwareSerial & _uart) : verbose(true), peer_name("source, unset"), uart(_uart)  {}
    source() : verbose(true) {}
    const std::string & to_str(audio_state_t state) { return audio_text[state]; }
    const std::string & to_str(connection_state_t state) { return connection_text[state]; }
    const std::string & command_text(uint8_t command) { return _command_text[command]; }
    virtual void vout(const char * fmt, ...) = 0;
    virtual void play() = 0;
    virtual void pause() = 0;
    virtual void stop() = 0;
    virtual void next_track() = 0;
    virtual void prev_track() = 0;
    virtual void volume_up() = 0;
    virtual void volume_down() = 0;
    virtual void connect() = 0;
    virtual void disconnect() = 0;
    virtual void forget() = 0;
    virtual void activate() = 0;
    virtual void deactivate() = 0;
    virtual state_t & get_state() = 0;
};


#endif // __SOURCES_H__
