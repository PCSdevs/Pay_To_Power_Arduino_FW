#include <Arduino.h>
#include "application.h"

void setup() {
  Serial.begin(115200);
  Serial.setDebugOutput(true);
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW);

  initializeEEPROM();  // Loads isOfflineMode, setupFlag, clientUnlocked, etc.
  debugPrint("[SETUP] Initial state: setupFlag=" + String(setupFlag ? "1 (First-time)" : "0 (Normal)") + ", isOfflineMode=" + String(isOfflineMode ? "Offline" : "Online"));

  // Initialize RTC
  rtc.init();
  if (rtc.isHalted()) {
    debugPrint("[RTC] RTC halted, starting...");
    rtc.start();
  }
  Ds1302::DateTime verifyDt;
  rtc.getDateTime(&verifyDt);
  if (verifyDt.year + 2000 < 2020 || verifyDt.year + 2000 > 2100 || verifyDt.month < 1 || verifyDt.month > 12 || verifyDt.day < 1 || verifyDt.day > 31 || verifyDt.hour > 23 || verifyDt.minute > 59 || verifyDt.second > 59) {
    debugPrint("[SETUP] Invalid RTC time, setting default");
    setRTCTime("2025-01-01", "00:00:00");
  } else {
    rtcInitialized = true;
    debugPrint("[SETUP] RTC time valid: " + String(verifyDt.year + 2000) + "-" + String(verifyDt.month) + "-" + String(verifyDt.day) + " " + String(verifyDt.hour) + ":" + String(verifyDt.minute) + ":" + String(verifyDt.second));
  }

  // Determine initial state
  if (setupFlag && !isOfflineMode) {

    currentState = STATE_ONLINE;
    debugPrint("[SETUP] First-time setup or online mode");

    connectToWiFi();

    if (WiFi.status() == WL_CONNECTED) {

      if (isRTCValid()) {
        debugPrint("[SETUP] RTC valid, proceeding immediately");
        initializeMQTT();
      } else {
        debugPrint("[SETUP] RTC invalid, waiting for NTP");
      }

      // Fire-and-forget NTP sync
      syncTimeFromNTP();

    } else {
      debugPrint("[SETUP] WiFi failed");

      if (!isRTCValid()) {
        debugPrint("[SETUP] RTC invalid, setting default");
        setRTCTime("2025-01-01", "00:00:00");
      }
    }
  } else if (isOfflineMode) {
    // Resume in OFFLINE mode
    if (mode_flag == 'Y' && dueDate.length() == 10 && dueTime.length() == 8) {
      currentState = STATE_OFFLINE;
      digitalWrite(RELAY_PIN, HIGH);
      debugPrint("[SETUP] Resuming in OFFLINE mode with admin due date: " + dueDate + " " + dueTime);
    } else if (mode_flag == 'T' && timer_remaining_seconds > 0) {
      currentState = STATE_OFFLINE;
      digitalWrite(RELAY_PIN, HIGH);
      debugPrint("[SETUP] Resuming in OFFLINE mode with timer: " + String(timer_remaining_seconds) + "s");
    } else if (clientUnlocked) {
      currentState = STATE_OFFLINE;
      digitalWrite(RELAY_PIN, HIGH);
      debugPrint("[SETUP] Resuming in OFFLINE mode with clientUnlocked");
    } else {
      currentState = STATE_LOCK;
      isLocked = true;
      debugPrint("[SETUP] Resuming in LOCK mode (no valid offline conditions)");
    }
    startHotspot();
  }
}

void loop() {
  switch (currentState) {
    case STATE_ONLINE:
      handleOnlineMode();
      break;
    case STATE_OFFLINE:
      handleOfflineMode();
      break;
    case STATE_LOCK:
      handleLockMode();
      break;
    case STATE_UNLOCK:
      handleUnlockMode();
      break;
    default:
      debugPrint("[LOOP] Unknown state, transitioning to LOCK");
      currentState = STATE_LOCK;
      startHotspot();
      break;
  }
  delay(10);
}