#ifndef __REMOTESOURCE_H__
#define __REMOTESOURCE_H__   

#include "source.h"
#include <HardwareSerial.h>
#include <string>

namespace {
typedef struct __attribute__((packed))
{
    uint8_t magic;
    uint8_t address;
    uint8_t type;
    uint8_t command;
    uint16_t request_id;
    source::state_t state;
//    char peer_name[20];

    uint8_t checksum;
} uart_control_message_t;

inline uint8_t uart_checksum(const uart_control_message_t &msg)
{
    const uint8_t *bytes = reinterpret_cast<const uint8_t *>(&msg);
    uint8_t sum = 0;
    for (size_t ii = 0; ii < sizeof(uart_control_message_t) - 1; ++ii)
    {
        sum ^= bytes[ii];
    }
    return sum;
}
};

class remote_source : public source {
public:
    static constexpr uint8_t UART_MESSAGE_COMMAND = 1;
    static constexpr uint8_t UART_MESSAGE_RESPONSE = 2;
    static constexpr uint8_t UART_MAGIC = 0xA5;
    static constexpr uint8_t UART_BROADCAST_ADDRESS = 0xFF;
    static constexpr uint8_t UART2_RX_PIN = 16;
    static constexpr uint8_t UART2_TX_PIN = 17;
    static constexpr uint32_t UART2_BAUD = 115200;
    static constexpr size_t PEER_NAME_SIZE = 64;

    HardwareSerial & uart;

    remote_source(HardwareSerial & _uart, uint8_t device_address);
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
    state_t & get_state();

private:
    uint8_t address;
    uint16_t request_id;

    static volatile bool response_ready;
    static volatile uint16_t response_request_id;
    static volatile uint8_t response_command;
    static state_t response_state;
    static char response_peer_name[PEER_NAME_SIZE];

    bool send_command(remote_command_t command, uint16_t request);
    bool wait_for_response(remote_command_t command, uint16_t request, uint32_t timeout_ms);
    bool read_message(uart_control_message_t &msg, uint32_t timeout_ms);
    bool send_message(uart_control_message_t &msg);
    static bool validate_message(const uart_control_message_t &msg);
};

#endif // __REMOTESOURCE_H__
