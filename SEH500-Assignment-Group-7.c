/*
 * Copyright 2016-2026 NXP
 * All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

/**
 * @file    SEH500-Lab-7.c
 * @brief   Application entry point.
 */

#include <stdio.h>
#include "board.h"
#include "peripherals.h"
#include "pin_mux.h"
#include "clock_config.h"
#include "fsl_debug_console.h"

void setup();
void func_led_on();
void func_led_off();
int read_sensor(void);
int update_alarm(int sensor, int alarm, int button);

// Global Variables

volatile int sensor = 0;
volatile int simulated_sensor = 1;
volatile int alarm = 0;
volatile int button_pressed = 0;

int read_sensor(void)
{
	return simulated_sensor;
}

int main(void) {

    /* Init board hardware. */
    BOARD_InitBootPins();
    BOARD_InitBootClocks();
    BOARD_InitBootPeripherals();

#ifndef BOARD_INIT_DEBUG_CONSOLE_PERIPHERAL
    /* Init FSL debug console. */
    BOARD_InitDebugConsole();
#endif

    // Seting the initial state as off before loop begins

    setup();

    sensor = 0;
    alarm = 0;
    button_pressed = 0;
    // simulated_sensor = 0;

    func_led_off();

    // Begin sensor reading

    while(1)
    {
    	// Read the sensror
    	sensor = read_sensor();

    	// Capture button pressed
    	int button = button_pressed;
    	button_pressed = 0;

    	//Assembely
    	alarm = update_alarm(sensor, alarm, button);

    	// LED control
    	if (alarm == 1)
    	{
    		func_led_on();
    	}
    	else
    	{
    		func_led_off();
    	}

        /* 'Dummy' NOP to allow source level single stepping of
            tight while() loop */
        __asm volatile ("nop");
    }
    return 0 ;
}

void SW2_GPIOC_IRQHANDLER(void) //Interrupt Service Routine for SW2
{
    // clear interrupt flag set by button SW2 connected to pin PTC6
    GPIO_PortClearInterruptFlags(GPIOC, 1U << 6U);

    // Infrom the main loop that button is pressed to reset the alarm
    button_pressed = 1;
}
