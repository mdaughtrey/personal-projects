#include <ESP_I2S.h>
#include <BluetoothA2DPSink.h>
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
constexpr auto I2S_BITS = I2S_DATA_BIT_WIDTH_16BIT;
constexpr auto I2S_CHANNELS = I2S_SLOT_MODE_STEREO;
constexpr auto NUM_SOURCES = 1;

I2SClass i2s;
BluetoothA2DPSink sink(i2s);
Command * commandset;
Source * sources[NUM_SOURCES] = {new LocalSource(sink, i2s)};
Source * current_source = sources[0];


const char help_help[] PROGMEM = "Help";
const char help_activate[] PROGMEM = "Activate";
const char help_deactivate[] PROGMEM = "Deactivate";
const char help_play[] PROGMEM = "Play";
const char help_pause[] PROGMEM = "Pause";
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

Command commands_main[] = {
    {'a', FSH(help_activate), [](){ current_source->activate(); }},
    {'d', FSH(help_deactivate), [](){ current_source->deactivate(); }},
    {'h', FSH(help_help), [](){ help();}},
    {'p', FSH(help_play), [](){ current_source->play(true); }},
    {'P', FSH(help_pause), [](){ current_source->play(false); }},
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

void updateSampleRate(uint16_t rate) {
  if (!i2s.configureTX(rate, I2S_BITS, I2S_CHANNELS)) {
    Serial.printf("I2S: failed to set sample rate to %u Hz\n", rate);
  }
}

void setup() {
  Serial.begin(115200);
  i2s.setPins(I2S_BCLK, I2S_WS, I2S_DOUT);
  if (!i2s.begin(I2S_MODE_STD, 44100, I2S_BITS, I2S_CHANNELS)) {
    Serial.println("I2S initialization failed");
    return;
  }

  sink.set_sample_rate_callback(updateSampleRate);
  sink.start("testmux");
  Serial.println("Bluetooth A2DP sink: testmux");
  commandset = commands_main;
}

void loop()
{
    if (Serial.available())
    {
        handleCommand(Serial.read());
    }
}
