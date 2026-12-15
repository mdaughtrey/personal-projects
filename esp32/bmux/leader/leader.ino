#include <esp_task_wdt.h>
#ifdef NOWIRE
#include "driver/i2c_master.h"
#include "driver/i2c_slave.h"
#else // NOWIRE
#include <Wire.h>
#endif // NOWIRE
#include <local_source.h>
#include <remote_source.h>

#ifdef LEADER
constexpr uint8_t NUM_SOURCES = 2;
#else // LEADER
#include <vector>
constexpr uint8_t NUM_SOURCES = 1;
#endif // LEADER
// I2S pins for ESP32 D1 Mini
constexpr uint8_t WDT_TIMEOUT = 2000;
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
#ifdef NOWIRE
constexpr gpio_num_t SDA_PIN = GPIO_NUM_21;
constexpr gpio_num_t SCL_PIN = GPIO_NUM_22;
#define I2C_FREQ_HZ     400000

i2c_master_bus_handle_t bus_handle;
i2c_master_dev_handle_t master_handle;
i2c_slave_dev_handle_t slave_handle;
#endif // NOWIRE

Command * commandset;
int16_t param;
uint8_t selected_source = 0;
bool verbose = true;
bool i2c_task = false;
source * sources[NUM_SOURCES];
source * current_source = nullptr;
std::vector<uint8_t> rx_buffer;
       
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
        Serial.printf("Source %u: [%s]\r\n", ii, sources[ii]->get_peer_name().c_str());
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
    set_verbose(verbose);
}

void set_verbose(bool verbose)
{
    for (auto ii = 0; ii < NUM_SOURCES; ii++)
    {
        sources[ii]->set_verbose(verbose);
    }
    Serial.printf("Verbose %d\r\n", verbose);
}

void cmd_initialize()
{
}

