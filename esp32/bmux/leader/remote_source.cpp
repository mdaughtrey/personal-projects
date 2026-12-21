#include <Arduino.h>
#include <HardwareSerial.h>
#include <cstring>
#include "remote_source.h"

namespace {
constexpr uint32_t RESPONSE_TIMEOUT_MS = 1000;
constexpr uint8_t UART2_TX_PIN = 17;

inline void release_tx_line()
{
    pinMode(UART2_TX_PIN, INPUT);
}

inline void drive_tx_line()
{
    //pinMode(UART2_TX_PIN, OUTPUT);
    //uart.begin(UART2_BAUD, SERIAL_8N1, UART2_RX_PIN, UART2_TX_PIN);
}
}

volatile bool remote_source::response_ready = false;
volatile uint16_t remote_source::response_request_id = 0;
volatile uint8_t remote_source::response_command = 0;
source::state_t remote_source::response_state = {0, 0};
char remote_source::response_peer_name[PEER_NAME_SIZE] = {0};

remote_source::remote_source(HardwareSerial & _uart, uint8_t device_address)
    : uart(_uart),  address(device_address), request_id(1)
{
    uart.begin(UART2_BAUD, SERIAL_8N1, UART2_RX_PIN, UART2_TX_PIN);
//    release_tx_line();
    strcpy(state.peer_name, "unset");
    verbose = true;
}

void remote_source::vout(const char * fmt, ...)
{
    if (!verbose)
    {
        return;
    }

    char buffer[256];
    std::string format = "remote_source ";
    format += fmt;
    va_list args;
    va_start(args, fmt);
    vsnprintf(buffer, sizeof(buffer) - 1, format.c_str(), args);
    va_end(args);
    Serial.print(buffer);
}

bool remote_source::validate_message(const uart_control_message_t &msg)
{
    if (msg.magic != UART_MAGIC)
    {
        return false;
    }
    return msg.checksum == uart_checksum(msg);
}

bool remote_source::read_message(uart_control_message_t &msg, uint32_t timeout_ms)
{
    if (!uart)
    {
        return false;
    }

    const uint32_t deadline = millis() + timeout_ms;
    while (millis() < deadline)
    {
        if (uart.available() < static_cast<int>(sizeof(uart_control_message_t)))
        {
            delay(1);
            continue;
        }

        if (uart.peek() != UART_MAGIC)
        {
            uart.read();
            continue;
        }

        int read_len = uart.readBytes(reinterpret_cast<char *>(&msg), sizeof(uart_control_message_t));
        if (read_len != static_cast<int>(sizeof(uart_control_message_t)))
        {
            continue;
        }
        if (!validate_message(msg))
        {
            continue;
        }
        if (msg.address != address && msg.address != UART_BROADCAST_ADDRESS)
        {
            continue;
        }
        return true;
    }

    return false;
}

bool remote_source::send_message(uart_control_message_t &msg)
{
    if (!uart)
    {
        vout("no uart?\r\n");
        return false;
    }

    msg.magic = UART_MAGIC;
    msg.address = address;
    msg.checksum = uart_checksum(msg);

    uart.begin(UART2_BAUD, SERIAL_8N1, UART2_RX_PIN, UART2_TX_PIN);
    size_t written = uart.write(reinterpret_cast<const uint8_t *>(&msg), sizeof(msg));
    uart.flush();
    release_tx_line();
    return written == sizeof(msg);
}

bool remote_source::send_command(remote_command_t command, uint16_t request)
{
    vout("send_command\r\n");
    uart_control_message_t msg = {};
    msg.type = UART_MESSAGE_COMMAND;
    msg.command = static_cast<uint8_t>(command);
    msg.request_id = request;
    return send_message(msg);
}

bool remote_source::wait_for_response(remote_command_t command, uint16_t request, uint32_t timeout_ms)
{
//    release_tx_line();
    vout("wait_for_response\r\n");

    const uint32_t deadline = millis() + timeout_ms;
    while (millis() < deadline)
    {
        uart_control_message_t msg = {};
        if (!read_message(msg, 5))
        {
            continue;
        }
        vout("got something\r\n");
        if (msg.type != UART_MESSAGE_RESPONSE)
        {
            continue;
        }
        vout("got a response\r\n");
        response_request_id = msg.request_id;
        response_command = msg.command;
        response_state = msg.state;
        memcpy(response_peer_name, msg.peer_name, PEER_NAME_SIZE);
        response_ready = true;

        if (response_request_id == request &&
            response_command == static_cast<uint8_t>(command))
        {
            response_ready = false;
//            drive_tx_line();
            return true;
        }
    }

//    drive_tx_line();
    vout("response timeout command=%s request=%u\r\n", command_text(command).c_str(), request);
    return false;
}

void remote_source::play() { send_command(PLAY, 0); }
void remote_source::pause() { send_command(PAUSE, 0); }
void remote_source::stop() { send_command(STOP, 0); }
void remote_source::next_track() { send_command(NEXT_TRACK, 0); }
void remote_source::prev_track() { send_command(PREV_TRACK, 0); }
void remote_source::volume_up() { send_command(VOLUME_UP, 0); }
void remote_source::volume_down() { send_command(VOLUME_DOWN, 0); }
void remote_source::disconnect() { send_command(DISCONNECT, 0); }
void remote_source::connect() { send_command(CONNECT, 0); }
void remote_source::forget() { send_command(FORGET, 0); }
void remote_source::activate() { send_command(ACTIVATE, 0); }
void remote_source::deactivate() { send_command(DEACTIVATE, 0); }

//const std::string & remote_source::get_peer_name()
//{
//    vout("get_peer_name\r\n");
//    const uint16_t request = request_id++;
//    response_ready = false;
//    if (!send_command(GET_NAME, request))
//    {
//        return peer_name;
//    }
//    if (!wait_for_response(GET_NAME, request, RESPONSE_TIMEOUT_MS))
//    {
//        return peer_name;
//    }
//
//    peer_name.assign(response_peer_name, response_peer_name + PEER_NAME_SIZE);
//    return peer_name;
//}

source::state_t & remote_source::get_state()
{
    const uint16_t request = request_id++;
    response_ready = false;
    if (!send_command(GET_STATE, request))
    {
        return state;
    }
    if (!wait_for_response(GET_STATE, request, RESPONSE_TIMEOUT_MS))
    {
        return state;
    }

    state = response_state;
    return state;
}
