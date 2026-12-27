#ifndef LOCAL_SOURCE_H
#define LOCAL_SOURCE_H
#include "source.h"
#include <ESP_I2S.h>
#include <BluetoothA2DPOutput.h>
#include <BluetoothA2DPSink.h>
#include <mutex>

class LocalSource : public Source, public BluetoothA2DPOutput
{
    static constexpr auto I2S_BITS = I2S_DATA_BIT_WIDTH_16BIT;
    static constexpr auto I2S_CHANNELS = I2S_SLOT_MODE_STEREO;
    inline static LocalSource * instance = nullptr;
    I2SClass & i2s;
    BluetoothA2DPSink * sink;
    const uint8_t bclk_pin;
    const uint8_t ws_pin;
    const uint8_t dout_pin;
    std::mutex output_mutex;
    int sample_rate = 44100;
    bool i2s_active = false;
    bool playing = false;
    esp_a2d_connection_state_t connection_state;

    static void set_peer_name(char* peer_name) 
    {
        Serial.printf("Received peer name %s\r\n", peer_name);
        strncpy(instance->state.peer_name, peer_name, 64);
    }

    static void set_connection_state(esp_a2d_connection_state_t state, void * ctx)
    {
        Serial.printf("set_connection %d\r\n", state);
        instance->state.connection_state = state;
        if (ESP_A2D_CONNECTION_STATE_CONNECTED != state)       /*!< connection established */
        {
            instance->set_peer_name("Not Connected");
        }
    }
    static void set_audio_state(esp_a2d_audio_state_t state, void * ctx)
    {
        instance->state.audio_state = state;
        instance->playing = (ESP_A2D_AUDIO_STATE_STARTED == state);
    }

public:
    LocalSource(I2SClass &, uint8_t bclk, uint8_t ws, uint8_t dout);
    void set_sink(BluetoothA2DPSink * sink);
    void play_pause() override;
    void volume_up() override;
    void volume_down() override;
    void next_track() override;
    void previous_track() override;
    void activate() override;
    void deactivate() override;
    state_t & get_info() override;

private:
    void release_i2s();
    bool begin() override { return true; }
    void end() override { deactivate(); }
    void set_output_active(bool) override {}
    void set_sample_rate(int rate) override;
    size_t write(const uint8_t * data, size_t len) override;
};

#endif // LOCAL_SOURCE_H
