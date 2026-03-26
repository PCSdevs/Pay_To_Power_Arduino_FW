#include "application.h"

// MQTT CA Certificate
const char* mqtt_ca_cert = R"EOF(
-----BEGIN CERTIFICATE-----
MIIDrzCCApegAwIBAgIQCDvgVpBCRrGhdWrJWZHHSjANBgkqhkiG9w0BAQUFADBh
MQswCQYDVQQGEwJVUzEVMBMGA1UEChMMRGlnaUNlcnQgSW5jMRkwFwYDVQQLExB3
d3cuZGlnaWNlcnQuY29tMSAwHgYDVQQDExdEaWdpQ2VydCBHbG9iYWwgUm9vdCBD
QTAeFw0wNjExMTAwMDAwMDBaFw0zMTExMTAwMDAwMDBaMGExCzAJBgNVBAYTAlVT
MRUwEwYDVQQKEwxEaWdpQ2VydCBJbmMxGTAXBgNVBAsTEHd3dy5kaWdpY2VydC5j
b20xIDAeBgNVBAMTF0RpZ2lDZXJ0IEdsb2JhbCBSb290IENBMIIBIjANBgkqhkiG
9w0BAQEFAAOCAQ8AMIIBCgKCAQEA4jvhEXLeqKTTo1eqUKKPC3eQyaKl7hLOllsB
CSDMAZOnTjC3U/dDxGkAV53ijSLdhwZAAIEJzs4bg7/fzTtxRuLWZscFs3YnFo97
nh6Vfe63SKMI2tavegw5BmV/Sl0fvBf4q77uKNd0f3p4mVmFaG5cIzJLv07A6Fpt
43C/dxC//AH2hdmoRBBYMql1GNXRor5H4idq9Joz+EkIYIvUX7Q6hL+hqkpMfT7P
T19sdl6gSzeRntwi5m3OFBqOasv+zbMUZBfHWymeMr/y7vrTC0LUq7dBMtoM1O/4
gdW7jVg/tRvoSSiicNoxBN33shbyTApOB6jtSj1etX+jkMOvJwIDAQABo2MwYTAO
BgNVHQ8BAf8EBAMCAYYwDwYDVR0TAQH/BAUwAwEB/zAdBgNVHQ4EFgQUA95QNVbR
TLtm8KPiGxvDl7I90VUwHwYDVR0jBBgwFoAUA95QNVbRTLtm8KPiGxvDl7I90VUw
DQYJKoZIhvcNAQEFBQADggEBAMucN6pIExIK+t1EnE9SsPTfrgT1eXkIoyQY/Esr
hMAtudXH/vTBH1jLuG2cenTnmCmrEbXjcKChzUyImZOMkXDiqw8cvpOp/2PV5Adg
06O/nVsJ8dWO41P0jmP6P6fbtGbfYmbW0W5BjfIttep3Sp+dWOIrWcBAI+0tKIJF
PnlUkiaY4IBIqDfv8NZ5YBberOgOzW6sRBc4L0na4UU+Krk2U886UAb3LujEV0ls
YSEY1QSteDwsOoBrp+uvFRTp2InBuThs4pFsiv9kuXclVzDAGySj4dzp30d8tbQk
CAUw7C29C79Fv1C5qfPrmAESrciIxpg0X40KPMbp1ZWVbd4=
-----END CERTIFICATE-----
)EOF";

// Global Variables
WiFiClientSecure espClient;
PubSubClient client(espClient);
StaticJsonDocument<512> mqttDoc;
StaticJsonDocument<512> httpDoc;
Ds1302 rtc(DS1302_CE_PIN, DS1302_SCLK_PIN, DS1302_IO_PIN);
Ds1302::DateTime dt;
WebServer server(80);
DNSServer dnsServer;
const byte DNS_PORT = 53;
char deviceId[] = "1KZ";
bool mqttInitialized = false;
bool rtcInitialized = false;
bool isOfflineMode = false;
bool isLocked = false;
bool clientUnlocked = false;
unsigned long lastApiCall = 0;
unsigned long lastCompare = 0;
String dueDate, dueTime;
bool timer_mode = false;
unsigned long timer_remaining_seconds = 0;
String timer_start_time;
char mode_flag = 'N';
String wifiSSID;
String wifiPassword;
bool setupFlag = true;
String apSSID = "DeviceLockAP";
String apPassword = "admin1234";
String adminUsername = "admin";
String adminPassword = "adminpass123";
String clientUsername = "client";
String clientPassword = "clientpass123";
DeviceState currentState = STATE_ONLINE;
bool serverInitialized = false;


void debugPrint(const String& message) {
  Serial.println(message);
  Serial.flush();
}

void initializeEEPROM() {
  if (!EEPROM.begin(EEPROM_SIZE)) {
    debugPrint("[EEPROM] Failed to initialize EEPROM");
    return;
  }

  uint8_t sentinel = EEPROM.read(EEPROM_SENTINEL_ADDR);
  if (sentinel != SENTINEL_VALUE) {
    debugPrint("[EEPROM] Uninitialized EEPROM detected (sentinel=" + String(sentinel, HEX) + "), initializing...");
    setupFlag = true;
    clientUnlocked = false;
    isOfflineMode = false;  // Default to online mode for first-time setup
    wifiSSID = "realme 5 pro";
    wifiPassword = "99995555";
    apSSID = "DeviceLockAP";
    apPassword = "admin1234";
    clientUsername = "client";
    clientPassword = "clientpass123";
    adminUsername = "admin";
    adminPassword = "adminpass123";
    mode_flag = 'N';
    dueDate = "";
    dueTime = "";
    timer_mode = false;
    timer_remaining_seconds = 0;
    timer_start_time = "";
    saveWiFiCredentials();
    saveClientModeCredentials();
    saveSetupFlag(setupFlag);
    EEPROM.write(EEPROM_CLIENT_UNLOCKED_ADDR, clientUnlocked);
    EEPROM.write(EEPROM_OFFLINE_MODE_ADDR, isOfflineMode);
    saveModeFlag(mode_flag);
    saveDueDateTime();
    saveTimerState();
    EEPROM.write(EEPROM_SENTINEL_ADDR, SENTINEL_VALUE);
    EEPROM.commit();
    debugPrint("[EEPROM] Initialized: setupFlag=1, clientUnlocked=0, isOfflineMode=0, mode_flag=N, sentinel=0xA5");
  } else {
    debugPrint("[EEPROM] EEPROM initialized (sentinel=" + String(sentinel, HEX) + "), loading values...");
    loadWiFiCredentials();
    loadClientModeCredentials();
    loadSetupFlag();
    clientUnlocked = EEPROM.read(EEPROM_CLIENT_UNLOCKED_ADDR);
    isOfflineMode = EEPROM.read(EEPROM_OFFLINE_MODE_ADDR);
    debugPrint("[EEPROM] Loaded clientUnlocked: " + String(clientUnlocked ? "1 (Unlocked)" : "0 (Not unlocked)"));
    debugPrint("[EEPROM] Loaded isOfflineMode: " + String(isOfflineMode ? "Offline" : "Online"));
    loadModeFlag();
    if (mode_flag == 'Y') {
      loadDueDateTime();
    } else if (mode_flag == 'T') {
      loadTimerState();
    } else {
      debugPrint("[EEPROM] No valid mode in EEPROM");
    }
  }
}

