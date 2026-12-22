// Dev kits have one addressable RGB LED instead of two plain LEDs: CONNECT = blue, STATUS = green.
// LED functions only set these levels; ledUpdate() pushes changes to the LED (so serial tasks never wait on it).
volatile uint8_t rgbConnectLevel = 0;
volatile uint8_t rgbStatusLevel = 0;
volatile bool rgbDirty = true;
const uint8_t rgbMaxBrightness = 40; // Of 255. Dev kit RGB LEDs are very bright.

void rgbSetConnect(uint8_t level)
{
    if (rgbConnectLevel != level)
    {
        rgbConnectLevel = level;
        rgbDirty = true;
    }
}

void rgbSetStatus(uint8_t level)
{
    if (rgbStatusLevel != level)
    {
        rgbStatusLevel = level;
        rgbDirty = true;
    }
}

void rgbRefresh()
{
    if ((pin_rgbLED == PIN_UNDEFINED) || (rgbDirty == false))
        return;
    rgbDirty = false;
    rgbLedWrite(pin_rgbLED, 0, (rgbStatusLevel * rgbMaxBrightness) / 255, (rgbConnectLevel * rgbMaxBrightness) / 255);
}

void ledBegin()
{
    if (pin_connectLED != PIN_UNDEFINED)
        pinMode(pin_connectLED, OUTPUT);
    if (pin_statusLED != PIN_UNDEFINED)
        pinMode(pin_statusLED, OUTPUT);

    // Turn LEDs on to indicate system power-up
    ledConnectOn();
    ledStatusOn();
    ledState = LED_BLUETOOTH_STARTING;

    // Create a task to handle LED updates
    if (ledTaskHandle == nullptr)
        xTaskCreatePinnedToCore(ledUpdate,        // Function to call
                                "ledUpdate",      // Just for humans
                                ledTaskStackSize, // Stack Size
                                nullptr,          // Task input parameter
                                1,                // Priority 0 = lowest, 3 = highest
                                &ledTaskHandle,   // Task handle
                                taskCore(1));     // Core where task should run, 0=core, 1=Arduino
}

// The status (red) and connect (green) LEDs are lit based on the bluetoothState
// There are two styles of LED blinking, Classic and Serial Traffic
//  Classic is the original RN-41 behavior. Connect blinks while waiting for BT connect, solid when connected.
//  Status LED off waiting for BT connect, blinks with TX/RX traffic.
//  Serial traffic is where the Status LED blinks with RX traffic, Connect LED blinks with TX traffic
//  Taken care of during task
void ledUpdate(void *e)
{
    while (true)
    {
        if (ledState == LED_OFF)
        {
            ledConnectOff();
            ledStatusOff();
        }
        else if (ledState == LED_BLUETOOTH_STARTING)
        {
            ledConnectOn();
            ledStatusOn();
        }
        else if (ledState == LED_NOTCONNECTED)
        {
            // Blink Connect LED at 1Hz while waiting for connection
            if (millis() - lastLedUpdate > 1000)
            {
                lastLedUpdate = millis();
                ledConnectBlink();
                ledStatusOff();
            }
        }
        else if (ledState == LED_CONNECTED)
        {
            if (settings.ledStyle == LEDS_CLASSIC)
            {
                // Status LED controlled by serial traffic
                ledConnectOn();
            }
            else if (settings.ledStyle == LEDS_SERIAL_TRAFFIC)
            {
                // Status and Connect LEDs are controlled by serial traffic
            }
        }

        // S-1/C-0: Entered if a board is connecting to a paired MAC
        else if (ledState == LED_CONNECTING)
        {
            ledStatusOn();
            ledConnectOff();
        }

        // S-Fade/C-0: Device is actively scanning for friendly devices to pair with
        else if (ledState == LED_SCANNING)
        {
            if (millis() - lastLedUpdate > fadeUpdateTimeMs) // Update fade every 30ms
            {
                lastLedUpdate = millis();
                ledConnectOff();
                ledStatusFade();
            }
        }
        else if (ledState == LED_DISCOVERABLE)
        {
            // Status off, Connect fade on/off
            if (millis() - lastLedUpdate > fadeUpdateTimeMs) // Update fade every 30ms
            {
                lastLedUpdate = millis();
                ledStatusOff();
                ledConnectFade();
            }
        }

        // Blink S/C back/forth at 2Hz. Entered when user holds button for > 3 second
        else if (ledState == LED_BUTTON_3S_HOLD)
        {
            if (millis() - lastLedUpdate > 500)
            {
                lastLedUpdate = millis();
                ledStatusBlink();
                ledConnectBlink();
            }
        }

        // Blink S/C back/forth at 10Hz. Entered when user holds button for > 8 seconds
        else if (ledState == LED_BUTTON_8S_HOLD)
        {
            if (millis() - lastLedUpdate > 100)
            {
                lastLedUpdate = millis();
                ledStatusBlink();
                ledConnectBlink();
            }
        }

        // Fade S/C. Entered when user enters serial config
        else if (ledState == LED_CONFIG)
        {
            if (millis() - lastLedUpdate > fadeUpdateTimeMs)
            {
                lastLedUpdate = millis();
                ledStatusFade();
                ledConnectFade();
            }
        }

        else
        {
            systemPrintf("Unknown LED state: %d", ledState); // We should not be here
            delay(100);                                      // Limit print output
        }
        rgbRefresh();
        feedWdt();
        taskYIELD();
    }
}

