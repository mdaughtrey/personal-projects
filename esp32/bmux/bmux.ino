#include <ESP_I2S.h>
#include <BluetoothA2DPSink.h>
#include <HardwareSerial.h>
#include <WiFi.h>
#include <ArduinoJson.h>
#include <vector>
#include "source.h"
#include "local_source.h"
#include "remote_source.h"
#include "vout.h"
#ifdef LEADER
#include <WebServer.h>
#include "control_page.h"
#endif

#define FSH(s) reinterpret_cast<const __FlashStringHelper *>(s)

typedef struct
{
    char key;
    const __FlashStringHelper * help;
    void (*fun)();
}Command;

typedef std::vector<Source *> Sources;
typedef Sources::iterator iSources;

constexpr char SSID[] = "MultiSpeaker";
constexpr int I2S_BCLK = 26;
constexpr int I2S_WS = 25;
constexpr int I2S_DOUT = 22;

I2SClass i2s;
LocalSource local_source(i2s, I2S_BCLK, I2S_WS, I2S_DOUT);
BluetoothA2DPSink sink(local_source);
Vout vout;
Command * commandset;
Sources sources = {&local_source};
Source * current_source = sources[0];
#ifdef LEADER
RemoteSource rs1(1);
RemoteSource rs2(2);
RemoteSource rs3(3);
RemoteSource * const followers[] = {&rs1, &rs2, &rs3};
WebServer server(80);
#endif // LEADER


const char * audio_state_text[4] = {"Suspend", "Started", "Stopped", "Remote Suspend"};
const char * connection_state_text[4] = {"Disconnected", "Connecting", "Connected", "Disonnecting"};

const char help_select_source[] PROGMEM = "Select Source"; const char help_help[] PROGMEM = "Help";
const char help_activate[] PROGMEM = "Activate";
const char help_get_info_all[] PROGMEM = "Get Info All";
const char help_get_info_current[] PROGMEM = "Get Info Current";
const char help_deactivate[] PROGMEM = "Deactivate";
const char help_play[] PROGMEM = "Play/Pause";
const char help_prev_track[] PROGMEM = "Previous Track";
const char help_next_track[] PROGMEM = "Next Track";
const char help_volume_up[] PROGMEM = "Volume Up";
const char help_volume_down[] PROGMEM = "Volume Down";
const char help_verbose[] PROGMEM = "Toggle Verbose";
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

bool cmd_select_source(uint8_t source_id)
{
    if (source_id >= sources.size())
    {
        return false;
    }
    current_source->deactivate();
    current_source = sources[source_id];
    current_source->activate();
    vout("Switched to device %d\r\n", source_id);
    return true;
}

