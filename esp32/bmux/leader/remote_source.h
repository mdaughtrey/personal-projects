#ifndef __REMOTESOURCE_H__
#define __REMOTESOURCE_H__   

#include "source.h"
#include <array>
#include <string>

class remote_source : public source {
public:
    remote_source();
    explicit remote_source(const std::array<uint8_t, 6> &peer_mac);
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
    state_t & get_state();
    static void handle_espnow_receive(const uint8_t *src_mac, const uint8_t *data, size_t len);
    static void note_peer(const uint8_t *src_mac);
    static bool is_peer(const uint8_t *src_mac);

private:
    std::array<uint8_t, 6> peer_mac;
    bool peer_mac_known;
    uint16_t request_id;

    static remote_source * instance;
    static volatile bool response_ready;
    static volatile uint16_t response_request_id;
    static volatile uint8_t response_command;
    static state_t response_state;
    static char response_peer_name[PEER_NAME_SIZE];

    bool ensure_peer(const uint8_t *mac);
    bool send_command(remote_command_t command, uint16_t request);
    bool wait_for_response(remote_command_t command, uint16_t request, uint32_t timeout_ms);
    void set_peer_mac(const uint8_t *mac);
};


#endif // __REMOTESOURCE_H__
