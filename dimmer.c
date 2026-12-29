// A light with a dimmer: the knob says how bright, and the button makes it
// breathe by itself. Nothing here waits by counting: a timer makes the PWM,
// another one wakes the chip up 244 times a second, and the button interrupts.
//
//   A0   potentiometer
//   2    button, to ground
//   9    LED
//
// avr-gcc -mmcu=atmega328p -DF_CPU=16000000UL -Os -o dimmer.elf dimmer.c
// avr-objcopy -O ihex dimmer.elf dimmer.hex

#include <avr/interrupt.h>
#include <avr/io.h>
#include <avr/sleep.h>

static volatile unsigned char ticked, breathing;
// A button bounces: after a press, the ticks for which it is not heard.
static volatile unsigned char deaf;

// Timer 2 went around: 4 ms have passed.
ISR(TIMER2_OVF_vect) {
    ticked = 1;
    if (deaf) deaf--;
}

// The button went down.
ISR(INT0_vect) {
    if (deaf) return;
    breathing ^= 1;
    deaf = 12;
}

static unsigned read(unsigned char pin) {
    ADMUX = 1 << REFS0 | pin;
    ADCSRA |= 1 << ADSC;
    while (ADCSRA & 1 << ADSC);
    return ADC;
}

int main(void) {
    DDRB = 1 << PB1;
    PORTD = 1 << PD2;
    ADCSRA = 1 << ADEN | 7;

    // Timer 1 on pin 9: phase correct PWM of 8 bits, 490 times a second, as
    // analogWrite does. OCR1A, of 255, is how long of each it stays on.
    TCCR1A = 1 << COM1A1 | 1 << WGM10;
    TCCR1B = 1 << CS11 | 1 << CS10;

    // Timer 2 counts to 256 every 4 ms and says so.
    TCCR2B = 1 << CS22 | 1 << CS21;
    TIMSK2 = 1 << TOIE2;

    // The button, when it goes down.
    EICRA = 1 << ISC01;
    EIMSK = 1 << INT0;
    sei();

    unsigned char level = 0;
    signed char way = 1;
    for (;;) {
        // Asleep until something interrupts.
        sleep_mode();
        if (!ticked) continue;
        ticked = 0;

        if (breathing) {
            // Up and down, a step at a time: two seconds each breath.
            level += way;
            if (level == 0 || level == 255) way = -way;
        } else {
            level = read(0) >> 2;
            way = level == 255 ? -1 : 1;
        }
        OCR1A = level;
    }
}
