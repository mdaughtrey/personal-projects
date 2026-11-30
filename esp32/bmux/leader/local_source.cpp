#include <ESP_I2S.h>
#include <BluetoothA2DPSink.h>
#include "local_source.h"

       //
// I2S pins for ESP32 D1 Mini
constexpr uint8_t I2S_DOUT = 25;
constexpr uint8_t I2S_BCLK = 26;
constexpr uint8_t I2S_LRC = 32;

local_source::local_source(const char * device_name)
{
    Serial.printf("Device name %s\r\n", device_name);
    i2s = I2SClass();
    a2dp_sink = BluetoothA2DPSink(i2s);
    i2s.setPins(I2S_BCLK, I2S_LRC, I2S_DOUT);
    if (!i2s.begin(I2S_MODE_STD, 44100, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO, I2S_STD_SLOT_BOTH))
    {
//         while (1)
//         {
            Serial.println("Failed to initialize I2S!");
//            delay(1000);
         }
//    }
    a2dp_sink.start(device_name, true);
}

void local_source::play()
{
}

void local_source::pause()
{
}

void local_source::stop()
{
}

void local_source::next_track()
{
}

void local_source::prev_track()
{
}

void local_source::volume_up()
{
}

void local_source::volume_down()
{
}

void local_source::disconnect()
{
}

void local_source::forget()
{
}

