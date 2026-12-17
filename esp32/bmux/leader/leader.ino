#include <esp_task_wdt.h>
#include <WiFi.h>
#include <esp_now.h>
#include <algorithm>
#include <array>
#include <local_source.h>
#include <remote_source.h>

#ifdef LEADER
constexpr uint8_t NUM_SOURCES = 2;
#else
constexpr uint8_t NUM_SOURCES = 1;
#endif

constexpr uint8_t WDT_TIMEOUT = 2000;
constexpr uint8_t I2S_DOUT = 25;
constexpr uint8_t I2S_BCLK = 26;
constexpr uint8_t I2S_LRC = 32;

typedef struct
{
    char key;
    const __FlashStringHelper * help;
    void (*fun)();
} Command;
#define FSH(s) reinterpret_cast<const __FlashStringHelper *>(s)

I2SClass i2s;
BluetoothA2DPSink a2dp_sink(i2s);

Command * commandset;
int16_t param;
bool verbose = true;
source * sources[NUM_SOURCES];
source * current_source = nullptr;

#ifdef LEADER
constexpr size_t AUDIO_BUFFER_SIZE = 32768;
uint8_t audio_buffer[AUDIO_BUFFER_SIZE];
volatile size_t audio_head = 0;
volatile size_t audio_tail = 0;
portMUX_TYPE audio_mux = portMUX_INITIALIZER_UNLOCKED;
#else
std::array<uint8_t, 6> leader_mac = {0};
bool leader_mac_known = false;
bool stream_enabled = false;
uint16_t stream_sequence = 0;
#endif

void vout(const char * fmt, ...)
{
    if (!verbose)
    {
        return;
    }

    char buffer[256];
    std::string format = "main: ";
    format += fmt;
    va_list args;
    va_start(args, fmt);
    vsnprintf(buffer, sizeof(buffer) - 1, format.c_str(), args);
    va_end(args);
    Serial.print(buffer);
}

bool ensure_espnow_peer(const uint8_t *peer_mac)
{
    if (esp_now_is_peer_exist(peer_mac))
    {
        return true;
    }

    esp_now_peer_info_t peer = {};
    memcpy(peer.peer_addr, peer_mac, sizeof(peer.peer_addr));
    peer.channel = 0;
    peer.encrypt = false;
    return esp_now_add_peer(&peer) == ESP_OK;
}

#ifdef LEADER
void enqueue_audio(const uint8_t *data, size_t len)
{
    portENTER_CRITICAL(&audio_mux);
    for (size_t ii = 0; ii < len; ++ii)
    {
        size_t next_head = (audio_head + 1) % AUDIO_BUFFER_SIZE;
        if (next_head == audio_tail)
        {
            audio_tail = (audio_tail + 1) % AUDIO_BUFFER_SIZE;
        }
        audio_buffer[audio_head] = data[ii];
        audio_head = next_head;
    }
    portEXIT_CRITICAL(&audio_mux);
}

size_t dequeue_audio(uint8_t *data, size_t max_len)
{
    size_t read_len = 0;
    portENTER_CRITICAL(&audio_mux);
    while (read_len < max_len && audio_tail != audio_head)
    {
        data[read_len++] = audio_buffer[audio_tail];
        audio_tail = (audio_tail + 1) % AUDIO_BUFFER_SIZE;
    }
    portEXIT_CRITICAL(&audio_mux);
    return read_len;
}
#else
void follower_stream_reader(const uint8_t *data, uint32_t len)
{
    if (!leader_mac_known || !stream_enabled || !data || len == 0)
    {
        return;
    }

    size_t offset = 0;
    while (offset < len)
    {
        const uint8_t chunk = std::min<size_t>(source::ESP_NOW_AUDIO_PAYLOAD_SIZE, len - offset);
        espnow_audio_packet_t packet = {};
        packet.type = source::ESP_NOW_MESSAGE_AUDIO;
        packet.sequence = stream_sequence++;
        packet.payload_size = chunk;
        memcpy(packet.payload, data + offset, chunk);
        esp_err_t send_status = esp_now_send(leader_mac.data(), reinterpret_cast<const uint8_t *>(&packet), sizeof(packet));
        if (send_status != ESP_OK)
        {
            return;
        }
        offset += chunk;
    }
}
#endif