void loadOfflineMode() {
  isOfflineMode = EEPROM.read(EEPROM_OFFLINE_MODE_ADDR);
  debugPrint("[EEPROM] Loaded isOfflineMode: " + String(isOfflineMode ? "Offline" : "Online"));
}

void saveOfflineMode() {
  EEPROM.write(EEPROM_OFFLINE_MODE_ADDR, isOfflineMode);
  EEPROM.commit();
  debugPrint("[EEPROM] Saved isOfflineMode: " + String(isOfflineMode ? "Offline" : "Online"));
}

void loadWiFiCredentials() {
  char ssid[32], pass[32];
  EEPROM.get(EEPROM_SSIDADDR, ssid);
  EEPROM.get(EEPROM_PASS__ADDR, pass);
  wifiSSID = String(ssid);
  wifiPassword = String(pass);
  debugPrint("Loaded WiFi: SSID=" + wifiSSID + ", Pass=" + wifiPassword);
}

void saveWiFiCredentials() {
  char ssid[32], pass[32];
  wifiSSID.toCharArray(ssid, 32);
  wifiPassword.toCharArray(pass, 32);
  EEPROM.put(EEPROM_SSIDADDR, ssid);
  EEPROM.put(EEPROM_PASS__ADDR, pass);
  EEPROM.commit();
  debugPrint("Saved WiFi: SSID=" + wifiSSID + ", Pass=" + wifiPassword);
}

void loadDueDateTime() {
  char date[16], time[16];
  EEPROM.get(EEPROM_DUEDATE_ADDR, date);
  EEPROM.get(EEPROM_DUETIME_ADDR, time);
  dueDate = String(date);
  dueTime = String(time);
  int year, month, day, hour, minute, second;
  if (dueDate.length() == 10 && dueTime.length() == 8 && sscanf(dueDate.c_str(), "%d-%d-%d", &year, &month, &day) == 3 && sscanf(dueTime.c_str(), "%d:%d:%d", &hour, &minute, &second) == 3 && year >= 2020 && year <= 2100 && month >= 1 && month <= 12 && day >= 1 && day <= 31 && hour <= 23 && minute <= 59 && second <= 59) {
    debugPrint("Loaded Due Date: " + dueDate + ", Time: " + dueTime);
  } else {
    dueDate = "";
    dueTime = "";
    mode_flag = 'N';
    saveModeFlag(mode_flag);
    debugPrint("Invalid due date/time in EEPROM, resetting mode");
  }
}

void saveDueDateTime() {
  char date[16], time[16];
  dueDate.toCharArray(date, 16);
  dueTime.toCharArray(time, 16);
  EEPROM.put(EEPROM_DUEDATE_ADDR, date);
  EEPROM.put(EEPROM_DUETIME_ADDR, time);
  EEPROM.commit();
  debugPrint("Saved Due Date: " + dueDate + ", Time: " + dueTime);
}

void loadTimerState() {
  char start[20];
  unsigned long remaining;
  EEPROM.get(EEPROM_TIMER_START_ADDR, start);
  EEPROM.get(EEPROM_TIMER_REMAINING_ADDR, remaining);
  timer_start_time = String(start);
  timer_remaining_seconds = remaining;
  int year, month, day, hour, minute, second;
  if (timer_start_time.length() >= 19 && parseDateTime(timer_start_time, year, month, day, hour, minute, second) && timer_remaining_seconds <= 86400) {
    timer_mode = true;
    debugPrint("Loaded Timer: Start=" + timer_start_time + ", Remaining=" + String(timer_remaining_seconds) + "s");
  } else {
    timer_mode = false;
    timer_start_time = "";
    timer_remaining_seconds = 0;
    mode_flag = 'N';
    saveModeFlag(mode_flag);
    saveTimerState();
    debugPrint("Invalid timer state in EEPROM, resetting mode");
  }
}

void saveTimerState() {
  char start[20];
  timer_start_time.toCharArray(start, 20);
  EEPROM.put(EEPROM_TIMER_START_ADDR, start);
  EEPROM.put(EEPROM_TIMER_REMAINING_ADDR, timer_remaining_seconds);
  EEPROM.commit();
  debugPrint("Saved Timer: Start=" + timer_start_time + ", Remaining=" + String(timer_remaining_seconds) + "s");
}

void loadModeFlag() {
  mode_flag = EEPROM.read(EEPROM_MODE_ADDR);
  if (mode_flag != 'Y' && mode_flag != 'T' && mode_flag != 'N') {
    mode_flag = 'N';
    saveModeFlag(mode_flag);
    debugPrint("Invalid mode flag in EEPROM, set to None");
  } else {
    debugPrint("Loaded Mode: " + String(mode_flag == 'Y' ? "Yearly" : mode_flag == 'T' ? "Timer"
                                                                                       : "None"));
  }
}

void saveModeFlag(char mode) {
  EEPROM.write(EEPROM_MODE_ADDR, mode);
  EEPROM.commit();
  debugPrint("Saved Mode: " + String(mode == 'Y' ? "Yearly" : mode == 'T' ? "Timer"
                                                                          : "None"));
}

void loadSetupFlag() {
  setupFlag = EEPROM.read(EEPROM_SETUP_FLAG_ADDR);
  debugPrint("[EEPROM] Loaded setupFlag: " + String(setupFlag ? "1 (First-time)" : "0 (Normal)"));
}

void saveSetupFlag(bool flag) {
  EEPROM.write(EEPROM_SETUP_FLAG_ADDR, flag);
  EEPROM.commit();
  debugPrint("[EEPROM] Saved setupFlag: " + String(flag ? "1 (First-time)" : "0 (Normal)"));
}

void connectToWiFi() {
  if (WiFi.getMode() != WIFI_STA) {
    debugPrint("[WiFi] Resetting WiFi mode to STA");
    WiFi.mode(WIFI_OFF);
    delay(100);
    WiFi.mode(WIFI_STA);
  }

  debugPrint("[WiFi] Connecting to SSID: " + wifiSSID);
  WiFi.begin(wifiSSID.c_str(), wifiPassword.c_str());
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 20) {
    delay(500);
    attempts++;
    debugPrint("[WiFi] Attempt " + String(attempts) + ", Status: " + String(WiFi.status()));
  }
  if (WiFi.status() == WL_CONNECTED) {
    debugPrint("[WiFi] Connected, IP: " + WiFi.localIP().toString());
    debugPrint("[WiFi] RSSI: " + String(WiFi.RSSI()) + " dBm");
  } else {
    debugPrint("[WiFi] Connection failed, Status: " + String(WiFi.status()));
    printRTCTime();  // Print RTC time on connection failure
    // isOfflineMode = true;
    // saveOfflineMode();
  }
}

