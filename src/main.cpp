#include <Arduino.h>
#include <HardwareSerial.h>

// ==================== PIN DEFINITIONS ====================
// DWIN Display UART Pins
#define RX_PIN 16  // ESP32 RX2 -> DWIN TX
#define TX_PIN 17  // ESP32 TX2 -> DWIN RX

// LED Pin
#define LED_PIN 2  // Built-in LED or external LED with 220Ω resistor

// ==================== DWIN CONFIGURATION ====================
HardwareSerial DwinSerial(2); // Use UART2 for DWIN communication

// VP Address from your DGUS project (Incremental Adjustment button)
#define TOGGLE_VP 0x5000  // VP = 5000 (matches your settings)

// ==================== VARIABLES ====================
byte receiveBuffer[20];
int bufferIndex = 0;
bool ledState = false;

// ==================== FUNCTION DECLARATIONS ====================
void processFrame();
void printHex(byte data);
void sendVPData(unsigned int vpAddress, unsigned int data);

// ==================== SETUP ====================
void setup() {
  // Initialize Serial for debugging
  Serial.begin(115200);
  delay(1000);
  Serial.println("\n\n=================================");
  Serial.println("ESP32 DWIN LED Control Started");
  Serial.println("Configuration:");
  Serial.println("  - VP Address: 0x5000 (5000)");
  Serial.println("  - Type: Bit Icon Display");
  Serial.println("  - Button: Incremental Adjustment");
  Serial.println("=================================\n");
  
  // Initialize DWIN Serial Communication
  DwinSerial.begin(115200, SERIAL_8N1, RX_PIN, TX_PIN);
  Serial.println("DWIN Serial initialized at 115200 baud");
  Serial.print("RX Pin: GPIO ");
  Serial.println(RX_PIN);
  Serial.print("TX Pin: GPIO ");
  Serial.println(TX_PIN);
  
  // Initialize LED Pin
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);
  Serial.print("LED Pin: GPIO ");
  Serial.println(LED_PIN);
  Serial.println("LED initialized to OFF state\n");
  
  // Send initial state to display (LED OFF = 0)
  delay(2000); // Wait for display to boot
  sendVPData(TOGGLE_VP, 0);
  Serial.println("Initial state sent to display: OFF (0)\n");
  
  Serial.println("Waiting for DWIN display data...\n");
}

// ==================== MAIN LOOP ====================
void loop() {
  // Read data from DWIN display
  while (DwinSerial.available()) {
    byte incomingByte = DwinSerial.read();
    
    // Print received byte for debugging
    printHex(incomingByte);
    
    receiveBuffer[bufferIndex++] = incomingByte;
    
    // Check if we received a complete frame
    // DGUS frame format: 5A A5 [Length] 83 [VP_H] [VP_L] [Data_H] [Data_L]
    if (bufferIndex >= 3 && bufferIndex >= receiveBuffer[2] + 3) {
      Serial.println(); // New line after complete frame
      processFrame();
      bufferIndex = 0;  // Reset buffer
    }
    
    // Prevent buffer overflow
    if (bufferIndex >= 20) {
      Serial.println("\n[WARNING] Buffer overflow, resetting...");
      bufferIndex = 0;
    }
  }
}

// ==================== PROCESS DWIN FRAME ====================
void processFrame() {
  Serial.println("\n--- Processing Frame ---");
  
  // Check frame header (5A A5)
  if (receiveBuffer[0] == 0x5A && receiveBuffer[1] == 0xA5) {
    int length = receiveBuffer[2];
    byte command = receiveBuffer[3];
    
    Serial.print("Header: Valid (5A A5)\n");
    Serial.print("Length: ");
    Serial.println(length);
    Serial.print("Command: 0x");
    Serial.println(command, HEX);
    
    // Command 0x83 = Variable data return from display
    if (command == 0x83 && length >= 4) {
      // Get VP address (16-bit)
      unsigned int vpAddress = (receiveBuffer[4] << 8) | receiveBuffer[5];
      
      // Get data value (16-bit) - for Bit type, check bit 0
      unsigned int dataValue = (receiveBuffer[6] << 8) | receiveBuffer[7];
      
      Serial.print("VP Address: 0x");
      Serial.print(vpAddress, HEX);
      Serial.print(" (");
      Serial.print(vpAddress);
      Serial.println(")");
      Serial.print("Raw Data Value: 0x");
      Serial.print(dataValue, HEX);
      Serial.print(" (");
      Serial.print(dataValue);
      Serial.println(")");
      
      // Check if it's our toggle button VP address
      if (vpAddress == TOGGLE_VP) {
        // For Bit Icon display, check bit 0 (LSB)
        // Bit num(0x) = 0 means check the first bit
        bool bitState = (dataValue & 0x0001) != 0;
        
        Serial.print("Bit 0 State: ");
        Serial.println(bitState ? "1 (ON)" : "0 (OFF)");
        
        if (bitState) {
          // Toggle button bit is ON
          digitalWrite(LED_PIN, HIGH);
          ledState = true;
          Serial.println("\n*** LED TURNED ON ***");
          Serial.println("▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓");
        } else {
          // Toggle button bit is OFF
          digitalWrite(LED_PIN, LOW);
          ledState = false;
          Serial.println("\n*** LED TURNED OFF ***");
          Serial.println("░░░░░░░░░░░░░░░░░░░░");
        }
        
        // Optional: Send confirmation back to display
        // sendVPData(TOGGLE_VP, bitState ? 1 : 0);
        
      } else {
        Serial.print("[INFO] VP address 0x");
        Serial.print(vpAddress, HEX);
        Serial.print(" does not match TOGGLE_VP (0x");
        Serial.print(TOGGLE_VP, HEX);
        Serial.println(")");
      }
    } else {
      Serial.println("[INFO] Not a variable data command (0x83) or invalid length");
    }
  } else {
    Serial.print("[ERROR] Invalid frame header: ");
    printHex(receiveBuffer[0]);
    printHex(receiveBuffer[1]);
    Serial.println();
  }
  
  Serial.println("--- End of Frame ---\n");
}

// ==================== SEND DATA TO DWIN ====================
void sendVPData(unsigned int vpAddress, unsigned int data) {
  // Frame format: 5A A5 [Length] 82 [VP_H] [VP_L] [Data_H] [Data_L]
  byte frame[8];
  frame[0] = 0x5A;  // Header
  frame[1] = 0xA5;  // Header
  frame[2] = 0x05;  // Length (5 bytes after length byte)
  frame[3] = 0x82;  // Write command
  frame[4] = (vpAddress >> 8) & 0xFF;  // VP High
  frame[5] = vpAddress & 0xFF;         // VP Low
  frame[6] = (data >> 8) & 0xFF;       // Data High
  frame[7] = data & 0xFF;              // Data Low
  
  DwinSerial.write(frame, 8);
  
  Serial.print("[TX] Sent to DWIN - VP: 0x");
  Serial.print(vpAddress, HEX);
  Serial.print(", Data: ");
  Serial.println(data);
}

// ==================== PRINT HEX HELPER ====================
void printHex(byte data) {
  if (data < 0x10) {
    Serial.print("0");
  }
  Serial.print(data, HEX);
  Serial.print(" ");
}