#ifndef LEADER
void handle_remote_command(const espnow_message_t &request, const uint8_t *source_mac)
{
    if (!leader_mac_known)
    {
        memcpy(leader_mac.data(), source_mac, leader_mac.size());
        leader_mac_known = true;
    }

    const source::remote_command_t command = static_cast<source::remote_command_t>(request.command);
    switch (command)
    {
        case source::PLAY: current_source->play(); return;
        case source::PAUSE: current_source->pause(); return;
        case source::STOP: current_source->stop(); return;
        case source::NEXT_TRACK: current_source->next_track(); return;
        case source::PREV_TRACK: current_source->prev_track(); return;
        case source::VOLUME_UP: current_source->volume_up(); return;
        case source::VOLUME_DOWN: current_source->volume_down(); return;
        case source::DISCONNECT: current_source->disconnect(); return;
        case source::CONNECT: current_source->connect(); return;
        case source::FORGET: current_source->forget(); return;
        case source::ACTIVATE:
            stream_enabled = true;
            current_source->activate();
            return;
        case source::DEACTIVATE:
            stream_enabled = false;
            current_source->deactivate();
            return;
        case source::GET_NAME:
            {
                vout("handle_remote_command GET_NAME\r\n");
                espnow_message_t response = {};
                response.type = source::ESP_NOW_MESSAGE_RESPONSE;
                response.command = request.command;
                response.request_id = request.request_id;
                std::string peer_name = current_source->get_peer_name();
                const size_t copy_len = std::min(peer_name.length(), source::PEER_NAME_SIZE);
                memcpy(response.peer_name, peer_name.c_str(), copy_len);
                if (!ensure_espnow_peer(source_mac))
                {
                    vout("failed to register response peer\r\n");
                    return;
                }

                esp_err_t send_status = esp_now_send(source_mac, reinterpret_cast<const uint8_t *>(&response), sizeof(response));
                if (send_status != ESP_OK)
                {
                    vout("response send failed: %d\r\n", send_status);
                }
                break;
            }

        case source::GET_STATE:
            {
                vout("handle_remote_command GET_STATE\r\n");
                espnow_message_t response = {};
                response.type = source::ESP_NOW_MESSAGE_RESPONSE;
                response.command = request.command;
                response.request_id = request.request_id;

                memcpy(&response.state, &current_source->get_state(), sizeof(response.state));
                if (!ensure_espnow_peer(source_mac))
                {
                    vout("failed to register response peer\r\n");
                    return;
                }

                esp_err_t send_status = esp_now_send(source_mac, reinterpret_cast<const uint8_t *>(&response), sizeof(response));
                if (send_status != ESP_OK)
                {
                    vout("response send failed: %d\r\n", send_status);
                }
                break;
            }
            break;
    }

//    espnow_message_t response = {};
//    response.type = source::ESP_NOW_MESSAGE_RESPONSE;
//    response.command = request.command;
//    response.request_id = request.request_id;
//    response.state = current_source->get_state();
//
//    memset(response.peer_name, ' ', source::PEER_NAME_SIZE);
//    std::string remote_name = current_source->get_peer_name();
//    const size_t copy_len = std::min(remote_name.length(), source::PEER_NAME_SIZE);
//    memcpy(response.peer_name, remote_name.c_str(), copy_len);
//
//    if (!ensure_espnow_peer(source_mac))
//    {
//        vout("failed to register response peer\r\n");
//        return;
//    }
//
//    esp_err_t send_status = esp_now_send(source_mac, reinterpret_cast<const uint8_t *>(&response), sizeof(response));
//    if (send_status != ESP_OK)
//    {
//        vout("response send failed: %d\r\n", send_status);
//    }
}
#endif

