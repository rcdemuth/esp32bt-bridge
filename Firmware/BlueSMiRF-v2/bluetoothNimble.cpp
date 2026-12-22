// BTNimbleSerial: adapter from BTSerialInterface to "BLE Serial - NUS" (uutzinger BLESerial). See bluetoothNimble.h.

#if defined(BRIDGE_BLE_STACKS) && (BRIDGE_BLE_STACKS & 2)

#include "bluetoothNimble.h"

#include <BLESerial.h> // BLE Serial - NUS 2.2.0 (http://librarymanager/All#BLE_Serial_-_NUS), needs NimBLE-Arduino
#include <logger.h>    // UUtzinger_logger, used by the library

extern void systemPrintf(const char *format, ...);

namespace
{
// The library prints diagnostics to Serial by default. Serial is the bridged UART on every supported board, so its
// diagnostics and the shared logger go nowhere.
class NullPrint : public Print
{
  public:
    size_t write(uint8_t) override
    {
        return 1;
    }
    size_t write(const uint8_t *, size_t size) override
    {
        return size;
    }
};
NullPrint nullOutput;

BleLinkCallback linkCallback = nullptr;
} // namespace

#define BLE ((BLESerial *)_ble)

bool BTNimbleSerial::begin(const char *deviceName, bool isMaster, bool disableBLE, uint16_t rxQueueSize,
                           uint16_t txQueueSize)
{
    if (_ble == nullptr)
        _ble = new BLESerial();

    logSetOutput(nullOutput);
    logSetLevel(LOG_LEVEL_NONE);
    BLE->setDiagnosticOutput(nullOutput);

    BLE->setOnClientConnect([](const std::string &) {
        if (linkCallback != nullptr)
            linkCallback(true);
    });
    BLE->setOnClientDisconnect([](const std::string &, uint16_t) {
        if (linkCallback != nullptr)
            linkCallback(false);
    });

    // Library defaults otherwise: Mode::Fast link settings, no pairing (as the Bluedroid transport), 4 KB RX/TX rings
    if (!BLE->begin(BLESerial::Mode::Fast, deviceName, BLESerial::Security::None))
        return false;
    BLE->setPumpMode(BLESerial::PumpMode::Task); // ESP32: the library's own task moves TX data
    return true;
}

void BTNimbleSerial::end()
{
    if (_ble)
        BLE->end();
}

// The advertised name is set by begin(); BLE-only mode does not rename later (only SPP renames)
bool BTNimbleSerial::setName(const char *deviceName)
{
    return (_ble != nullptr);
}

bool BTNimbleSerial::connected()
{
    return _ble && BLE->isConnected();
}

bool BTNimbleSerial::disconnect()
{
    return _ble && BLE->isConnected() && BLE->disconnectClient();
}

void BTNimbleSerial::setTimeout(unsigned long timeout)
{
    if (_ble)
        BLE->setTimeout(timeout);
}

int BTNimbleSerial::available()
{
    return _ble ? BLE->available() : 0;
}

size_t BTNimbleSerial::readBytes(uint8_t *buffer, size_t bufferSize)
{
    if ((_ble == nullptr) || (bufferSize == 0))
        return 0;
    int count = BLE->read(buffer, bufferSize);
    return (count > 0) ? count : 0;
}

int BTNimbleSerial::read()
{
    return _ble ? BLE->read() : -1;
}

// Library write(): bounded blocking enqueue (waits up to its write timeout for space), returns bytes accepted
size_t BTNimbleSerial::write(const uint8_t *buffer, size_t size)
{
    return _ble ? BLE->write(buffer, size) : 0;
}

size_t BTNimbleSerial::write(uint8_t value)
{
    return _ble ? BLE->write(value) : 0;
}

void BTNimbleSerial::flush()
{
    if (_ble)
        BLE->flush();
}

const char *BTNimbleSerial::stackName()
{
    return "NimBLE";
}

const char *BTNimbleSerial::libraryName()
{
    return "BLE Serial - NUS 2.2.0";
}

void BTNimbleSerial::setLinkCallback(BleLinkCallback callback)
{
    linkCallback = callback;
}

bool BTNimbleSerial::readyForData()
{
    return _ble && BLE->isSubscribed();
}

void BTNimbleSerial::printStatus()
{
    if (_ble == nullptr)
        return;
    systemPrintf("  BLE (%s, %s): %s%s  MTU: %u  TX queued: %u\r\n", stackName(), libraryName(),
                 BLE->isConnected() ? "connected" : "not connected", BLE->isSubscribed() ? ", subscribed" : "",
                 (unsigned)BLE->getMtu(), (unsigned)BLE->getTxUsed());
    systemPrintf("  BLE bytes sent: %lu  received: %lu  TX dropped: %lu  RX dropped: %lu\r\n",
                 (unsigned long)BLE->getBytesTx(), (unsigned long)BLE->getBytesRx(), (unsigned long)BLE->getTxDrops(),
                 (unsigned long)BLE->getRxDrops());
}

#endif // BRIDGE_BLE_STACKS & 2
