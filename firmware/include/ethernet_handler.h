#ifndef ETHERNET_HANDLER_H
#define ETHERNET_HANDLER_H

#include <Arduino.h>
#include <SPI.h>
#include <ETH.h>
#include <WiFiUdp.h> // Native ESP32 UDP library (Works seamlessly with ETH.h)
#include "hardware_config.h" 

// Thrusters/depth/servo use 8 fields; optional motor controls add 7 fields.
#define DATA_LENGTH 8
#define ETH_DATA_SIZE 8
#define MOTOR_COMMAND_DATA_SIZE 7

// Function declarations
void init_ethernet();
bool send_ethernet_data(String data_to_be_sent);
bool receive_ethernet_data(
    int ethernet_data[DATA_LENGTH],
    int motor_data[MOTOR_COMMAND_DATA_SIZE],
    bool *motor_data_received);

#endif