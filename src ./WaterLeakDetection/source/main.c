/*
 * main.c - Water Leak Detection, Member A (Morsal Faizi)
 *
 * Board: FRDM-K64F
 *   LEDs (active-low): Red PTB22, Green PTE26, Blue PTB21
 *   SW2 button (active-low, external pull-up): PTC6
 *
 * LED meaning:
 *   DRY          -> green
 *   WARNING      -> blue
 *   LEAK         -> red, blinking
 *   ACKNOWLEDGED -> red, solid (alarm muted by button)
 */

#include <stdint.h>
#include "board.h"
#include "peripherals.h"
#include "pin_mux.h"
#include "clock_config.h"
#include "MK64F12.h"
#include "fsl_gpio.h"
#include "fsl_port.h"
#include "fsl_clock.h"

/* ---------- assembly functions (detect.S) ---------- */
extern void     detect_reset(void);
extern uint32_t detect_update(uint32_t sample);
extern uint32_t detect_acknowledge(void);
extern void     detect_set_threshold(uint32_t high);
extern uint32_t detect_get_state(void);
extern uint32_t detect_get_average(void);

#define STATE_DRY      0U
#define STATE_WARNING  1U
#define STATE_LEAK     2U
#define STATE_ACK      3U

#define SAMPLE_MS      100U   /* detection runs every 100 ms */
#define BLINK_MS       250U   /* red LED toggles every 250 ms in LEAK */
#define BUTTON_PIN     6U     /* PTC6 = SW2 */

/* ---------- shared with Member B (UART/commands) ---------- */
/* B's command parser writes this: WET -> e.g. 3000, DRY -> 0 */
volatile uint32_t g_sim_value = 0U;
/* B can set this to 1 when the real sensor/ADC is ready */
volatile uint32_t g_use_real_sensor = 0U;

/* ---------- interrupt flags / time ---------- */
volatile uint8_t  g_button_pressed = 0U;  /* set in ISR, used in main */
volatile uint32_t g_ms = 0U;              /* millisecond tick */

/* ---------- LED module ---------- */
typedef enum { LED_OFF, LED_RED, LED_GREEN, LED_BLUE } led_color_t;

/* Enable clocks, set the 3 LED pins as outputs, start with all OFF (1 = off). */
static void led_init(void)
{
    gpio_pin_config_t cfg = { kGPIO_DigitalOutput, 1U };

    CLOCK_EnableClock(kCLOCK_PortB);
    CLOCK_EnableClock(kCLOCK_PortE);

    PORT_SetPinMux(PORTB, 22U, kPORT_MuxAsGpio);
    PORT_SetPinMux(PORTE, 26U, kPORT_MuxAsGpio);
    PORT_SetPinMux(PORTB, 21U, kPORT_MuxAsGpio);

    GPIO_PinInit(GPIOB, 22U, &cfg);
    GPIO_PinInit(GPIOE, 26U, &cfg);
    GPIO_PinInit(GPIOB, 21U, &cfg);
}

/* Show one colour: turn all off first, then turn on the requested one (0 = on). */
static void led_set(led_color_t color)
{
    GPIO_PinWrite(GPIOB, 22U, 1U);
    GPIO_PinWrite(GPIOE, 26U, 1U);
    GPIO_PinWrite(GPIOB, 21U, 1U);

    switch (color)
    {
        case LED_RED:   GPIO_PinWrite(GPIOB, 22U, 0U); break;
        case LED_GREEN: GPIO_PinWrite(GPIOE, 26U, 0U); break;
        case LED_BLUE:  GPIO_PinWrite(GPIOB, 21U, 0U); break;
        default: break;
    }
}

/* ---------- button interrupt ---------- */
/* SW2 on PTC6: interrupt on falling edge (press). */
static void button_init(void)
{
    gpio_pin_config_t cfg = { kGPIO_DigitalInput, 0U };

    CLOCK_EnableClock(kCLOCK_PortC);
    PORT_SetPinMux(PORTC, BUTTON_PIN, kPORT_MuxAsGpio);
    GPIO_PinInit(GPIOC, BUTTON_PIN, &cfg);
    PORT_SetPinInterruptConfig(PORTC, BUTTON_PIN, kPORT_InterruptFallingEdge);
    EnableIRQ(PORTC_IRQn);
}

/* ISR: keep it short. Clear the flag, then tell main() the button was pressed. */
void PORTC_IRQHandler(void)
{
    PORTC->ISFR = (1U << BUTTON_PIN);   /* write 1 to clear the interrupt flag */
    g_button_pressed = 1U;
}

/* ---------- 1 ms system tick (for timing and blinking) ---------- */
void SysTick_Handler(void)
{
    g_ms++;
}

/* ---------- sensor input ---------- */
/* Simulated for now. Member B will add the real ADC read here. */
static uint32_t sensor_read(void)
{
    if (g_use_real_sensor)
    {
        /* TODO (Member B): return adc_read(); */
        return g_sim_value;
    }
    return g_sim_value;
}

int main(void)
{
    uint32_t state = STATE_DRY;
    uint32_t lastSample = 0U;
    uint32_t lastBlink = 0U;
    uint8_t  blinkOn = 0U;

    BOARD_InitBootPins();
    BOARD_InitBootClocks();
    BOARD_InitBootPeripherals();

    led_init();
    button_init();
    SysTick_Config(SystemCoreClock / 1000U);   /* interrupt every 1 ms */

    detect_reset();
    detect_set_threshold(2000U);               /* high = 2000, low = 1500 */


    while (1)
    {
        /* Button pressed: mute the alarm (only has an effect in LEAK) */
        if (g_button_pressed)
        {
            g_button_pressed = 0U;
            state = detect_acknowledge();
        }

        /* Run detection every SAMPLE_MS */
        if ((g_ms - lastSample) >= SAMPLE_MS)
        {
            lastSample = g_ms;
            state = detect_update(sensor_read());
        }

        /* Drive the LED from the state */
        switch (state)
        {
            case STATE_DRY:     led_set(LED_GREEN); break;
            case STATE_WARNING: led_set(LED_BLUE);  break;
            case STATE_LEAK:
                if ((g_ms - lastBlink) >= BLINK_MS)
                {
                    lastBlink = g_ms;
                    blinkOn ^= 1U;
                }
                led_set(blinkOn ? LED_RED : LED_OFF);
                break;
            case STATE_ACK:     led_set(LED_RED);   break;
            default:            led_set(LED_OFF);   break;
        }
    }
}
