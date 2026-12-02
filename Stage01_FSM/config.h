#ifndef CONTROLLER_CONFIG_H
#define CONTROLLER_CONFIG_H

#include <stdint.h>

typedef enum { PROFILE_CONSTANT, PROFILE_TRIANGLE, PROFILE_BREATHING } Profile;
typedef enum { RATE_SLOW, RATE_MEDIUM, RATE_FAST } UpdateRate;
typedef enum { FIELD_DUTY, FIELD_RATE, FIELD_PROFILE } ConfigField;

typedef struct
{
    Profile profile;
    uint16_t dutyPercent;
    UpdateRate rate;
} ControllerConfig;

ConfigField nextConfigField(ConfigField field);
void advanceConfigValue(ControllerConfig *config, ConfigField field);
const char *configFieldName(ConfigField field);
const char *profileName(Profile profile);
const char *rateName(UpdateRate rate);

#endif
