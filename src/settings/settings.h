#pragma once

/**
 * @file settings.h
 * @brief Настраиваемые параметры системы, переживающие перезагрузку.
 *
 * Параметр - это обычная глобальная переменная, которую модуль читает напрямую,
 * плюс запись в реестре: имя, границы и значение по умолчанию. Реестр собирает
 * линкер из секции .settings, поэтому объявить параметр можно рядом с тем
 * кодом, который им пользуется, и нигде больше его перечислять не нужно.
 *
 * Значения хранятся во внешней EEPROM (AT24C02C на I2C1). Реестр cfg занимает
 * 0x00..0xEF (привязка слота - по хэшу имени, не по позиции). Хвост 0xF0..0xFF
 * отведён панели шейвера и пишется отдельно, см. Settings_ReadPanel().
 *
 * Типы ограничены целыми и логическим намеренно: значение параметра занимает
 * ровно 4 байта, а вывод и разбор обходятся без поддержки плавающей точки в
 * printf, которой в сборке с newlib-nano может не оказаться.
 *
 * Порядок работы:
 * @code
 * // backlight.c - объявление рядом с владельцем
 * SETTING_U32(Setting_LcdBrightness, "lcd.brightness", "Яркость подсветки, %",
 *             60, 5, 100);
 *
 * // backlight.h - для остальных это просто переменная
 * extern uint32_t Setting_LcdBrightness;
 * @endcode
 */

#include <stdbool.h>
#include <stdint.h>

#include "mem_sections.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Тип значения параметра. */
typedef enum {
    SETTING_TYPE_BOOL, /**< bool, печатается как on/off. */
    SETTING_TYPE_U32,  /**< uint32_t. */
    SETTING_TYPE_I32,  /**< int32_t. */
} SettingType_t;

/** Значение параметра в том виде, в каком оно лежит в реестре и в EEPROM. */
typedef union {
    bool Bool;
    uint32_t U32;
    int32_t I32;
} SettingValue_t;

/**
 * @brief Запись реестра: описание одного параметра.
 *
 * Лежит во flash. Само значение живёт в ОЗУ по указателю Value, чтобы модуль
 * читал его как обычную переменную, без обращений к подсистеме.
 */
typedef struct {
    const char* Name;    /**< Имя вида "модуль.параметр", по нему идёт поиск. */
    const char* Descr;   /**< Однострочное описание для команды cfg. */
    SettingType_t Type;  /**< Тип значения. */
    void* Value;         /**< Переменная в ОЗУ: bool, uint32_t или int32_t. */
    SettingValue_t Def;  /**< Значение по умолчанию. */
    SettingValue_t Min;  /**< Нижняя граница; для BOOL не используется. */
    SettingValue_t Max;  /**< Верхняя граница; для BOOL не используется. */

    /** Довести новое значение до железа; NULL, если этого не требуется.
     *
     * Нужен параметрам, которые владелец не перечитывает сам, а однажды
     * переносит в регистр: без обработчика `cfg --set` менял бы переменную, а
     * железо оставалось на прежнем значении до перезагрузки. Вызывается и при
     * чтении из EEPROM на старте - тогда владелец может быть ещё не поднят, и
     * обработчик обязан это переживать. */
    void (*Apply)(void);
} Setting_t;

/** Результат обращения к хранилищу параметров. */
typedef enum {
    SETTINGS_OK,           /**< Готово. */
    SETTINGS_ERR_ABSENT,   /**< Микросхема не отвечает. */
    SETTINGS_ERR_IO,       /**< Обмен по I2C не удался. */
    SETTINGS_ERR_EMPTY,    /**< В микросхеме нет сохранённых значений. */
    SETTINGS_ERR_CORRUPT,  /**< Значения есть, но контрольная сумма не сошлась. */
    SETTINGS_ERR_OVERFLOW, /**< Параметров больше, чем вмещает микросхема. */
    SETTINGS_ERR_COLLISION,/**< Два параметра дали одинаковый хэш имени. */
    SETTINGS_ERR_PARAM,    /**< Неверные аргументы. */
} SettingsStatus_t;

/** Общая часть объявления параметра: запись реестра плюс указатель на неё. */
#define SETTING__REGISTER(var, type_id, name, descr, field, def, min, max, apply)  \
    static const Setting_t setting_descr_##var = {                                 \
        (name), (descr), (type_id), &(var), {.field = (def)}, {.field = (min)},    \
        {.field = (max)}, (apply),                                                 \
    };                                                                             \
    static const Setting_t* const setting_entry_##var SETTING_ENTRY =              \
        &setting_descr_##var

/**
 * @brief Объявляет логический параметр и заводит его в реестр.
 *
 * Переменная определяется здесь же, поэтому её тип и запись в реестре не могут
 * разойтись. Модулям, которым нужно её читать, достаточно `extern bool var;`.
 */
