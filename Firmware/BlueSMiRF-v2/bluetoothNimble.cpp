// BTNimbleSerial: glue from BTSerialInterface to NimBLE-Arduino 2.6.1's NimBLEStreamServer. See bluetoothNimble.h.
// Only NimBLE-Arduino calls; no buffering or flow control of its own.

#if defined(BRIDGE_BLE_STACKS) && (BRIDGE_BLE_STACKS & 2)

#include "bluetoothNimble.h"

#include <NimBLEDevice.h> // NimBLE-Arduino 2.6.1 (http://librarymanager/All#NimBLE-Arduino)
#include <NimBLEStream.h> // NimBLEStreamServer, in NimBLE-Arduino since 2.4.0

extern void systemPrintf(const char *format, ...);

// build.sh sets the preferred ATT MTU to 515: payloads (MTU - 3) of at most 512 bytes, the attribute value limit.
// NimBLE rejects longer writes to RX (silently for write without response), and ESP32_BleSerial on Bluedroid caps
// its packets at 512 bytes too. NimBLEStream sizes its notification buffer from the same define.
static_assert(CONFIG_BT_NIMBLE_ATT_PREFERRED_MTU == 515, "build.sh NIMBLE_FLAGS sets the preferred MTU to 515");

namespace
{
// Stream buffer sizes (heap, allocated by NimBLEStreamServer::begin). Reasons: docs/BLUETOOTH.md.
//   TX (UART -> phone): four 512-byte bridge frames. Data that does not fit waits in the bridge's serial receive
//                       buffer (bluetoothBleWrite retries), so a larger stream buffer would only add latency.
//   RX (phone -> UART): 4096 bytes, the same as ESP32_BleSerial's receive buffer on Bluedroid. Holds a full RTCM
//                       correction epoch while the bridge moves it to the UART.
constexpr uint32_t NUS_TX_BUFFER_SIZE = 2048;
constexpr uint32_t NUS_RX_BUFFER_SIZE = 4096;

NimBLEServer *server = nullptr;
NimBLEStreamServer rxStream; // Receive-only (txBufSize 0) on RX 6E400002
NimBLEStreamServer txStream; // Send-only (rxBufSize 0) on TX 6E400003
BleLinkCallback linkCallback = nullptr;
uint32_t rxDroppedBytes = 0; // Written by the NimBLE host task only, read by ATI
bool running = false;

// RX overflow (NimBLE host task, RX buffer lock held; the lock is recursive so available() is safe here).
// Policy: drop the oldest buffered bytes and keep the new write, as ESP32_BleSerial's receive buffer does on
// Bluedroid. Newer corrections are worth more than older ones, and an overflow breaks an RTCM frame either way.
NimBLEStream::RxOverflowAction rxOverflow(const uint8_t *data, size_t length, void *userArg)
{
    size_t room = NUS_RX_BUFFER_SIZE - rxStream.available();
    if (length > room)
        rxDroppedBytes += length - room;
    return NimBLEStream::DROP_OLDER_DATA;
}

// Connection state for the CONNECT LED and the link state machine (NimBLE host task)
class LinkCallbacks : public NimBLEServerCallbacks
{
    void onConnect(NimBLEServer *, NimBLEConnInfo &) override
    {
        // A bridge write that raced the last disconnect may have left data behind: the new client has not
        // subscribed yet, so the stream is not ready and flush() only discards it
        if (running)
            txStream.flush();
        if (linkCallback != nullptr)
            linkCallback(true);
    }
    void onDisconnect(NimBLEServer *, NimBLEConnInfo &, int) override
    {
        // Drop data queued for the client that left, so the next one does not start with stale GNSS data. NimBLE has
        // deleted the connection before this event, so the stream is not ready and its flush() discards the buffer
        // without sending or waiting. This runs in the NimBLE host task, the same task as the stream's own sending.
        // Relies on one connection at most (CONFIG_BT_NIMBLE_MAX_CONNECTIONS=1 in build.sh). Skipped while end()
        // frees the streams.
        if (running)
            txStream.flush();
        if (linkCallback != nullptr)
            linkCallback(false);
    }
};
LinkCallbacks linkCallbacks;
} // namespace

bool BTNimbleSerial::begin(const char *deviceName, bool isMaster, bool disableBLE, uint16_t rxQueueSize,
                           uint16_t txQueueSize)
{
    if (running)
        return true;

    // NimBLE defaults: no bonding, no MITM, IO capability none. As on Bluedroid, BLE uses no pairing
    // (AT-BluetoothPairingMode applies to SPP).
    if (!NimBLEDevice::init(deviceName))
        return false;

    server = NimBLEDevice::createServer();
    server->setCallbacks(&linkCallbacks, false); // Static object: the library must not delete it
    server->advertiseOnDisconnect(true);         // As ESP32_BleSerial: advertise again after a disconnect

    // Standard Nordic UART Service
    NimBLEService *service = server->createService(BLE_NUS_SERVICE_UUID);
    NimBLECharacteristic *rx =
        service->createCharacteristic(BLE_NUS_RX_UUID, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR);
    NimBLECharacteristic *tx = service->createCharacteristic(BLE_NUS_TX_UUID, NIMBLE_PROPERTY::NOTIFY);

    rxStream.setRxOverflowCallback(rxOverflow);
    if (!rxStream.begin(rx, 0, NUS_RX_BUFFER_SIZE) || !txStream.begin(tx, NUS_TX_BUFFER_SIZE, 0) || !server->start())
    {
        rxStream.end();
        txStream.end();
        NimBLEDevice::deinit(true);
        server = nullptr;
        return false;
    }

    // Advertising as on Bluedroid (Arduino BLEAdvertising used by ESP32_BleSerial): NUS UUID and the preferred
    // connection interval range in the advertisement, the name in the scan response
    NimBLEAdvertising *advertising = NimBLEDevice::getAdvertising();
    advertising->enableScanResponse(true);
    advertising->addServiceUUID(BLE_NUS_SERVICE_UUID);
    advertising->setPreferredParams(0x12, 0x40);
    advertising->setName(deviceName);
    if (!advertising->start())
    {
        end();
        return false;
    }

    running = true;
    return true;
}