void on_espnow_receive(const esp_now_recv_info_t *info, const uint8_t *data, int len)
{
    if (!info || !data || len <= 0)
    {
        return;
    }

    const uint8_t message_type = data[0];

#ifdef LEADER
    if (message_type == source::ESP_NOW_MESSAGE_RESPONSE && len == sizeof(espnow_message_t))
    {
        remote_source::handle_espnow_receive(info->src_addr, data, len);
        return;
    }

    if (message_type == source::ESP_NOW_MESSAGE_AUDIO && len == sizeof(espnow_audio_packet_t))
    {
        if (!remote_source::is_peer(info->src_addr))
        {
            return;
        }
        remote_source::note_peer(info->src_addr);
        if (NUM_SOURCES > 1 && current_source == sources[1])
        {
            espnow_audio_packet_t packet = {};
            memcpy(&packet, data, sizeof(packet));
            const size_t payload_size = std::min<size_t>(packet.payload_size, source::ESP_NOW_AUDIO_PAYLOAD_SIZE);
            enqueue_audio(packet.payload, payload_size);
        }
    }
#else
    if (message_type != source::ESP_NOW_MESSAGE_COMMAND || len != sizeof(espnow_message_t))
    {
        return;
    }

    espnow_message_t request = {};
    memcpy(&request, data, sizeof(request));
    handle_remote_command(request, info->src_addr);
#endif
}

void on_espnow_send(const esp_now_send_info_t *tx_info, esp_now_send_status_t status)
{
    if (!verbose || !tx_info || status == ESP_NOW_SEND_SUCCESS)
    {
        return;
    }
    const uint8_t *mac_addr = tx_info->des_addr;
    vout("send failed to %02x:%02x:%02x:%02x:%02x:%02x\r\n",
        mac_addr[0], mac_addr[1], mac_addr[2], mac_addr[3], mac_addr[4], mac_addr[5]);
}

bool init_espnow()
{
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);
    if (esp_now_init() != ESP_OK)
    {
        return false;
    }

    if (esp_now_register_recv_cb(on_espnow_receive) != ESP_OK)
    {
        return false;
    }
    if (esp_now_register_send_cb(on_espnow_send) != ESP_OK)
    {
        return false;
    }

#ifdef LEADER
    constexpr uint8_t BROADCAST_MAC[6] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff};
    if (!ensure_espnow_peer(BROADCAST_MAC))
    {
        return false;
    }
#endif

    return true;
}

void cmd_help();
void cmd_disconnect(uint16_t)
{
    current_source->disconnect();
}

void cmd_forget(uint16_t)
{
    current_source->forget();
}

void cmd_list_sources()
{
    for (auto ii = 0; ii < NUM_SOURCES; ii++)
    {
        Serial.printf("Source %u: [%s]\r\n", ii, sources[ii]->get_peer_name().c_str());
    }
}

void cmd_play()
{
    current_source->play();
}

void cmd_pause()
{
    current_source->pause();
}

void cmd_select_source(uint16_t source_num)
{
    if (source_num >= NUM_SOURCES)
    {
        return;
    }
    if (current_source)
    {
        current_source->deactivate();
    }
    current_source = sources[source_num];
    current_source->activate();
}

void cmd_volume_down()
{
    current_source->volume_down();
}

void cmd_volume_up()
{
    current_source->volume_up();
}

void cmd_next_track()
{
    current_source->next_track();
}

void cmd_prev_track()
{
    current_source->prev_track();
}

void set_verbose(bool value)
{
    for (auto ii = 0; ii < NUM_SOURCES; ii++)
    {
        sources[ii]->set_verbose(value);
    }
    Serial.printf("Verbose %d\r\n", value);
}

void cmd_toggle_verbose()
{
    verbose = !verbose;
    set_verbose(verbose);
}

void cmd_initialize()
{
}

void cmd_get_states()
{
    for (auto ii = 0; ii < NUM_SOURCES; ii++)
    {
        source::state_t state = sources[ii]->get_state();
        Serial.printf("Source %u: %s %s\r\n", ii,
            sources[ii]->to_str(static_cast<source::audio_state_t>(state.audio)).c_str(),
            sources[ii]->to_str(static_cast<source::connection_state_t>(state.connection)).c_str());
    }
}