void reconnect() {
  if (WiFi.status() != WL_CONNECTED) {
    debugPrint("[RECONNECT] WiFi not connected, skipping MQTT");
  }

  if (!mqttInitialized) {
    debugPrint("[RECONNECT] MQTT not initialized, initializing...");
    initializeMQTT();
  }

  int mqttAttempts = 0;
  const int maxMqttAttempts = 5;
  while (!client.connected() && mqttAttempts < maxMqttAttempts) {
    debugPrint("[RECONNECT] Attempting MQTT connection, attempt " + String(mqttAttempts + 1));
    String clientId = "ESP32Client-" + String(deviceId) + "-" + String(millis());
    if (client.connect(clientId.c_str(), MQTT_USER, MQTT_PASS)) {
      debugPrint("[RECONNECT] Connected to MQTT broker");
      String onlineTopic = "device/" + String(deviceId) + "/online";
      String wifiTopic = "device/" + String(deviceId) + "/wifi";
      String subTopic = "device/" + String(deviceId) + "/subscription";
      String clientModeTopic = "device/" + String(deviceId) + "/clientMode";

      String payload = "{\"checkingConnection\": \"Online\"}";
      client.publish(onlineTopic.c_str(), payload.c_str());
      debugPrint("[RECONNECT] Published status: " + payload);

      client.subscribe(onlineTopic.c_str());
      debugPrint("[RECONNECT] Subscribed: " + onlineTopic);
      client.subscribe(wifiTopic.c_str());
      debugPrint("[RECONNECT] Subscribed: " + wifiTopic);
      client.subscribe(subTopic.c_str());
      debugPrint("[RECONNECT] Subscribed: " + subTopic);
      client.subscribe(clientModeTopic.c_str());
      debugPrint("[RECONNECT] Subscribed: " + clientModeTopic);
      break;  // Exit loop on successful connection
    } else {
      debugPrint("[RECONNECT] Failed, rc=" + String(client.state()) + ", attempt " + String(mqttAttempts + 1));
      mqttAttempts++;
      delay(2000);  // Wait 2 seconds before retrying
    }
  }

  if (!client.connected()) {
    debugPrint("[RECONNECT] Failed to connect to MQTT after " + String(maxMqttAttempts) + " attempts");
  }
}

void initializeMQTT() {
  debugPrint("[MQTT] Initializing...");
  espClient.setCACert(mqtt_ca_cert);
  espClient.setTimeout(10);
  client.setServer(MQTT_SERVER, MQTT_PORT);
  client.setCallback(callback);
  mqttInitialized = true;
  reconnect();
  debugPrint("[MQTT] Initialization complete");
}

void printFreeHeap() {
  debugPrint("[HEAP] Free: " + String(ESP.getFreeHeap()) + " bytes");
}

bool parseDateTime(String dateTime, int& year, int& month, int& day, int& hour, int& minute, int& second) {
  if (dateTime.length() < 19) {
    debugPrint("[PARSE] Invalid datetime length: " + dateTime);
    return false;
  }
  int separatorIndex = dateTime.indexOf(' ');
  if (separatorIndex != 10) {
    separatorIndex = dateTime.indexOf('T');
    if (separatorIndex != 10) {
      debugPrint("[PARSE] Invalid datetime separator: " + dateTime);
      return false;
    }
  }
  String dateStr = dateTime.substring(0, 10);
  String timeStr = dateTime.substring(11, 19);
  if (sscanf(dateStr.c_str(), "%d-%d-%d", &year, &month, &day) != 3 || sscanf(timeStr.c_str(), "%d:%d:%d", &hour, &minute, &second) != 3) {
    debugPrint("[PARSE] Failed to parse datetime: " + dateTime);
    return false;
  }
  if (year < 2020 || year > 2100 || month < 1 || month > 12 || day < 1 || day > 31 || hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 59) {
    debugPrint("[PARSE] Invalid datetime values: " + dateTime);
    return false;
  }
  return true;
}

bool parse_Due_DateTime(String dateTime, int& year, int& month, int& day, int& hour, int& minute, int& second) {
  if (dateTime.length() < 19) {
    debugPrint("[PARSE] Invalid datetime length (too short): " + dateTime);
    return false;
  }
  int separatorIndex = dateTime.indexOf(' ');
  if (separatorIndex != 10) {
    separatorIndex = dateTime.indexOf('T');
    if (separatorIndex != 10) {
      debugPrint("[PARSE] Invalid datetime format (separator issue): " + dateTime);
      return false;
    }
  }
  String dateStr = dateTime.substring(0, 10);
  String timeStr = dateTime.substring(11, 19);
  if (sscanf(dateStr.c_str(), "%d-%d-%d", &year, &month, &day) != 3 || sscanf(timeStr.c_str(), "%d:%d:%d", &hour, &minute, &second) != 3) {
    debugPrint("[PARSE] Failed to parse numeric values from: " + dateTime);
    return false;
  }
  if (year < 2020 || year > 2100 || month < 1 || month > 12 || day < 1 || day > 31 || hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 59) {
    debugPrint("[PARSE] Invalid range for date/time values in: " + dateTime);
    return false;
  }
  return true;
}

bool isRTCValid() {
  Ds1302::DateTime now;
  rtc.getDateTime(&now);
  // Any year < 2024 is considered invalid
  return (now.year >= 26 && now.year <= 60);
}


bool syncTimeFromNTP() {
  struct tm timeinfo;

  debugPrint("[NTP] Initializing NTP");
  configTime(GMT_OFFSET_SEC, DAYLIGHT_OFFSET_SEC, NTP_SERVER);

  for (int attempt = 1; attempt <= 3; attempt++) {
    if (getLocalTime(&timeinfo, 5000)) {
      Ds1302::DateTime dt;
      dt.year = timeinfo.tm_year - 100;
      dt.month = timeinfo.tm_mon + 1;
      dt.day = timeinfo.tm_mday;
      dt.hour = timeinfo.tm_hour;
      dt.minute = timeinfo.tm_min;
      dt.second = timeinfo.tm_sec;
      dt.dow = timeinfo.tm_wday == 0 ? 7 : timeinfo.tm_wday;

      rtc.setDateTime(&dt);
      rtcInitialized = true;

      debugPrint("[RTC] Updated from NTP");
      return true;
    }

    debugPrint("[NTP] Retry " + String(attempt));
    delay(1000);
  }

  debugPrint("[NTP] All attempts failed");
  return false;
}



