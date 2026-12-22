/*
  Settings migration (NVM written by older firmware -> current Settings layout).
  Header-only so tests/host can check it. Included by BlueSMiRF-v2.ino after settings.h.
*/

#pragma once

#include <string.h>

// Copy the fields every layout since v1 has. Template so the same list serves SettingsV1 and SettingsV2.
template <typename OldSettings> inline void copyV1Fields(const OldSettings *old, Settings *now)
{
    now->btConnectRetries = old->btConnectRetries;
    now->btConnectTimeoutMs = old->btConnectTimeoutMs;
    now->btEscapeCharacter = old->btEscapeCharacter;
    memcpy(now->btNickname, old->btNickname, sizeof(now->btNickname));
    memcpy(now->btPairedMac, old->btPairedMac, sizeof(now->btPairedMac));
    memcpy(now->btPairedName, old->btPairedName, sizeof(now->btPairedName));
    now->btPairOnStartup = old->btPairOnStartup;
    memcpy(now->btPin, old->btPin, sizeof(now->btPin));
    now->btReadTaskCore = old->btReadTaskCore;
    now->btReadTaskPriority = old->btReadTaskPriority;
    now->btRxSize = old->btRxSize;
    now->btTimeout = old->btTimeout;
    now->btTxSize = old->btTxSize;
    now->btType = old->btType;
    now->btWriteTaskCore = old->btWriteTaskCore;
    now->btWriteTaskPriority = old->btWriteTaskPriority;

    now->flowControl = old->flowControl;
    now->invertCts = old->invertCts;
    now->invertRts = old->invertRts;
    now->serialPartialFrameTimeoutMs = old->serialPartialFrameTimeoutMs;
    now->rtsStartSendingPercent = old->rtsStartSendingPercent;
    now->serialReceiveBufferSize = old->serialReceiveBufferSize;
    now->rtsStopSendingPercent = old->rtsStopSendingPercent;
    now->baudRate = old->baudRate;
    now->serialTransmitBufferSize = old->serialTransmitBufferSize;
    now->uartReceiveBufferSize = old->uartReceiveBufferSize;
    now->serialRxFullThreshold = old->serialRxFullThreshold;
    now->serialTimeout = old->serialTimeout;
    now->serialReadTaskPriority = old->serialReadTaskPriority;
    now->serialReadTaskCore = old->serialReadTaskCore;
    now->serialWriteTaskPriority = old->serialWriteTaskPriority;
    now->serialWriteTaskCore = old->serialWriteTaskCore;

    now->escapeCharacter = old->escapeCharacter;
    now->maxEscapeCharacters = old->maxEscapeCharacters;
    now->ledStyle = old->ledStyle;
    now->maxCommandTime_ms = old->maxCommandTime_ms;
    now->minEscapeTime_ms = old->minEscapeTime_ms;
    now->psramThreshold = old->psramThreshold;
    memcpy(now->wifiSsid, old->wifiSsid, sizeof(now->wifiSsid));
    memcpy(now->wifiPassword, old->wifiPassword, sizeof(now->wifiPassword));

    now->debugSerial = old->debugSerial;
    now->debugBluetooth = old->debugBluetooth;
    now->enableHeapReport = old->enableHeapReport;
}

// Layout 1 (SparkFun BlueSMiRF-v2 v1.x): copy every v1 field; new fields keep their defaults.
// btType keeps its stored value (an SPP unit stays SPP).
inline void migrateSettingsV1(const SettingsV1 *old, Settings *now)
{
    *now = Settings(); // Defaults for everything added since v1
    copyV1Fields(old, now);

    // v1.x stored a partial-frame timeout (default 50) but never applied it: frames went out at once. 0 keeps
    // exactly that behaviour. Users can still set AT-PartialFrameTimeoutMs.
    now->serialPartialFrameTimeoutMs = 0;
}

// Layout 2 (esp32bt-bridge v2.0 pre-release builds, PR #4): v1 fields + the layout 2 fields. bleWriteTimeoutMs is
// dropped (it belonged to the in-house BLE class, now on branch experimental/blenus-serial); bleStack gets its
// default. A partial-frame timeout still at the old default (50) becomes the new default (0); other values are kept.
inline void migrateSettingsV2(const SettingsV2 *old, Settings *now)
{
    *now = Settings();
    copyV1Fields(old, now);
    if (old->serialPartialFrameTimeoutMs == 50)
        now->serialPartialFrameTimeoutMs = 0;

    now->btPairingMode = old->btPairingMode;
    now->uartTxPin = old->uartTxPin;
    now->uartRxPin = old->uartRxPin;
    now->ctsPin = old->ctsPin;
    now->rtsPin = old->rtsPin;
    now->statusLedPin = old->statusLedPin;
    now->connectLedPin = old->connectLedPin;
    now->rgbLedPin = old->rgbLedPin;
    now->pairButtonPin = old->pairButtonPin;
}