const char help_param0[] PROGMEM = "param = 0";
const char help_disconnect[] PROGMEM = "Disconnect (param)";
const char help_forget[] PROGMEM = "Forget (param)";
const char help_list_sources[] PROGMEM = "List sources";
const char help_play[] PROGMEM = "Play current source";
const char help_pause[] PROGMEM = "Pause current source";
const char help_reset[] PROGMEM = "Watchdog Reset";
const char help_select[] PROGMEM = "Select source (param)";
const char help_states[] PROGMEM = "Get connection states";
const char help_volume_down[] PROGMEM = "Volume Down";
const char help_volume_up[] PROGMEM = "Volume Up";
const char help_next_track[] PROGMEM = "Next Track";
const char help_prev_track[] PROGMEM = "Previous Track";
const char help_toggle_verbose[] PROGMEM = "Toggle Verbose";
const char help_init[] PROGMEM = "Initialize";
const char help_help[] PROGMEM = "Help";
const char empty[] PROGMEM = "";

Command commands_main[] = {
{'c', FSH(help_param0), []() { param = 0; }},
{'d', FSH(help_disconnect), []() { cmd_disconnect(param); }},
{'f', FSH(help_forget), []() { cmd_forget(param); }},
{'i', FSH(help_init), []() { cmd_initialize(); }},
{'l', FSH(help_list_sources), []() { cmd_list_sources(); }},
{'p', FSH(help_play), []() { cmd_play(); }},
{'P', FSH(help_pause), []() { cmd_pause(); }},
{'R', FSH(help_reset), []() { vout("RESET\r\n"); while (true) {} }},
{'s', FSH(help_select), []() { cmd_select_source(param); }},
{'S', FSH(help_states), []() { cmd_get_states(); }},
{'v', FSH(help_toggle_verbose), []() { cmd_toggle_verbose(); }},
{'[', FSH(help_volume_down), []() { cmd_volume_down(); }},
{']', FSH(help_volume_up), []() { cmd_volume_up(); }},
{'.', FSH(help_next_track), []() { cmd_next_track(); }},
{',', FSH(help_prev_track), []() { cmd_prev_track(); }},
{'h', FSH(help_help), []() { cmd_help(); }},
{'&', FSH(empty), []() {}},
};

const char dashes[] PROGMEM = "-------------------------------------------------------\r\n";
void cmd_help()
{
    Serial.printf("%s\r\n", FSH(dashes));
    for (Command *iter = commandset; iter->key != '&'; iter++)
    {
        Serial.printf("%c: %s\r\n", iter->key, iter->help);
    }
}

void handleCommand()
{
    uint8_t lastCommand = Serial.read();
    for (Command *iter = commandset; iter->key != '&'; iter++)
    {
        if (iter->key == lastCommand)
        {
            iter->fun();
            return;
        }
    }

    if (lastCommand >= '0' && lastCommand <= '9')
    {
        param *= 10;
        param += lastCommand - '0';
    }
}

void setup()
{
    Serial.begin(115200);
    delay(3000);
    vout("setup done\r\n");

    if (!init_espnow())
    {
        Serial.println("ESP-NOW init failed");
        while (true)
        {
            delay(1000);
        }
    }

#ifdef LEADER
    sources[0] = new local_source(a2dp_sink, DEVICE_NAME, true, nullptr);
#else
    sources[0] = new local_source(a2dp_sink, DEVICE_NAME, false, follower_stream_reader);
#endif
#ifdef LEADER
    sources[1] = new remote_source();
#endif
    current_source = sources[0];

    commandset = commands_main;
#ifdef LEADER
    i2s.setPins(I2S_BCLK, I2S_LRC, I2S_DOUT);
    if (!i2s.begin(I2S_MODE_STD, 44100, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO, I2S_STD_SLOT_BOTH))
    {
        while (true)
        {
            Serial.println("Failed to initialize I2S!");
            delay(1000);
        }
    }
#endif

    set_verbose(true);
    esp_task_wdt_config_t wdt_config = {
        .timeout_ms = WDT_TIMEOUT,
        .idle_core_mask = (1 << portNUM_PROCESSORS) - 1,
        .trigger_panic = true
    };
    esp_task_wdt_init(&wdt_config);
    esp_task_wdt_add(NULL);
}

void loop()
{
    esp_task_wdt_reset();
#ifdef LEADER
    if (NUM_SOURCES > 1 && current_source == sources[1])
    {
        uint8_t chunk[512];
        size_t bytes = dequeue_audio(chunk, sizeof(chunk));
        if (bytes > 0)
        {
            i2s.write(chunk, bytes);
        }
    }
#endif
    if (Serial.available())
    {
        handleCommand();
    }
}