void cmd_get_states()
{
    for (auto ii = 0; ii < NUM_SOURCES; ii++)
    {
        vout("Requesting state from %d\r\n", ii);
        source::state_t state = sources[ii]->get_state();
        vout("get_state: audio_state_t %02x connection_state_t %02x\r\n", state.audio, state.connection);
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
const char help_reset[] PROGMEM="Watchdog Reset";
const char help_select[] PROGMEM="Select source (param)";
const char help_states[] PROGMEM="Get connection states";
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
{'R',FSH(help_reset), [](){ vout("RESET\r\n"); while(true); }},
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
#ifdef NOWIRE
static bool i2c_slave_receive_cb(i2c_slave_dev_handle_t i2c_slave, const i2c_slave_rx_done_event_data_t *evt_data, void *arg)
{
		vout("i2c_slave_recieve\r\n");
//    i2c_slave_github_context_t *context = (i2c_slave_github_context_t *)arg;
//    i2c_slave_event_t evt = I2C_SLAVE_EVT_RX;
//    BaseType_t xTaskWoken = 0;
    // Command only contains one byte, so just save one bytes here.
    //context->command_data = *evt_data->buffer;
		return false;
//    xQueueSendFromISR(context->event_queue, &evt, &xTaskWoken);
//    return xTaskWoken;
}

static bool i2c_slave_request_cb(i2c_slave_dev_handle_t i2c_slave, const i2c_slave_request_event_data_t *evt_data, void *arg)
{
		vout("i2c_slave_request\r\n");
		return false;
//    i2c_slave_github_context_t *context = (i2c_slave_github_context_t *)arg;
//    i2c_slave_event_t evt = I2C_SLAVE_EVT_TX;
//    BaseType_t xTaskWoken = 0;
//    xQueueSendFromISR(context->event_queue, &evt, &xTaskWoken);
//    return xTaskWoken;
}

bool i2c_slave_recv_done_cb(i2c_slave_dev_handle_t i2c_slave, const i2c_slave_rx_done_event_data_t *evt_data, void *arg)
{
    vout("i2c_slave_recv_done_db\r\n");
    return false;
}

void i2c_slave_init()
{
		i2c_slave_config_t slave_config = {
				.i2c_port = I2C_NUM_0,
				.sda_io_num = SDA_PIN,
				.scl_io_num = SCL_PIN,
				.clk_source = I2C_CLK_SRC_DEFAULT,
				.send_buf_depth = 10,
				.slave_addr = I2C_ADDRESS,
				.addr_bit_len = I2C_ADDR_BIT_LEN_7,
				.intr_priority = 0
		};

		i2c_slave_event_callbacks_t callbacks = {
				.on_recv_done = i2c_slave_recv_done_cb,
//				.on_receive = i2c_slave_receive_cb,
//				.on_request = i2c_slave_request_cb,
		};
//		esp_err_t i2c_slave_register_event_callbacks(i2c_slave_dev_handle_t i2c_slave, const i2c_slave_event_callbacks_t *cbs, void *user_data);

    ESP_ERROR_CHECK(i2c_new_slave_device(&slave_config, &slave_handle));
		ESP_ERROR_CHECK(i2c_slave_register_event_callbacks(slave_handle, &callbacks, nullptr));

    sources[0] = new local_source(a2dp_sink, DEVICE_NAME);
    current_source = sources[0];
}


#else // NOWIRE
void i2c_receive(uint16_t bytes_received)
{
//		vout("i2c_receive\r\n");
    while (Wire.available())
    {
        rx_buffer.push_back(static_cast<uint8_t>(Wire.read()));
    }
}

void i2c_request()
{
		vout("i2c_request\r\n");
		i2c_task = true;
}

void i2c_process_request()
{
		i2c_task = false;
    vout("i2c_processrequest, got %d bytes\r\n", rx_buffer.size());
    if (rx_buffer[0] <= source::GET_STATE)
    {
       vout("%s\r\n", current_source->command_text(rx_buffer[0]).c_str());
    }

    switch (rx_buffer[0])
    {
        case source::PLAY: current_source->play(); break;
        case source::PAUSE: current_source->pause(); break;
        case source::STOP: current_source->stop(); break;
        case source::NEXT_TRACK: current_source->next_track(); break;
        case source::PREV_TRACK: current_source->prev_track(); break;
        case source::VOLUME_UP: current_source->volume_up(); break;
        case source::VOLUME_DOWN: current_source->volume_down(); break;
        case source::DISCONNECT: current_source->disconnect(); break;
        case source::CONNECT: current_source->connect(); break;
        case source::FORGET: current_source->forget(); break;
        case source::ACTIVATE: current_source->activate(); break;
        case source::DEACTIVATE: current_source->deactivate(); break;
        case source::GET_NAME: 
				{
    				std::string name(current_source->get_peer_name());
						vout("peer name is %s\r\n", name.c_str());
            uint8_t response[20];
						int name_len = name.length();
						memcpy(response, name.c_str(), name_len);
						memset(response + name_len, ' ', 20 - name_len);
						vout("Response: ");
						for (auto ii = 0; ii < 20; ii++)
						{
							vout("%02x ", response[ii]);
						}
  					int wrote = Wire.write(response, 20);
            vout("\r\nWrote %d bytes\r\n", wrote);
						break;
				}
        case source::GET_STATE:
				{
    				source::state_t state(current_source->get_state());
            Wire.write(reinterpret_cast<const uint8_t *>(&state), sizeof(state));
            break;
				}
        default:
            Serial.printf("Unknown command byte %02\r\n", rx_buffer[0]);
            break;
    }

    rx_buffer.clear();
}


#endif // NOWIRE
#else // LEADER
#ifdef NOWIRE
void i2c_master_init(void)
{
    i2c_master_bus_config_t bus_cfg = {
        .i2c_port = I2C_NUM_0,
//        .i2c_port = -1,
        .sda_io_num = SDA_PIN,
        .scl_io_num = SCL_PIN,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .intr_priority = 0,
        .trans_queue_depth = 16,
        .flags = { .enable_internal_pullup = false, .allow_pd = 0 }
    };

//    i2c_master_bus_config_t bus_cfg = {0};

    ESP_ERROR_CHECK(
        i2c_new_master_bus(&bus_cfg, &bus_handle));

    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = 0x50,
        .scl_speed_hz = I2C_FREQ_HZ,
    };
    ESP_ERROR_CHECK(
        i2c_master_bus_add_device(
            bus_handle,
            &dev_cfg,
            &master_handle));
    sources[0] = new local_source(a2dp_sink, DEVICE_NAME);
    sources[1] = new remote_source(0x51, master_handle);

//    i2c_device_config_t dev_cfg = {
//        .device_address = SLAVE_ADDR,
//        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
//        .scl_speed_hz = I2C_FREQ_HZ,
//    };
//    ESP_ERROR_CHECK( //        i2c_master_bus_add_device(
//            bus_handle,
//            &dev_cfg,
//            &slave_dev0));
}

#endif // NOWIRE
#endif // LEADER

void setup()
{
    Serial.begin(115200);
    delay(3000);
		vout("setup done \r\n");
#ifdef LEADER
#ifdef NOWIRE
  i2c_master_init();
//    sources[2] = new remote_source(I2C_ADDRESS_BASE + 1);
//    sources[3] = new remote_source(I2C_ADDRESS_BASE + 2);
#else // NOWIRE
    Wire.begin();
    sources[0] = new local_source(a2dp_sink, DEVICE_NAME);
    sources[1] = new remote_source(I2C_ADDRESS_BASE);
#endif // NOWIRE
#else // LEADER
#ifdef NOWIRE
  i2c_slave_init();
#else // NOWIRE
    Wire.begin(I2C_ADDRESS);
    Wire.onReceive(i2c_receive);
    Wire.onRequest(i2c_request);
    sources[0] = new local_source(a2dp_sink, DEVICE_NAME);
		current_source = sources[0];
#endif // NOWIRE
#endif // LEADER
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
    set_verbose(true);
#ifndef LEADER
    rx_buffer.clear();
#endif // LEADER
    esp_task_wdt_config_t wdt_config = {
        .timeout_ms = WDT_TIMEOUT,
        .idle_core_mask = (1 << portNUM_PROCESSORS) - 1,
        .trigger_panic = true
    };
    esp_task_wdt_init(&wdt_config);
    esp_task_wdt_add(NULL);
}

void loop()
{
    esp_task_wdt_reset();
#ifndef LEADER
#ifndef NOWIRE
		if (i2c_task)
		{
				vout("i2c_task set\r\n");
				i2c_process_request();
		}
#endif // NOWIRE
#endif // LEADER
    if (Serial.available())
    {
        handleCommand();
    }
}
