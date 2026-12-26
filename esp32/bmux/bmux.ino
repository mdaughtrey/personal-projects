#include <ESP_I2S.h>
#include <BluetoothA2DPSink.h>
#include <HardwareSerial.h>
#include <vector>
#include "source.h"
#include "local_source.h"
#include "remote_source.h"

#define FSH(s) reinterpret_cast<const __FlashStringHelper *>(s)

typedef struct
{
    char key;
    const __FlashStringHelper * help;
    void (*fun)();
}Command;

typedef std::vector<Source *> Sources;
typedef Sources::iterator iSources;

constexpr int I2S_BCLK = 26;
constexpr int I2S_WS = 25;
constexpr int I2S_DOUT = 22;

I2SClass i2s;
LocalSource local_source(i2s, I2S_BCLK, I2S_WS, I2S_DOUT);
BluetoothA2DPSink sink(local_source);
Command * commandset;
Sources sources = {&local_source};
Source * current_source = sources[0];
#ifdef LEADER
RemoteSource rs1(1);
#endif // LEADER


const char help_select_source[] PROGMEM = "Select Source"; const char help_help[] PROGMEM = "Help";
const char help_activate[] PROGMEM = "Activate";
const char help_get_info[] PROGMEM = "Get Info";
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
//
void cmd_select_source(uint8_t source_id)
{
    if (source_id >= sources.size())
    {
        return;
    }
    current_source->deactivate();
    current_source = sources[source_id];
    current_source->activate();
    Serial.printf("Switched to device %d\r\n", source_id);
}

void cmd_get_info()
{
    for (auto iter = sources.begin(); iter != sources.end(); iter++)
    {
        Serial.printf("Device %c%s\r\n",
            current_source == sources[0] ? '*' : ' ',
            (*iter)->get_info().peer_name);
    }
}

Command commands_main[] = {
    {'1', FSH(help_select_source), [](){ cmd_select_source(0); }},
    {'2', FSH(help_select_source), [](){ cmd_select_source(1); }},
    {'a', FSH(help_activate), [](){ current_source->activate(); }},
    {'d', FSH(help_deactivate), [](){ current_source->deactivate(); }},
    {'h', FSH(help_help), [](){ help();}},
    {'i', FSH(help_get_info), [](){ cmd_get_info();}},
    {'p', FSH(help_play), [](){ current_source->play_pause(); }},
    {',', FSH(help_prev_track), [](){ current_source->previous_track(); } },
    {'.', FSH(help_next_track), [](){ current_source->next_track();} },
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

#ifndef LEADER
void poll_serial()
{
    if (!Serial2.available())
    {
        return;
    }
    uint8_t buffer[4];
    Serial2.readBytes(buffer, 4);
    if ((0x02 != buffer[0]) || (DEVICE_ID != buffer[1]) || (0x03 != buffer[3]))
    {
        Serial.printf("Bad frame %02x %02x %02x %02x\r\n", buffer[0], buffer[1], buffer[2], buffer[3]);
        return;
    }
    switch (buffer[2])
    {
      case Source::CMD_PLAY_PAUSE:
            Serial.printf("Play Pause\r\n");
            current_source->play_pause();
            break;
      case Source::CMD_VOLUME_UP:
            Serial.printf("Volume Up\r\n");
            current_source->volume_up();
            break;
      case Source::CMD_VOLUME_DOWN:
            Serial.printf("Volume Down\r\n");
            current_source->volume_down();
            break;
      case Source::CMD_NEXT_TRACK:
            Serial.printf("Next Track\r\n");
            current_source->next_track();
            break;
      case Source::CMD_PREVIOUS_TRACK:
            Serial.printf("Previous Track\r\n");
            current_source->previous_track();
            break;
      case Source::CMD_ACTIVATE:
            Serial.printf("Activate\r\n");
            current_source->activate();
            break;
      case Source::CMD_DEACTIVATE:
            Serial.printf("Deactivate\r\n");
            current_source->deactivate();
            break;
      case Source::CMD_GET_INFO:
      {
          Serial.printf("Get Info\r\n");
          Source::state_t &state(current_source->get_info());
          Serial2.write(reinterpret_cast<char *>(&state), sizeof(state));
          break;
      }
       default:
            Serial.printf("Unknown command %02x\r\n", buffer[2]);
            break;
    }
}
#endif // LEADER

void setup() {
  Serial.begin(115200);
  delay(2000);
  local_source.set_sink(&sink);
#ifdef LEADER
  current_source->activate();
  sources.push_back(&rs1);
#endif // LEADER
  Serial2.begin(115200, SERIAL_8N1, 16, 17);
  commandset = commands_main;
}

void loop()
{
#ifndef LEADER
    poll_serial();
#endif // LEADER
    if (Serial.available())
    {
        handleCommand(Serial.read());
    }
}
