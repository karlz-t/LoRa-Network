#include <arduino_lsm.h>
#include <arduino_lsm_cli_support.h>
#include <IWatchdog.h>
#include <time.h>
#include <array>

//(NMD)Queue and payload size definition
#define MAX_QUEUE_SIZE 10
#define MAX_PACKET_SIZE 110

using namespace ArduinoLSM;

#if defined(ARDUINO_BOARD_LS200)
LS200SX1262Interface lsm;
#elif defined(ARDUINO_BOARD_NUCLEO_L476_SX1261) || defined(ARDUINO_BOARD_NUCLEO_WB55_SX1261)
NucleoSX1261Interface lsm;
#elif defined(ARDUINO_BOARD_NUCLEO_L476_SX1262) || defined(ARDUINO_BOARD_NUCLEO_WB55_SX1262)
NucleoSX1262Interface lsm;
#elif defined(ARDUINO_BOARD_NUCLEO_L476_LR1110) || defined(ARDUINO_BOARD_NUCLEO_WB55_LR1110)
NucleoLR1110Interface lsm;
#elif defined(ARDUINO_BOARD_LS300)
LS300Interface lsm;
#else
#   error "unsupported board"
#endif

LSM::SatMAC sat_mac(lsm.radio_manager);
SerialAggregator serial;
std::array<uint8_t, 8192> workspace;
uint32_t workspace_size;

static void configure_for_variant();
static void two_second_led();
static void sync_integration_test();

extern const CLI::Command cli_commands;

extern "C" {

    void SystemClock_Config_Before(void)
    {
        // set to protect the code before setup()
        IWatchdog.begin(3000000);
    }
};

//(NMD)Buffer and string to store incoming packets
char LoraDataQueue[MAX_QUEUE_SIZE][MAX_PACKET_SIZE];
String LoraDataPacket;

//(NMD)Variable to manipulate buffer queue
int queueHead = 0;
int packetCount = 0;
unsigned long previousMillis = 0;
const long interval = 5000;

//(NMD)Serial processor of incoming data
void receiveData(){
  LoraDataPacket = "";
  while (Serial1.available()){
    LoraDataPacket = Serial1.readStringUntil('\r\n');
    IWatchdog.reload();
    if(LoraDataPacket != "" && isValidPacket(LoraDataPacket.c_str())){
      IWatchdog.reload();
      addToQueue(LoraDataPacket.c_str());
    }
  }
}

//Data validity checker
bool isValidPacket(const char* packet){

  if (strlen(packet) >= MAX_PACKET_SIZE){
    return false;
  }

  const char* expectedHeader = "queue_message";
  size_t headerLength = strlen(expectedHeader);

  if (strncmp(packet, expectedHeader, headerLength) !=0){
    return false;
  }

  const char* actualData = packet + headerLength + 1;
  const char* expectedHexHeader = "533a";

  if (strncmp(actualData, expectedHexHeader, strlen(expectedHexHeader)) != 0){
    return false;
  }
  Serial.println("Valid data format: " +(String)actualData);
  LoraDataPacket = (String)actualData;
  return true;
}

//(NMD)Buffer management function
void addToQueue(const char* newPacket){
  if(packetCount>=MAX_QUEUE_SIZE){
    for (int i = 0; i<MAX_QUEUE_SIZE - 1; i++){
      strncpy(LoraDataQueue[i], LoraDataQueue[i+1], MAX_PACKET_SIZE);
    }
  }else{
    packetCount++;
  }
  strncpy(LoraDataQueue[packetCount - 1], newPacket, MAX_PACKET_SIZE);
  LoraDataQueue[packetCount - 1][MAX_PACKET_SIZE - 1] = '\0';
  for (int i = 0; i < packetCount; i++){
      Serial.print("Packet ");
      Serial.print(i+1);
      Serial.print(": ");
      Serial.println(LoraDataQueue[i]);
  }
}

