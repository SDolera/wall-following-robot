#include <avr/io.h>
#include <avr/interrupt.h>
#include <stdint.h>
#include <util/delay.h>
#include <stdbool.h>
#include <stdio.h>   // if using printf
#include "motors.h"
#include "ultrasonic.h"

static volatile uint32_t g_millis = 0; // increments every 1 ms

static const double originalSpeed       = 0.30;
static const double distanceThreshold   = 8.0;
static double       percentSpeed        = 0.30;
static double       percentSpeed_left   = 0.30;

static bool firstWall  = false;  // not strictly used
static bool secondWall = false;  // not strictly used

// We'll store the last time we switched logic
static uint32_t t = 0;

void initTimer0(void)
{
    // Clear Timer/Counter Control Registers
    TCCR0A = 0;
    TCCR0B = 0;
    TCNT0  = 0;

    // CTC mode: OCR0A = top
    // For 16 MHz clock and prescaler 64 => 16MHz/64 = 250kHz (4us per tick).
    // We want 1ms => 250 ticks => OCR0A = 249 (counts 0..249 = 250).
    OCR0A = 249;
    TCCR0A |= (1 << WGM01);             // CTC mode
    TCCR0B |= (1 << CS01) | (1 << CS00) // prescaler = 64
           | 0;                         // no other bits

    // Enable Output Compare Match A Interrupt
    TIMSK0 |= (1 << OCIE0A);
}

ISR(TIMER0_COMPA_vect)
{
    g_millis++; // increment every 1 ms
}

uint32_t getMillis(void)
{
    uint32_t ms;
    // Temporarily disable interrupts to ensure atomic read
    cli();
    ms = g_millis;
    sei();
    return ms;
}

static void old_maneuver_right(void)
{
    // forward
    setMotorSpeed(MOTOR_RIGHT, percentSpeed, FORWARD);
    setMotorSpeed(MOTOR_LEFT,  percentSpeed, FORWARD);
    _delay_ms(300);

    // stop
    setMotorSpeed(MOTOR_RIGHT, 0, BACKWARD);
    setMotorSpeed(MOTOR_LEFT,  0, BACKWARD);
    _delay_ms(500);

    // turn Right
    setMotorSpeed(MOTOR_LEFT,  percentSpeed, FORWARD);
    setMotorSpeed(MOTOR_RIGHT, percentSpeed, BACKWARD);
    _delay_ms(300);

    // stop
    setMotorSpeed(MOTOR_LEFT,  0, FORWARD);
    setMotorSpeed(MOTOR_RIGHT, 0, FORWARD);
    _delay_ms(500);

    // forward
    setMotorSpeed(MOTOR_RIGHT, percentSpeed, FORWARD);
    setMotorSpeed(MOTOR_LEFT,  percentSpeed, FORWARD);
    _delay_ms(800);

    // stop
    setMotorSpeed(MOTOR_RIGHT, 0, BACKWARD);
    setMotorSpeed(MOTOR_LEFT,  0, BACKWARD);
    _delay_ms(500);
}


// ----------------------------------------------------------------------------
// Emulate the old Arduino "maneuver" functions
// ----------------------------------------------------------------------------
static void maneuver_right(void)
{
    // forward
    // setMotorSpeed(MOTOR_RIGHT, percentSpeed, FORWARD);
    // setMotorSpeed(MOTOR_LEFT,  percentSpeed, FORWARD);
    // _delay_ms(300);

    // stop
    // setMotorSpeed(MOTOR_RIGHT, 0, BACKWARD);
    // setMotorSpeed(MOTOR_LEFT,  0, BACKWARD);
    // _delay_ms(500);

    // turn Right
    setMotorSpeed(MOTOR_LEFT,  percentSpeed, FORWARD);
    setMotorSpeed(MOTOR_RIGHT, percentSpeed, BACKWARD);
    _delay_ms(300);

    // stop
    setMotorSpeed(MOTOR_LEFT,  0, FORWARD);
    setMotorSpeed(MOTOR_RIGHT, 0, FORWARD);
    _delay_ms(500);

    // forward
    setMotorSpeed(MOTOR_RIGHT, percentSpeed, FORWARD);
    setMotorSpeed(MOTOR_LEFT,  percentSpeed, FORWARD);
    _delay_ms(800);

    // stop
    setMotorSpeed(MOTOR_LEFT,  0, FORWARD);
    setMotorSpeed(MOTOR_RIGHT, 0, FORWARD);
    _delay_ms(500);

    // pivot left
    setMotorSpeed(MOTOR_LEFT,  percentSpeed, BACKWARD);
    setMotorSpeed(MOTOR_RIGHT, percentSpeed, FORWARD);
    _delay_ms(300);

    // stop
    setMotorSpeed(MOTOR_RIGHT, 0, BACKWARD);
    setMotorSpeed(MOTOR_LEFT,  0, BACKWARD);
    _delay_ms(500);
}

