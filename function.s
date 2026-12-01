.syntax unified
.thumb

.global setup
.global update_alarm
.global func_led_on
.global func_led_off
.global process_command
.global detect_water

setup:

    ldr r1, =0x40048038     @ Enable Port B System Clock Gate Control Register 5 (SIM_SCGC5)
    ldr r0, [r1]            @ read current register value
    orr r0, r0, #(1<<10)    @ enable clock for port B (bit 10) Red + Blue
    @orr r0, r0, #(1<<13)    @ enable clock for port E (bit 13) Green

    @ orr r0, r0, #(1<<11)  @ For K66, red LED is at port C (bit 11)
    str r0, [r1]            @ apply the new settings

	@ Red LED
    @ldr r1, =0x4004A058     @ PTB22 Pin Control Register (PORTB_PCR22)
    @mov r0, #0x00000100     @ set pin to GPIO mode
    @str r0, [r1]            @ apply the new settings

	@ Blue LED Configuration
    ldr r1, =0x4004A054     @ PTB21 Pin Control Register (PORTB_PCR21)
    mov r0, #0x00000100     @ set pin to GPIO mode
    str r0, [r1]            @ apply the new settings

    @ Green LED
    ldr r1, =0x4004D068     @ PTE26 Pin Control Register (PORTE_PCR26)
    mov r0, #0x00000100     @ set pin to GPIO mode
    str r0, [r1]            @ apply the new settings

    @ PDOR to Control the output High/Low
    @ Initial Off from func off for all ports (Red+Blue)
    ldr r1, =0x400FF040     @ GPIOB Port Data Output Register (GPIOB_PDOR)
    ldr r0, [r1]            @ read the current value sotred
    @orr r0, r0, #(1<<22)    @ Set PTB22 High (Red off)
    orr r0, r0, #(1<<21)    @ Set PTB21 High (Blue off)
    str r0, [r1]            @ apply the new settings

    @ Makeing sure all LED are off before the program starts
    @ we couldnt use mov r0 #1<<21 and mov r0 #1<<22 because the red and blue both share same port

    @ Initial Off from func off for all ports (Green)
    ldr r1, =0x400FF100     @ GPIOE Port Data Output Register (GPIOE_PDOR)
    ldr r0, [r1]            @ read the current value sotred
    orr r0, r0, #(1<<26)    @ Set PTE26 High (Green off)
    str r0, [r1]            @ apply the new settings

	@ PDDR to control input/output direction
	@ input/Output setting Port B (Red + Blue) set to output

	ldr r1, =0x400FF054     @ GPIOB Port Data Output Register (GPIOB_PDDR)
    ldr r0, [r1]            @ read the current value sotred
    @orr r0, r0, #(1<<22)    @ Red pin  = Output
    orr r0, r0, #(1<<21)    @ Blue pin = Output
    str r0, [r1]            @ apply the new settings

	@ input/Output setting Port E (Green) set to output

	ldr r1, =0x400FF114     @ GPIOE Port Data Output Register (GPIOE_PDDR)
    ldr r0, [r1]            @ read the current value sotred
    orr r0, r0, #(1<<26)    @ Green pin  = Output
    str r0, [r1]            @ apply the new settings

    bx  lr

.type func_led_on, %function    @ set to function type


update_alarm:

    @ Compare sensor

    cmp r0, #1
    beq water_detected

    @ Check button acknowledgment

    @ Update and return alarm state

    cmp r2, #1
    bne alarm_done

    mov r1, #0
    b alarm_done

water_detected:

    @ Compare sensor

    mov r1, #1

alarm_done:

    @ Compare sensor

    mov r0, r1

    bx lr

process_command:

    @ Command serial input

    cmp r0, #'W'
    beq command_wet

    cmp r0, #'w'
    beq command_wet

    cmp r0, #'D'
    beq command_dry

    cmp r0, #'d'
    beq command_dry

    cmp r0, #'S'
    beq command_status

    cmp r0, #'s'
    beq command_status

    cmp r0, #'R'
    beq command_real

    cmp r0, #'r'
    beq command_real

    cmp r0, #'M'
    beq command_simulation

    cmp r0, #'m'
    beq command_simulation

    // To handle invalid inputs or commands
    mov r0, #0
    bx lr

command_wet:

    mov r0, #1
    bx lr

command_dry:

    mov r0, #2
    bx lr

command_status:

    mov r0, #3
    bx lr

command_real:

    mov r0, #4
    bx lr

command_simulation:

    mov r0, #5
    bx lr

detect_water:

	@ R0 = ADC value
	@ R1 = address of wet_count
	@ Return 0 = (Dry) , 1 = (Wet)

	ldr r2, =700
	cmp r0, r2
	bge reading_wet

	@ Reading Below threshold: reset counter
	mov r2, #0
	str r2, [r1]
	mov r0, #0
	bx lr

reading_wet:

	@ Load current consecutive wet count
	ldr r2, [r1]

	@ if already 3, keep it at 3
	cmp r2, #3
	bge confirmed_wet

	@ Increase the consecutive wet count
	add r2, r2, #1
	str r2, [r1]

	@ Check Whether reached 3 pass threshold
	cmp r2, #3
	bge confirmed_wet

	@ Not enough consectuive readings yet
	mov r0, #0
	bx lr

confirmed_wet:

	mov r0, #1
	bx lr

//sensor_wet:

//	mov r0, #1
//	bx lr

func_led_on:

    @ Write to GPIO registers

    ldr r1, =0x400FF040     @ GPIOB Port Data Output Register (GPIOB_PDOR)
    ldr r0, [r1]            @ read the current value sotred

    bic r0, r0, #(1<<21)    @ Set PTB21 (bit21) Low (Blue LED On)
    str r0, [r1]            @ apply settings

    ldr r1, =0x400FF100     @ GPIOE Port Data Output Register (GPIOE_PDOR)
    ldr r0, [r1]            @ read the current value sotred

    bic r0, r0, #(1<<26)    @ Set PTC26 (bit26) Low (Green LED On)
    str r0, [r1]            @ apply settings

    bx  lr

func_led_off:

    @ Write to GPIO registers

    ldr r1, =0x400FF040     @ GPIOB Port Data Output Register (GPIOB_PDOR)
    ldr r0, [r1]            @ read the current value sotred
    @orr r0, r0, #(1<<22)    @ Set PTB22 High (Red off)
    orr r0, r0, #(1<<21)    @ Set PTB21 High (Blue off)
    str r0, [r1]            @ apply settings

    ldr r1, =0x400FF100     @ GPIOE Port Data Output Register (GPIOE_PDOR)
    ldr r0, [r1]            @ read the current value sotred
    orr r0, r0, #(1<<26)    @ Set PTE26 High (Green off)
    str r0, [r1]            @ apply settings

    bx  lr