void setup()
{
    //(NMD) Begin serial communications
    Serial1.begin(115200);

    configure_for_variant();

    // change the log level here
    serial.set_log_level(LogLevel::Trace);

    // the light comes on for two seconds while the thread blocks
    two_second_led();

    // attach LSM to physical layer
    lsm.start();

    // LSM will bootstrap by default
    // sat_mac.set_bootstrap_permitted(false);

    // change the country code
    sat_mac.set_country(LSM::CountryCode::kZAF);

    // change the location
    sat_mac.set_location(4.01958, 9.69681);

    // change the keys
    {
        static const LSM::AES::Key apps_key{0x8E, 0x80, 0x86, 0x7F, 0x7B, 0xAC, 0x58, 0xBB, 0x61, 0xDA, 0x15, 0x61, 0x08, 0x01, 0x6D, 0x0E};
        static const LSM::AES::Key nwks_key{0xB3, 0xEB, 0xF4, 0x96, 0x14, 0x4B, 0xE5, 0x59, 0x42, 0xD9, 0xEF, 0x08, 0xDC, 0x78, 0x0F, 0x0E};

        (void)lsm.system.set_key(LSM::KeyID::SatApps0, apps_key);
        (void)lsm.system.set_key(LSM::KeyID::SatNwks0, nwks_key);
    }

    // change network settings, but only if they haven't already been set
    if(!sat_mac.network_is_active()){

        LSM::SatActivationParam arg = {

            .dev_addr = 0x260B6ED9,
            .up_counter = 0
        };

        (void)sat_mac.add_network(arg);
    }

    // an n second delay used by LacunaSpace to sync integration test
    sync_integration_test();

    // satellite protocol will start working now
    sat_mac.start();
}

void loop()
{
    IWatchdog.reload();

    //(NMD) make the UART communication work
    receiveData();

    // make the CLI work
    serial.process();

    // make LSM work
    lsm.process();

    // times are in microseconds
    static uint64_t time_of_last_send;
    //(NMD)static const uint64_t send_delay = 5*60*1000000;           // send no more frequently than this delay
    static const uint64_t send_delay = 10*1000000;
    static const uint64_t long_duration_pass = 5*60*1000000;    // app specific definition of a long duration pass

    LSM::SatMAC::UplinkInfo info;

    if(sat_mac.uplink_is_available() && sat_mac.get_uplink_info(info)){

        // We need some kind of uplink strategy in this simple application.
        //
        // For a short pass, we will send once at TCA.
        // For a long pass, we will send many times with a delay between each send
        //
        // In your own app use any strategy you like.
        //
        if(
            (
                ((info.end - info.start) >= long_duration_pass)
                ||
                (lsm.system.get_real_time() >= info.tca)
            )
            &&
            (
                (time_of_last_send == 0)
                ||
                ((LPTimer::get_ticks() - time_of_last_send) > send_delay)
            )
        ){

            //(NMD)
            if(packetCount>0){
              char msg[MAX_PACKET_SIZE - 16];
              strncpy(msg, LoraDataQueue[queueHead], MAX_PACKET_SIZE - 16);
              msg[MAX_PACKET_SIZE - 16] = '\0';
              (void)sat_mac.uplink(1, msg, strlen(msg));
              Serial.println("Uplink Established");

              for(int i =0; i < packetCount - 1; i++){
                strncpy(LoraDataQueue[(queueHead + i)%MAX_QUEUE_SIZE],LoraDataQueue[(queueHead + i + 1)%MAX_QUEUE_SIZE], (MAX_PACKET_SIZE - 15));
              }

              queueHead = (queueHead + 1) %MAX_QUEUE_SIZE;
              packetCount--;
            }

            time_of_last_send = LPTimer::get_ticks();
        }
    }

    IWatchdog.reload();

    Singletons::control.sleep();
}