void setRTCTime(String dateStr, String timeStr) {
  int year, month, day, hour, minute, second;
  if (sscanf(dateStr.c_str(), "%d-%d-%d", &year, &month, &day) != 3 || sscanf(timeStr.c_str(), "%d:%d:%d", &hour, &minute, &second) != 3) {
    debugPrint("[RTC] Invalid date/time format: " + dateStr + " " + timeStr);
    rtcInitialized = false;
    return;
  }

  if (year < 2020 || year > 2100 || month < 1 || month > 12 || day < 1 || day > 31 || hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 59) {
    debugPrint("[RTC] Invalid date/time values: " + dateStr + " " + timeStr);
    rtcInitialized = false;
    return;
  }

  dt.year = year - 2000;
  dt.month = month;
  dt.day = day;
  dt.hour = hour;
  dt.minute = minute;
  dt.second = second;
  dt.dow = Ds1302::DOW_MON;

  if (rtc.isHalted()) {
    debugPrint("[RTC] RTC halted, starting...");
    rtc.start();
  }
  rtc.setDateTime(&dt);

  Ds1302::DateTime verifyDt;
  rtc.getDateTime(&verifyDt);
  if (verifyDt.year + 2000 < 2020 || verifyDt.year + 2000 > 2100 || verifyDt.month < 1 || verifyDt.month > 12 || verifyDt.day < 1 || verifyDt.day > 31 || verifyDt.hour > 23 || verifyDt.minute > 59 || verifyDt.second > 59) {
    debugPrint("[RTC] Invalid RTC time after set: " + dateStr + " " + timeStr);
    rtcInitialized = false;
  } else {
    debugPrint("[RTC] Time set to: " + dateStr + " " + timeStr);
    rtcInitialized = true;
  }
}

bool compareDateTime() {
  if (!rtcInitialized) {
    debugPrint("[COMPARE] RTC not initialized, skipping comparison");
    return false;
  }

  static String lastDueDate = "";
  static String lastDueTime = "";
  bool dueTimeChanged = (dueDate != lastDueDate || dueTime != lastDueTime);

  rtc.getDateTime(&dt);
  int cYear = dt.year + 2000;
  int cMonth = dt.month;
  int cDay = dt.day;
  int cHour = dt.hour;
  int cMinute = dt.minute;
  int cSecond = dt.second;

  if (cYear < 2020 || cYear > 2100 || cMonth < 1 || cMonth > 12 || cDay < 1 || cDay > 31 || cHour < 0 || cHour > 23 || cMinute < 0 || cMinute > 59 || cSecond < 0 || cSecond > 59) {
    debugPrint("[COMPARE] Invalid RTC time: " + String(cYear) + "-" + String(cMonth) + "-" + String(cDay) + " " + String(cHour) + ":" + String(cMinute) + ":" + String(cSecond));
    return false;
  }

  int dYear, dMonth, dDay, dHour, dMinute, dSecond;
  if (sscanf(dueDate.c_str(), "%d-%d-%d", &dYear, &dMonth, &dDay) != 3 || sscanf(dueTime.c_str(), "%d:%d:%d", &dHour, &dMinute, &dSecond) != 3) {
    debugPrint("[COMPARE] Invalid due date/time format: " + dueDate + " " + dueTime);
    return false;
  }

  if (dYear < 2020 || dYear > 2100 || dMonth < 1 || dMonth > 12 || dDay < 1 || dDay > 31 || dHour < 0 || dHour > 23 || dMinute < 0 || dMinute > 59 || dSecond < 0 || dSecond > 59) {
    debugPrint("[COMPARE] Invalid due date/time values: " + dueDate + " " + dueTime);
    return false;
  }

  char currentTimeStr[20];
  snprintf(currentTimeStr, sizeof(currentTimeStr), "%04d-%02d-%02d %02d:%02d:%02d",
           cYear, cMonth, cDay, cHour, cMinute, cSecond);
  char dueTimeStr[20];
  snprintf(dueTimeStr, sizeof(dueTimeStr), "%04d-%02d-%02d %02d:%02d:%02d",
           dYear, dMonth, dDay, dHour, dMinute, dSecond);

  bool isPast = (cYear > dYear) || (cYear == dYear && cMonth > dMonth) || (cYear == dYear && cMonth == dMonth && cDay > dDay) || (cYear == dYear && cMonth == dMonth && cDay == dDay && cHour > dHour) || (cYear == dYear && cMonth == dMonth && cDay == dDay && cHour == dHour && cMinute >= dMinute);

  if (dueTimeChanged || millis() - lastCompare >= 1000) {
    debugPrint("[COMPARE] Current RTC Time: " + String(currentTimeStr));
    debugPrint("[COMPARE] Due Time: " + String(dueTimeStr));
    debugPrint(isPast ? "[COMPARE] Due date/time is in the past" : "[COMPARE] Due date/time is in the future");
    lastCompare = millis();
    lastDueDate = dueDate;
    lastDueTime = dueTime;
  }

  return isPast;
}

bool compareTimer() {
  if (!rtcInitialized) {
    debugPrint("[TIMER] RTC not initialized, skipping comparison");
    return false;
  }

  if (timer_remaining_seconds == 0) {
    debugPrint("[TIMER] Timer expired or not set");
    return false;
  } else {
    debugPrint("[TIMER] Timer compare >> remaining sec : " + String(timer_remaining_seconds));
  }

  static unsigned long lastCheck = 0;  // Initialize to 0
  unsigned long currentTime = millis();

  // Reset lastCheck if this is a new timer (e.g., timer_start_time has changed)
  static String lastTimerStartTime = "";
  if (lastTimerStartTime != timer_start_time || lastCheck == 0) {
    lastCheck = currentTime;
    lastTimerStartTime = timer_start_time;
    debugPrint("[TIMER] New timer initialized, lastCheck=" + String(lastCheck) + ", remaining=" + String(timer_remaining_seconds) + "s");
    return true;
  }

  unsigned long deltaMillis = currentTime - lastCheck;
  unsigned long deltaSeconds = deltaMillis / 1000;
  if (deltaSeconds > 0) {
    lastCheck = currentTime;  // Update lastCheck after calculation
    debugPrint("[TIMER] delta sec :" + String(deltaSeconds));
    if (deltaSeconds >= timer_remaining_seconds) {
      timer_remaining_seconds = 0;
      timer_start_time = "";
      mode_flag = 'N';
      saveModeFlag(mode_flag);
      saveTimerState();
      debugPrint("[TIMER] Timer expired");
      return false;
    } else {
      timer_remaining_seconds -= deltaSeconds;
      saveTimerState();
      debugPrint("[TIMER] Remaining: " + String(timer_remaining_seconds) + "s");
      return true;
    }
  }
  return true;
}

