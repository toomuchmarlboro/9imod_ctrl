/* This file sets up MCPWM0 for 4 servos.
 * It writes the hardware registers directly.
 * See docs/servo_pwm.md for the channel-to-GPIO map and the clock math. */
#include "servo_pwm.h"

#include <stdint.h>

#include "soc/mcpwm_struct.h"
#include "soc/gpio_struct.h"
#include "soc/io_mux_struct.h"
#include "soc/io_mux_reg.h"
#include "soc/gpio_sig_map.h"
#include "soc/hp_sys_clkrst_struct.h"

#define GEN_ACT_LOW     1        // MCPWM generator action: force low
#define GEN_ACT_HIGH    2        // MCPWM generator action: force high

static const int SERVO_GPIO[NUM_SERVOS] = { 20, 21, 22, 23 };
static const uint32_t SERVO_OUT_SIG[NUM_SERVOS] = {
    PWM0_CH0_A_PAD_OUT_IDX, PWM0_CH0_B_PAD_OUT_IDX,
    PWM0_CH1_A_PAD_OUT_IDX, PWM0_CH1_B_PAD_OUT_IDX,
};

/* ch/2 picks the timer+operator, ch%2 picks generator A or B (and its
 * own dedicated comparator, so the two fins on one timer are independent). */
void servo_pwm_set_pulse(int ch, int us)
{
    uint32_t op = (uint32_t)ch / 2;
    uint32_t ts = (uint32_t)ch % 2;
    MCPWM0.operators[op].timestamp[ts].cmpr = (uint32_t)us;
}

void servo_pwm_init(void)
{
    /* Clock on, peripheral out of reset, group clock = 40 MHz XTAL / 40 = 1 MHz
     * (1 tick = 1 us), so timer period and pulse widths are plain microseconds. */
    HP_SYS_CLKRST.soc_clk_ctrl2.reg_mcpwm0_apb_clk_en = 1;
    HP_SYS_CLKRST.hp_rst_en1.reg_rst_en_pwm0 = 1;
    HP_SYS_CLKRST.hp_rst_en1.reg_rst_en_pwm0 = 0;
    HP_SYS_CLKRST.peri_clk_ctrl20.reg_mcpwm0_clk_src_sel = 0;   // 0 = XTAL
    HP_SYS_CLKRST.peri_clk_ctrl20.reg_mcpwm0_clk_div_num = 39;  // /40
    HP_SYS_CLKRST.peri_clk_ctrl20.reg_mcpwm0_clk_en = 1;

    /* Timer0 drives fins 0-1, timer1 drives fins 2-3; both free-running,
     * counting up, 20000 us period (50 Hz). */
    for (int t = 0; t < 2; t++) {
        MCPWM0.timer[t].timer_cfg0.timer_prescale = 0;
        MCPWM0.timer[t].timer_cfg0.timer_period = SERVO_PERIOD_US - 1;
        MCPWM0.timer[t].timer_cfg0.timer_period_upmethod = 0;   // apply immediately
        MCPWM0.timer[t].timer_cfg1.timer_mod = 1;               // count up
        MCPWM0.timer[t].timer_cfg1.timer_start = 2;             // run continuously
    }
    MCPWM0.operator_timersel.operator0_timersel = 0;   // operator0 <- timer0
    MCPWM0.operator_timersel.operator1_timersel = 1;   // operator1 <- timer1

    for (int ch = 0; ch < NUM_SERVOS; ch++) {
        int op = ch / 2;
        int gen = ch % 2;

        MCPWM0.operators[op].gen_stmp_cfg.cmpr_a_upmethod = 0;  // apply compares immediately
        MCPWM0.operators[op].gen_stmp_cfg.cmpr_b_upmethod = 0;
        MCPWM0.operators[op].gen_cfg0.gen_cfg_upmethod = 0;     // apply gen actions immediately

        MCPWM0.operators[op].generator[gen].gen_utez = GEN_ACT_HIGH;  // high at period start
        if (gen == 0) {
            MCPWM0.operators[op].generator[gen].gen_utea = GEN_ACT_LOW;  // low at its own compare
        } else {
            MCPWM0.operators[op].generator[gen].gen_uteb = GEN_ACT_LOW;
        }
        MCPWM0.operators[op].timestamp[gen].cmpr = 0;   // no pulses until ARM

        IO_MUX.gpio[SERVO_GPIO[ch]].mcu_sel = PIN_FUNC_GPIO;
        GPIO.func_out_sel_cfg[SERVO_GPIO[ch]].out_sel = SERVO_OUT_SIG[ch];
        GPIO.func_out_sel_cfg[SERVO_GPIO[ch]].oen_sel = 0;
        GPIO.enable_w1ts.enable_w1ts = 1u << SERVO_GPIO[ch];
    }
}