static void sync_integration_test()
{
    serial.start_event("reset reason=");
    serial.next_part(CLICodec::encode_reset_reason(Singletons::control.get_reset_reason()));
    serial.end();

    uint64_t wait_until = LPTimer::get_ticks() + 5000000;

    while(LPTimer::get_ticks() < wait_until){

        IWatchdog.reload();

        serial.process();

        lsm.process();

        Singletons::control.sleep();
    }
}

static void two_second_led()
{
    digitalWrite(LED_BUILTIN, HIGH);
    IWatchdog.reload();
    delay(2000);
    IWatchdog.reload();
    digitalWrite(LED_BUILTIN, LOW);
}

static void configure_for_variant()
{
    // adjust to slightly longer than the longest recurring interrupt
    IWatchdog.set(uint32_t(LPTimer::get_overflow_ticks()) + uint32_t(1000000));

#if defined(Serial)
    Serial.begin(115200);
    serial.set_port(Serial, 0);
#endif
#if defined(LS_EXT_UART)
    LS_EXT_UART.begin(38400);
#if defined(Serial)
    if(reinterpret_cast<Stream *>(&LS_EXT_UART) != reinterpret_cast<Stream *>(&Serial)){
#endif
        serial.set_port(LS_EXT_UART, 1);
#if defined(Serial)
    }
#endif
#endif

    serial.set_command(cli_commands);

    {
        const LSM::SatMAC::Callback cb = {
            .uplink_complete = [](void *ctx, LSM::Status status){

                (void)ctx;

                serial.start_event("service_complete");
                serial.next_token("sat_uplink");
                serial.next_token(LSM::Utility::status_to_s(status));
                serial.end();
            },
            .contact_started = [](void *ctx)
            {
                (void)ctx;

                serial.put_event("sat_contact_started");
            },
            .contact_ended = [](void *ctx)
            {
                (void)ctx;

                serial.put_event("sat_contact_ended");
            },
            .almanac_downlink_complete = [](void *ctx)
            {
                (void)ctx;

                serial.put_event("sat_almanac_downlink_complete");
            },
            .time_from_wakeup = [](void *ctx, uint64_t unix_time, uint64_t gps_time)
            {
                LSM::SatMAC *sat_mac = (LSM::SatMAC *) ctx;

                RealTimeClock::set_time(unix_time);

                sat_mac->time_has_changed();

                char buffer[100];
                serial.start_event("sat_time_from_wakeup");

                serial.next_token("unix_time=");
                serial.next_part(CLICodec::encode_uint64(unix_time, buffer, sizeof(buffer)));

                serial.next_token("gps_time=");
                serial.next_part(CLICodec::encode_uint64(gps_time, buffer, sizeof(buffer)));

                serial.end();
            },
            .clear_to_send_active = [](void *ctx)
            {
                (void)ctx;

                serial.put_event("sat_clear_to_send_active");
            },
            .clear_to_send_inactive = [](void *ctx)
            {
                (void)ctx;

                serial.put_event("sat_clear_to_send_inactive");
            }
        };

        sat_mac.set_callback(&sat_mac, cb);
    }
}