void callback(char* topic, byte* payload, unsigned int length) {
  debugPrint("[CALLBACK] Topic: " + String(topic));
  if (length >= MQTT_MAX_PACKET_SIZE) {
    debugPrint("[CALLBACK] Payload too large: " + String(length));
    return;
  }

  char message[MQTT_MAX_PACKET_SIZE];
  for (unsigned int i = 0; i < length && i < MQTT_MAX_PACKET_SIZE - 1; i++) {
    message[i] = (char)payload[i];
  }
  message[length] = '\0';
  debugPrint("[CALLBACK] Raw Message: " + String(message));

  DeserializationError error = deserializeJson(mqttDoc, message);
  if (error) {
    debugPrint("[CALLBACK] JSON Parsing Failed: " + String(error.c_str()));
    return;
  }

  String ackTopic = "device/" + String(deviceId) + "/acknowledge";
  String expectedOnlineTopic = "device/" + String(deviceId) + "/online";
  String expectedWifiTopic = "device/" + String(deviceId) + "/wifi";
  String expectedSubTopic = "device/" + String(deviceId) + "/subscription";
  String expectedClientModeTopic = "device/" + String(deviceId) + "/clientMode";

  if (String(topic) == expectedWifiTopic) {
    String payload = "{\"topic\": \"device/" + String(deviceId) + "/wifi\"}";
    client.publish(ackTopic.c_str(), payload.c_str());
    debugPrint("[CALLBACK] Publishing Ackowladge : " + payload);
    if (mqttDoc.containsKey("wifi_ssid") && mqttDoc.containsKey("wifi_password")) {
      wifiSSID = mqttDoc["wifi_ssid"].as<String>();
      wifiPassword = mqttDoc["wifi_password"].as<String>();
      saveWiFiCredentials();
      debugPrint("[CALLBACK] Updated WiFi: SSID=" + wifiSSID + ", Pass=" + wifiPassword);
      ESP.restart();
    }
  } else if (String(topic) == expectedSubTopic) {
    if (mqttDoc.containsKey("mode")) {
      String mode = mqttDoc["mode"].as<String>();
      if (mode == "Yearly" && mqttDoc.containsKey("dueTimestamp")) {
        String dueTimeStrInput = mqttDoc["dueTimestamp"].as<String>();
        debugPrint("[CALLBACK] dueTimestamp: " + dueTimeStrInput);
        int year, month, day, hour, minute, second;
        if (parse_Due_DateTime(dueTimeStrInput, year, month, day, hour, minute, second)) {
          char dateBuf[11], timeBuf[9];
          snprintf(dateBuf, sizeof(dateBuf), "%04d-%02d-%02d", year, month, day);
          snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d:%02d", hour, minute, second);
          dueDate = String(dateBuf);
          dueTime = String(timeBuf);
          timer_mode = false;
          timer_remaining_seconds = 0;
          timer_start_time = "";
          mode_flag = 'Y';
          clientUnlocked = false;  // Reset clientUnlocked
          saveDueDateTime();
          saveTimerState();
          saveModeFlag(mode_flag);
          EEPROM.write(EEPROM_CLIENT_UNLOCKED_ADDR, clientUnlocked);
          EEPROM.commit();
          debugPrint("[CALLBACK] Due Date: " + dueDate);
          debugPrint("[CALLBACK] Due Time: " + dueTime);
          isLocked = false;
        } else {
          debugPrint("[CALLBACK] Invalid due_timestamp: " + dueTimeStrInput);
          mode_flag = 'N';
          saveModeFlag(mode_flag);
          digitalWrite(RELAY_PIN, LOW);
          isLocked = true;
        }
      } else if (mode == "Timer" && mqttDoc.containsKey("additionalTime")) {
        String additionalTime = mqttDoc["additionalTime"].as<String>();
        int hours = 0;
        int minutes = 0;
        int seconds = 0;
        unsigned long total_timer_seconds = 0;
        bool parse_ok = false;

        if (sscanf(additionalTime.c_str(), "%d:%d:%d", &hours, &minutes, &seconds) == 3) {
          if (hours >= 0 && hours <= 23 && minutes >= 0 && minutes <= 59 && seconds >= 0 && seconds <= 59) {
            total_timer_seconds = (unsigned long)hours * 3600 + (unsigned long)minutes * 60 + (unsigned long)seconds;
            parse_ok = true;
          } else {
            debugPrint("[CALLBACK] Parsed additionalTime values out of valid range: " + additionalTime);
          }
        } else {
          debugPrint("[CALLBACK] Failed to parse additionalTime: " + additionalTime);
        }

        if (parse_ok && total_timer_seconds > 0 && total_timer_seconds <= 86400) {
          timer_remaining_seconds = total_timer_seconds;
          debugPrint("[CALLBACK] store timer remaining sec: " + String(timer_remaining_seconds));
          rtc.getDateTime(&dt);
          char startBuf[20];
          snprintf(startBuf, sizeof(startBuf), "%04d-%02d-%02d %02d:%02d:%02d",
                   dt.year + 2000, dt.month, dt.day, dt.hour, dt.minute, dt.second);
          timer_start_time = String(startBuf);
          timer_mode = true;
          dueDate = "";
          dueTime = "";
          mode_flag = 'T';
          saveTimerState();
          saveModeFlag(mode_flag);
          debugPrint("[CALLBACK] Timer set: " + String(total_timer_seconds) + " seconds");
          digitalWrite(RELAY_PIN, HIGH);
        } else {
          debugPrint("[CALLBACK] Invalid additional_time: " + additionalTime);
          mode_flag = 'N';
          saveModeFlag(mode_flag);
          digitalWrite(RELAY_PIN, LOW);
          isLocked = true;
        }
      }
    } else {
      debugPrint("[CALLBACK] Missing mode");
      mode_flag = 'N';
      saveModeFlag(mode_flag);
      digitalWrite(RELAY_PIN, LOW);
      isLocked = true;
    }
    String payload = "{\"topic\": \"device/" + String(deviceId) + "/subscription\"}";
    client.publish(ackTopic.c_str(), payload.c_str());
    debugPrint("[CALLBACK] Publishing Ackowladge : " + payload);
  } else if (String(topic) == expectedOnlineTopic) {
    const char* connectionStatus = mqttDoc["checkingConnection"];
    if (connectionStatus && strcmp(connectionStatus, "isDeviceOnline") == 0) {
      String payload = "{\"checkingConnection\": \"Online\"}";
      client.publish(expectedOnlineTopic.c_str(), payload.c_str());
      Serial.println("[CALLBACK] Publishing status: " + payload);
    } else {
      Serial.println("[CALLBACK] Key 'checkingConnection' not found or invalid");
    }
  } else if (String(topic) == expectedClientModeTopic) {
    String payload = "{\"topic\": \"device/" + String(deviceId) + "/clientMode\"}";
    client.publish(ackTopic.c_str(), payload.c_str());
    debugPrint("[CALLBACK] Publishing Ackowladge : " + payload);
    if (mqttDoc.containsKey("apId") && mqttDoc.containsKey("apPass") && mqttDoc.containsKey("clientId") && mqttDoc.containsKey("clientPass") && mqttDoc.containsKey("adminId") && mqttDoc.containsKey("adminPass")) {
      apSSID = mqttDoc["apId"].as<String>();
      apPassword = mqttDoc["apPass"].as<String>();
      clientUsername = mqttDoc["clientId"].as<String>();
      clientPassword = mqttDoc["clientPass"].as<String>();
      adminUsername = mqttDoc["adminId"].as<String>();
      adminPassword = mqttDoc["adminPass"].as<String>();
      saveClientModeCredentials();  // Save credentials to EEPROM
      debugPrint("[CALLBACK] Updated AP: SSID=" + apSSID + ", Pass=" + apPassword);
      debugPrint("[CALLBACK] Updated Client: ID=" + clientUsername + ", Pass=" + clientPassword);
      debugPrint("[CALLBACK] Updated Admin: ID=" + adminUsername + ", Pass=" + adminPassword);
      isOfflineMode = true;
      saveOfflineMode();
      currentState = STATE_OFFLINE;
      WiFi.softAPdisconnect(true);
      WiFi.disconnect(true);
      WiFi.mode(WIFI_OFF);
      server.close();
      dnsServer.stop();
      startHotspot();
    } else {
      debugPrint("[CALLBACK] Missing required keys for clientMode");
    }
  } else {
    debugPrint("[CALLBACK] Unknown topic");
    mode_flag = 'N';
    saveModeFlag(mode_flag);
    digitalWrite(RELAY_PIN, LOW);
    isLocked = true;
  }
}