#define SETTING_BOOL(var, name, descr, def) SETTING_BOOL_APPLY(var, name, descr, def, NULL)

/** @brief Объявляет беззнаковый параметр с границами и заводит его в реестр. */
#define SETTING_U32(var, name, descr, def, min, max) \
    SETTING_U32_APPLY(var, name, descr, def, min, max, NULL)

/** @brief Объявляет знаковый параметр с границами и заводит его в реестр. */
#define SETTING_I32(var, name, descr, def, min, max) \
    SETTING_I32_APPLY(var, name, descr, def, min, max, NULL)

/**
 * @brief То же, но с обработчиком, доводящим новое значение до железа.
 *
 * Нужно там, где владелец переносит значение в регистр однажды, а не читает
 * переменную при каждом обращении. Требования к обработчику - в описании поля
 * Setting_t::Apply.
 */
#define SETTING_BOOL_APPLY(var, name, descr, def, apply) \
    bool var = (def);                                    \
    SETTING__REGISTER(var, SETTING_TYPE_BOOL, name, descr, Bool, def, false, true, apply)

/** @copydoc SETTING_BOOL_APPLY */
#define SETTING_U32_APPLY(var, name, descr, def, min, max, apply) \
    uint32_t var = (def);                                         \
    SETTING__REGISTER(var, SETTING_TYPE_U32, name, descr, U32, def, min, max, apply)

/** @copydoc SETTING_BOOL_APPLY */
#define SETTING_I32_APPLY(var, name, descr, def, min, max, apply) \
    int32_t var = (def);                                          \
    SETTING__REGISTER(var, SETTING_TYPE_I32, name, descr, I32, def, min, max, apply)

/**
 * @brief Проверяет реестр и вычитывает сохранённые значения.
 *
 * Вызывается один раз при старте, после инициализации I2C1 и до инициализации
 * модулей, которые читают свои параметры. Значения, которых в микросхеме нет,
 * остаются равными значениям по умолчанию.
 *
 * Ничего не пишет: отсутствующая или испорченная запись - не повод трогать
 * микросхему без явной команды.
 */
SettingsStatus_t Settings_Init(void);

/** @brief Число параметров в реестре. */
uint32_t Settings_Count(void);

/** @brief Параметр по номеру в реестре или NULL, если номер за пределами. */
const Setting_t* Settings_At(uint32_t index);

/** @brief Параметр по имени или NULL. */
const Setting_t* Settings_Find(const char* pcName);

/** @brief Текущее значение параметра. */
SettingValue_t Settings_Get(const Setting_t* pcSetting);

/**
 * @brief Разбирает текстовое значение и присваивает его параметру.
 *
 * Понимает десятичные и шестнадцатеричные (0x...) числа, а для логических
 * параметров - on/off, true/false, yes/no, 1/0. Значение вне границ считается
 * ошибкой, а не подрезается: подрезать молча - значит соврать о результате.
 *
 * Меняет только переменную в ОЗУ; чтобы значение пережило перезагрузку, нужен
 * Settings_Save().
 */
SettingsStatus_t Settings_Parse(const Setting_t* pcSetting, const char* pcText);

/** @brief Печатает значение параметра в буфер в том же виде, в каком его
 *         принимает Settings_Parse(). */
void Settings_Format(const Setting_t* pcSetting, char* pBuf, uint32_t bufLen);

/** @brief Возвращает всем параметрам значения по умолчанию (только в ОЗУ). */
void Settings_Reset(void);

/** @brief Сохраняет текущие значения всех параметров в EEPROM. */
SettingsStatus_t Settings_Save(void);

/** @brief Перечитывает значения из EEPROM, затирая текущие. */
SettingsStatus_t Settings_Load(void);

/** @brief Стирает сохранённые значения: следующий старт возьмёт умолчания. */
SettingsStatus_t Settings_Erase(void);

/**
 * @brief Читает фиксированный хвост EEPROM (SETTINGS_PANEL_SIZE байт с 0xF0).
 *
 * Реестр cfg туда не пишет. Раскладку задаёт владелец - панель шейвера.
 */
#define SETTINGS_PANEL_SIZE 16U

SettingsStatus_t Settings_ReadPanel(uint8_t* pBuf, uint32_t len);

/** @brief Пишет фиксированный хвост EEPROM. Не меняет реестр cfg. */
SettingsStatus_t Settings_WritePanel(const uint8_t* pcBuf, uint32_t len);

/** @brief Текстовое описание результата для вывода в консоль. */
const char* Settings_StatusName(SettingsStatus_t status);

#ifdef __cplusplus
}
#endif