const CLI::CommandRecord command_table[] = {
    {
        "help",
        [](CLI::Server& server, unsigned argc, const char **argv)
        {
            ParseHelp arg(server, argc, argv);
        },
        nullptr
    },
    {
        "get_sketch_name",
        [](CLI::Server& server, unsigned argc, const char **argv)
        {
            if(ParseNoArgument(server, argc, argv)){

                server.put_ack("satellite");
            }
        },
        nullptr
    },
    {
        "get_version",
        [](CLI::Server& server, unsigned argc, const char **argv)
        {
            if(ParseGetVersion(server, argc, argv)){

                server.put_ack(LSM::get_version_string());
            }
        },
        nullptr
    },
    {
        "soft_reset",
        [](CLI::Server& server, unsigned argc, const char **argv)
        {
            if(ParseSoftReset(server, argc, argv)){

                lsm.stop();
                server.put_ack();
                server.flush();
                Singletons::control.soft_reset();
            }
        },
        nullptr
    },
    {
        "set_location",
        [](CLI::Server& server, unsigned argc, const char **argv)
        {
            ParseSetLocation arg(server, argc, argv);

            if(arg){

                sat_mac.set_location(arg.lat, arg.lon);
            }
        },
        nullptr
    },
    {
        "set_country",
        [](CLI::Server& server, unsigned argc, const char **argv)
        {
            ParseSetCountry arg(server, argc, argv);

            if(arg){

                sat_mac.set_country(arg.code);
            }
        },
        nullptr
    },
    {
        "get_real_time",
        [](CLI::Server& server, unsigned argc, const char **argv)
        {
            char buffer[32];

            if(ParseGetRealTime(server, argc, argv)){

                server.put_ack(
                    CLICodec::encode_uint64(lsm.system.get_real_time(), buffer, sizeof(buffer))
                );
            }
        },
        ParseGetRealTime::get_help
    },
    {
        "set_real_time",
        [](CLI::Server& server, unsigned argc, const char **argv)
        {
            ParseSetRealTime arg(server, argc, argv);

            if(arg){

                if(RealTimeClock::set_time(arg.unix_epoch)){

                    sat_mac.time_has_changed();

                    server.put_ack();
                }
                else{

                    server.put_nak("out_of_range");
                }
            }
        },
        ParseSetRealTime::get_help
    },
    {
        "real_time_is_valid",
        [](CLI::Server& server, unsigned argc, const char **argv)
        {
            if(ParseRealTimeIsValid(server, argc, argv)){

                server.put_ack(
                    CLICodec::encode_bool(
                        lsm.system.real_time_is_valid()
                    )
                );
            }
        },
        ParseRealTimeIsValid::get_help
    },
    {
        "set_key",
        [](CLI::Server& server, unsigned argc, const char **argv)
        {
            ParseSetKey arg(server, argc, argv);

            if(arg){

                if(lsm.system.set_key(arg.key_id, arg.key)){

                    server.put_ack();
                }
                else{

                    server.put_nak("error");
                }
            }
        },
        ParseSetKey::get_help
    },
    {
        "get_key",
        [](CLI::Server& server, unsigned argc, const char **argv)
        {
            LSM::AES::Key key;

            char buffer[100];

            ParseGetKey arg(server, argc, argv);

            if(arg){

                key.fill(0);

                if(lsm.system.get_key(arg.key_id, key)){

                    server.put_ack(CLICodec::encode_aes_key(key, buffer, sizeof(buffer)));
                }
                else{

                    server.put_nak("error");
                }
            }
        },
        ParseGetKey::get_help
    },
    {
        "set_log_level",
        [](CLI::Server& server, unsigned argc, const char **argv)
        {
            ParseSetLogLevel arg(server, argc, argv);

            if(arg){

                serial.set_log_level(arg.level);
            }
        },
        nullptr
    },
    {
        "get_log_level",
        [](CLI::Server& server, unsigned argc, const char **argv)
        {
            if(ParseNoArgument(server, argc, argv)){

                server.put_ack(
                    CLICodec::encode_log_level(
                        serial.get_log_level()
                    )
                );
            }
        },
        nullptr
    },
    {
        "sat_add_network",
        [](CLI::Server& server, unsigned argc, const char **argv)
        {
            ParseSatActivate arg(server, argc, argv);

            if(arg){

                LSM::SatActivationParam param;

                param.up_counter = arg.up_counter;
                param.dev_addr = arg.dev_addr;

                if(sat_mac.add_network(param, arg.net)){

                    server.put_ack();
                }
                else{

                    server.put_nak("error");
                }
            }
        },
        ParseSatActivate::get_help
    },
    {
        "sat_remove_network",
        [](CLI::Server& server, unsigned argc, const char **argv)
        {
            ParseSatDeactivate arg(server, argc, argv);

            if(arg){

                sat_mac.remove_network(arg.net);
            }
        },
        ParseSatDeactivate::get_help
    },
    {
        "sat_remove_all_networks",
        [](CLI::Server& server, unsigned argc, const char **argv)
        {
            if(ParseNoArgument(server, argc, argv)){

                sat_mac.remove_all_networks();
            }
        },
        [](){ return "remove all network sessions"; }
    },
    {
        "sat_network_is_active",
        [](CLI::Server& server, unsigned argc, const char **argv)
        {
            ParseSatIsActive arg(server, argc, argv);

            if(arg){

                server.put_ack(
                    CLICodec::encode_bool(
                        sat_mac.network_is_active(arg.net)
                    )
                );
            }
        },
        ParseSatIsActive::get_help
    },
    {
        "get_factory_eui64",
        [](CLI::Server& server, unsigned argc, const char **argv)
        {
            if(ParseNoArgument(server, argc, argv)){

                LSM::EUI64 value;
                char buffer[20];

                if(!FactoryEUI::get_eui64(value)){

                    server.put_nak("not_available");
                }
                else{

                    server.put_ack(
                        CLICodec::encode_eui(
                            value,
                            buffer,
                            sizeof(buffer)
                        )
                    );
                }
            };
        },
        nullptr
    },
    {
        "clear_all_config",
        [](CLI::Server& server, unsigned argc, const char **argv)
        {
            if(ParseNoArgument(server, argc, argv)){

                Singletons::indexed_store.reset();
            }
        },
        nullptr
    },
    {
        "sat_install_almanac",
        [](CLI::Server& server, unsigned argc, const char **argv)
        {
            ParseSatInstallAlmanac arg(server, argc, argv);

            if(arg){

                if(arg.expected_size_present && (arg.expected_size != workspace_size)){

                    server.put_nak("unexpected_size");
                }
                else if(!sat_mac.install_almanac(workspace.data(), workspace_size)){

                    server.put_nak("error");
                }
                else{

                    server.put_ack();
                }
            }
        },
        nullptr
    },
    {
        "sat_clear_almanac",
        [](CLI::Server& server, unsigned argc, const char **argv)
        {
            if(ParseNoArgument(server, argc, argv)){

                sat_mac.clear_almanac();
            }
        },
        nullptr
    },
    {
        "write_workspace",
        [](CLI::Server& server, unsigned argc, const char **argv)
        {
            ParseWriteWorkspace arg(server, argc, argv);

            if(arg){

                if(arg.offset > workspace.size()){

                    server.put_nak("workspace_overrun");
                }
                else if((workspace.size() - arg.offset) < arg.size){

                    server.put_nak("workspace_overrun");
                }
                else{

                    workspace_size = ((arg.offset + arg.size) > workspace_size) ? (arg.offset + arg.size) : workspace_size;
                    (void)memcpy(&workspace[arg.offset], arg.chunk, arg.size);

                    server.put_ack();
                }
            }
        },
        nullptr
    },
    {
        "clear_workspace",
        [](CLI::Server& server, unsigned argc, const char **argv)
        {
            if(ParseNoArgument(server, argc, argv)){

                workspace.fill(0);
                workspace_size = 0;
            }
        },
        nullptr
    },
    {
        "get_write_workspace_chunk_size",
        [](CLI::Server& server, unsigned argc, const char **argv)
        {
            char buffer[10];

            if(ParseNoArgument(server, argc, argv)){

                server.put_ack(CLICodec::encode_uint32(ParseWriteWorkspace::get_chunk_size(), buffer, sizeof(buffer)));
            }
        },
        nullptr
    },
    {
        "get_workspace_size",
        [](CLI::Server& server, unsigned argc, const char **argv)
        {
            char buffer[10];

            if(ParseNoArgument(server, argc, argv)){

                server.put_ack(CLICodec::encode_uint32(workspace_size, buffer, sizeof(buffer)));
            }
        },
        nullptr
    },
    {
        "get_workspace_max",
        [](CLI::Server& server, unsigned argc, const char **argv)
        {
            char buffer[10];

            if(ParseNoArgument(server, argc, argv)){

                server.put_ack(CLICodec::encode_uint32(workspace.size(), buffer, sizeof(buffer)));
            }
        },
        nullptr
    },
    {
        "sat_set_almanac_key",
        [](CLI::Server& server, unsigned argc, const char **argv)
        {
            ParseSatSetAlmanacKey arg(server, argc, argv);

            if(arg){

                if(!sat_mac.lpp.set_user_key(arg.key, sizeof(arg.key))){

                    server.put_nak("error");
                }
            }
        },
        nullptr
    },
    {
        "sat_clear_almanac_key",
        [](CLI::Server& server, unsigned argc, const char **argv)
        {
            if(ParseNoArgument(server, argc, argv)){

                sat_mac.lpp.clear_user_key();
            }
        },
        nullptr
    },
    {
        "sat_lpp_almanac_installed",
        [](CLI::Server& server, unsigned argc, const char **argv)
        {
            if(ParseNoArgument(server, argc, argv)){

                server.put_ack(
                    CLICodec::encode_bool(
                        sat_mac.lpp.almanac_installed()
                    )
                );
            }
        },
        nullptr
    },
    {
        "sat_set_bootstrap_permitted",
        [](CLI::Server& server, unsigned argc, const char **argv)
        {
            ParseSatSetBootstrapPermitted arg(server, argc, argv);

            if(arg){

                sat_mac.set_bootstrap_permitted(arg.value);
            }
        },
        nullptr
    },
    {
        "set_utc_time",
        [](CLI::Server& server, unsigned argc, const char **argv)
        {

            ParseSetUTCTime arg(server, argc, argv);

            if(arg){

                RealTimeClock::set_time(arg.time);
                sat_mac.time_has_changed();
            }
        },
        nullptr
    },
    {
        "get_utc_time",
        [](CLI::Server& server, unsigned argc, const char **argv)
        {

            if(ParseNoArgument(server, argc, argv)){

                char buffer[100];
                server.put_ack(
                    CLICodec::encode_time(
                        RealTimeClock::get_time(),
                        buffer,
                        sizeof(buffer),
                        CLICodec::TimePrecision::Microseconds
                    )
                );
            }
        },
        nullptr
    },
    {
        "sat_get_tx_capability",
        [](CLI::Server& server, unsigned argc, const char **argv)
        {
            if(ParseNoArgument(server, argc, argv)){

                LSM::RadioAdapterHardwareCapability cap;

                sat_mac.get_tx_capability(cap);

                server.start_ack("800=");
                server.next_part(CLICodec::encode_bool(cap.k800));

                server.next_token("900=");
                server.next_part(CLICodec::encode_bool(cap.k900));

                server.next_token("2000=");
                server.next_part(CLICodec::encode_bool(cap.k2000));

                server.end();
            }
        },
        nullptr
    },
    {
        "sat_get_rx_capability",
        [](CLI::Server& server, unsigned argc, const char **argv)
        {
            if(ParseNoArgument(server, argc, argv)){

                LSM::RadioAdapterHardwareCapability cap;

                sat_mac.get_rx_capability(cap);

                server.start_ack("800=");
                server.next_part(CLICodec::encode_bool(cap.k800));

                server.next_token("900=");
                server.next_part(CLICodec::encode_bool(cap.k900));

                server.next_token("2000=");
                server.next_part(CLICodec::encode_bool(cap.k2000));

                server.end();
            }
        },
        nullptr
    }
};

const CLI::Command cli_commands(command_table, sizeof(command_table)/sizeof(*command_table));

