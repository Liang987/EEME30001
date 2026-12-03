#include <stdint.h>

#include "device.h"
#include "driverlib.h"
#include "config.h"
#include "timebase.h"
#include "pwm_output.h"

#define SERIAL_BAUD 9600UL
#define UPDATE_MARKER_GPIO 2U

typedef enum
{
    STATE_IDLE,
    STATE_CONFIGURATION,
    STATE_RUN,
    STATE_DIAGNOSTIC
} State;

// These two variables can also be inspected in CCS Expressions.
static volatile State state = STATE_IDLE;
static volatile uint32_t transitionCount = 0U;
static ControllerConfig config = { PROFILE_CONSTANT, 50U, RATE_SLOW };
static ConfigField selectedField = FIELD_DUTY;
static uint32_t runStartedMs;
static uint32_t lastRunMs;
static uint32_t lastPhaseMs;
static uint16_t phase;
static uint16_t phaseCount;
static uint16_t stepMs;
static uint32_t skippedRunUpdates;
static uint32_t runQueries;

static void writeText(const char *text)
{
    while (*text != '\0')
    {
        SCI_writeCharBlockingFIFO(SCIA_BASE, (uint16_t)*text);
        ++text;
    }
}

static void writeUnsigned(uint32_t value)
{
    char digits[11];
    char *next = &digits[10];
    *next = '\0';
    do
    {
        *--next = (char)('0' + value % 10U);
        value /= 10U;
    } while (value != 0U);
    writeText(next);
}

static void writeConfig(void)
{
    writeText("profile=");
    writeText(profileName(config.profile));
    writeText(" duty=");
    writeUnsigned(config.dutyPercent);
    writeText("% rate=");
    writeText(rateName(config.rate));
}

static void initSerial(void)
{
    GPIO_setPinConfig(DEVICE_GPIO_CFG_SCIRXDA);
    GPIO_setDirectionMode(DEVICE_GPIO_PIN_SCIRXDA, GPIO_DIR_MODE_IN);
    GPIO_setPadConfig(DEVICE_GPIO_PIN_SCIRXDA, GPIO_PIN_TYPE_STD);
    GPIO_setQualificationMode(DEVICE_GPIO_PIN_SCIRXDA, GPIO_QUAL_ASYNC);

    GPIO_setPinConfig(DEVICE_GPIO_CFG_SCITXDA);
    GPIO_setDirectionMode(DEVICE_GPIO_PIN_SCITXDA, GPIO_DIR_MODE_OUT);
    GPIO_setPadConfig(DEVICE_GPIO_PIN_SCITXDA, GPIO_PIN_TYPE_STD);

    SCI_performSoftwareReset(SCIA_BASE);
    SCI_setConfig(SCIA_BASE, DEVICE_LSPCLK_FREQ, SERIAL_BAUD,
                  SCI_CONFIG_WLEN_8 | SCI_CONFIG_STOP_ONE | SCI_CONFIG_PAR_NONE);
    SCI_resetChannels(SCIA_BASE);
    SCI_resetRxFIFO(SCIA_BASE);
    SCI_resetTxFIFO(SCIA_BASE);
    SCI_clearInterruptStatus(SCIA_BASE, SCI_INT_TXFF | SCI_INT_RXFF);
    SCI_enableFIFO(SCIA_BASE);
    SCI_enableModule(SCIA_BASE);
    SCI_performSoftwareReset(SCIA_BASE);
}

static void initOutputs(void)
{
    GPIO_setPinConfig(DEVICE_GPIO_CFG_LED1);
    GPIO_setPadConfig(DEVICE_GPIO_PIN_LED1, GPIO_PIN_TYPE_STD);
    GPIO_writePin(DEVICE_GPIO_PIN_LED1, 1U);
    GPIO_setDirectionMode(DEVICE_GPIO_PIN_LED1, GPIO_DIR_MODE_OUT);

    GPIO_setPinConfig(GPIO_2_GPIO2);
    GPIO_writePin(UPDATE_MARKER_GPIO, 0U);
    GPIO_setDirectionMode(UPDATE_MARKER_GPIO, GPIO_DIR_MODE_OUT);
    pwmOutputInit();
}

static uint16_t phaseDutyPermille(void)
{
    /* Rounded samples of 500 * (1 - cos(2*pi*phase/100)); mirror the falling half. */
    static const uint16_t breathingRise[] = {
        0, 1, 4, 9, 16, 24, 35, 48, 62, 78, 95, 115, 136, 158, 181, 206, 232,
        259, 287, 316, 345, 376, 406, 437, 469, 500, 531, 563, 594, 624, 655,
        684, 713, 741, 768, 794, 819, 842, 864, 885, 905, 922, 938, 952,
        965, 976, 984, 991, 996, 999, 1000
    };
    uint16_t ramp, level;
    if (config.profile == PROFILE_CONSTANT)
        return phase == 0U ? config.dutyPercent * 10U : 0U;

    ramp = phase <= 50U ? phase : 100U - phase;
    level = config.profile == PROFILE_TRIANGLE ? ramp * 20U : breathingRise[ramp];
    /* C28x int is 16 bits. Widen before multiplying by the peak percentage. */
    return (uint16_t)(((uint32_t)config.dutyPercent * level + 50U) / 100U);
}

