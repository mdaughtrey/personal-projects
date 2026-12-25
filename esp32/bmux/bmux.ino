#include <ESP_I2S.h>
#include <BluetoothA2DPSink.h>
#include <HardwareSerial.h>
#include "source.h"
#include "local_source.h"

#define FSH(s) reinterpret_cast<const __FlashStringHelper *>(s)

typedef struct
{
    char key;
    const __FlashStringHelper * help;
    void (*fun)();
}Command;

constexpr int I2S_BCLK = 26;
constexpr int I2S_WS = 25;
constexpr int I2S_DOUT = 22;
constexpr auto NUM_SOURCES = 1;

I2SClass i2s;
LocalSource local_source(i2s, I2S_BCLK, I2S_WS, I2S_DOUT);
BluetoothA2DPSink sink(local_source);
Command * commandset;
Source * sources[NUM_SOURCES] = {&local_source};
Source * current_source = sources[0];


const char help_help[] PROGMEM = "Help";
const char help_activate[] PROGMEM = "Activate";
const char help_deactivate[] PROGMEM = "Deactivate";
const char help_play[] PROGMEM = "Play/Pause";
const char help_prev_track[] PROGMEM = "Previous Track";
const char help_next_track[] PROGMEM = "Next Track";
const char help_volume_up[] PROGMEM = "Volume Up";
const char help_volume_down[] PROGMEM = "Volume Down";
const char empty[] PROGMEM = "";

const char dashes[] PROGMEM="-------------------------------------------------------\r\n";
void help()
{
    Serial.printf("%s\r\n", FSH(dashes));
    for (Command * iter = commandset; iter->key != '&'; iter++)
    {
        Serial.printf("%c: %s\r\n", iter->key, iter->help);
    }
}

//void verbose(const char * fmt, ...)
//{
//    char buffer[256];
//    va_list args;
//    va_start(args, fmt);
//    vsnprintf(buffer, 255, fmt, args);
//    va_end(args);
//    Serial.print(buffer);
//}

Command commands_main[] = {
    {'a', FSH(help_activate), [](){ current_source->activate(); }},
    {'d', FSH(help_deactivate), [](){ current_source->deactivate(); }},
    {'h', FSH(help_help), [](){ help();}},
    {'p', FSH(help_play), [](){ current_source->play_pause(); }},
    {'<', FSH(help_prev_track), [](){ current_source->previous_track(); } },
    {'>', FSH(help_next_track), [](){ current_source->next_track();} },
    {'[', FSH(help_volume_down), [](){ current_source->volume_down(); } },
    {']', FSH(help_volume_up), [](){ current_source->volume_up(); }},
    {'&', FSH(empty), [](){}}};


void handleCommand(uint8_t command)
{
    for (Command * iter = commandset; iter->key != '&'; iter++)
    {
        if (iter->key == command)
        {
            iter->fun();
            return;
        }
    }
}

void poll_serial()
{
    if (!Serial2.available())
    {
        return;
    }
    uint8_t buffer[4];
    Serial2.readBytes(buffer, 4);
    if ((0x02 != buffer[0]) || (device_id != buffer[1]) || (0x03 != buffer[3]))
    {
        Serial.printf("Bad frame %02x %02x %02x %02x\r\n", buffer[0], buffer[1], buffer[2], buffer[3]);
        return;
    }
    switch (buffer[2])
    {
        case CMD_PLAY_PAUSE:
            Serial.printf("Play Pause\r\n");
            current_source->play_pause();
            break;
        case CMD_VOLUME_UP:
            Serial.printf("Volume Up\r\n");
            current_source->volume_up();
            break;
        case CMD_VOLUME_DOWN:
            Serial.printf("Volume Down\r\n");
            current_source->volume_down();
            break;
        case CMD_NEXT_TRACK:
            Serial.printf("Next Track\r\n");
            current_source->next_track();
            break;
        case CMD_PREVIOUS_TRACK:
            Serial.printf("Previous Track\r\n");
            current_source->previous_track();
            break;
        case CMD_ACTIVATE:
            Serial.printf("Activate\r\n");
            current_source->activate();
            break;
        case CMD_DEACTIVATE:
            Serial.printf("Deactivate\r\n");
            current_source->deactivate();
            break;
        default:
            Serial.printf("Unknown command %02x\r\n", buffer[2]);
            break;
    }
}

void setup() {
  Serial.begin(115200);
  local_source.set_sink(&sink);
  current_source->activate();
  Serial.println("Bluetooth A2DP sink: testmux");
  commandset = commands_main;
}

void loop()
{
    poll_serial();
    if (Serial.available())
    {
        handleCommand(Serial.read());
    }
}
