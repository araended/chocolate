#include "motor_driver.h"
#include "hardware_config.h"

#include <stdlib.h>

namespace {

constexpr size_t COMMAND_BUFFER_SIZE = 64;

bool motor_driver_ready = false;
int motor_a_direction = 0;
int motor_b_direction = 0;
int previous_motor_a_direction = 0;
int previous_motor_b_direction = 0;
int motor_a_pwm = 80;
int motor_b_pwm = 80;
int motor_a_kick_pwm = 110;
int motor_b_kick_pwm = 110;
int kick_duration_ms = 150;
unsigned long motor_a_kick_end = 0;
unsigned long motor_b_kick_end = 0;
unsigned long last_command_time = 0;
char command_buffer[COMMAND_BUFFER_SIZE];
size_t command_length = 0;
bool command_overflow = false;

int clamp_value(long value, int minimum, int maximum) {
  if (value < minimum) {
    return minimum;
  }
  if (value > maximum) {
    return maximum;
  }
  return static_cast<int>(value);
}

void write_motor(int rpwm_pin, int lpwm_pin, int direction, int speed) {
  if (!motor_driver_ready) {
    return;
  }

  speed = clamp_value(speed, 0, 255);
  if (direction > 0) {
    ledcWrite(rpwm_pin, speed);
    ledcWrite(lpwm_pin, 0);
  } else if (direction < 0) {
    ledcWrite(rpwm_pin, 0);
    ledcWrite(lpwm_pin, speed);
  } else {
    ledcWrite(rpwm_pin, 0);
    ledcWrite(lpwm_pin, 0);
  }
}

void stop_motor_states() {
  motor_a_direction = 0;
  motor_b_direction = 0;
  previous_motor_a_direction = 0;
  previous_motor_b_direction = 0;
  motor_a_kick_end = 0;
  motor_b_kick_end = 0;
}

bool parse_command(char *line) {
  long values[7];
  char *cursor = line;

  for (size_t index = 0; index < 7; ++index) {
    char *end = nullptr;
    values[index] = strtol(cursor, &end, 10);
    if (end == cursor) {
      return false;
    }

    cursor = end;
    while (*cursor == ' ' || *cursor == '\t' || *cursor == '\r') {
      ++cursor;
    }

    if (index < 6) {
      if (*cursor != ',') {
        return false;
      }
      ++cursor;
    } else if (*cursor != '\0') {
      return false;
    }
  }

  set_motor_commands(
      clamp_value(values[0], -1, 1),
      clamp_value(values[1], -1, 1),
      clamp_value(values[2], 0, 255),
      clamp_value(values[3], 0, 255),
      clamp_value(values[4], 0, 255),
      clamp_value(values[5], 0, 255),
      clamp_value(values[6], 0, 500));
  return true;
}

void handle_command_byte(char value) {
  if (value == '\n') {
    if (!command_overflow && command_length > 0) {
      command_buffer[command_length] = '\0';
      if (!parse_command(command_buffer)) {
        Serial.println("Invalid motor command; expected 7 comma-separated integers.");
      }
    } else if (command_overflow) {
      Serial.println("Motor command too long; command ignored.");
    }
    command_length = 0;
    command_overflow = false;
    return;
  }

  if (value == '\r' || command_overflow) {
    return;
  }

  if (command_length + 1 >= COMMAND_BUFFER_SIZE) {
    command_length = 0;
    command_overflow = true;
    return;
  }

  command_buffer[command_length++] = value;
}

}  // namespace

void set_motor_commands(
    int direction_a,
    int direction_b,
    int pwm_a,
    int pwm_b,
    int kick_pwm_a,
    int kick_pwm_b,
    int kick_duration) {
  motor_a_direction = clamp_value(direction_a, -1, 1);
  motor_b_direction = clamp_value(direction_b, -1, 1);
  motor_a_pwm = clamp_value(pwm_a, 0, 255);
  motor_b_pwm = clamp_value(pwm_b, 0, 255);
  motor_a_kick_pwm = clamp_value(kick_pwm_a, 0, 255);
  motor_b_kick_pwm = clamp_value(kick_pwm_b, 0, 255);
  kick_duration_ms = clamp_value(kick_duration, 0, 500);
  last_command_time = millis();
}