static void serviceProfile(void)
{
    const uint32_t elapsed = timebaseNowMs() - lastPhaseMs;
    if (elapsed >= stepMs)
    {
        const uint32_t steps = elapsed / stepMs;
        lastPhaseMs += steps * stepMs;
        phase = (uint16_t)((phase + steps) % phaseCount);
        pwmOutputSetDutyPermille(phaseDutyPermille());
        /* Each edge marks one completed update to the PWM shadow registers. */
        GPIO_togglePin(UPDATE_MARKER_GPIO);
        skippedRunUpdates += steps - 1U;
    }
}

static void showDiagnostics(void)
{
    const uint32_t now = timebaseNowMs();
    writeText("DIAGNOSTIC ");
    writeConfig();
    writeText(" transitions=");
    writeUnsigned(transitionCount);
    writeText(" uptime_ms=");
    writeUnsigned(now);
    writeText(" last_run_ms=");
    writeUnsigned(lastRunMs);
    writeText(" skipped_updates=");
    writeUnsigned(skippedRunUpdates);
    writeText(" run_queries=");
    writeUnsigned(runQueries);
    writeText("\r\n");
}

static void showState(void)
{
    switch (state)
    {
        case STATE_IDLE:
            writeText("IDLE\r\n");
            break;
        case STATE_CONFIGURATION:
            writeText("CONFIGURATION field=");
            writeText(configFieldName(selectedField));
            writeText(" | ");
            writeConfig();
            writeText("\r\n");
            break;
        case STATE_RUN:
            writeText("RUN\r\n");
            break;
        case STATE_DIAGNOSTIC:
            showDiagnostics();
            break;
    }
}

static void enterState(State nextState)
{
    if (nextState == STATE_RUN)
    {
        static const uint16_t cycleMs[] = {2000U, 1000U, 500U};
        runStartedMs = timebaseNowMs();
        lastPhaseMs = runStartedMs;
        skippedRunUpdates = 0U;
        runQueries = 0U;
        GPIO_writePin(UPDATE_MARKER_GPIO, 0U);
        phase = 0U;
        phaseCount = config.profile == PROFILE_CONSTANT ? 2U : 100U;
        stepMs = cycleMs[config.rate] / phaseCount;
        pwmOutputEnable(phaseDutyPermille());
    }
    else if (state == STATE_RUN)
    {
        pwmOutputDisable();
        /* Unsigned subtraction also handles one wrap during this Run. */
        lastRunMs = timebaseNowMs() - runStartedMs;
    }
    state = nextState;
    if (state == STATE_CONFIGURATION)
    {
        selectedField = FIELD_DUTY;
    }

    // LD10 is active-low on the LaunchPad.
    GPIO_writePin(DEVICE_GPIO_PIN_LED1, state == STATE_IDLE ? 0U : 1U);
    showState();
}

static void handleCommand(uint16_t command)
{
    if (command == '?')
    {
        if (state == STATE_RUN)
            ++runQueries;
        showState();
        return;
    }

    if (state == STATE_CONFIGURATION && (command == 'p' || command == '+'))
    {
        if (command == 'p')
        {
            selectedField = nextConfigField(selectedField);
        }
        else
        {
            advanceConfigValue(&config, selectedField);
        }
        showState();
        return;
    }

    if (command != 'n')
    {
        return;
    }

    ++transitionCount;
    switch (state)
    {
        case STATE_IDLE:
            enterState(STATE_CONFIGURATION);
            break;
        case STATE_CONFIGURATION:
            enterState(STATE_RUN);
            break;
        case STATE_RUN:
            enterState(STATE_DIAGNOSTIC);
            break;
        case STATE_DIAGNOSTIC:
            enterState(STATE_IDLE);
            break;
    }
}

void main(void)
{
    Device_init();
    Device_initGPIO();
    Interrupt_initModule();
    Interrupt_initVectorTable();
    initOutputs();
    initSerial();
    timebaseInit();
    EINT;

    writeText("\r\nV5 | n: next state | ?: status | Config: p field, + value\r\n");
    enterState(STATE_IDLE);

    for (;;)
    {
        if (state == STATE_RUN)
        {
            serviceProfile();
        }
        if (SCI_getRxFIFOStatus(SCIA_BASE) != SCI_FIFO_RX0)
        {
            handleCommand(SCI_readCharNonBlocking(SCIA_BASE));
        }
    }
}