void startHotspot() {
  debugPrint("[HOTSPOT] Starting Access Point...");
  if (WiFi.getMode() == WIFI_AP && WiFi.softAPIP() != IPAddress(0, 0, 0, 0)) {
    debugPrint("[HOTSPOT] AP already running, IP: " + WiFi.softAPIP().toString());
    return;
  }

  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1), IPAddress(255, 255, 255, 0));
  if (!WiFi.softAP(apSSID.c_str(), apPassword.c_str(), 1, 0, 4)) {
    debugPrint("[HOTSPOT] Failed to start AP");
    return;
  }
  debugPrint("[HOTSPOT] AP Started, IP: " + WiFi.softAPIP().toString());

  dnsServer.start(DNS_PORT, "*", WiFi.softAPIP());

  if (!serverInitialized) {
    server.on("/", handleRoot);
    server.on("/login", HTTP_POST, handleLogin);
    server.on("/client_unlock", HTTP_POST, handleClientUnlock);
    server.on("/admin_edit_due_date", HTTP_POST, handleAdminEditDueDate);
    server.on("/admin_go_online", HTTP_POST, handleAdminGoOnline);
    server.onNotFound([]() {
      server.sendHeader("Location", String("http://") + WiFi.softAPIP().toString() + "/", true);
      server.send(302, "text/plain", "");
    });
    server.begin();
    serverInitialized = true;
    debugPrint("[HOTSPOT] Web server started");
  } else {
    debugPrint("[HOTSPOT] Web server already initialized");
  }
}

void handleRoot() {
  debugPrint("[WEB] Serving login page");
  server.send(200, "text/html", LOGIN_PAGE_HTML);
}

void handleLogin() {
  debugPrint("[WEB] Handling login request");
  if (!server.hasArg("username") || !server.hasArg("password")) {
    debugPrint("[LOGIN] Missing username or password");
    server.send(400, "text/plain", "Missing username or password");
    return;
  }

  String username = server.arg("username");
  String password = server.arg("password");
  bool isAdmin = (username == adminUsername && password == adminPassword);
  bool isClient = (username == clientUsername && password == clientPassword);

  if (isAdmin) {
    debugPrint("[LOGIN] Admin authenticated");
    String html = "<!DOCTYPE html><html><head><title>Admin Panel</title>";
    html += "<style>body{font-family:Arial,sans-serif;display:flex;justify-content:center;align-items:center;height:100vh;margin:0;background:#f0f0f0}";
    html += "form{background:#fff;padding:20px;border-radius:10px;box-shadow:0 0 10px rgba(0,0,0,0.1);width:300px}";
    html += "input[type='date'],input[type='time'],input[type='submit']{width:100%;padding:10px;margin:10px 0;border:1px solid #ccc;border-radius:5px}";
    html += "input[type='submit']{background:#007BFF;color:#fff;border:none;cursor:pointer}</style>";
    html += "<script>function submitForm(form) { form.submit(); setTimeout(() => { window.location.reload(); }, 1000); }</script>";
    html += "</head><body><form action='/admin_edit_due_date' method='POST' onsubmit='submitForm(this);'>";
    html += "<h2>Edit Due Date</h2>";
    html += "<label for='due_date'>Due Date:</label><input type='date' id='due_date' name='due_date' min='2020-01-01' max='2100-12-31' required>";
    html += "<label for='due_time'>Due Time:</label><input type='time' id='due_time' name='due_time' required>";
    html += "<input type='submit' value='Set Due Date'>";
    html += "</form><form action='/admin_go_online' method='POST'>";
    html += "<input type='submit' value='Go to Online Mode'>";
    html += "</form></body></html>";
    server.send(200, "text/html", html);
  } else if (isClient) {
    debugPrint("[LOGIN] Client authenticated");
    String html = "<!DOCTYPE html><html><head><title>Client Unlock</title>";
    html += "<style>body{font-family:Arial,sans-serif;display:flex;justify-content:center;align-items:center;height:100vh;margin:0;background:#f0f0f0}";
    html += "div{background:#fff;padding:20px;border-radius:10px;box-shadow:0 0 10px rgba(0,0,0,0.1);text-align:center}";
    html += "button{padding:10px 20px;background:#007BFF;color:#fff;border:none;border-radius:5px;cursor:pointer}</style>";
    html += "</head><body><div><h2>Client Access</h2>";
    html += "<form action='/client_unlock' method='POST'><button type='submit'>Unlock Device</button></form>";
    html += "</div></body></html>";
    server.send(200, "text/html", html);
  } else {
    debugPrint("[LOGIN] Authentication failed");
    server.send(401, "text/plain", "Invalid username or password");
  }
}

