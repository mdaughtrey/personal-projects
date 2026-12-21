#include <esp_task_wdt.h>
#include <WiFi.h>
#include <algorithm>
#include <local_source.h>
#include <remote_source.h>

#ifdef LEADER
constexpr uint8_t NUM_SOURCES = 2;
#else
constexpr uint8_t NUM_SOURCES = 1;
#endif

#ifndef DEVICE_ADDRESS
#ifdef LEADER
#define DEVICE_ADDRESS 0
#else
#define DEVICE_ADDRESS 1
#endif
#endif

constexpr uint8_t WDT_TIMEOUT = 2000;
//constexpr uint8_t UART2_RX_PIN = 16;
//constexpr uint8_t UART2_TX_PIN = 17;
//constexpr uint32_t UART2_BAUD = 115200;
//constexpr uint8_t REMOTE_DEVICE_ADDRESS = 1;

typedef struct
{
    char key;
    const __FlashStringHelper *help;
    void (*fun)();
} Command;
#define FSH(s) reinterpret_cast<const __FlashStringHelper *>(s)

//I2SClass i2s;
//BluetoothA2DPSink a2dp_sink(i2s);
HardwareSerial &transport_uart = Serial2;

Command *commandset;
int16_t param;
bool verbose = true;
source *sources[NUM_SOURCES];
source *current_source = nullptr;

char vout_buffer[256];

void vout(const char *fmt, ...)
{
    if (!verbose)
    {
        return;
    }

    std::string format = "main: ";
    format += fmt;
    va_list args;
    va_start(args, fmt);
    vsnprintf(vout_buffer, sizeof(vout_buffer) - 1, format.c_str(), args);
    va_end(args);
    Serial.print(vout_buffer);
}

#ifndef LEADER
bool read_uart_message(uart_control_message_t &msg, uint32_t timeout_ms)
{
    const uint32_t deadline = millis() + timeout_ms;
    while (millis() < deadline)
    {
        if (transport_uart.available() < static_cast<int>(sizeof(uart_control_message_t)))
        {
            delay(1);
            continue;
        }

        if (transport_uart.peek() != remote_source::UART_MAGIC)
        {
            transport_uart.read();
            continue;
        }

        int read_len = transport_uart.readBytes(reinterpret_cast<char *>(&msg), sizeof(uart_control_message_t));
        if (read_len != static_cast<int>(sizeof(uart_control_message_t)))
        {
            continue;
        }
        if (msg.magic != remote_source::UART_MAGIC || msg.checksum != uart_checksum(msg))
        {
            continue;
        }
        return true;
    }
    return false;
}

void send_control_response(const uart_control_message_t &request, const uart_control_message_t &response_in)
{
    uart_control_message_t response = response_in;
    response.magic = remote_source::UART_MAGIC;
    response.address = request.address;
    response.checksum = uart_checksum(response);

    pinMode(remote_source::UART2_TX_PIN, OUTPUT);
    transport_uart.write(reinterpret_cast<const uint8_t *>(&response), sizeof(response));
    transport_uart.flush();
    pinMode(remote_source::UART2_TX_PIN, INPUT);
}

void handle_remote_command(const uart_control_message_t &request)
{
    vout("handle remote command\r\n");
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
            current_source->activate();
            return;
        case source::DEACTIVATE:
            current_source->deactivate();
            return;
        case source::GET_STATE:
            break;
    }

    uart_control_message_t response = {};
    response.type = remote_source::UART_MESSAGE_RESPONSE;
    response.command = request.command;
    response.request_id = request.request_id;
    response.state = current_source->get_state();

    std::string name = current_source->get_peer_name();
    const size_t copy_len = std::min(name.length(), remote_source::PEER_NAME_SIZE);
    memcpy(response.peer_name, name.c_str(), copy_len);
    send_control_response(request, response);
}

void poll_transport_uart()
{
    uart_control_message_t msg = {};
    while (read_uart_message(msg, 1))
    {
        vout("got type byte %d\r\n", msg.type);
        if (msg.type != remote_source::UART_MESSAGE_COMMAND)
        {
            continue;
        }
        vout("got command, address %02x\r\n", msg.address);
        if (msg.address != DEVICE_ADDRESS && msg.address != remote_source::UART_BROADCAST_ADDRESS)
        {
            continue;
        }
        handle_remote_command(msg);
    }
}
#endif

void init_follower_transport()
{
//     pinMode(UART2_TX_PIN, OUTPUT);
    transport_uart.begin(remote_source::UART2_BAUD, SERIAL_8N1, remote_source::UART2_RX_PIN, remote_source::UART2_TX_PIN);
    pinMode(remote_source::UART2_TX_PIN, INPUT);
}

void cmd_help();
void cmd_disconnect(uint16_t) { current_source->disconnect(); }
void cmd_forget(uint16_t) { current_source->forget(); }

void cmd_list_sources()
{
    for (auto ii = 0; ii < NUM_SOURCES; ii++)
    {
        Serial.printf("Source %u: [%s]\r\n", ii, sources[ii]->get_peer_name().c_str());
    }
}

void cmd_play() { current_source->play(); }
void cmd_pause() { current_source->pause(); }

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

void cmd_volume_down() { current_source->volume_down(); }
void cmd_volume_up() { current_source->volume_up(); }
void cmd_next_track() { current_source->next_track(); }
void cmd_prev_track() { current_source->prev_track(); }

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

//void cmd_init_transport()
//{
//    if (!init_transport())
//    {
//        Serial.println("UART2 transport init failed");
//    }
//}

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

const char help_activate[] PROGMEM = "Activate";
const char help_param0[] PROGMEM = "param = 0";
const char help_deactivate[] PROGMEM = "Deactivate";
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
const char help_prev_track[] PROGMEM = "Prev Track";
const char help_toggle_verbose[] PROGMEM = "Toggle Verbose";
//const char help_init_transport[] PROGMEM = "Init Transport";
const char help_help[] PROGMEM = "Help";
const char empty[] PROGMEM = "";

Command commands_main[] = {
{'a', FSH(help_activate), []() { current_source->activate(); }},
{'c', FSH(help_param0), []() { param = 0; }},
{'d', FSH(help_deactivate), []() { current_source->deactivate(); }},
{'f', FSH(help_forget), []() { cmd_forget(param); }},
//{'i', FSH(help_init_transport), []() { cmd_init_transport(); }},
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

#ifndef LEADER
    init_follower_transport();
#endif // LEADER

    sources[0] = new local_source(DEVICE_NAME);
#ifdef LEADER
    sources[1] = new remote_source(transport_uart, DEVICE_ADDRESS_BASE);
#endif
    current_source = sources[0];

    commandset = commands_main;
    set_verbose(true);
//    esp_task_wdt_config_t wdt_config = {
//        .timeout_ms = WDT_TIMEOUT,
//        .idle_core_mask = (1 << portNUM_PROCESSORS) - 1,
//        .trigger_panic = true
//    };
//    esp_task_wdt_init(&wdt_config);
//    esp_task_wdt_add(NULL);
}

void loop()
{
//    esp_task_wdt_reset();

#ifndef LEADER
    poll_transport_uart();
#endif

    if (Serial.available())
    {
        handleCommand();
    }
}
