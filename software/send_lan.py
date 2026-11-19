import socket
import time
from typing import Dict, Tuple

import pygame

from data_source import get_data, get_motor_buttons


HOST = "192.168.42.177"
PORT = 8888
SEND_INTERVAL = 0.05

PWM_MAX = 180
HOLD_PWM = 255
PWM_STEP = 5
KICK_STEP = 5
DEFAULT_PWM = 80


def calculate_motor_commands(
    l1: bool,
    l2: bool,
    r1: bool,
    r2: bool,
    direction_pwm: Dict[str, int],
    last_direction1: int,
    last_direction2: int,
) -> Tuple[int, int, int, int]:
    motor1_direction = 0
    motor2_direction = 0
    pwm1 = direction_pwm["M1_OPEN"]
    pwm2 = direction_pwm["M2_OPEN"]

    if l1 and l2:
        motor1_direction = last_direction1
        pwm1 = HOLD_PWM
    elif l1:
        motor1_direction = 1
        pwm1 = direction_pwm["M1_OPEN"]
    elif l2:
        motor1_direction = -1
        pwm1 = direction_pwm["M1_CLOSE"]

    if r1 and r2:
        motor2_direction = last_direction2
        pwm2 = HOLD_PWM
    elif r1:
        motor2_direction = 1
        pwm2 = direction_pwm["M2_OPEN"]
    elif r2:
        motor2_direction = -1
        pwm2 = direction_pwm["M2_CLOSE"]

    return motor1_direction, motor2_direction, pwm1, pwm2


def build_packet(
    data: Tuple[int, ...],
    motor1_direction: int,
    motor2_direction: int,
    pwm1: int,
    pwm2: int,
    kick1: int,
    kick2: int,
    kick_duration: int,
) -> str:
    if len(data) < 8:
        raise ValueError("Joystick data must contain at least 8 fields.")

    fields = list(data[:8]) + [
        motor1_direction,
        motor2_direction,
        pwm1,
        pwm2,
        kick1,
        kick2,
        kick_duration,
    ]
    return ",".join(str(int(value)) for value in fields)


def draw_text(
    screen: pygame.Surface,
    font: pygame.font.Font,
    text: str,
    y: int,
    color: Tuple[int, int, int] = (255, 255, 255),
) -> None:
    screen.blit(font.render(text, True, color), (24, y))