void handleAdminEditDueDate() {
  debugPrint("[ADMIN] Handling due date edit request");
  if (!server.hasArg("due_date") || !server.hasArg("due_time")) {
    debugPrint("[ADMIN] Missing due date or time");
    server.send(400, "text/plain", "Missing due date or time");
    return;
  }

  String newDueDate = server.arg("due_date");
  String newDueTime = server.arg("due_time");
  // Append seconds to time input (HH:MM -> HH:MM:00)
  if (newDueTime.length() == 5) {
    newDueTime += ":00";
  }
  int year, month, day, hour, minute, second;
  if (sscanf(newDueDate.c_str(), "%d-%d-%d", &year, &month, &day) != 3 || sscanf(newDueTime.c_str(), "%d:%d:%d", &hour, &minute, &second) != 3) {
    debugPrint("[ADMIN] Invalid date/time format: " + newDueDate + " " + newDueTime);
    server.send(400, "text/plain", "Invalid date/time format (use YYYY-MM-DD HH:MM:SS)");
    return;
  }

  if (year < 2020 || year > 2100 || month < 1 || month > 12 || day < 1 || day > 31 || hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 59) {
    debugPrint("[ADMIN] Invalid date/time values: " + newDueDate + " " + newDueTime);
    server.send(400, "text/plain", "Invalid date/time values");
    return;
  }

  dueDate = newDueDate;
  dueTime = newDueTime;
  mode_flag = 'Y';
  timer_mode = false;
  timer_remaining_seconds = 0;
  timer_start_time = "";
  isLocked = false;
  isOfflineMode = true;
  clientUnlocked = false;  // Reset clientUnlocked
  saveDueDateTime();
  saveTimerState();
  saveModeFlag(mode_flag);
  saveOfflineMode();
  EEPROM.write(EEPROM_CLIENT_UNLOCKED_ADDR, clientUnlocked);
  EEPROM.commit();
  digitalWrite(RELAY_PIN, HIGH);
  server.send(200, "text/plain", "Due date updated, device in offline mode until " + dueDate + " " + dueTime);
  debugPrint("[ADMIN] Due date set to: " + dueDate + " " + dueTime);
  currentState = STATE_OFFLINE;
  if (WiFi.getMode() != WIFI_AP) {
    startHotspot();
  }
}

void handleAdminGoOnline() {
  debugPrint("[ADMIN] Handling go online request");
  isLocked = false;
  isOfflineMode = false;
  clientUnlocked = false;
  mode_flag = 'N';
  dueDate = "";
  dueTime = "";
  timer_mode = false;
  timer_remaining_seconds = 0;
  timer_start_time = "";
  saveModeFlag(mode_flag);
  saveDueDateTime();
  saveTimerState();
  saveOfflineMode();
  EEPROM.write(EEPROM_CLIENT_UNLOCKED_ADDR, clientUnlocked);
  EEPROM.commit();
  digitalWrite(RELAY_PIN, HIGH);
  server.send(200, "text/plain", "Device transitioning to online mode");
  currentState = STATE_ONLINE;
  serverInitialized = false;
  WiFi.softAPdisconnect(true);
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  server.close();
  dnsServer.stop();
  debugPrint("[ADMIN] Transitioning to ONLINE mode");
  connectToWiFi();
}

void handleClientUnlock() {
  debugPrint("[UNLOCK] Handling client unlock request");
  debugPrint("[UNLOCK] Client IP: " + server.client().remoteIP().toString());
  debugPrint("[UNLOCK] AP IP: " + WiFi.softAPIP().toString());
  debugPrint("[UNLOCK] Free Heap: " + String(ESP.getFreeHeap()) + " bytes");

  debugPrint("[UNLOCK] Client unlocking device");
  isLocked = false;
  clientUnlocked = true;  // Mark as client-unlocked
  isOfflineMode = true;   // Ensure offline mode
  // Do not clear mode_flag, dueDate, or dueTime to respect admin settings
  saveOfflineMode();
  EEPROM.write(EEPROM_CLIENT_UNLOCKED_ADDR, clientUnlocked);
  EEPROM.commit();
  debugPrint("[UNLOCK] Saved clientUnlocked: 1 (Unlocked)");
  digitalWrite(RELAY_PIN, HIGH);
  server.send(200, "text/plain", "Device unlocked, staying in offline mode");
  currentState = STATE_OFFLINE;
  debugPrint("[UNLOCK] Staying in OFFLINE mode");
  if (WiFi.getMode() != WIFI_AP) {
    startHotspot();
  }
}

void clearDueDateTimer() {
  dueDate = "";
  dueTime = "";
  timer_mode = false;
  timer_remaining_seconds = 0;
  timer_start_time = "";
  mode_flag = 'N';
  saveDueDateTime();
  saveTimerState();
  saveModeFlag(mode_flag);
  debugPrint("[CLEAR] Due date/timer cleared from EEPROM");
}

void handleOnlineMode() {

  static unsigned long lastNtpSync = 0;
  unsigned long now = millis();

  if (WiFi.status() != WL_CONNECTED) {
    static unsigned long lastWiFiAttempt = 0;
    if (now - lastWiFiAttempt >= 15000) {
      connectToWiFi();
      lastWiFiAttempt = now;
    }
  }

  if (WiFi.status() == WL_CONNECTED) {
    if (!mqttInitialized) {
      debugPrint("[ONLINE] MQTT not initialized, initializing...");
      initializeMQTT();
    }
    if (!client.connected()) {
      debugPrint("[ONLINE] MQTT not connected, attempting reconnect...");
      reconnect();
    } else {
      client.loop();
    }
    if (millis() - lastNtpSync > 86400000UL) {
      syncTimeFromNTP();
      lastNtpSync = millis();
    }
  }

  if (rtcInitialized && (millis() - lastCompare >= 1000)) {
    printRTCTime();
    if (mode_flag == 'Y' && dueDate.length() > 0 && dueTime.length() > 0) {
      if (!compareDateTime()) {
        digitalWrite(RELAY_PIN, HIGH);
        debugPrint("[ONLINE] Admin due date valid, relay ON");
      } else {
        digitalWrite(RELAY_PIN, LOW);
        clearDueDateTimer();
        debugPrint("[ONLINE] Due date expired, relay OFF, staying in ONLINE mode");
      }
    } else if (mode_flag == 'T' && timer_remaining_seconds > 0) {
      static unsigned long lastTimerCheck = 0;
      if (compareTimer()) {
        digitalWrite(RELAY_PIN, HIGH);
        debugPrint("[ONLINE] Timer active, relay ON");
      } else {
        digitalWrite(RELAY_PIN, LOW);
        clearDueDateTimer();
        debugPrint("[ONLINE] Timer expired, relay OFF, staying in ONLINE mode");
      }
    } else if (clientUnlocked) {
      digitalWrite(RELAY_PIN, HIGH);
      debugPrint("[ONLINE] Client unlocked, relay ON");
    } else {
      digitalWrite(RELAY_PIN, LOW);
      debugPrint("[ONLINE] No valid mode or data, relay OFF");
      if (setupFlag) {
        debugPrint("[ONLINE] First-time setup, waiting for configuration");
      }
    }
    lastCompare = millis();
  } else if (!rtcInitialized) {
    digitalWrite(RELAY_PIN, LOW);
    debugPrint("[ONLINE] RTC not initialized, relay OFF");
    printRTCTime();
  }
}

