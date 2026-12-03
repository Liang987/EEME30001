#include <stdint.h>

#include "device.h"
#include "driverlib.h"
#include "config.h"
#include "timebase.h"
#include "pwm_output.h"

#define SERIAL_BAUD 9600UL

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
static uint16_t halfCycleMs;
static bool lightOn;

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

    pwmOutputInit();
}

static void serviceConstantProfile(void)
{
    const uint32_t elapsed = timebaseNowMs() - lastPhaseMs;
    if (elapsed >= halfCycleMs)
    {
        /* Keep the original phase even if a serial reply delays this update. */
        const uint32_t halfCycles = elapsed / halfCycleMs;
        lastPhaseMs += halfCycles * halfCycleMs;
        if ((halfCycles & 1UL) != 0UL)
        {
            lightOn = !lightOn;
            pwmOutputSetDuty(lightOn ? config.dutyPercent : 0U);
        }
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
        static const uint16_t halfCyclesMs[] = {1000U, 500U, 250U};
        runStartedMs = timebaseNowMs();
        if (config.profile == PROFILE_CONSTANT)
        {
            lastPhaseMs = runStartedMs;
            halfCycleMs = halfCyclesMs[config.rate];
            lightOn = true;
            pwmOutputEnable(config.dutyPercent);
        }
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

    writeText("\r\nV3 | n: next state | ?: status | Config: p field, + value\r\n");
    enterState(STATE_IDLE);

    for (;;)
    {
        if (state == STATE_RUN && config.profile == PROFILE_CONSTANT)
        {
            serviceConstantProfile();
        }
        if (SCI_getRxFIFOStatus(SCIA_BASE) != SCI_FIFO_RX0)
        {
            handleCommand(SCI_readCharNonBlocking(SCIA_BASE));
        }
    }
}