def main() -> None:
    direction_pwm = {
        "M1_OPEN": DEFAULT_PWM,
        "M1_CLOSE": DEFAULT_PWM,
        "M2_OPEN": DEFAULT_PWM,
        "M2_CLOSE": DEFAULT_PWM,
    }
    kick1 = 110
    kick2 = 110
    kick_duration = 150

    pwm_keys = {
        pygame.K_1: ("M1_OPEN", -PWM_STEP),
        pygame.K_2: ("M1_OPEN", PWM_STEP),
        pygame.K_3: ("M1_CLOSE", -PWM_STEP),
        pygame.K_4: ("M1_CLOSE", PWM_STEP),
        pygame.K_5: ("M2_OPEN", -PWM_STEP),
        pygame.K_6: ("M2_OPEN", PWM_STEP),
        pygame.K_7: ("M2_CLOSE", -PWM_STEP),
        pygame.K_8: ("M2_CLOSE", PWM_STEP),
    }

    client = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    connected = False
    data = (1500, 1500, 1500, 1500, 1500, 1500, 0, 0)
    running = True
    last_direction1 = 0
    last_direction2 = 0
    motor1_direction = 0
    motor2_direction = 0
    pwm1 = DEFAULT_PWM
    pwm2 = DEFAULT_PWM
    l1 = l2 = r1 = r2 = False

    try:
        client.connect((HOST, PORT))
        connected = True

        screen = pygame.display.set_mode((760, 530))
        pygame.display.set_caption("ROV LAN Joystick Controller")
        font = pygame.font.SysFont("consolas", 18)
        clock = pygame.time.Clock()
        active_color = (80, 220, 100)
        inactive_color = (255, 255, 255)
        last_send = 0.0

        while running:
            for event in pygame.event.get():
                if event.type == pygame.QUIT:
                    running = False
                elif event.type == pygame.KEYDOWN:
                    if event.key == pygame.K_ESCAPE:
                        running = False
                    elif event.key in pwm_keys:
                        direction, delta = pwm_keys[event.key]
                        direction_pwm[direction] = max(
                            0,
                            min(PWM_MAX, direction_pwm[direction] + delta),
                        )
                    elif event.key == pygame.K_q:
                        kick1 = max(0, kick1 - KICK_STEP)
                    elif event.key == pygame.K_e:
                        kick1 = min(PWM_MAX, kick1 + KICK_STEP)
                    elif event.key == pygame.K_z:
                        kick2 = max(0, kick2 - KICK_STEP)
                    elif event.key == pygame.K_x:
                        kick2 = min(PWM_MAX, kick2 + KICK_STEP)
                    elif event.key == pygame.K_LEFTBRACKET:
                        kick_duration = max(0, kick_duration - 10)
                    elif event.key == pygame.K_RIGHTBRACKET:
                        kick_duration = min(500, kick_duration + 10)

            now = time.monotonic()
            if now - last_send >= SEND_INTERVAL:
                data = tuple(get_data())
                l1, l2, r1, r2 = get_motor_buttons()
                (
                    motor1_direction,
                    motor2_direction,
                    pwm1,
                    pwm2,
                ) = calculate_motor_commands(
                    l1,
                    l2,
                    r1,
                    r2,
                    direction_pwm,
                    last_direction1,
                    last_direction2,
                )
                if motor1_direction != 0:
                    last_direction1 = motor1_direction
                if motor2_direction != 0:
                    last_direction2 = motor2_direction

                packet = build_packet(
                    data,
                    motor1_direction,
                    motor2_direction,
                    pwm1,
                    pwm2,
                    kick1,
                    kick2,
                    kick_duration,
                )
                client.send(packet.encode("utf-8"))
                last_send = now

            screen.fill((30, 30, 40))
            draw_text(screen, font, "ROV LAN JOYSTICK CONTROLLER", 20)
            draw_text(screen, font, f"UDP TARGET: {HOST}:{PORT}", 50, active_color)
            draw_text(screen, font, "MOTOR MOVEMENT", 85)
            draw_text(
                screen, font, "L1: Motor 1 OPEN", 115,
                active_color if l1 else inactive_color,
            )
            draw_text(
                screen, font, "L2: Motor 1 CLOSE", 140,
                active_color if l2 else inactive_color,
            )
            draw_text(
                screen, font, "R1: Motor 2 OPEN", 165,
                active_color if r1 else inactive_color,
            )
            draw_text(
                screen, font, "R2: Motor 2 CLOSE", 190,
                active_color if r2 else inactive_color,
            )

            draw_text(
                screen, font,
                f"M1 OPEN:{direction_pwm['M1_OPEN']}  "
                f"M1 CLOSE:{direction_pwm['M1_CLOSE']}  "
                f"M2 OPEN:{direction_pwm['M2_OPEN']}  "
                f"M2 CLOSE:{direction_pwm['M2_CLOSE']}",
                225,
            )
            draw_text(screen, font, "1/2: M1 OPEN PWM -/+   3/4: M1 CLOSE -/+", 255)
            draw_text(screen, font, "5/6: M2 OPEN PWM -/+   7/8: M2 CLOSE -/+", 280)

            hold1 = (
                "ACTIVE"
                if l1 and l2 and motor1_direction
                else "WAITING FOR DIRECTION"
            )
            hold2 = (
                "ACTIVE"
                if r1 and r2 and motor2_direction
                else "WAITING FOR DIRECTION"
            )
            draw_text(
                screen, font, f"L1 + L2 HOLD: PWM 255 ({hold1})", 315,
                active_color if l1 and l2 and motor1_direction else inactive_color,
            )
            draw_text(
                screen, font, f"R1 + R2 HOLD: PWM 255 ({hold2})", 340,
                active_color if r1 and r2 and motor2_direction else inactive_color,
            )

            draw_text(screen, font, f"Kick PWM 1: {kick1} (Q / E)", 380)
            draw_text(screen, font, f"Kick PWM 2: {kick2} (Z / X)", 405)
            draw_text(
                screen, font,
                f"Kick Duration: {kick_duration} ms ([ / ])",
                430,
            )
            draw_text(screen, font, "Motor PWM range: 0-180; hold override: 255", 465)
            draw_text(screen, font, "ESC: Exit", 495)

            pygame.display.flip()
            clock.tick(60)
    finally:
        try:
            if connected:
                safe_data = (1500, 1500, 1500, 1500, 1500, 1500, data[6], data[7])
                stop_packet = build_packet(
                    safe_data, 0, 0, pwm1, pwm2, kick1, kick2, kick_duration
                )
                client.send(stop_packet.encode("utf-8"))
        finally:
            client.close()
            pygame.quit()


if __name__ == "__main__":
    main()