#ifdef LEADER
std::string cmd_get_info_all(bool generate_json = false, bool print_status = true)
{
    JsonDocument json;
    JsonArray devices = json.to<JsonArray>();
    for (size_t ii = 0; ii < sources.size(); ii++)
    {
        Source::state_t state{};
        const bool available = ii == 0 ? (state = local_source.get_info(), true)
                                       : followers[ii - 1]->get_info(state);
        state.peer_name[sizeof(state.peer_name) - 1] = '\0';
        const char * name = available ? state.peer_name : "";
        const char * connection = available ? "Unknown" : "Unavailable";
        const char * audio = "Unknown";

        if (available)
        {
            switch (state.connection_state)
            {
                case ESP_A2D_CONNECTION_STATE_DISCONNECTED: connection = "Disconnected"; break;
                case ESP_A2D_CONNECTION_STATE_CONNECTING: connection = "Connecting"; break;
                case ESP_A2D_CONNECTION_STATE_CONNECTED: connection = "Connected"; break;
                case ESP_A2D_CONNECTION_STATE_DISCONNECTING: connection = "Disconnecting"; break;
                default: break;
            }
            if (state.audio_state == ESP_A2D_AUDIO_STATE_STARTED)
                audio = "Started";
            else if (state.audio_state == ESP_A2D_AUDIO_STATE_SUSPEND)
                audio = "Suspend";
        }

        if (print_status)
            Serial.printf("Device %u: %c[%s] %s %s\r\n", ii + 1,
                current_source == sources[ii] ? '*' : ' ', name, connection, audio);

        if (generate_json)
        {
            JsonObject device = devices.add<JsonObject>();
            device["name"] = std::string(name);
            device["connection_state"] = connection;
            device["audio_state"] = audio;
            device["selected"] = current_source == sources[ii] ? "true" : "false";
        }
    }

    if (print_status)
        serializeJsonPretty(json, Serial);
    std::string result;
    if (generate_json)
        serializeJson(json, result);
    return result;
}
#else
std::string cmd_get_info_all(bool generate_json = false)
{
    JsonDocument json;
    JsonArray devices = json.to<JsonArray>();

    for (auto ii = 0; ii < sources.size(); ii++)
    {
        Source::state_t & state(sources[ii]->get_info());
        Serial.printf("Device %d: %c[%s] %s %s\r\n",
            ii+1,
            current_source == sources[ii] ? '*' : ' ',
            state.peer_name,
            connection_state_text[state.connection_state],
            audio_state_text[state.audio_state]);

        if (generate_json)
        {
            JsonObject device = devices.add<JsonObject>();
            device["name"] = state.peer_name;
            device["connection_state"] = connection_state_text[state.connection_state];
            device["audio_state"] = audio_state_text[state.audio_state];
        }
    }
    serializeJsonPretty(json, Serial);
    return "";
}
#endif

void cmd_get_info_current()
{
    Serial.printf("Device [%s]\r\n", current_source->get_info().peer_name);
}

Command commands_main[] = {
#ifdef LEADER
    {'1', FSH(help_select_source), [](){ cmd_select_source(0); }},
    {'2', FSH(help_select_source), [](){ cmd_select_source(1); }},
    {'3', FSH(help_select_source), [](){ cmd_select_source(2); }},
    {'4', FSH(help_select_source), [](){ cmd_select_source(3); }},
#endif // LEADER
    {'a', FSH(help_activate), [](){ current_source->activate(); }},
    {'d', FSH(help_deactivate), [](){ current_source->deactivate(); }},
    {'h', FSH(help_help), [](){ help();}},
    {'i', FSH(help_get_info_all), [](){ cmd_get_info_current();}},
    {'I', FSH(help_get_info_all), [](){ cmd_get_info_all(true);}},
    {'p', FSH(help_play), [](){ current_source->play_pause(); }},
    {'v', FSH(help_verbose), [](){ vout.toggle(); }},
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

    if (0x02 != Serial2.peek())
    {
        Serial2.read();
        return;
    }
    uint8_t buffer[4];
    Serial2.readBytes(buffer, 4);
    if ((0x02 != buffer[0]) || (DEVICE_ID != buffer[1]) || (0x03 != buffer[3]))
    {
        vout("Bad frame/not me %02x %02x %02x %02x\r\n", buffer[0], buffer[1], buffer[2], buffer[3]);
        return;
    }
    switch (buffer[2])
    {
      case Source::CMD_PLAY_PAUSE:
            vout("Play Pause\r\n");
            current_source->play_pause();
            break;
      case Source::CMD_VOLUME_UP:
            vout("Volume Up\r\n");
            current_source->volume_up();
            break;
      case Source::CMD_VOLUME_DOWN:
            vout("Volume Down\r\n");
            current_source->volume_down();
            break;
      case Source::CMD_NEXT_TRACK:
            vout("Next Track\r\n");
            current_source->next_track();
            break;
      case Source::CMD_PREVIOUS_TRACK:
            vout("Previous Track\r\n");
            current_source->previous_track();
            break;
      case Source::CMD_ACTIVATE:
            vout("Activate\r\n");
            current_source->activate();
            break;
      case Source::CMD_DEACTIVATE:
            vout("Deactivate\r\n");
            current_source->deactivate();
            break;
      case Source::CMD_GET_INFO:
      {
          size_t wrote;
          vout("Get Info\r\n");
          Source::state_t &state(current_source->get_info());
          vout("Get Info peer name is %s\r\n", state.peer_name);
          Serial2.setPins(-1, 17);
          wrote = Serial2.write(reinterpret_cast<char *>(&state), sizeof(state));
          Serial2.flush();
          pinMode(17, INPUT_PULLUP);
          vout("CMD_GET_INFO Wrote %d bytes\r\n", wrote);
          break;
      }
       default:
            vout("Unknown command %02x\r\n", buffer[2]);
            break;
    }
}
#endif // LEADER
       //
