#ifndef LOCAL_SOURCE_H
#define LOCAL_SOURCE_H
#include "source.h"
#include <ESP_I2S.h>

class LocalSource : public Source
{
public:
    static constexpr auto I2S_BITS = I2S_DATA_BIT_WIDTH_16BIT;
    static constexpr auto I2S_CHANNELS = I2S_SLOT_MODE_STEREO;
    I2SClass & i2s;
    LocalSource(I2SClass &);
    void play(bool) override;
    void pause() override;
    void volume_up() override;
    void volume_down() override;
    void next_track() override;
    void previous_track() override;
    void activate() override;
    void deactivate() override;
};

#endif // LOCAL_SOURCE_H
