@ ============================================================
@ detect.S - Leak detection core (Member A), GNU Assembler, Cortex-M4
@
@ What it does:
@   1. Stores the last 4 sensor samples in a ring buffer
@   2. Computes the moving average (sum / 4)
@   3. Applies hysteresis: wet at >= thr_high, dry at < thr_low,
@      in between it keeps the previous decision
@   4. Debounce: needs DEBOUNCE_N wet samples in a row
@   5. State machine: DRY -> WARNING -> LEAK -> ACKNOWLEDGED
@
@ Functions (ARM calling convention: args r0-r3, result r0):
@   void     detect_reset(void)
@   uint32_t detect_update(uint32_t sample)   returns new state
@   uint32_t detect_acknowledge(void)         returns new state
@   void     detect_set_threshold(uint32_t high)
@   uint32_t detect_get_state(void)
@   uint32_t detect_get_average(void)
@ ============================================================

    .syntax unified
    .cpu cortex-m4
    .thumb

    .equ STATE_DRY,     0
    .equ STATE_WARNING, 1
    .equ STATE_LEAK,    2
    .equ STATE_ACK,     3
    .equ DEBOUNCE_N,    5          @ wet samples in a row needed for LEAK

@ ---------- variables (RAM) ----------
    .data
    .align 2
samples:     .word 0, 0, 0, 0      @ ring buffer of last 4 samples
sample_idx:  .word 0               @ next slot to overwrite (0-3)
wet_flag:    .word 0               @ 1 = currently considered wet
wet_count:   .word 0               @ consecutive wet samples
cur_state:   .word 0
cur_avg:     .word 0
thr_high:    .word 2000            @ go wet at or above this
thr_low:     .word 1500            @ go dry below this

    .text

@ ------------------------------------------------------------
@ detect_reset: clear all history and return to DRY
@ ------------------------------------------------------------
    .global detect_reset
    .thumb_func
detect_reset:
    movs r2, #0
    ldr  r1, =samples
    str  r2, [r1]
    str  r2, [r1, #4]
    str  r2, [r1, #8]
    str  r2, [r1, #12]
    ldr  r1, =sample_idx
    str  r2, [r1]
    ldr  r1, =wet_flag
    str  r2, [r1]
    ldr  r1, =wet_count
    str  r2, [r1]
    ldr  r1, =cur_state
    str  r2, [r1]
    ldr  r1, =cur_avg
    str  r2, [r1]
    bx   lr

@ ------------------------------------------------------------
@ detect_update: r0 = new raw sample, returns state in r0
@ ------------------------------------------------------------
    .global detect_update
    .thumb_func
detect_update:
    push {r4-r6, lr}

    @ --- 1. put the sample in the ring buffer ---
    ldr  r1, =sample_idx
    ldr  r2, [r1]                  @ r2 = index
    ldr  r3, =samples
    str  r0, [r3, r2, lsl #2]      @ samples[index] = sample
    adds r2, r2, #1
    ands r2, r2, #3                @ wrap 4 -> 0
    str  r2, [r1]

    @ --- 2. moving average of 4 samples ---
    ldr  r0, [r3]
    ldr  r4, [r3, #4]
    adds r0, r0, r4
    ldr  r4, [r3, #8]
    adds r0, r0, r4
    ldr  r4, [r3, #12]
    adds r0, r0, r4
    lsrs r0, r0, #2                @ divide by 4
    ldr  r1, =cur_avg
    str  r0, [r1]

    @ --- 3. hysteresis: result in r4 (1 = wet, 0 = dry) ---
    ldr  r1, =thr_high
    ldr  r1, [r1]
    cmp  r0, r1
    bhs  du_wet                    @ avg >= high -> wet
    ldr  r1, =thr_low
    ldr  r1, [r1]
    cmp  r0, r1
    blo  du_dry                    @ avg < low -> dry
    ldr  r1, =wet_flag             @ in between: keep old decision
    ldr  r4, [r1]
    b    du_store
du_wet:
    movs r4, #1
    b    du_store
du_dry:
    movs r4, #0
du_store:
    ldr  r1, =wet_flag
    str  r4, [r1]

    @ --- 4. debounce counter (r5) ---
    ldr  r1, =wet_count
    ldr  r5, [r1]
    cmp  r4, #0
    beq  du_clear
    adds r5, r5, #1
    cmp  r5, #DEBOUNCE_N
    ble  du_save
    movs r5, #DEBOUNCE_N           @ cap the counter
    b    du_save
du_clear:
    movs r5, #0
du_save:
    str  r5, [r1]

    @ --- 5. state machine (state in r6) ---
    ldr  r1, =cur_state
    ldr  r6, [r1]
    cmp  r4, #0
    bne  du_is_wet
    movs r6, #STATE_DRY            @ dry again: any state goes back to DRY
    b    du_done
du_is_wet:
    cmp  r6, #STATE_DRY
    bne  du_chk_warn
    movs r6, #STATE_WARNING        @ first wet sample
    b    du_done
du_chk_warn:
    cmp  r6, #STATE_WARNING
    bne  du_done                   @ LEAK / ACK stay as they are
    cmp  r5, #DEBOUNCE_N
    blt  du_done                   @ not enough wet samples yet
    movs r6, #STATE_LEAK           @ debounce satisfied -> LEAK
du_done:
    str  r6, [r1]
    mov  r0, r6
    pop  {r4-r6, pc}

@ ------------------------------------------------------------
@ detect_acknowledge: LEAK -> ACKNOWLEDGED (button ISR flag)
@ returns the current state in r0
@ ------------------------------------------------------------
    .global detect_acknowledge
    .thumb_func
detect_acknowledge:
    ldr  r1, =cur_state
    ldr  r0, [r1]
    cmp  r0, #STATE_LEAK
    bne  ack_done
    movs r0, #STATE_ACK
    str  r0, [r1]
ack_done:
    bx   lr

@ ------------------------------------------------------------
@ detect_set_threshold: r0 = high threshold
@ low threshold = high - high/4 (hysteresis band is 25%)
@ ------------------------------------------------------------
    .global detect_set_threshold
    .thumb_func
detect_set_threshold:
    ldr  r1, =thr_high
    str  r0, [r1]
    lsrs r2, r0, #2
    subs r2, r0, r2
    ldr  r1, =thr_low
    str  r2, [r1]
    bx   lr

@ ------------------------------------------------------------
@ getters
@ ------------------------------------------------------------
    .global detect_get_state
    .thumb_func
detect_get_state:
    ldr  r1, =cur_state
    ldr  r0, [r1]
    bx   lr

    .global detect_get_average
    .thumb_func
detect_get_average:
    ldr  r1, =cur_avg
    ldr  r0, [r1]
    bx   lr

    .end
