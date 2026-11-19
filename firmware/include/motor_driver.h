#ifndef MOTOR_DRIVER_H
#define MOTOR_DRIVER_H

#include <Arduino.h>

bool init_motor_driver();
void stop_motors();
void set_motor_commands(
    int direction_a,
    int direction_b,
    int pwm_a,
    int pwm_b,
    int kick_pwm_a,
    int kick_pwm_b,
    int kick_duration);
void process_motor_serial();
void update_motors();

#endif
