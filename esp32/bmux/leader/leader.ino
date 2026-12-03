#include <Wire.h>
#include <local_source.h>
#include <remote_source.h>

#ifdef LEADER
constexpr uint8_t NUM_SOURCES = 2;
#else // LEADER
#include <vector>
constexpr uint8_t NUM_SOURCES = 1;
#endif // LEADER
// I2S pins for ESP32 D1 Mini
constexpr uint8_t I2S_DOUT = 25;
constexpr uint8_t I2S_BCLK = 26;
constexpr uint8_t I2S_LRC = 32;


typedef struct
{
    char key;
    const __FlashStringHelper * help;
    void (*fun)();
}Command;
#define FSH(s) reinterpret_cast<const __FlashStringHelper *>(s)

I2SClass i2s;
BluetoothA2DPSink a2dp_sink(i2s);

Command * commandset;
int16_t param;
uint8_t selected_source = 0;
bool verbose = false;
source * sources[NUM_SOURCES];
source * current_source = nullptr;

#ifndef LEADER
std::vector<uint8_t> rx_buffer;
#endif // LEADER
       
void vout(const char * fmt, ...)
{
    if (!verbose)
    {
        return;
    }
    char buffer[256];
    std::string format = "main: ";
    format += fmt;
    va_list args;
    va_start(args, fmt);
    vsnprintf(buffer, 255, format.c_str(), args);
    va_end(args);
    Serial.print(buffer);
}

void rate_callback(uint16_t rate)
{
    vout("Sample Rate %u\r\n", rate);
}

void cmd_help();
void cmd_disconnect(uint16_t param)
{
    current_source->disconnect();
}

void cmd_forget(uint16_t param)
{
    current_source->forget();
}

void cmd_list_sources()
{
    for (auto ii = 0; ii < NUM_SOURCES; ii++)
    {
        Serial.printf("Source %u: %s\r\n", ii, sources[ii]->get_name().c_str());
    }
}

void cmd_play()
{
    current_source->play();
}

void cmd_pause()
{
    current_source->pause();
}

void cmd_select_source(uint16_t param)
{
    if (param >= NUM_SOURCES)
    {
        return;
    }
    if (current_source)
    {
        current_source->deactivate();
    }
    current_source = sources[param];
    current_source->activate();
}

void cmd_volume_down()
{
    current_source->volume_down();
}

void cmd_volume_up()
{
    current_source->volume_up();
}

void cmd_next_track()
{
    current_source->next_track();
}

void cmd_prev_track()
{
    current_source->prev_track();
}

void cmd_toggle_verbose()
{
    verbose = !verbose;
    for (auto ii = 0; ii < NUM_SOURCES; ii++)
    {
        sources[ii]->set_verbose(verbose);
    }
}

void cmd_initialize()
{
}

void cmd_get_states()
{
    for (auto ii = 0; ii < NUM_SOURCES; ii++)
    {
        source::state_t state = sources[ii]->get_state();
        Serial.printf("Source %u: %s %s\r\n", ii,
            sources[ii]->to_str(state.audio).c_str(),
            sources[ii]->to_str(state.connection).c_str());
    }
}

const char help_param0[] PROGMEM="param = 0";
const char help_disconnect[] PROGMEM="Disconnect (param)";
const char help_forget[] PROGMEM="Forget (param)";
const char help_list_sources[] PROGMEM="List sources";
const char help_play[] PROGMEM="Play current source";
const char help_pause[] PROGMEM="Pause current source";
const char help_select[] PROGMEM="Select source (param)";
const char help_states[] PROGMEM="Get connetion states";
const char help_volume_down[] PROGMEM="Volume Down";
const char help_volume_up[] PROGMEM="Volume Up";
const char help_next_track[] PROGMEM="Next Track";
const char help_prev_track[] PROGMEM="Previous Track";
const char help_toggle_verbose[] PROGMEM="Toggle Verbose";
const char help_init[] PROGMEM="Initialize";
const char help_help[] PROGMEM="Help";
const char empty[] PROGMEM="";

Command commands_main[] = {
{'c',FSH(help_param0), [](){param = 0;}},
{'d',FSH(help_disconnect), [](){ cmd_disconnect(param); }},
{'f',FSH(help_forget), [](){ cmd_forget(param); }},
{'i',FSH(help_init), [](){ cmd_initialize(); }},
{'l',FSH(help_list_sources), [](){ cmd_list_sources(); }},
{'p',FSH(help_play), [](){ cmd_play(); }},
{'P',FSH(help_pause), [](){ cmd_pause(); }},
{'s',FSH(help_select), [](){ cmd_select_source(param); }},
{'S',FSH(help_states), [](){ cmd_get_states(); }},
{'v',FSH(help_toggle_verbose), [](){ cmd_toggle_verbose(); }},
{'[',FSH(help_volume_down), [](){ cmd_volume_down(); }},
{']',FSH(help_volume_up), [](){ cmd_volume_up(); }},
{'.',FSH(help_next_track), [](){ cmd_next_track(); }},
{',',FSH(help_prev_track), [](){ cmd_prev_track(); }},
{'h',FSH(help_help), [](){ cmd_help();}},
{'&', FSH(empty), [](){} },
};

const char dashes[] PROGMEM="-------------------------------------------------------\r\n";
void cmd_help()
{
    Serial.printf("%s\r\n", FSH(dashes));
    for (Command * iter = commandset; iter->key != '&'; iter++)
    {
        Serial.printf("%c: %s\r\n", iter->key, iter->help);
    }
}

void handleCommand()
{
	uint8_t lastCommand;
    lastCommand = Serial.read();
    for (Command * iter = commandset; iter->key != '&'; iter++)
    {
        if (iter->key == lastCommand)
        {
            iter->fun();
            return;
        }
    }

    if (lastCommand >= '0' & lastCommand <= '9')
    {
        param *= 10;
        param += lastCommand - '0';
    }
}

#ifndef LEADER
void i2c_receive(uint16_t bytes_received)
{
    Serial.println("i2c_receive");
    rx_buffer.clear();
    while (Wire.available())
    {
        rx_buffer.push_back(static_cast<uint8_t>(Wire.read()));
    }
}

void i2c_request()
{
    Serial.println("i2c_request");
}

#endif // LEADER

void setup()
{
    Serial.begin(115200);
    delay(3000);
    commandset = commands_main;
    i2s.setPins(I2S_BCLK, I2S_LRC, I2S_DOUT);
    if (!i2s.begin(I2S_MODE_STD, 44100, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO, I2S_STD_SLOT_BOTH))
    {
         while (1)
         {
            Serial.println("Failed to initialize I2S!");
            delay(1000);
         }
    }
    sources[0] = new local_source(a2dp_sink, DEVICE_NAME);
#ifdef LEADER
    sources[1] = new remote_source(I2C_ADDRESS_BASE);
//    sources[2] = new remote_source(I2C_ADDRESS_BASE + 1);
//    sources[3] = new remote_source(I2C_ADDRESS_BASE + 2);
    Wire.begin();
#endif // LEADER
    current_source = sources[0];
#ifndef LEADER
    Wire.begin(I2C_ADDRESS);
    Wire.onReceive(i2c_receive);
    Wire.onRequest(i2c_request);
#endif // LEADER
}

void loop()
{
    if (Serial.available())
    {
        handleCommand();
    }
}