void wifi_setup()
{
    WiFi.mode(WIFI_AP);
    IPAddress local_ip(192, 168, 4, 1);
    IPAddress gateway(192, 168, 4, 1);
    IPAddress subnet(255, 255, 255, 0);
    WiFi.softAPConfig(local_ip, gateway, subnet);
    WiFi.softAP(SSID);
    vout("AP SSID %s IP address: %s\r\n", SSID, WiFi.softAPIP().toString().c_str());
}

#ifdef LEADER
void rest_setup()
{
    server.on("/", HTTP_GET, []() {
        server.send_P(200, PSTR("text/html; charset=utf-8"), control_page, sizeof(control_page) - 1);
    });
    server.on("/info", HTTP_GET, []() {
        server.send(200, "application/json", "{\"status\": \"ok\"}");
    });
    server.on("/sources", HTTP_GET, []() {
        const auto json = cmd_get_info_all(true, false);
        server.sendHeader("Cache-Control", "no-store");
        server.send(200, "application/json", json.c_str());
    });
    server.on("/playpause", HTTP_GET, []() {
        current_source->play_pause();
        server.send(200); // , "application/json", "{\"status\": \"ok\"}");
    });
    server.on("/select", HTTP_GET, []() {
        uint8_t source_id = server.arg("source_id").toInt();
        if (cmd_select_source(source_id))
        {
            //server.send(200, "application/json", "{\"status\": \"ok\"}");
            server.send(200);
        }
        else
        {
            //server.send(400, "application/json", "{\"status\": \"invalid source id\"}");
            server.send(400);
        }
        });
    server.on("/volup", HTTP_GET, []() {
        current_source->volume_up();
        server.send(200); // , "application/json", "{\"status\": \"ok\"}");
    });
    server.on("/voldown", HTTP_GET, []() {
        current_source->volume_down();
        server.send(200); // , "application/json", "{\"status\": \"ok\"}");
    });
    server.on("/prevtrack", HTTP_GET, []() {
        current_source->previous_track();
        server.send(200); // , "application/json", "{\"status\": \"ok\"}");
    });
    server.on("/nextrack", HTTP_GET, []() {
        current_source->next_track();
        server.send(200); // , "application/json", "{\"status\": \"ok\"}");
    });
    server.on("/activate", HTTP_GET, []() {
        current_source->activate();
        server.send(200); // , "application/json", "{\"status\": \"ok\"}");
    });
    server.on("/deactivate", HTTP_GET, []() {
        current_source->activate();
        server.send(200); // , "application/json", "{\"status\": \"ok\"}");
    });

    server.begin();
}
#endif


void setup() {
  Serial.begin(115200);
  delay(2000);
  local_source.set_sink(&sink);
  Serial2.begin(115200, SERIAL_8N1, 16, 17);
#ifdef LEADER
  current_source->activate();
  for (auto * follower : followers) {
    sources.push_back(follower);
    follower->deactivate();
  }
#else // LEADER
  pinMode(17, INPUT_PULLUP);
#endif // LEADER
  commandset = commands_main;
  wifi_setup();
#ifdef LEADER
  rest_setup();
#endif
  vout.set(false);
}

void loop()
{
#ifdef LEADER
    server.handleClient();
#else
    poll_serial();
#endif // LEADER
    if (Serial.available())
    {
        handleCommand(Serial.read());
    }
}