// Turn on TX (aka Connect) LED
void ledTxOn()
{
    if (ledState == LED_BUTTON_3S_HOLD || ledState == LED_BUTTON_8S_HOLD)
    {
        // Don't allow serial tasks to control the LEDs during these states
    }
    else if (settings.ledStyle == LEDS_CLASSIC) // Blink the status LED during serial traffic
    {
        ledStatusBlinkSerial();
    }
    else if (settings.ledStyle == LEDS_SERIAL_TRAFFIC) // Connect = TX, Status = RX
    {
        ledConnectOn();
    }
    else
    {
        ledStatusOff();
        ledConnectOff();
    }
}
void ledTxOff()
{
    if (ledState == LED_BUTTON_3S_HOLD || ledState == LED_BUTTON_8S_HOLD)
    {
        // Don't allow serial tasks to control the LEDs during these states
    }
    else if (settings.ledStyle == LEDS_CLASSIC) // Blink the status LED during serial traffic
    {
        ledStatusOff();
    }
    else if (settings.ledStyle == LEDS_SERIAL_TRAFFIC) // Connect = TX, Status = RX
    {
        ledConnectOff();
    }
    else
    {
        ledStatusOff();
        ledConnectOff();
    }
}

// Turn on RX (aka Status) LED
void ledRxOn()
{
    if (ledState == LED_BUTTON_3S_HOLD || ledState == LED_BUTTON_8S_HOLD)
    {
        // Don't allow serial tasks to control the LEDs during these states
    }
    else if (settings.ledStyle == LEDS_CLASSIC) // Blink the status LED during serial traffic
    {
        ledStatusBlinkSerial();
    }
    else if (settings.ledStyle == LEDS_SERIAL_TRAFFIC) // Connect = TX, Status = RX
    {
        ledStatusOn();
    }
    else
    {
        ledStatusOff();
        ledConnectOff();
    }
}
void ledRxOff()
{
    if (ledState == LED_BUTTON_3S_HOLD || ledState == LED_BUTTON_8S_HOLD)
    {
        // Don't allow serial tasks to control the LEDs during these states
    }
    else if (settings.ledStyle == LEDS_CLASSIC) // Blink the status LED during serial traffic
    {
        ledStatusOff();
    }
    else if (settings.ledStyle == LEDS_SERIAL_TRAFFIC) // Connect = TX, Status = RX
    {
        ledStatusOff();
    }
    else
    {
        ledStatusOff();
        ledConnectOff();
    }
}

