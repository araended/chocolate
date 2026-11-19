#include "ethernet_handler.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

namespace {

bool parse_packet(char *buffer, long values[15], size_t *value_count) {
  char *cursor = buffer;
  *value_count = 0;

  while (true) {
    if (*value_count >= 15) {
      return false;
    }

    char *separator = strchr(cursor, ',');
    if (separator != NULL) {
      *separator = '\0';
    }

    char *end = NULL;
    const long value = strtol(cursor, &end, 10);
    if (end == cursor) {
      return false;
    }

    while (isspace(static_cast<unsigned char>(*end))) {
      ++end;
    }
    if (*end != '\0') {
      return false;
    }

    values[(*value_count)++] = value;
    if (separator == NULL) {
      return true;
    }
    cursor = separator + 1;
  }
}

}  // namespace

// --- Network Configuration ---
// Note: ETH.h requires a Gateway and Subnet when setting a static IP
IPAddress static_ip(192, 168, 42, 177); 
IPAddress gateway(192, 168, 42, 1);    
IPAddress subnet(255, 255, 255, 0);    

unsigned int localPort = 8888;  // The port the ROV will listen on

IPAddress remote_ip(192, 168, 42, 99); // Your topside computer's IP
unsigned int remote_port = 8888;       // Your topside computer's listening port

// Create the UDP instance
WiFiUDP Udp;

void init_ethernet() {
  // 1. Hardware Reset the W5500 chip 
  pinMode(PIN_W5500_RST, OUTPUT);
  digitalWrite(PIN_W5500_RST, LOW);
  delay(10);
  digitalWrite(PIN_W5500_RST, HIGH);
  delay(150); // Give it time to wake up

  // 2. Initialize the ESP32-S3 SPI bus
  // Notice we DO NOT pass the CS pin here for the S3 hardware SPI
  SPI.begin(PIN_SPI_SCK, PIN_SPI_MISO, PIN_SPI_MOSI);
  
  // 3. Start the ETH library
  // Parameters: phy_type, phy_address, cs_pin, irq_pin, rst_pin, spi_bus
  if (!ETH.begin(ETH_PHY_W5500, 1, PIN_W5500_CS, -1, PIN_W5500_RST, SPI)) {
    Serial.println("❌ ERROR: ETH.begin failed. Check SPI wiring.");
  } else {
    Serial.println("✅ ETH Driver Started Successfully.");
  }

  // 4. Force the Static IP configuration
  ETH.config(static_ip, gateway, subnet);
  
  // Small delay to let the network link negotiate
  delay(3000);
  
  if (ETH.linkUp()) {
    Serial.print("✅ Ethernet Link UP. IP: ");
    Serial.println(ETH.localIP());
  } else {
    Serial.println("⚠️ Ethernet Link DOWN (Is the tether unplugged?)");
  }
  delay(3000);

  // 5. Start listening for UDP packets
  Udp.begin(localPort);
}

bool send_ethernet_data(String data_to_be_sent) {
  // 1. Open a connection to the destination IP and Port
  Udp.beginPacket(remote_ip, remote_port);
  
  // 2. Load the string data into the packet
  Udp.print(data_to_be_sent);
  
  // 3. Fire the packet over the network! 
  if (Udp.endPacket() == 1) {
    Serial.print("Data sent to ethernet : ");
    Serial.print(data_to_be_sent);
    return true;  // Sent successfully
  } else {
    Serial.println("failed to send data through ethernet");
    return false; // Failed to send
  }
}

bool receive_ethernet_data(
    int ethernet_data[DATA_LENGTH],
    int motor_data[MOTOR_COMMAND_DATA_SIZE],
    bool *motor_data_received) {
  *motor_data_received = false;
  int packetSize = Udp.parsePacket();

  if (packetSize > 0) {
    char packetBuffer[256];
    if (packetSize >= static_cast<int>(sizeof(packetBuffer))) {
      while (Udp.available()) {
        Udp.read();
      }
      Serial.println("UDP control packet too large; packet ignored.");
      return false;
    }

    const int length = Udp.read(packetBuffer, sizeof(packetBuffer) - 1);
    if (length <= 0) {
      return false;
    }

    packetBuffer[length] = '\0';
    long values[15];
    size_t value_count = 0;
    if (!parse_packet(packetBuffer, values, &value_count) ||
        (value_count != DATA_LENGTH && value_count != 10 &&
         value_count != DATA_LENGTH + MOTOR_COMMAND_DATA_SIZE)) {
      Serial.println("Invalid UDP control packet; expected 8, 10, or 15 integers.");
      return false;
    }

    for (size_t index = 0; index < DATA_LENGTH; ++index) {
      ethernet_data[index] = static_cast<int>(values[index]);
    }

    if (value_count >= 10) {
      motor_data[0] = static_cast<int>(values[8]);
      motor_data[1] = static_cast<int>(values[9]);
      motor_data[2] = 80;
      motor_data[3] = 80;
      motor_data[4] = 110;
      motor_data[5] = 110;
      motor_data[6] = 150;

      if (value_count == DATA_LENGTH + MOTOR_COMMAND_DATA_SIZE) {
        for (size_t index = 2; index < MOTOR_COMMAND_DATA_SIZE; ++index) {
          motor_data[index] =
              static_cast<int>(values[DATA_LENGTH + index]);
        }
      }
      *motor_data_received = true;
    }

    return true;
  }

  return false;
}