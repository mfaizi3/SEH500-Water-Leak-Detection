/*
 * Copyright 2016-2026 NXP
 * All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

/**
 * @file    SEH500-Assignment-Group-7.c
 * @brief   Application entry point.
 */

#include <stdio.h>
#include "board.h"
#include "peripherals.h"
#include "pin_mux.h"
#include "clock_config.h"
#include "fsl_debug_console.h"
#include "fsl_adc16.h"


void setup();
void func_led_on();
void func_led_off();
int read_sensor(void);
int update_alarm(int sensor, int alarm, int button);
int process_command(char command);
int read_adc_raw(void);
int detect_water(int adc_value, volatile int *wet_count);


// Global Variables

volatile int sensor = 0;
volatile int simulated_sensor = 0;
volatile int alarm = 0;
volatile int button_pressed = 0;
volatile int adc_value = 0;
volatile int wet_count = 0;

// 0 Simulation - 1 Physical sensor
volatile int sensor_mode = 0;

int read_sensor(void)
{
	return simulated_sensor;
}

// Function for physical sensor
int read_adc_raw(void)
{
    adc16_channel_config_t channelConfig;

    // Select ADC0 channel 12 (A0 / PTB2)
    channelConfig.channelNumber = 12;
    channelConfig.enableInterruptOnConversionCompleted = false;

    // Start ADC conversion on group 0
    ADC16_SetChannelConfig(ADC0, 0, &channelConfig);

    // Wait until the ADC conversion is complete
    while (!(ADC16_GetChannelStatusFlags(ADC0, 0) & kADC16_ChannelConversionDoneFlag))
    {
    }
    // Return the measured ADC value
    return ADC16_GetChannelConversionValue(ADC0, 0);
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
    simulated_sensor = 0;

    func_led_off();

    char command;

    // Begin sensor reading

    PRINTF("Water Leak Detection System Started\r\n");

    int previous_alarm = 0;

    while(1)
    {
    	// Check if a command was received
        if (DbgConsole_TryGetchar(&command) == kStatus_Success)
        {
            // Assembly identifies the command
            int result = process_command(command);

            if (result == 1)
            {
                if (sensor_mode == 0)
                {
                    simulated_sensor = 1;
                    PRINTF("Simulation mode: Changed to WET\r\n");
                }
                else
                {
                    PRINTF("Cannot use W in physical mode\r\n");
                }
            }
            else if (result == 2)
            {
                if (sensor_mode == 0)
                {
                    simulated_sensor = 0;
                    PRINTF("Simulation mode: Changed to DRY\r\n");
                }
                else
                {
                    PRINTF("Cannot use D in physical mode\r\n");
                }
            }
            else if (result == 3)
            {
                PRINTF("Mode: %s\r\n", sensor_mode == 0 ? "Simulation" : "Physical");

                PRINTF("Sensor: %d, Alarm: %d\r\n", sensor, alarm);

                PRINTF("ADC Reading: %d\r\n", read_adc_raw());
            }
            else if (result == 4) // R = Physical Mode
            {
            	sensor_mode = 1;
            	alarm = 0;
            	previous_alarm = 0;
            	button_pressed = 0;
            	wet_count = 0;

                PRINTF("Physical sensor mode selected. Alarm reset.\r\n");
            }
            else if (result == 5) // M = Simulation
            {
            	sensor_mode = 0;
            	alarm = 0;
            	previous_alarm = 0;
            	button_pressed = 0;
            	simulated_sensor = 0;
            	wet_count = 0;

                PRINTF("Simulation mode selected. Alarm reset.\r\n");
            }
        }

        // Read sensor based on selected mode
        if (sensor_mode == 0)
        {
            // Simulated mode
            sensor = read_sensor();
        }
        else
        {
            // Physical sensor mode
            adc_value = read_adc_raw();
            sensor = detect_water(adc_value, &wet_count);
        }

    	// Capture button pressed
    	int button = button_pressed;
    	button_pressed = 0;

    	//Assembly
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

    	// Serial Warning When Alarm changes
    	if (alarm != previous_alarm)
    	{
    		if (alarm == 1)
    		{
    			PRINTF("Warning: Water leak detected!\r\n");
    		}
    		else
    		{
    			PRINTF("Alarm acknowledge. System normal.\r\n");
    		}

    		previous_alarm = alarm;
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
