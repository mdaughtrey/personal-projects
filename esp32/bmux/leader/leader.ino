//#include <AudioTools.h>
#include <local_source.h>
#include <remote_source.h>

#ifdef LEADER
constexpr char DEVICE_NAME[] = "Bmux0";
#endif // LEADER
                      //
constexpr uint8_t NUM_SOURCES = 4;

typedef struct
{
    char key;
    const __FlashStringHelper * help;
    void (*fun)();
}Command;
#define FSH(s) reinterpret_cast<const __FlashStringHelper *>(s)

Command * commandset;
int16_t param;
uint8_t selected_source = 0;
bool verbose = false;
//source * sources[] = { new local_source(DEVICE_NAME), new remote_source(0x51), new remote_source(0x52), new remote_source(0x53) };
//source * sources[];
source * sources[NUM_SOURCES] = { new local_source(DEVICE_NAME), nullptr, nullptr, nullptr };
source * current_source = sources[0];

//void connection_callback(bool state)
//{
//    if (verbose)
//    {
//        Serial.printf("Connect state %u\r\n", state);
//    }
//    a2dp_sink.set_output_active(state);
//}

void rate_callback(uint16_t rate)
{
    Serial.printf("Sample Rate %u\r\n", rate);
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
}

void cmd_initialize()
{
    current_source = new local_source(DEVICE_NAME);
}

const char help_param0[] PROGMEM="param = 0";
const char help_disconnect[] PROGMEM="Disconnect (param)";
const char help_forget[] PROGMEM="Forget (param)";
const char help_list_sources[] PROGMEM="List sources";
const char help_play[] PROGMEM="Play current source";
const char help_pause[] PROGMEM="Pause current source";
const char help_select[] PROGMEM="Select source (param)";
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

void setup()
{
    Serial.begin(115200);
    delay(1000);
    commandset = commands_main;
}

void loop()
{
    if (Serial.available())
    {
        handleCommand();
    }
}
