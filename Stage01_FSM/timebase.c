#include "timebase.h"
#include "device.h"
#include "driverlib.h"

static volatile uint32_t tickMs;

static __interrupt void timer0ISR(void)
{
    ++tickMs;
    Interrupt_clearACKGroup(INTERRUPT_ACK_GROUP1);
}

void timebaseInit(void)
{
    CPUTimer_stopTimer(CPUTIMER0_BASE);
    CPUTimer_setPreScaler(CPUTIMER0_BASE, 0U);
    CPUTimer_setPeriod(CPUTIMER0_BASE, (DEVICE_SYSCLK_FREQ / 1000UL) - 1UL);
    CPUTimer_setEmulationMode(CPUTIMER0_BASE, CPUTIMER_EMULATIONMODE_STOPAFTERNEXTDECREMENT);
    CPUTimer_reloadTimerCounter(CPUTIMER0_BASE);
    CPUTimer_clearOverflowFlag(CPUTIMER0_BASE);
    Interrupt_register(INT_TIMER0, &timer0ISR);
    CPUTimer_enableInterrupt(CPUTIMER0_BASE);
    Interrupt_enable(INT_TIMER0);
    CPUTimer_startTimer(CPUTIMER0_BASE);
}

uint32_t timebaseNowMs(void)
{
    /* An aligned uint32_t is read in a single C28x MOVL instruction. */
    return tickMs;
}