bool isConnectOn()
{
    if (pin_rgbLED != PIN_UNDEFINED)
        return (rgbConnectLevel > 0);
    if (pin_connectLED == PIN_UNDEFINED)
        return (LOW);
    return (digitalRead(pin_connectLED));
}
void ledConnectOn()
{
    rgbSetConnect(255);
    if (pin_connectLED != PIN_UNDEFINED)
    {
        pinMode(pin_connectLED, OUTPUT); // Reconfig pin, post analog write
        digitalWrite(pin_connectLED, HIGH);
    }
}
void ledConnectOff()
{
    rgbSetConnect(0);
    if (pin_connectLED != PIN_UNDEFINED)
    {
        pinMode(pin_connectLED, OUTPUT); // Reconfig pin, post analog write
        digitalWrite(pin_connectLED, LOW);
    }
}
void ledConnectBlink()
{
    rgbSetConnect(rgbConnectLevel ? 0 : 255);
    if (pin_connectLED != PIN_UNDEFINED)
    {
        pinMode(pin_connectLED, OUTPUT); // Reconfig pin, post analog write
        digitalWrite(pin_connectLED, !digitalRead(pin_connectLED));
    }
}
void ledConnectBlinkSerial()
{
    if (ledState == LED_BUTTON_3S_HOLD || ledState == LED_BUTTON_8S_HOLD)
    {
        // Don't allow serial tasks to control the LEDs during these states
    }
    else
    {
        ledConnectBlink();
    }
}
void ledConnectFade()
{
    connectLedBrightness += connectFadeAmount;
    if (connectLedBrightness > maxFadeBrightness)
    {
        connectLedBrightness = maxFadeBrightness;
        connectFadeAmount *= -1; // Switch directions
    }
    if (connectLedBrightness < 0)
    {
        connectLedBrightness = 0;
        connectFadeAmount *= -1; // Switch directions
    }

    rgbSetConnect(connectLedBrightness);
    if (pin_connectLED != PIN_UNDEFINED)
        analogWrite(pin_connectLED, connectLedBrightness);
}

bool isStatusOn()
{
    if (pin_rgbLED != PIN_UNDEFINED)
        return (rgbStatusLevel > 0);
    if (pin_statusLED == PIN_UNDEFINED)
        return (LOW);
    return (digitalRead(pin_statusLED));
}
void ledStatusOn()
{
    rgbSetStatus(255);
    if (pin_statusLED != PIN_UNDEFINED)
    {
        pinMode(pin_statusLED, OUTPUT); // Reconfig pin, post analog write
        digitalWrite(pin_statusLED, HIGH);
    }
}
void ledStatusOff()
{
    rgbSetStatus(0);
    if (pin_statusLED != PIN_UNDEFINED)
    {
        pinMode(pin_statusLED, OUTPUT); // Reconfig pin, post analog write
        digitalWrite(pin_statusLED, LOW);
    }
}
void ledStatusBlink()
{
    rgbSetStatus(rgbStatusLevel ? 0 : 255);
    if (pin_statusLED != PIN_UNDEFINED)
    {
        pinMode(pin_statusLED, OUTPUT); // Reconfig pin, post analog write
        digitalWrite(pin_statusLED, !digitalRead(pin_statusLED));
    }
}
void ledStatusBlinkSerial()
{
    if (ledState == LED_BUTTON_3S_HOLD || ledState == LED_BUTTON_8S_HOLD)
    {
        // Don't allow serial tasks to control the LEDs during these states
    }
    else
    {
        ledStatusBlink();
    }
}
void ledStatusFade()
{
    statusLedBrightness += statusFadeAmount;
    if (statusLedBrightness > maxFadeBrightness)
    {
        statusLedBrightness = maxFadeBrightness;
        statusFadeAmount *= -1; // Switch directions
    }
    if (statusLedBrightness < 0)
    {
        statusLedBrightness = 0;
        statusFadeAmount *= -1; // Switch directions
    }

    rgbSetStatus(statusLedBrightness);
    if (pin_statusLED != PIN_UNDEFINED)
        analogWrite(pin_statusLED, statusLedBrightness);
}
