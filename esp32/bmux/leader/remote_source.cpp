#include <Arduino.h>
#include <esp_now.h>
#include <cstring>
#include "remote_source.h"

namespace {
constexpr uint8_t BROADCAST_MAC[6] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff};
constexpr uint32_t RESPONSE_TIMEOUT_MS = 250;
}

remote_source * remote_source::instance = nullptr;
volatile bool remote_source::response_ready = false;
volatile uint16_t remote_source::response_request_id = 0;
volatile uint8_t remote_source::response_command = 0;
source::state_t remote_source::response_state = {0, 0};
char remote_source::response_peer_name[source::PEER_NAME_SIZE] = {0};

remote_source::remote_source()
    : peer_mac{0}, peer_mac_known(false), request_id(1)
{
    peer_name = "remote source, unset";
    instance = this;
}

remote_source::remote_source(const std::array<uint8_t, 6> &peer)
    : peer_mac(peer), peer_mac_known(true), request_id(1)
{
    peer_name = "remote source, unset";
    instance = this;
    ensure_peer(peer_mac.data());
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

void remote_source::set_peer_mac(const uint8_t *mac)
{
    memcpy(peer_mac.data(), mac, peer_mac.size());
    peer_mac_known = true;
    ensure_peer(peer_mac.data());
}

bool remote_source::ensure_peer(const uint8_t *mac)
{
    if (esp_now_is_peer_exist(mac))
    {
        return true;
    }

    esp_now_peer_info_t peer = {};
    memcpy(peer.peer_addr, mac, sizeof(peer.peer_addr));
    peer.channel = 0;
    peer.encrypt = false;
    esp_err_t add_status = esp_now_add_peer(&peer);
    if (add_status != ESP_OK)
    {
        vout("esp_now_add_peer failed: %d\r\n", add_status);
        return false;
    }
    return true;
}

bool remote_source::send_command(remote_command_t command, uint16_t request)
{
    const uint8_t *destination = peer_mac_known ? peer_mac.data() : BROADCAST_MAC;
    if (!ensure_peer(destination))
    {
        return false;
    }

    espnow_message_t message = {};
    message.type = ESP_NOW_MESSAGE_COMMAND;
    message.command = static_cast<uint8_t>(command);
    message.request_id = request;

    esp_err_t send_status = esp_now_send(destination, reinterpret_cast<const uint8_t *>(&message), sizeof(message));
    if (send_status != ESP_OK)
    {
        vout("esp_now_send failed: %d\r\n", send_status);
        return false;
    }
    return true;
}

bool remote_source::wait_for_response(remote_command_t command, uint16_t request, uint32_t timeout_ms)
{
    const uint32_t deadline = millis() + timeout_ms;
    while (millis() < deadline)
    {
        if (response_ready &&
            response_request_id == request &&
            response_command == static_cast<uint8_t>(command))
        {
            response_ready = false;
            return true;
        }
        delay(1);
    }

    vout("response timeout command=%u request=%u\r\n", command, request);
    return false;
}

void remote_source::play()
{
    vout("play\r\n");
    send_command(PLAY, 0);
}

void remote_source::pause()
{
    vout("pause\r\n");
    send_command(PAUSE, 0);
}

void remote_source::stop()
{
    vout("stop\r\n");
    send_command(STOP, 0);
}

void remote_source::next_track()
{
    vout("next_track\r\n");
    send_command(NEXT_TRACK, 0);
}

void remote_source::prev_track()
{
    vout("prev_track\r\n");
    send_command(PREV_TRACK, 0);
}

void remote_source::volume_up()
{
    vout("volume_up\r\n");
    send_command(VOLUME_UP, 0);
}

void remote_source::volume_down()
{
    vout("volume_down\r\n");
    send_command(VOLUME_DOWN, 0);
}

void remote_source::disconnect()
{
    vout("disconnect\r\n");
    send_command(DISCONNECT, 0);
}

void remote_source::connect()
{
    vout("connect\r\n");
    send_command(CONNECT, 0);
}

void remote_source::forget()
{
    vout("forget\r\n");
    send_command(FORGET, 0);
}

void remote_source::activate()
{
    vout("activate\r\n");
    send_command(ACTIVATE, 0);
}

void remote_source::deactivate()
{
    vout("deactivate\r\n");
    send_command(DEACTIVATE, 0);
}

const std::string & remote_source::get_peer_name()
{
    const uint16_t request = request_id++;
    response_ready = false;
    if (!send_command(GET_NAME, request))
    {
        return peer_name;
    }
    if (!wait_for_response(GET_NAME, request, RESPONSE_TIMEOUT_MS))
    {
        return peer_name;
    }

    peer_name.assign(response_peer_name, response_peer_name + PEER_NAME_SIZE);
    return peer_name;
}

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
    vout("get_state: audio=%u connection=%u\r\n", state.audio, state.connection);
    return state;
}

void remote_source::handle_espnow_receive(const uint8_t *src_mac, const uint8_t *data, size_t len)
{
    if (!instance || len != sizeof(espnow_message_t))
    {
        return;
    }

    espnow_message_t message = {};
    memcpy(&message, data, sizeof(message));
    if (message.type != source::ESP_NOW_MESSAGE_RESPONSE)
    {
        return;
    }

    if (instance->peer_mac_known &&
        memcmp(src_mac, instance->peer_mac.data(), instance->peer_mac.size()) != 0)
    {
        return;
    }

    if (!instance->peer_mac_known)
    {
        instance->set_peer_mac(src_mac);
    }

    response_request_id = message.request_id;
    response_command = message.command;
    response_state = message.state;
    memcpy(response_peer_name, message.peer_name, source::PEER_NAME_SIZE);
    response_ready = true;
}

void remote_source::note_peer(const uint8_t *src_mac)
{
    if (!instance || !src_mac || instance->peer_mac_known)
    {
        return;
    }

    instance->set_peer_mac(src_mac);
}

bool remote_source::is_peer(const uint8_t *src_mac)
{
    if (!instance || !src_mac)
    {
        return false;
    }
    if (!instance->peer_mac_known)
    {
        return true;
    }
    return memcmp(src_mac, instance->peer_mac.data(), instance->peer_mac.size()) == 0;
}
