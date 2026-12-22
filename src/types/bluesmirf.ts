export type HardwareVariant = 'pth' | 'headers' | 'jst';

export type BluetoothRadioType = 0 | 1 | 2 | 3; // 0 = SPP, 1 = BLE, 2 = OFF, 3 = SPP + BLE

// Boards supported by the firmware (Firmware/BlueSMiRF-v2/src/BridgeCore/BoardTable.h, docs/BOARDS.md).
// Classic Bluetooth (SPP) exists only on the original ESP32; S3/C3/C6 builds are BLE only.
export interface BridgeBoard {
  id: string;
  name: string;
  chip: string;
  hasClassicBt: boolean;
  pinsFixed: boolean;
  uart: string;
  hasNimble?: boolean; // Image contains NimBLE next to Bluedroid (AT-BleStack). ESP32/S3/C3 dev kits use separate -nimble images (none for the C6).
}

export const BRIDGE_BOARDS: BridgeBoard[] = [
  { id: 'bluesmirf-v2', name: 'SparkFun BlueSMiRF v2', chip: 'ESP32', hasClassicBt: true, pinsFixed: true, uart: 'TX 1, RX 3, CTS 19, RTS 22', hasNimble: true },
  { id: 'esp32-devkit', name: 'ESP32 DevKit (WROOM-32)', chip: 'ESP32', hasClassicBt: true, pinsFixed: false, uart: 'TX 1, RX 3 (USB port)' },
  { id: 'esp32s3-devkit', name: 'ESP32-S3-DevKitC-1', chip: 'ESP32-S3', hasClassicBt: false, pinsFixed: false, uart: 'TX 43, RX 44 (USB-UART port)' },
  { id: 'esp32c3-devkit', name: 'ESP32-C3-DevKitM-1', chip: 'ESP32-C3', hasClassicBt: false, pinsFixed: false, uart: 'TX 21, RX 20' },
  { id: 'esp32c6-devkit', name: 'ESP32-C6-DevKitC-1', chip: 'ESP32-C6', hasClassicBt: false, pinsFixed: false, uart: 'TX 16, RX 17' },
];

// Pin settings: 255 = board default, 254 = not used
export const PIN_DEFAULT = 255;
export const PIN_NONE = 254;
export type LedStyleType = 0 | 1 | 2; // 0 = CLASSIC, 1 = SERIAL_TRAFFIC, 2 = ALL_OFF

export interface BlueSMiRFSettings {
  // Bluetooth parameters ('B')
  btConnectRetries: number;       // default 5 (0-100)
  btConnectTimeoutMs: number;     // default 3000 (100-25000)
  btEscapeCharacter: string;      // default '+'
  btNickname: string;             // default "BlueSMiRF-ABCD" (max 29 chars)
  btPairedMac: string;            // MAC address "XX:XX:XX:XX:XX:XX"
  btPairedName: string;           // max 50 chars
  btPin: string;                  // default "1234" (max 4 chars)
  btRxSize: number;               // default 10240
  btTxSize: number;               // default 10240
  btType: BluetoothRadioType;     // 0=SPP, 1=BLE, 2=OFF, 3=SPP+BLE
  btPairingMode: number;          // 0 = Just Works + legacy PIN, 1 = confirm code with PAIR button
  bleStack: number;               // 0 = Bluedroid, 1 = NimBLE (BLE-only mode, images with NimBLE)
  btReadTaskCore: number;
  btReadTaskPriority: number;
  btWriteTaskCore: number;
  btWriteTaskPriority: number;

  // Serial parameters ('S')
  flowControl: boolean;           // default false
  invertCts: boolean;             // default false
  invertRts: boolean;             // default false
  rtsStartSendingPercent: number; // default 25 (1-99)
  rtsStopSendingPercent: number;  // default 5 (1-99)
  serialReceiveBufferSize: number;// default 512000
  serialTransmitBufferSize: number;// default 512000
  baudRate: number;               // default 115200 (SerialSpeed)
  serialPartialFrameTimeoutMs: number; // default 0 (send at once)
  uartTxPin: number;              // 255 = board default, 254 = none (generic boards only)
  uartRxPin: number;
  ctsPin: number;
  rtsPin: number;

  // System parameters ('Y')
  escapeCharacter: string;        // default '$'
  maxEscapeCharacters: number;    // default 3
  ledStyle: LedStyleType;         // default 0 (CLASSIC)
  maxCommandTimeMs: number;       // default 60000
  minEscapeTimeMs: number;        // default 2000
  wifiSsid: string;
  wifiPassword: string;

  // Debug parameters ('D')
  debugSerial: boolean;
  debugBluetooth: boolean;
  debugHeap: boolean;
}

export const DEFAULT_SETTINGS: BlueSMiRFSettings = {
  btConnectRetries: 5,
  btConnectTimeoutMs: 3000,
  btEscapeCharacter: '+',
  btNickname: 'BlueSMiRF-4B2E',
  btPairedMac: '00:00:00:00:00:00',
  btPairedName: '',
  btPin: '1234',
  btRxSize: 10240,
  btTxSize: 10240,
  btType: 3,
  btPairingMode: 0,
  bleStack: 0,
  btReadTaskCore: 1,
  btReadTaskPriority: 1,
  btWriteTaskCore: 1,
  btWriteTaskPriority: 1,

  flowControl: false,
  invertCts: false,
  invertRts: false,
  rtsStartSendingPercent: 25,
  rtsStopSendingPercent: 5,
  serialReceiveBufferSize: 512000,
  serialTransmitBufferSize: 512000,
  baudRate: 115200,
  serialPartialFrameTimeoutMs: 0,
  uartTxPin: 255,
  uartRxPin: 255,
  ctsPin: 255,
  rtsPin: 255,

  escapeCharacter: '$',
  maxEscapeCharacters: 3,
  ledStyle: 0,
  maxCommandTimeMs: 60000,
  minEscapeTimeMs: 2000,
  wifiSsid: '',
  wifiPassword: '',

  debugSerial: false,
  debugBluetooth: false,
  debugHeap: false,
};

// Common rates. The firmware accepts any rate from 300 to 5,000,000 (AT-SerialSpeed).
export const SUPPORTED_BAUD_RATES = [
  2400, 4800, 9600, 14400, 19200, 38400, 57600, 115200, 230400, 460800, 921600, 1500000, 2000000, 3000000
] as const;
export const MIN_BAUD = 300;
export const MAX_BAUD = 5000000;

export type BlueSMiRFMode = 'DATA' | 'COMMAND' | 'PAIRING' | 'REBOOTING';

export interface TerminalLine {
  id: string;
  timestamp: string;
  type: 'tx' | 'rx' | 'system' | 'error' | 'info';
  text: string;
  source?: 'serial' | 'bluetooth';
}