bool init_motor_driver() {
  pinMode(MOTOR_A_RPWM, OUTPUT);
  pinMode(MOTOR_A_LPWM, OUTPUT);
  pinMode(MOTOR_B_RPWM, OUTPUT);
  pinMode(MOTOR_B_LPWM, OUTPUT);
  digitalWrite(MOTOR_A_RPWM, LOW);
  digitalWrite(MOTOR_A_LPWM, LOW);
  digitalWrite(MOTOR_B_RPWM, LOW);
  digitalWrite(MOTOR_B_LPWM, LOW);

  const bool motor_a_rpwm_ready =
      ledcAttach(MOTOR_A_RPWM, MOTOR_PWM_FREQ, MOTOR_PWM_RESOLUTION);
  const bool motor_a_lpwm_ready =
      ledcAttach(MOTOR_A_LPWM, MOTOR_PWM_FREQ, MOTOR_PWM_RESOLUTION);
  const bool motor_b_rpwm_ready =
      ledcAttach(MOTOR_B_RPWM, MOTOR_PWM_FREQ, MOTOR_PWM_RESOLUTION);
  const bool motor_b_lpwm_ready =
      ledcAttach(MOTOR_B_LPWM, MOTOR_PWM_FREQ, MOTOR_PWM_RESOLUTION);

  if (!motor_a_rpwm_ready || !motor_a_lpwm_ready ||
      !motor_b_rpwm_ready || !motor_b_lpwm_ready) {
    Serial.println("BTS7960 PWM initialization failed; motors remain stopped.");
    if (motor_a_rpwm_ready) {
      ledcWrite(MOTOR_A_RPWM, 0);
    }
    if (motor_a_lpwm_ready) {
      ledcWrite(MOTOR_A_LPWM, 0);
    }
    if (motor_b_rpwm_ready) {
      ledcWrite(MOTOR_B_RPWM, 0);
    }
    if (motor_b_lpwm_ready) {
      ledcWrite(MOTOR_B_LPWM, 0);
    }
    return false;
  }

  motor_driver_ready = true;
  last_command_time = millis();
  stop_motors();
  return true;
}

void stop_motors() {
  stop_motor_states();
  write_motor(MOTOR_A_RPWM, MOTOR_A_LPWM, 0, 0);
  write_motor(MOTOR_B_RPWM, MOTOR_B_LPWM, 0, 0);
}

void process_motor_serial() {
  while (Serial.available() > 0) {
    handle_command_byte(static_cast<char>(Serial.read()));
  }
}

void update_motors() {
  if (!motor_driver_ready) {
    return;
  }

  const unsigned long now = millis();
  if (now - last_command_time > MOTOR_COMMAND_TIMEOUT &&
      (motor_a_direction != 0 || motor_b_direction != 0)) {
    stop_motors();
  }

  if (motor_a_direction != previous_motor_a_direction) {
    motor_a_kick_end =
        motor_a_direction != 0 && motor_a_kick_pwm > motor_a_pwm
            ? now + kick_duration_ms
            : 0;
    previous_motor_a_direction = motor_a_direction;
  }

  if (motor_b_direction != previous_motor_b_direction) {
    motor_b_kick_end =
        motor_b_direction != 0 && motor_b_kick_pwm > motor_b_pwm
            ? now + kick_duration_ms
            : 0;
    previous_motor_b_direction = motor_b_direction;
  }

  const int motor_a_output =
      motor_a_direction != 0 && now < motor_a_kick_end
          ? motor_a_kick_pwm
          : motor_a_pwm;
  const int motor_b_output =
      motor_b_direction != 0 && now < motor_b_kick_end
          ? motor_b_kick_pwm
          : motor_b_pwm;

  write_motor(MOTOR_A_RPWM, MOTOR_A_LPWM, motor_a_direction, motor_a_output);
  write_motor(MOTOR_B_RPWM, MOTOR_B_LPWM, motor_b_direction, motor_b_output);
}
