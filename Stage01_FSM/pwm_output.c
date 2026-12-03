#include "pwm_output.h"
#include "device.h"
#include "driverlib.h"

#define PWM_FREQUENCY_HZ 2000UL
#define PERIOD_TICKS ((DEVICE_SYSCLK_FREQ / 2UL) / PWM_FREQUENCY_HZ)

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
    EPWM_setActionQualifierAction(EPWM1_BASE, EPWM_AQ_OUTPUT_A, EPWM_AQ_OUTPUT_HIGH,
                                  EPWM_AQ_OUTPUT_ON_TIMEBASE_ZERO);
    EPWM_setActionQualifierAction(EPWM1_BASE, EPWM_AQ_OUTPUT_A, EPWM_AQ_OUTPUT_LOW,
                                  EPWM_AQ_OUTPUT_ON_TIMEBASE_UP_CMPA);
    EPWM_setActionQualifierContSWForceShadowMode(EPWM1_BASE, EPWM_AQ_SW_SH_LOAD_ON_CNTR_ZERO);
    pwmOutputSetDuty(0U);
    SysCtl_enablePeripheral(SYSCTL_PERIPH_CLK_TBCLKSYNC);
}

void pwmOutputSetDuty(uint16_t dutyPercent)
{
    EPWM_ActionQualifierSWOutput force = EPWM_AQ_SW_DISABLED;
    if (dutyPercent == 0U)
        force = EPWM_AQ_SW_OUTPUT_LOW;
    else if (dutyPercent >= 100U)
        force = EPWM_AQ_SW_OUTPUT_HIGH;
    else
        EPWM_setCounterCompareValue(EPWM1_BASE, EPWM_COUNTER_COMPARE_A,
                                    (uint16_t)((PERIOD_TICKS * dutyPercent) / 100UL));
    EPWM_setActionQualifierContSWForceAction(EPWM1_BASE, EPWM_AQ_OUTPUT_A, force);
}

void pwmOutputEnable(uint16_t dutyPercent)
{
    pwmOutputSetDuty(dutyPercent);
    GPIO_setPinConfig(GPIO_0_EPWM1A);
}

void pwmOutputDisable(void)
{
    /* The GPIO output latch stays low while the peripheral owns the pin. */
    GPIO_setPinConfig(GPIO_0_GPIO0);
    pwmOutputSetDuty(0U);
}
