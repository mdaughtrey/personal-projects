#include "local_source.h"
#include <driver/gpio.h>

LocalSource::LocalSource(I2SClass & _i2s, uint8_t bclk, uint8_t ws, uint8_t dout)
    : sink(nullptr), i2s(_i2s), bclk_pin(bclk), ws_pin(ws), dout_pin(dout)
{
    LocalSource::instance = this;
}

void LocalSource::set_sink(BluetoothA2DPSink * _sink)
{
    sink = _sink;
    sink->set_volume(64);
    sink->start(BT_NAME);
    sink->set_peer_name_callback(LocalSource::set_peer_name);
//    sink->set_avrc_connection_state_callback(connection_state_callback);
//    sink->set_avrc_rn_playstatus_callback(playstatus_callback);

//  void set_peer_name_callback(void (*callback)(char* peer_name)) {
//  virtual void set_avrc_connection_state_callback(void (*callback)(bool)) {
//  virtual void set_avrc_rn_playstatus_callback(
//      void (*callback)(esp_avrc_playback_stat_t playback)) {
//    sink->set_peer_name_callback();
//            void (*callback)(char* peer_name)) {
}

void LocalSource::play_pause()
{
    Serial.println("LocalSource::play_pause");
    playing = !playing;
    playing ? sink->play() : sink->pause();
}

void LocalSource::volume_up()
{
    Serial.println("LocalSource::volume_up");
    sink->set_volume(std::min(127, sink->get_volume() + 8));
}

void LocalSource::volume_down()
{
    Serial.println("LocalSource::volume_down");
    sink->set_volume(std::max(0, sink->get_volume() - 8));
}

void LocalSource::next_track()
{
    Serial.println("LocalSource::next_track");
    sink->next();
}

void LocalSource::previous_track()
{
    Serial.println("LocalSource::previous");
    sink->previous();
}

void LocalSource::activate()
{
    Serial.println("LocalSource::activate");
    std::lock_guard<std::mutex> lock(output_mutex);
    if (i2s_active) return;

    i2s.setPins(bclk_pin, ws_pin, dout_pin);
    i2s_active = i2s.begin(I2S_MODE_STD, sample_rate, I2S_BITS, I2S_CHANNELS);
    if (!i2s_active) {
        release_i2s();
        Serial.println("I2S initialization failed");
    }
}

void LocalSource::deactivate()
{
    Serial.println("LocalSource::deactivate");
    std::lock_guard<std::mutex> lock(output_mutex);
    if (!i2s_active) return;

    i2s_active = false;
    release_i2s();
}

void LocalSource::release_i2s()
{
    if (!i2s.end()) {
        Serial.println("I2S shutdown failed");
    }

    gpio_config_t pins = {};
    pins.pin_bit_mask = (1ULL << bclk_pin) | (1ULL << ws_pin) | (1ULL << dout_pin);
    pins.mode = GPIO_MODE_INPUT;
    if (gpio_config(&pins) != ESP_OK) {
        Serial.println("Failed to release shared I2S pins");
    }
}

void LocalSource::set_sample_rate(int rate)
{
    std::lock_guard<std::mutex> lock(output_mutex);
    sample_rate = rate;
    if (i2s_active && !i2s.configureTX(rate, I2S_BITS, I2S_CHANNELS)) {
        Serial.printf("I2S: failed to set sample rate to %d Hz\n", rate);
    }
}

size_t LocalSource::write(const uint8_t * data, size_t len)
{
    std::lock_guard<std::mutex> lock(output_mutex);
    if (i2s_active) {
        size_t written = i2s.write(data, len);
        if (written != 0) return written;
    }
    // Consume discarded data; a zero write would make A2DP retry indefinitely.
    return len;
}

Source::state_t & LocalSource::get_info()
{
    Serial.printf("LocalSource::get_info [%s]\r\n", state.peer_name);
    return state;
}