// Bluetooth is never stopped at runtime (settings changes reboot); this only runs when begin() fails to advertise.
void BTNimbleSerial::end()
{
    if (server == nullptr)
        return;
    running = false;
    NimBLEDevice::getAdvertising()->stop();
    for (uint16_t handle : server->getPeerDevices())
        server->disconnect(handle);
    // Streams first: they hand the characteristics' callbacks back and release their buffers and NimBLE events
    rxStream.end();
    txStream.end();
    NimBLEDevice::deinit(true); // Deletes the server and services
    server = nullptr;
}

// The GAP name and the advertised name; advertising restarts so scanners see it
bool BTNimbleSerial::setName(const char *deviceName)
{
    if (!running)
        return false;
    if (!NimBLEDevice::setDeviceName(deviceName))
        return false;
    NimBLEAdvertising *advertising = NimBLEDevice::getAdvertising();
    advertising->setName(deviceName);
    if (!connected())
    {
        advertising->stop();
        advertising->start();
    }
    return true;
}

bool BTNimbleSerial::connected()
{
    return running && (server->getConnectedCount() > 0);
}

// ATH
bool BTNimbleSerial::disconnect()
{
    if (!connected())
        return false;
    for (uint16_t handle : server->getPeerDevices())
        server->disconnect(handle);
    return true;
}

void BTNimbleSerial::setTimeout(unsigned long timeout)
{
    _timeout = timeout;
}

int BTNimbleSerial::available()
{
    return rxStream.available();
}

size_t BTNimbleSerial::readBytes(uint8_t *buffer, size_t bufferSize)
{
    return rxStream.read(buffer, bufferSize); // Non-blocking
}

int BTNimbleSerial::read()
{
    return rxStream.read();
}

// Bytes the stream accepted: 0 until the client subscribes to TX, fewer than size when the buffer is full. The bridge
// keeps and retries the rest (bluetoothBleWrite).
size_t BTNimbleSerial::write(const uint8_t *buffer, size_t size)
{
    return txStream.write(buffer, size);
}

size_t BTNimbleSerial::write(uint8_t value)
{
    return txStream.write(&value, 1);
}

// Wait (up to AT-BluetoothTimeout) until the stream has handed its buffer to NimBLE (ATH). Not
// NimBLEStreamServer::flush() from a bridge task: that one sends from the calling task while the library's own drain
// event may send the same bytes from the NimBLE host task.
void BTNimbleSerial::flush()
{
    unsigned long start = millis();
    while (txStream.ready() && (txStream.availableForWrite() < (int)NUS_TX_BUFFER_SIZE) && (millis() - start < _timeout))
        delay(1);
}

const char *BTNimbleSerial::stackName()
{
    return "NimBLE";
}

const char *BTNimbleSerial::libraryName()
{
    return "NimBLE-Arduino 2.6.1 NimBLEStreamServer";
}

void BTNimbleSerial::setLinkCallback(BleLinkCallback callback)
{
    linkCallback = callback;
}

// Connected and subscribed to TX notifications (NimBLEStreamServer tracks the subscriber)
bool BTNimbleSerial::readyForData()
{
    return txStream.ready();
}

void BTNimbleSerial::printStatus()
{
    std::vector<uint16_t> peers;
    if (running)
        peers = server->getPeerDevices();
    if (peers.empty())
        systemPrintf("  BLE (%s, %s): not connected\r\n", stackName(), libraryName());
    else
        systemPrintf("  BLE (%s, %s): connected%s, MTU %u\r\n", stackName(), libraryName(),
                     txStream.ready() ? ", subscribed" : ", not subscribed to TX",
                     (unsigned)server->getPeerMTU(peers.front()));
    if (running)
        systemPrintf("  BLE buffers: TX %d/%lu bytes queued, RX %d/%lu bytes waiting, RX bytes dropped (full, oldest "
                     "first): %lu\r\n",
                     (int)NUS_TX_BUFFER_SIZE - txStream.availableForWrite(), (unsigned long)NUS_TX_BUFFER_SIZE,
                     rxStream.available(), (unsigned long)NUS_RX_BUFFER_SIZE, (unsigned long)rxDroppedBytes);
}

#endif // BRIDGE_BLE_STACKS & 2
