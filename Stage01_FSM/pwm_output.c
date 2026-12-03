#include "pwm_output.h"
#include "device.h"
#include "driverlib.h"

#define PWM_FREQUENCY_HZ 2000UL
#define PERIOD_TICKS ((DEVICE_SYSCLK_FREQ / 2UL) / PWM_FREQUENCY_HZ)
#define PULSE_START_TICK 16U

void pwmOutputInit(void)
{
    GPIO_writePin(0U, 0U);
    GPIO_setDirectionMode(0U, GPIO_DIR_MODE_OUT);
    GPIO_setPadConfig(0U, GPIO_PIN_TYPE_STD);
    GPIO_setPinConfig(GPIO_0_GPIO0);

    SysCtl_disablePeripheral(SYSCTL_PERIPH_CLK_TBCLKSYNC);
    SysCtl_setEPWMClockDivider(SYSCTL_EPWMCLK_DIV_2);
    EPWM_setClockPrescaler(EPWM1_BASE, EPWM_CLOCK_DIVIDER_1, EPWM_HSCLOCK_DIVIDER_1);
    EPWM_setTimeBaseCounterMode(EPWM1_BASE, EPWM_COUNTER_MODE_UP);
    EPWM_setPeriodLoadMode(EPWM1_BASE, EPWM_PERIOD_DIRECT_LOAD);
    EPWM_setTimeBasePeriod(EPWM1_BASE, (uint16_t)(PERIOD_TICKS - 1UL));
    EPWM_setTimeBaseCounter(EPWM1_BASE, 0U);
    EPWM_setCounterCompareShadowLoadMode(EPWM1_BASE, EPWM_COUNTER_COMPARE_A,
                                         EPWM_COMP_LOAD_ON_CNTR_ZERO);
    EPWM_setCounterCompareShadowLoadMode(EPWM1_BASE, EPWM_COUNTER_COMPARE_B,
                                         EPWM_COMP_LOAD_ON_CNTR_ZERO);
    EPWM_setActionQualifierAction(EPWM1_BASE, EPWM_AQ_OUTPUT_A, EPWM_AQ_OUTPUT_HIGH,
                                  EPWM_AQ_OUTPUT_ON_TIMEBASE_UP_CMPA);
    EPWM_setActionQualifierAction(EPWM1_BASE, EPWM_AQ_OUTPUT_A, EPWM_AQ_OUTPUT_LOW,
                                  EPWM_AQ_OUTPUT_ON_TIMEBASE_UP_CMPB);
    EPWM_enableGlobalLoadRegisters(EPWM1_BASE, EPWM_GL_REGISTER_CMPA_CMPAHR |
                                   EPWM_GL_REGISTER_CMPB_CMPBHR);
    EPWM_setGlobalLoadTrigger(EPWM1_BASE, EPWM_GL_LOAD_PULSE_CNTR_ZERO);
    EPWM_enableGlobalLoadOneShotMode(EPWM1_BASE);
    EPWM_enableGlobalLoad(EPWM1_BASE);
    pwmOutputSetDutyPermille(0U);
    SysCtl_enablePeripheral(SYSCTL_PERIPH_CLK_TBCLKSYNC);
}

void pwmOutputSetDutyPermille(uint16_t dutyPermille)
{
    /* A compare beyond TBPRD suppresses that edge for the entire period. */
    uint16_t rise = dutyPermille == 0U ? (uint16_t)PERIOD_TICKS : PULSE_START_TICK;
    uint16_t fall = dutyPermille >= 1000U ? (uint16_t)PERIOD_TICKS :
                    (uint16_t)(PULSE_START_TICK + PERIOD_TICKS * dutyPermille / 1000UL);
    EPWM_setCounterCompareValue(EPWM1_BASE, EPWM_COUNTER_COMPARE_A, rise);
    EPWM_setCounterCompareValue(EPWM1_BASE, EPWM_COUNTER_COMPARE_B, fall);
    EPWM_setGlobalLoadOneShotLatch(EPWM1_BASE);
}

void pwmOutputEnable(uint16_t dutyPermille)
{
    pwmOutputSetDutyPermille(dutyPermille);
    GPIO_setPinConfig(GPIO_0_EPWM1A);
}

void pwmOutputDisable(void)
{
    /* The GPIO output latch stays low while the peripheral owns the pin. */
    GPIO_setPinConfig(GPIO_0_GPIO0);
    pwmOutputSetDutyPermille(0U);
}
