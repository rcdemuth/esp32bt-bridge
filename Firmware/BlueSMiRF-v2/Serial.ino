// Return number of bytes sitting in the serial transmit buffer
uint32_t availableTXBytes()
{
    if (serialTxHead >= serialTxTail)
        return (serialTxHead - serialTxTail);
    return (serialTxBufferSize - serialTxTail + serialTxHead);
}

// Return number of bytes sitting in the serial receive buffer
uint32_t availableRXBytes()
{
    if (serialRxHead >= serialRxTail)
        return (serialRxHead - serialRxTail);
    return (serialRxBufferSize - serialRxTail + serialRxHead);
}

// Returns true if CTS is asserted (low = host says it's ok to send data)
bool isCTS()
{
    if (pin_cts == PIN_UNDEFINED)
        return (true); // CTS not implmented on this board

    if (settings.flowControl == false)
        return (true); // CTS turned off

    // The SAMD21 specification (page 448) indicates that CTS is low when data is flowing
    // "Character transmission will start only if CTS = 0. When CTS is set, the transmitter will complete the
    // ongoing transmission and stop transmitting.
    return (digitalRead(pin_cts) == LOW) ^ settings.invertCts;
}

void rtsAssert()
{
    updateRTS(true);
}

void rtsDeassert()
{
    updateRTS(false);
}

// Update the output of the RTS pin
// BlueSMiRF will drive RTS low when it is ready for data
// Given false, we tell the host we *do not* need more data
// Given true, we tell the host we are ready for more data
void updateRTS(bool assertRTS)
{
    rtsAsserted = assertRTS;
    if (settings.flowControl && (pin_rts != PIN_UNDEFINED))
        // The SAMD21 specification (page 448) indicates that RTS is low to enable data flow
        digitalWrite(pin_rts, (assertRTS ? 0 : 1) ^ settings.invertRts);
}

//=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
// Command RX - Remote command data received from a remote system
//=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=

// Return number of bytes sitting in the serial receive buffer
uint16_t availableRXCommandBytes()
{
    if (commandRXHead >= commandRXTail)
        return (commandRXHead - commandRXTail);
    return (sizeof(commandRXBuffer) - commandRXTail + commandRXHead);
}

//=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=
// Command TX - Remote command data or command response data to be sent to the remote system
//=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=

// Return number of bytes sitting in the serial transmit buffer
uint16_t availableTXCommandBytes()
{
    if (commandTXHead >= commandTXTail)
        return (commandTXHead - commandTXTail);
    return (sizeof(commandTXBuffer) - commandTXTail + commandTXHead);
}

// Add given byte to serialTransmitBuffer
// See serialWriteTask for the actual SerialBridge.write
void serialAddToOutputBuffer(uint8_t data)
{
    // Make sure there is enough room in the buffer
    if ((serialTxBufferSize - availableTXBytes()) < 32)
    {
        // The message goes into the user's data stream, so only with AT-DebugSerial=1. ATI shows the count.
        if (settings.debugSerial == true)
            SerialBridge.printf("\r\nserialTransmitBuffer overflow! sizeof(serialTransmitBuffer): %d availableTXBytes(): %d\r\n",
                                serialTxBufferSize, availableTXBytes());
        bufferOverruns++;
    }

    // Add this byte to the serial output buffer
    serialTransmitBuffer[serialTxHead++] = data;
    serialTxHead %= serialTxBufferSize;
}

// If we are in command mode, ignore characters coming in from the Bluetooth radio
void bluetoothSerialAddToOutputBuffer(uint8_t data)
{
    if (inLocalCommandMode == true)
        return;

    serialAddToOutputBuffer(data);
}

// Bridge UART pins: board table, or AT-UartTxPin / AT-UartRxPin on generic boards
uint8_t uartTxPin()
{
    return boardPin(settings.uartTxPin, board.uartTx);
}

uint8_t uartRxPin()
{
    return boardPin(settings.uartRxPin, board.uartRx);
}

// Boards without PSRAM cannot hold the 500 KB defaults (sized for the BlueSMiRF's PSRAM)
uint32_t serialBufferSize(uint32_t requested, uint32_t noPsramLimit)
{
    if ((ESP.getPsramSize() == 0) && (requested > noPsramLimit))
        return noPsramLimit;
    return requested;
}

// UART event task: count lost received bytes
void serialReceiveErrorCallback(hardwareSerial_error_t error)
{
    if ((error == UART_FIFO_OVF_ERROR) || (error == UART_BUFFER_FULL_ERROR))
        bufferOverruns++;
}