static void maneuver_small_distance(void)
{
    // Move backward
    setMotorSpeed(MOTOR_LEFT,  percentSpeed, BACKWARD);
    setMotorSpeed(MOTOR_RIGHT, percentSpeed, BACKWARD);
    _delay_ms(450);

    // stop
    setMotorSpeed(MOTOR_LEFT,  0, FORWARD);
    setMotorSpeed(MOTOR_RIGHT, 0, FORWARD);
    _delay_ms(50);

    // pivot right
    setMotorSpeed(MOTOR_LEFT,  percentSpeed, FORWARD);
    setMotorSpeed(MOTOR_RIGHT, percentSpeed, BACKWARD);
    _delay_ms(500);

    setMotorSpeed(MOTOR_RIGHT, 0, BACKWARD);
    setMotorSpeed(MOTOR_LEFT,  0, BACKWARD);
    _delay_ms(200);

    // Move backward again
    setMotorSpeed(MOTOR_LEFT,  percentSpeed, BACKWARD);
    setMotorSpeed(MOTOR_RIGHT, percentSpeed, BACKWARD);
    _delay_ms(450);

    setMotorSpeed(MOTOR_RIGHT, 0, BACKWARD);
    setMotorSpeed(MOTOR_LEFT,  0, BACKWARD);
    _delay_ms(200);

    // Another pivot left
    setMotorSpeed(MOTOR_LEFT,  percentSpeed + 0.4, BACKWARD);
    setMotorSpeed(MOTOR_RIGHT, percentSpeed + 0.4, FORWARD);
    _delay_ms(300);

    // stop
    setMotorSpeed(MOTOR_LEFT,  0, FORWARD);
    setMotorSpeed(MOTOR_RIGHT, 0, FORWARD);

    setMotorSpeed(MOTOR_RIGHT, 0, BACKWARD);
    setMotorSpeed(MOTOR_LEFT,  0, BACKWARD);
    _delay_ms(200);
}

static void maneuver_left(void)
{
    // stop
    setMotorSpeed(MOTOR_LEFT,  0, FORWARD);
    setMotorSpeed(MOTOR_RIGHT, 0, FORWARD);
    _delay_ms(50);

    // rotate left
    setMotorSpeed(MOTOR_LEFT,  percentSpeed_left + 0.4, BACKWARD);
    setMotorSpeed(MOTOR_RIGHT, percentSpeed_left + 0.4, FORWARD);
    _delay_ms(300);

    // stop
    setMotorSpeed(MOTOR_LEFT,  0, FORWARD);
    setMotorSpeed(MOTOR_RIGHT, 0, FORWARD);
}

int main(void)
{
    // 1) If using UART-based printf, initialize it:
    // initUART(9600);

    // 2) Initialize our millisecond timer
    initTimer0();       // sets up Timer0 for 1ms interrupts
    sei();              // enable global interrupts

    // 3) Setup everything (motors, ultrasonic, servo, LED)
    setupMotors();
    setupUltrasonic();
    setupServo();
    setupLed();

    // 4) Mark the starting time
    t = getMillis();

    while (1)
    {
        // Read distance to the RIGHT (servo presumably turned RIGHT)
        double d = proximityRead(SERVO_RIGHT);

        // If less than 1 second has passed
        if ((getMillis() - t) < 1000UL)
        {
            // follow the wall on the right
            followWall(percentSpeed, distanceThreshold, MOTOR_RIGHT);

            // If distance > 20 => do maneuver_right
            if (d > 12.0 && d <= 20.0) {
                maneuver_right();
            }

            if (d > 20.0) {
                old_maneuver_right();
            }

            // If distance < 5 => do maneuver_small_distance
            if (d < 5.0) {
                maneuver_small_distance();
            }
        }
        else
        {
            // STOP motors
            setMotorSpeed(MOTOR_LEFT,  0, FORWARD);
            setMotorSpeed(MOTOR_RIGHT, 0, FORWARD);

            // If there is a wall in front (CENTER)
            double frontDist = proximityRead(SERVO_CENTER);
            if (frontDist < distanceThreshold)
            {
                percentSpeed_left = originalSpeed;
                maneuver_left();
                // check right again (as in original code)
                proximityRead(SERVO_RIGHT);
            }

            // Move the servo to the right if no walls are found
            moveServo(SERVO_RIGHT);

            // Reset our 1-second timer
            t = getMillis();
        }

        // For debugging, print the distance
        // (Use printf or some other UART function if you have it)
        // printf("Distance = %f\n", d);

        _delay_ms(50);
    }

    // We never get here
    return 0;
}
