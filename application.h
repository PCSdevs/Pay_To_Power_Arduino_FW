#ifndef APPLICATION_H
#define APPLICATION_H

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <HTTPClient.h>
#include <EEPROM.h>
#include <ArduinoJson.h>
#include <Ds1302.h>
#include <DNSServer.h>
#include <WebServer.h>
#include <time.h>


// Configuration
#define EEPROM_SIZE 1024
#define EEPROM_SSIDADDR 0
#define EEPROM_PASS__ADDR 100
#define EEPROM_DUEDATE_ADDR 200
#define EEPROM_DUETIME_ADDR 300
#define EEPROM_TIMER_START_ADDR 350
#define EEPROM_TIMER_REMAINING_ADDR 400
#define EEPROM_MODE_ADDR 450
#define EEPROM_SETUP_FLAG_ADDR 460
#define EEPROM_CLIENT_UNLOCKED_ADDR 461
#define EEPROM_SENTINEL_ADDR 462
#define EEPROM_OFFLINE_MODE_ADDR 463 // New address for isOfflineMode
#define SENTINEL_VALUE 0xA5
#define MQTT_MAX_PACKET_SIZE 512
#define RELAY_PIN 32
#define DS1302_CE_PIN 15
#define DS1302_IO_PIN 17
#define DS1302_SCLK_PIN 18
#define DEVICE_ID "II1"
#define MQTT_SERVER "ndcb9cd1.ala.eu-central-1.emqxsl.com"
#define MQTT_PORT 8883
#define MQTT_USER "pay2power"
#define MQTT_PASS "pay2power"
#define EEPROM_OFFLINE_MODE_ADDR 463

#define EEPROM_AP_SSID_ADDR 464
#define EEPROM_AP_PASS_ADDR 496
#define EEPROM_CLIENT_USER_ADDR 528
#define EEPROM_CLIENT_PASS_ADDR 560
#define EEPROM_ADMIN_USER_ADDR 592
#define EEPROM_ADMIN_PASS_ADDR 624

extern const char* mqtt_ca_cert;


// Global Variables
extern WiFiClientSecure espClient;
extern PubSubClient client;
extern StaticJsonDocument<512> mqttDoc;
extern StaticJsonDocument<512> httpDoc;
extern Ds1302 rtc;
extern Ds1302::DateTime dt;
extern WebServer server;
extern DNSServer dnsServer;
extern const byte DNS_PORT;
extern char deviceId[];
extern bool mqttInitialized;
extern bool rtcInitialized;
extern bool isOfflineMode;
extern bool isLocked;
extern bool clientUnlocked;
extern unsigned long lastApiCall;
extern unsigned long lastCompare;
extern String dueDate;
extern String dueTime;
extern bool timer_mode;
extern unsigned long timer_remaining_seconds;
extern String timer_start_time;
extern char mode_flag;
extern String wifiSSID;
extern String wifiPassword;
extern bool setupFlag;
extern String apSSID;
extern String apPassword;
extern String adminUsername;
extern String adminPassword;
extern String clientUsername;
extern String clientPassword;
extern const char* LOGIN_PAGE_HTML;
extern bool serverInitialized;


//NTP definitions 
#define NTP_SERVER "pool.ntp.org"
#define GMT_OFFSET_SEC (5 * 3600 + 1800)   // IST (UTC +5:30)
#define DAYLIGHT_OFFSET_SEC 0


// FSM States
enum DeviceState {
  STATE_ONLINE,
  STATE_OFFLINE,
  STATE_LOCK,
  STATE_UNLOCK
};
extern DeviceState currentState;

// Function Prototypes
void debugPrint(const String& message);
void initializeEEPROM();
void loadWiFiCredentials();
void saveWiFiCredentials();
void loadDueDateTime();
void saveDueDateTime();
void loadTimerState();
void saveTimerState();
void loadModeFlag();
void saveModeFlag(char mode);
void loadSetupFlag();
void saveSetupFlag(bool flag);
void loadOfflineMode(); // New function to load isOfflineMode
void saveOfflineMode(); // New function to save isOfflineMode
void connectToWiFi();
void initializeMQTT();
void reconnect();
void callback(char* topic, byte* payload, unsigned int length);
void printFreeHeap();
void setRTCTime(String cdateStr, String ctimeStr);
bool compareDateTime();
bool compareTimer();
bool parseDateTime(String dateTime, int& year, int& month, int& day, int& hour, int& minute, int& second);
bool parse_Due_DateTime(String dateTime, int& year, int& month, int& day, int& hour, int& minute, int& second);
void startHotspot();
void handleRoot();
void handleLogin();
void handleClientUnlock();
void handleAdminEditDueDate();
void handleAdminGoOnline();
void clearDueDateTimer();
void handleOnlineMode();
void handleOfflineMode();
void handleLockMode();
void handleUnlockMode();
void printRTCTime();
void saveClientModeCredentials();
void loadClientModeCredentials();
bool syncTimeFromNTP();
extern bool isRTCValid();

#endif