// Restart serial port at user setting baud rate
// Malloc the Tx and Rx buffers
// Calculate RTS thresholds
// Start serial tasks
void serialStart()
{
    SerialBridge.flush(); // Finish printing any errors before closing to avoid corruption
    SerialBridge.end();   // Close port before setting buffer size

    // Error check
    if (settings.serialReceiveBufferSize == 0 || settings.serialTransmitBufferSize == 0)
        factoryDefaults(); // NVM is corrupt

    // Buffer sizes are fixed until the next start: changing AT-Serial*BufferSize takes effect after a reboot.
    // (Previously ATX applied the new size to buffers that had not been reallocated.)
    serialRxBufferSize = serialBufferSize(settings.serialReceiveBufferSize, 32 * 1024);
    serialTxBufferSize = serialBufferSize(settings.serialTransmitBufferSize, 16 * 1024);

    SerialBridge.setRxBufferSize(serialBufferSize(settings.uartReceiveBufferSize, 16 * 1024));
    SerialBridge.setTimeout(settings.serialTimeout); // Requires serial traffic on the UART pins for detection
    int8_t rx = (uartRxPin() == PIN_UNDEFINED) ? -1 : uartRxPin();
    int8_t tx = (uartTxPin() == PIN_UNDEFINED) ? -1 : uartTxPin();
    SerialBridge.begin(settings.baudRate, SERIAL_8N1, rx, tx); // Restart serial at correct baud rate and pins
    uartRecordActive();

    // Count UART receive overflows (hardware FIFO or driver buffer full = bytes lost). Shown by ATI.
    SerialBridge.onReceiveError(serialReceiveErrorCallback);

    // Reduce threshold value above which RX FIFO full interrupt is generated
    // Allows more time between when the UART interrupt occurs and when the FIFO buffer overruns
    SerialBridge.setRxFIFOFull(settings.serialRxFullThreshold);

    if (serialReceiveBuffer != nullptr)
        free(serialReceiveBuffer);

    serialReceiveBuffer = (uint8_t *)malloc(serialRxBufferSize * sizeof(uint8_t));

    if (serialReceiveBuffer == nullptr)
    {
        // Print direct to serial port, don't use systemPrint
        SerialBridge.println("Error: serialReceiveBuffer failed to malloc. Freezing.");
        while (1)
            ;
    }

    if (serialTransmitBuffer != nullptr)
        free(serialTransmitBuffer);

    serialTransmitBuffer = (uint8_t *)malloc(serialTxBufferSize * sizeof(uint8_t));

    if (serialTransmitBuffer == nullptr)
    {
        // Print direct to serial port, don't use systemPrint
        SerialBridge.println("Error: serialTransmitBuffer failed to malloc. Freezing.");
        while (1)
            ;
    }

    // Calculate RTS high and low water marks
    rtsStartSendingBytes = serialRxBufferSize * ((float)settings.rtsStartSendingPercent / 100.0);
    rtsStopSendingBytes = serialRxBufferSize * ((float)settings.rtsStopSendingPercent / 100.0);

    // Reads data from Bluetooth and sends to serialTransmitBuffer
    if (serialReadTaskHandle == nullptr)
        xTaskCreatePinnedToCore(serialReadTask,                  // Function to call
                                "serialRead",                    // Just for humans
                                serialReadTaskStackSize,         // Stack Size
                                nullptr,                         // Task input parameter
                                settings.serialReadTaskPriority, // Priority
                                &serialReadTaskHandle,           // Task handle
                                taskCore(settings.serialReadTaskCore)); // Core where task should run

    if (serialWriteTaskHandle == nullptr)
        xTaskCreatePinnedToCore(serialWriteTask,                  // Function to call
                                "serialWrite",                    // Just for humans
                                serialWriteTaskStackSize,         // Stack Size
                                nullptr,                          // Task input parameter
                                settings.serialWriteTaskPriority, // Priority
                                &serialWriteTaskHandle,           // Task handle
                                taskCore(settings.serialWriteTaskCore)); // Core where task should run
}

// UART configuration currently applied (baud rate and pins can change at runtime)
int uartActiveBaud = 0;
uint8_t uartActiveTxSetting = PIN_SETTING_DEFAULT;
uint8_t uartActiveRxSetting = PIN_SETTING_DEFAULT;

void uartRecordActive()
{
    uartActiveBaud = settings.baudRate;
    uartActiveTxSetting = settings.uartTxPin;
    uartActiveRxSetting = settings.uartRxPin;
}

// True if these settings ask for a different baud rate or UART pins than the ones running now
bool uartSettingsDiffer(const Settings *requested)
{
    return (requested->baudRate != uartActiveBaud) || (requested->uartTxPin != uartActiveTxSetting) ||
           (requested->uartRxPin != uartActiveRxSetting);
}

// Apply a new baud rate and/or UART pins at runtime (after ATX). Buffers and tasks keep running.
void serialApplyUartSettings()
{
    // Let the "OK" from ATX leave at the old baud rate first
    for (int x = 0; x < 500 && availableTXBytes() > 0; x++)
        delay(1);
    SerialBridge.flush();
    delay(10);

    int8_t rx = (uartRxPin() == PIN_UNDEFINED) ? -1 : uartRxPin();
    int8_t tx = (uartTxPin() == PIN_UNDEFINED) ? -1 : uartTxPin();
    SerialBridge.setPins(rx, tx);
    SerialBridge.updateBaudRate(settings.baudRate);
    uartRecordActive();
}

// End serial
// Free the Tx and Rx buffers
// Delete serial tasks
void serialStop()
{
    SerialBridge.end();

    if (serialReceiveBuffer != nullptr)
        free(serialReceiveBuffer);

    if (serialTransmitBuffer != nullptr)
        free(serialTransmitBuffer);

    // Stop tasks
    if (serialReadTaskHandle != nullptr)
    {
        vTaskDelete(serialReadTaskHandle);
        serialReadTaskHandle = nullptr;
    }
    if (serialWriteTaskHandle != nullptr)
    {
        vTaskDelete(serialWriteTaskHandle);
        serialWriteTaskHandle = nullptr;
    }
}