#include "settings.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const Setting_t *const _ssettings[];
extern const Setting_t *const _esettings[];

static uint16_t SettingKey(const char *pcName) {
    uint32_t hash = 2166136261U;
    for (const char *p = pcName; *p != '\0'; p++) {
        hash ^= (uint32_t)(uint8_t)*p;
        hash *= 16777619U;
    }
    return (uint16_t)((hash >> 16) ^ (hash & 0xFFFFU));
}

uint32_t Settings_Count(void) {
    return (uint32_t)(_esettings - _ssettings);
}

const Setting_t *Settings_At(uint32_t index) {
    if (index >= Settings_Count()) {
        return NULL;
    }
    return _ssettings[index];
}

const Setting_t *Settings_Find(const char *pcName) {
    if (!pcName) {
        return NULL;
    }
    for (uint32_t i = 0; i < Settings_Count(); i++) {
        if (strcmp(_ssettings[i]->Name, pcName) == 0) {
            return _ssettings[i];
        }
    }
    return NULL;
}

SettingValue_t Settings_Get(const Setting_t *pcSetting) {
    SettingValue_t value = {.U32 = 0};
    if (!pcSetting) {
        return value;
    }
    switch (pcSetting->Type) {
        case SETTING_TYPE_BOOL:
            value.Bool = *(const bool *)pcSetting->Value;
            break;
        case SETTING_TYPE_I32:
            value.I32 = *(const int32_t *)pcSetting->Value;
            break;
        default:
            value.U32 = *(const uint32_t *)pcSetting->Value;
            break;
    }
    return value;
}

static void SettingStore(const Setting_t *pcSetting, SettingValue_t value) {
    switch (pcSetting->Type) {
        case SETTING_TYPE_BOOL:
            *(bool *)pcSetting->Value = value.Bool;
            break;
        case SETTING_TYPE_I32:
            *(int32_t *)pcSetting->Value = value.I32;
            break;
        default:
            *(uint32_t *)pcSetting->Value = value.U32;
            break;
    }
    if (pcSetting->Apply != NULL) {
        pcSetting->Apply();
    }
}

static bool SettingInRange(const Setting_t *pcSetting, SettingValue_t value) {
    switch (pcSetting->Type) {
        case SETTING_TYPE_BOOL:
            return true;
        case SETTING_TYPE_I32:
            return value.I32 >= pcSetting->Min.I32 && value.I32 <= pcSetting->Max.I32;
        default:
            return value.U32 >= pcSetting->Min.U32 && value.U32 <= pcSetting->Max.U32;
    }
}

static bool ParseBool(const char *pcText, bool *pOut) {
    static const char *const pcTrue[] = {"on", "true", "yes", "1"};
    static const char *const pcFalse[] = {"off", "false", "no", "0"};
    for (uint32_t i = 0; i < 4U; i++) {
        if (strcmp(pcText, pcTrue[i]) == 0) {
            *pOut = true;
            return true;
        }
        if (strcmp(pcText, pcFalse[i]) == 0) {
            *pOut = false;
            return true;
        }
    }
    return false;
}

SettingsStatus_t Settings_Parse(const Setting_t *pcSetting, const char *pcText) {
    if (!pcSetting || !pcText || *pcText == '\0') {
        return SETTINGS_ERR_PARAM;
    }
    SettingValue_t value = {.U32 = 0};
    if (pcSetting->Type == SETTING_TYPE_BOOL) {
        if (!ParseBool(pcText, &value.Bool)) {
            return SETTINGS_ERR_PARAM;
        }
    } else {
        char *pEnd = NULL;
        const long long raw = strtoll(pcText, &pEnd, 0);
        if (pEnd == pcText || *pEnd != '\0') {
            return SETTINGS_ERR_PARAM;
        }
        if (pcSetting->Type == SETTING_TYPE_I32) {
            value.I32 = (int32_t)raw;
        } else {
            if (raw < 0) {
                return SETTINGS_ERR_PARAM;
            }
            value.U32 = (uint32_t)raw;
        }
    }
    if (!SettingInRange(pcSetting, value)) {
        return SETTINGS_ERR_PARAM;
    }
    SettingStore(pcSetting, value);
    return SETTINGS_OK;
}

void Settings_Format(const Setting_t *pcSetting, char *pBuf, uint32_t bufLen) {
    if (!pBuf || bufLen == 0U) {
        return;
    }
    if (!pcSetting) {
        pBuf[0] = '\0';
        return;
    }
    const SettingValue_t value = Settings_Get(pcSetting);
    switch (pcSetting->Type) {
        case SETTING_TYPE_BOOL:
            snprintf(pBuf, bufLen, "%s", value.Bool ? "on" : "off");
            break;
        case SETTING_TYPE_I32:
            snprintf(pBuf, bufLen, "%ld", (long)value.I32);
            break;
        default:
            snprintf(pBuf, bufLen, "%lu", (unsigned long)value.U32);
            break;
    }
}

void Settings_Reset(void) {
    for (uint32_t i = 0; i < Settings_Count(); i++) {
        SettingStore(_ssettings[i], _ssettings[i]->Def);
    }
}

SettingsStatus_t Settings_Load(void) { return SETTINGS_ERR_EMPTY; }
SettingsStatus_t Settings_Save(void) { return SETTINGS_OK; }
SettingsStatus_t Settings_Erase(void) { return SETTINGS_OK; }

SettingsStatus_t Settings_ReadPanel(uint8_t *pBuf, uint32_t len) {
    (void)pBuf;
    (void)len;
    return SETTINGS_ERR_ABSENT;
}

SettingsStatus_t Settings_WritePanel(const uint8_t *pcBuf, uint32_t len) {
    (void)pcBuf;
    (void)len;
    return SETTINGS_ERR_ABSENT;
}

SettingsStatus_t Settings_Init(void) {
    const uint32_t count = Settings_Count();
    for (uint32_t i = 0; i < count; i++) {
        for (uint32_t j = i + 1U; j < count; j++) {
            if (SettingKey(_ssettings[i]->Name) == SettingKey(_ssettings[j]->Name)) {
                return SETTINGS_ERR_COLLISION;
            }
        }
    }
    return SETTINGS_ERR_EMPTY;
}

const char *Settings_StatusName(SettingsStatus_t status) {
    switch (status) {
        case SETTINGS_OK: return "ok";
        case SETTINGS_ERR_ABSENT: return "no persistent storage on this board";
        case SETTINGS_ERR_IO: return "storage transfer failed";
        case SETTINGS_ERR_EMPTY: return "nothing saved yet";
        case SETTINGS_ERR_CORRUPT: return "saved values corrupted";
        case SETTINGS_ERR_OVERFLOW: return "too many settings";
        case SETTINGS_ERR_COLLISION: return "two settings hash to the same key";
        default: return "invalid value";
    }
}
