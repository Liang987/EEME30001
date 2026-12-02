#include "config.h"

ConfigField nextConfigField(ConfigField field)
{
    return field == FIELD_PROFILE ? FIELD_DUTY : (ConfigField)(field + 1);
}

void advanceConfigValue(ControllerConfig *config, ConfigField field)
{
    switch (field)
    {
        case FIELD_DUTY:
            config->dutyPercent = config->dutyPercent == 100U ? 25U : config->dutyPercent + 25U;
            break;
        case FIELD_RATE:
            config->rate = config->rate == RATE_FAST ? RATE_SLOW : (UpdateRate)(config->rate + 1);
            break;
        case FIELD_PROFILE:
            config->profile = config->profile == PROFILE_BREATHING ?
                PROFILE_CONSTANT : (Profile)(config->profile + 1);
            break;
    }
}

const char *configFieldName(ConfigField field)
{
    static const char *const names[] = { "Duty", "Rate", "Profile" };
    return names[field];
}

const char *profileName(Profile profile)
{
    static const char *const names[] = { "Constant", "Triangle", "Breathing" };
    return names[profile];
}

const char *rateName(UpdateRate rate)
{
    static const char *const names[] = { "Slow", "Medium", "Fast" };
    return names[rate];
}
