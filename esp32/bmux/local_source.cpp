#include "local_source.h"
#include <ESP_I2S.h>
#include <BluetoothA2DPSink.h>

LocalSource::LocalSource(BluetoothA2DPSink & _sink, I2SClass & _i2s) : sink(_sink), i2s(_i2s)
{
}


void LocalSource::play(bool set) {
    // Implementation for playing the local source
}

void LocalSource::pause() {
    // Implementation for pausing the local source
}

void LocalSource::volume_up() {
    // Implementation for increasing the volume of the local source
}

void LocalSource::volume_down() {
    // Implementation for decreasing the volume of the local source
}

void LocalSource::next_track() {
    // Implementation for moving to the next track in the local source
}

void LocalSource::previous_track() {
    // Implementation for moving to the previous track in the local source  
}

void LocalSource::activate()
{
    // Implementation for activating the local source
    if (!i2s.begin(I2S_MODE_STD, 44100, I2S_BITS, I2S_CHANNELS))
    {
    }
}

void LocalSource::deactivate()
{
    i2s.end();
}