void handleOfflineMode() {
  if (rtcInitialized && (millis() - lastCompare >= 1000)) {
    printRTCTime();  // Print RTC time before mode checks
    if (mode_flag == 'Y' && dueDate.length() > 0 && dueTime.length() > 0) {
      if (!compareDateTime()) {
        digitalWrite(RELAY_PIN, HIGH);
        debugPrint("[OFFLINE] Admin due date valid, relay ON");
      } else {
        digitalWrite(RELAY_PIN, LOW);
        clearDueDateTimer();
        currentState = STATE_LOCK;
        isLocked = true;
        debugPrint("[OFFLINE] Due date expired, transitioning to LOCK");
        // startHotspot();
      }
    } else if (mode_flag == 'T' && timer_remaining_seconds > 0) {
      if (compareTimer()) {
        digitalWrite(RELAY_PIN, HIGH);
        debugPrint("[OFFLINE] Timer active, relay ON");
      } else {
        digitalWrite(RELAY_PIN, LOW);
        clearDueDateTimer();
        currentState = STATE_LOCK;
        isLocked = true;
        debugPrint("[OFFLINE] Timer expired, transitioning to LOCK");
        // startHotspot();
      }
    } else if (clientUnlocked) {
      digitalWrite(RELAY_PIN, HIGH);
      debugPrint("[OFFLINE] Client unlocked, relay ON");
    } else {
      digitalWrite(RELAY_PIN, LOW);
      currentState = STATE_LOCK;
      isLocked = true;
      debugPrint("[OFFLINE] No valid mode or data, transitioning to LOCK");
      // startHotspot();
    }
    lastCompare = millis();
  } else if (!rtcInitialized) {
    digitalWrite(RELAY_PIN, LOW);
    currentState = STATE_LOCK;
    isLocked = true;
    debugPrint("[OFFLINE] RTC not initialized, transitioning to LOCK");
    printRTCTime();  // Print RTC time when RTC is not initialized
    // startHotspot();
  }

  if (WiFi.getMode() != WIFI_AP) {
    startHotspot();
  }
  dnsServer.processNextRequest();
  server.handleClient();
}

void handleLockMode() {
  dnsServer.processNextRequest();
  server.handleClient();
  digitalWrite(RELAY_PIN, LOW);
  isLocked = true;
}

void handleUnlockMode() {
  debugPrint("[UNLOCK] Stopping hotspot and resetting WiFi...");
  WiFi.softAPdisconnect(true);
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  delay(200);
  server.close();
  dnsServer.stop();
  debugPrint("[UNLOCK] Hotspot stopped, transitioning to ONLINE mode");
  isOfflineMode = false;
  saveOfflineMode();
  currentState = STATE_ONLINE;
  connectToWiFi();
}

void saveClientModeCredentials() {
  char ap_ssid[32], ap_pass[32], client_user[32], client_pass[32], admin_user[32], admin_pass[32];
  apSSID.toCharArray(ap_ssid, 32);
  apPassword.toCharArray(ap_pass, 32);
  clientUsername.toCharArray(client_user, 32);
  clientPassword.toCharArray(client_pass, 32);
  adminUsername.toCharArray(admin_user, 32);
  adminPassword.toCharArray(admin_pass, 32);
  EEPROM.put(EEPROM_AP_SSID_ADDR, ap_ssid);
  EEPROM.put(EEPROM_AP_PASS_ADDR, ap_pass);
  EEPROM.put(EEPROM_CLIENT_USER_ADDR, client_user);
  EEPROM.put(EEPROM_CLIENT_PASS_ADDR, client_pass);
  EEPROM.put(EEPROM_ADMIN_USER_ADDR, admin_user);
  EEPROM.put(EEPROM_ADMIN_PASS_ADDR, admin_pass);
  EEPROM.commit();
  debugPrint("[EEPROM] Saved client mode credentials: apSSID=" + apSSID + ", apPassword=" + apPassword + ", clientUsername=" + clientUsername + ", clientPassword=" + clientPassword + ", adminUsername=" + adminUsername + ", adminPassword=" + adminPassword);
}

void loadClientModeCredentials() {
  char ap_ssid[32], ap_pass[32], client_user[32], client_pass[32], admin_user[32], admin_pass[32];
  EEPROM.get(EEPROM_AP_SSID_ADDR, ap_ssid);
  EEPROM.get(EEPROM_AP_PASS_ADDR, ap_pass);
  EEPROM.get(EEPROM_CLIENT_USER_ADDR, client_user);
  EEPROM.get(EEPROM_CLIENT_PASS_ADDR, client_pass);
  EEPROM.get(EEPROM_ADMIN_USER_ADDR, admin_user);
  EEPROM.get(EEPROM_ADMIN_PASS_ADDR, admin_pass);
  apSSID = String(ap_ssid);
  apPassword = String(ap_pass);
  clientUsername = String(client_user);
  clientPassword = String(client_pass);
  adminUsername = String(admin_user);
  adminPassword = String(admin_pass);
  debugPrint("[EEPROM] Loaded client mode credentials: apSSID=" + apSSID + ", apPassword=" + apPassword + ", clientUsername=" + clientUsername + ", clientPassword=" + clientPassword + ", adminUsername=" + adminUsername + ", adminPassword=" + adminPassword);
}

void printRTCTime() {
  if (rtcInitialized) {
    rtc.getDateTime(&dt);
    int year = dt.year + 2000;
    int month = dt.month;
    int day = dt.day;
    int hour = dt.hour;
    int minute = dt.minute;
    int second = dt.second;
    char timeStr[20];
    snprintf(timeStr, sizeof(timeStr), "%04d-%02d-%02d %02d:%02d:%02d", year, month, day, hour, minute, second);
    debugPrint("[RTC] Current Time: " + String(timeStr));
  } else {
    debugPrint("[RTC] Not initialized");
  }
}

const char* LOGIN_PAGE_HTML = R"EOF(
<!DOCTYPE html>
<html>
<head>
  <title>Device Login</title>
  <style>
    body {
      font-family: Arial, sans-serif;
      display: flex;
      justify-content: center;
      align-items: center;
      height: 100vh;
      margin: 0;
      background: #f0f0f0;
    }
    form {
      background: #fff;
      padding: 20px;
      border-radius: 10px;
      box-shadow: 0 0 10px rgba(0,0,0,0.1);
      width: 300px;
    }
    input[type='text'], input[type='password'] {
      width: 100%;
      padding: 10px;
      margin: 10px 0;
      border: 1px solid #ccc;
      border-radius: 5px;
    }
    input[type='submit'] {
      width: 100%;
      padding: 10px;
      background: #007BFF;
      color: #fff;
      border: none;
      border-radius: 5px;
      cursor: pointer;
    }
  </style>
</head>
<body>
  <form action='/login' method='POST'>
    <h2>Device Login</h2>
    <label for='username'>Username:</label>
    <input type='text' id='username' name='username' required>
    <label for='password'>Password:</label>
    <input type='password' id='password' name='password' required>
    <input type='submit' value='Login'>
  </form>
</body>
</html>
)EOF";