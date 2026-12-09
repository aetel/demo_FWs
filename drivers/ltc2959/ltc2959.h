/**
 * @file    ltc2959.h
 * @brief   Driver para LTC2959 - Battery Gas Gauge (tension, corriente,
 *          temperatura y carga acumulada)
 *          Interfaz abstracta con punteros a funciones (I2C)
 *
 * Datasheet: Analog Devices LTC2959 Rev. A (12/2022)
 *
 * Ejemplo de uso:
 *   ltc2959_t gauge;
 *   gauge.read   = ltc2959_i2c_read;
 *   gauge.write  = ltc2959_i2c_write;
 *   gauge.handle = &mi_i2c_handle;
 *   ltc2959_init(&gauge);
 */

#ifndef LTC2959_H
#define LTC2959_H

#include <stdint.h>
#include <stddef.h>

/* ---------------------------------------------------------------------------
 * Direccion I2C (datasheet pag. 14)
 * Direccion 7 bit hardcoded: 1100011 = 0x63
 * Direccion de 8 bit (con bit R/W=0): 0xC6
 * --------------------------------------------------------------------------- */
#define LTC2959_I2C_ADDR        0xC6    /* 8-bit address, bit R/W = 0 */

/* ---------------------------------------------------------------------------
 * Mapa de registros (datasheet pags. 10-11)
 * --------------------------------------------------------------------------- */

/* Registros de control */
#define LTC2959_REG_STATUS      0x00    /* Estado - Clear on Read          */
#define LTC2959_REG_ADC_CTRL    0x01    /* Control ADC (registro B)        */
#define LTC2959_REG_CC_CTRL     0x02    /* Control Coulomb Counter (reg C) */

/* Carga acumulada ACR - 32 bit unsigned, MSB first (registros D,E,F,G)
 * Leer los 4 bytes en una sola transaccion I2C (burst read) */
#define LTC2959_REG_ACR_MSB     0x03    /* Accumulated Charge bits 31:24   */
#define LTC2959_REG_ACR_B2      0x04    /* Accumulated Charge bits 23:16   */
#define LTC2959_REG_ACR_B1      0x05    /* Accumulated Charge bits 15:8    */
#define LTC2959_REG_ACR_LSB     0x06    /* Accumulated Charge bits 7:0     */

/* Umbrales de carga - 32 bit unsigned (registros H,I,J,K y L,M,N,O)
 * Mismo formato/offset (mid-scale) que el ACR: se comparan directamente
 * contra el valor crudo de D,E,F,G. H-K (Low) y L-O (High) son contiguos
 * en el mapa de registros, en ese orden (Low primero, luego High). */
#define LTC2959_REG_CHG_THL_MSB  0x07   /* Charge Threshold Low  bits 31:24 */
#define LTC2959_REG_CHG_THL_B2   0x08   /* Charge Threshold Low  bits 23:16 */
#define LTC2959_REG_CHG_THL_B1   0x09   /* Charge Threshold Low  bits 15:8  */
#define LTC2959_REG_CHG_THL_LSB  0x0A   /* Charge Threshold Low  bits 7:0   */
#define LTC2959_REG_CHG_THH_MSB  0x0B   /* Charge Threshold High bits 31:24 */
#define LTC2959_REG_CHG_THH_B2   0x0C   /* Charge Threshold High bits 23:16 */
#define LTC2959_REG_CHG_THH_B1   0x0D   /* Charge Threshold High bits 15:8  */
#define LTC2959_REG_CHG_THH_LSB  0x0E   /* Charge Threshold High bits 7:0   */

/* Tension (16 bit unsigned, registros P y Q) */
#define LTC2959_REG_VOLT_MSB    0x0F    /* Voltage MSB */
#define LTC2959_REG_VOLT_LSB    0x10    /* Voltage LSB */

/* Umbrales de tension - 16 bit unsigned (registros R,S y T,U)
 * Mismo formato que el registro de tension. High (R,S) y Low (T,U)
 * son contiguos, en ese orden (High primero, luego Low). */
#define LTC2959_REG_VOLT_THH_MSB 0x11   /* Voltage Threshold High MSB */
#define LTC2959_REG_VOLT_THH_LSB 0x12   /* Voltage Threshold High LSB */
#define LTC2959_REG_VOLT_THL_MSB 0x13   /* Voltage Threshold Low  MSB */
#define LTC2959_REG_VOLT_THL_LSB 0x14   /* Voltage Threshold Low  LSB */

/* Corriente (16 bit signed, complemento a 2, registros Z y AA) */
#define LTC2959_REG_CURR_MSB    0x19    /* Current MSB (bit 15 = signo)    */
#define LTC2959_REG_CURR_LSB    0x1A    /* Current LSB                     */

/* Umbrales de corriente - 16 bit signed (registros AB,AC y AD,AE)
 * Mismo formato que el registro de corriente. High (AB,AC) y Low (AD,AE)
 * son contiguos, en ese orden (High primero, luego Low). */
#define LTC2959_REG_CURR_THH_MSB 0x1B   /* Current Threshold High MSB */
#define LTC2959_REG_CURR_THH_LSB 0x1C   /* Current Threshold High LSB */
#define LTC2959_REG_CURR_THL_MSB 0x1D   /* Current Threshold Low  MSB */
#define LTC2959_REG_CURR_THL_LSB 0x1E   /* Current Threshold Low  LSB */

/* Temperatura (16 bit unsigned, registros AJ y AK) */
#define LTC2959_REG_TEMP_MSB    0x23    /* Temperature MSB                 */
#define LTC2959_REG_TEMP_LSB    0x24    /* Temperature LSB                 */

/* Umbrales de temperatura - 16 bit unsigned (registros AL,AM y AN,AO)
 * Mismo formato que el registro de temperatura. High (AL,AM) y Low (AN,AO)
 * son contiguos, en ese orden (High primero, luego Low). */
#define LTC2959_REG_TEMP_THH_MSB 0x25   /* Temperature Threshold High MSB */
#define LTC2959_REG_TEMP_THH_LSB 0x26   /* Temperature Threshold High LSB */
#define LTC2959_REG_TEMP_THL_MSB 0x27   /* Temperature Threshold Low  MSB */
#define LTC2959_REG_TEMP_THL_LSB 0x28   /* Temperature Threshold Low  LSB */

/* ---------------------------------------------------------------------------
 * Bits del registro de control ADC (registro B, addr 0x01)
 * Datasheet pag. 12
 * --------------------------------------------------------------------------- */

/* B[7:5] - Modo ADC */
#define LTC2959_ADC_SLEEP       (0x00 << 5)  /* No convierte               */
#define LTC2959_ADC_SMART_SLEEP (0x01 << 5)  /* Convierte cada 52 s        */
#define LTC2959_ADC_CONT_V      (0x02 << 5)  /* Continuo tension (2.5kS/s) */
#define LTC2959_ADC_CONT_I      (0x03 << 5)  /* Continuo corriente         */
#define LTC2959_ADC_CONT_VI     (0x04 << 5)  /* Alternando V e I           */
#define LTC2959_ADC_SINGLE_SHOT (0x05 << 5)  /* Single-shot V+I+T          */
#define LTC2959_ADC_CONT_VIT    (0x06 << 5)  /* Continuo V+I+T             */

/* B[2] - Seleccion de entrada de tension */
#define LTC2959_VOLT_SRC_VDD    (0 << 2)     /* ADC mide VDD               */
#define LTC2959_VOLT_SRC_SENSEN (1 << 2)     /* ADC mide SENSEN            */

/* ---------------------------------------------------------------------------
 * Bits del registro Coulomb Counter Control (registro C, addr 0x02)
 * Datasheet pag. 12
 * --------------------------------------------------------------------------- */
#define LTC2959_DEADBAND_0UV    (0x00 << 6)  /* Sin deadband               */
#define LTC2959_DEADBAND_20UV   (0x01 << 6)  /* 20 uV (valor por defecto)  */
#define LTC2959_DEADBAND_40UV   (0x02 << 6)  /* 40 uV                      */
#define LTC2959_DEADBAND_80UV   (0x03 << 6)  /* 80 uV                      */
#define LTC2959_CC_DO_NOT_COUNT (1 << 3)     /* Detiene el contador        */

/* ---------------------------------------------------------------------------
 * Constantes de conversion (datasheet pags. 3 y 13-14)
 * --------------------------------------------------------------------------- */
#define LTC2959_VOLT_FSR_V      62.6f        /* Fondo de escala tension (V) */
#define LTC2959_CURR_FSR_MV     97.5f        /* Fondo de escala corriente (mV sobre Rsense) */
#define LTC2959_TEMP_FSR_K      825.0f       /* Fondo de escala temperatura (K) */
#define LTC2959_ADC_COUNTS      65536.0f     /* 2^16 = resolucion 16 bit    */
#define LTC2959_CURR_HALF       32768.0f     /* 2^15 para corriente signed  */
#define LTC2959_CHARGE_LSB_NAH  533.0e-9f    /* LSB carga: 533 nAh (con Rsense=50mOhm) */

#define LTC2959_STATUS_GPIO_ALERT		0x80
#define LTC2959_STATUS_CURRENT_ALERT		0x40
#define LTC2959_STATUS_CHARGE_OVER_UNDERFLOW	0x20
#define LTC2959_STATUS_TEMPERATURE_ALERT	0x10
#define LTC2959_STATUS_CHARGE_HIGH		0x08
#define LTC2959_STATUS_CHARGE_LOW		0x04
#define LTC2959_STATUS_VOLTAGE_ALERT		0X02
#define LTC2959_UVLO_POWER_BAD			0x01

/* ---------------------------------------------------------------------------
 * Estructura principal del driver
 * --------------------------------------------------------------------------- */
typedef struct {
    /**
     * Funcion de lectura hardware (I2C).
     * Debe escribir 'reg' al dispositivo y luego leer 'len' bytes en 'data'.
     * Usar burst read (una sola transaccion) para registros multi-byte.
     * @return 0 si OK, distinto de 0 si error
     */
    int32_t (*read)(void *handle, uint8_t reg, void *data, size_t len);

    /**
     * Funcion de escritura hardware (I2C).
     * Debe escribir 'reg' seguido de 'len' bytes de 'data'.
     * @return 0 si OK, distinto de 0 si error
     */
    int32_t (*write)(void *handle, uint8_t reg, const void *data, size_t len);

    float rsense;

    /** Contexto hardware opaco (p.ej. puntero a ltc2959_i2c_t) */
    void *handle;

} ltc2959_t;

/* ---------------------------------------------------------------------------
 * API publica
 * --------------------------------------------------------------------------- */

/**
 * @brief  Inicializa el LTC2959: configura el ADC en modo continuo V+I+T
 *         y activa el Coulomb Counter con deadband de 20uV.
 *         El ACR arranca en mid-scale (0x80000000) segun el datasheet.
 *
 * @param  dev  Driver con read/write/handle asignados
 * @return 0 si OK, -1 si error I2C
 */
int32_t ltc2959_init(ltc2959_t *dev);

/**
 * @brief  Lee la tension de la bateria.
 *         Formula (datasheet pag. 13): V = 62.6 * RESULT / 65536
 *
 * @param  dev      Driver inicializado
 * @param  voltage  [out] Tension en voltios
 * @return 0 si OK, -1 si error
 */
int32_t ltc2959_read_voltage(ltc2959_t *dev, float *voltage);

/**
 * @brief  Lee la corriente instantanea.
 *         Formula (datasheet pag. 14): I = (97.5mV / Rsense) * RESULT / 32768
 *         El resultado es signed (positivo = descarga, negativo = carga)
 *
 * @param  dev     Driver inicializado
 * @param  current [out] Corriente en amperios
 * @param  rsense  Valor de la resistencia shunt en ohmios (p.ej. 0.047f)
 * @return 0 si OK, -1 si error
 */
int32_t ltc2959_read_current(ltc2959_t *dev, float *current);

/**
 * @brief  Lee la temperatura interna del chip.
 *         Formula (datasheet pag. 14): T(C) = 825 * RESULT / 65536 - 273.15
 *
 * @param  dev   Driver inicializado
 * @param  temp  [out] Temperatura en grados Celsius
 * @return 0 si OK, -1 si error
 */
int32_t ltc2959_read_temperature(ltc2959_t *dev, float *temp);

/**
 * @brief  Lee la carga acumulada del Coulomb Counter (registro ACR, 32 bit).
 *         IMPORTANTE: los 4 bytes se leen en una sola transaccion I2C
 *         para evitar datos corruptos (datasheet pag. 16).
 *         Formula: Q(Ah) = ACR * 533nAh * (50mOhm / Rsense)
 *
 * @param  dev     Driver inicializado
 * @param  charge  [out] Carga acumulada en Ah
 * @param  rsense  Valor de Rsense en ohmios
 * @return 0 si OK, -1 si error
 */
int32_t ltc2959_read_charge(ltc2959_t *dev, float *charge);

/**
 * @brief  Lee el byte de estado (registro A).
 *         Atencion: es Clear-on-Read (se borra al leer).
 *
 * @param  dev     Driver inicializado
 * @param  status  [out] Byte de estado
 * @return 0 si OK, -1 si error
 */
int32_t ltc2959_read_status(ltc2959_t *dev, uint8_t *status);

/* ---------------------------------------------------------------------------
 * Umbrales de alerta (thresholds)
 *
 * El LTC2959 compara cada conversion (y cada actualizacion del coulomb
 * counter) contra un par de registros high/low. Si el valor medido supera
 * el umbral, se levanta el bit correspondiente en el registro de Estado
 * (A[7],A[6],A[5:2],A[1]) y, si el pin GPIO esta configurado como salida
 * de alerta, se tira a GND (ver datasheet pag. 13, seccion "Internal
 * Registers").
 *
 * Cada funcion realiza un unico burst write (los registros high/low de
 * cada cantidad son contiguos en el mapa de registros), por lo que ambos
 * umbrales quedan consistentes en una sola transaccion I2C.
 * --------------------------------------------------------------------------- */

/**
 * @brief  Configura los umbrales de alerta de tension (registros R,S,T,U).
 *         Mismo formato que ltc2959_read_voltage: V = 62.6 * RESULT / 65536.
 *         Los valores fuera de rango [0, 62.6V] se saturan al limite mas
 *         cercano representable por el registro de 16 bit.
 *
 * @param  dev     Driver inicializado
 * @param  v_low   Umbral bajo en voltios
 * @param  v_high  Umbral alto en voltios
 * @return 0 si OK, -1 si error
 */
int32_t ltc2959_set_voltage_thresholds(ltc2959_t *dev, float v_low, float v_high);

/**
 * @brief  Configura los umbrales de alerta de corriente (registros
 *         AB,AC,AD,AE). Mismo formato/signo que ltc2959_read_current,
 *         escalado segun dev->rsense. Los valores fuera del rango
 *         representable se saturan al limite mas cercano (int16_t).
 *
 * @param  dev     Driver inicializado (usa dev->rsense)
 * @param  i_low   Umbral bajo en amperios (negativo = carga)
 * @param  i_high  Umbral alto en amperios (positivo = descarga)
 * @return 0 si OK, -1 si error
 */
int32_t ltc2959_set_current_thresholds(ltc2959_t *dev, float i_low, float i_high);

/**
 * @brief  Configura los umbrales de alerta de temperatura (registros
 *         AL,AM,AN,AO). Mismo formato que ltc2959_read_temperature:
 *         T(C) = 825 * RESULT / 65536 - 273.15.
 *
 * @param  dev       Driver inicializado
 * @param  t_low_c   Umbral bajo en grados Celsius
 * @param  t_high_c  Umbral alto en grados Celsius
 * @return 0 si OK, -1 si error
 */
int32_t ltc2959_set_temperature_thresholds(ltc2959_t *dev, float t_low_c, float t_high_c);

/**
 * @brief  Configura los umbrales de alerta de carga (registros H,I,J,K
 *         y L,M,N,O). Usan la misma referencia que ltc2959_read_charge /
 *         ltc2959_set_charge: el valor crudo del ACR (mid-scale =
 *         0x80000000) se compara directamente contra estos umbrales, por
 *         lo que q_low_ah/q_high_ah se interpretan respecto al mismo
 *         punto cero (carga neta, no carga absoluta).
 *
 * @param  dev        Driver inicializado (usa dev->rsense)
 * @param  q_low_ah   Umbral bajo de carga neta en Ah
 * @param  q_high_ah  Umbral alto de carga neta en Ah
 * @return 0 si OK, -1 si error
 */
int32_t ltc2959_set_charge_thresholds(ltc2959_t *dev, float q_low_ah, float q_high_ah);

/* ---------------------------------------------------------------------------
 * Configuracion del coulomb counter (ACR)
 *
 * El registro ACR (D,E,F,G) es R/W: se puede escribir directamente por I2C
 * para inicializar el gas gauge con un estado de carga conocido (p.ej. al
 * arrancar con la bateria a media carga, o tras una calibracion externa).
 *
 * ATENCION (datasheet pag. 15): no escribir el ACR mientras se este
 * afirmando "Charge Complete" via GPIO (GPIO en modo entrada digital y a
 * nivel bajo), ya que ambos mecanismos compiten por el mismo registro.
 * --------------------------------------------------------------------------- */

/**
 * @brief  Establece la carga neta acumulada en el coulomb counter,
 *         expresada en Ah respecto al mismo punto cero que usa
 *         ltc2959_read_charge (mid-scale del ACR, 0x80000000).
 *         Es la operacion inversa de ltc2959_read_charge: internamente
 *         calcula el valor crudo de 32 bit (escalado segun dev->rsense)
 *         y lo escribe en D,E,F,G en un unico burst write.
 *         Valores fuera del rango representable se saturan.
 *
 * @param  dev         Driver inicializado (usa dev->rsense)
 * @param  charge_ah   Carga neta deseada en Ah (puede ser negativa)
 * @return 0 si OK, -1 si error
 */
int32_t ltc2959_set_charge(ltc2959_t *dev, float charge_ah);

/**
 * @brief  Escribe directamente el valor crudo de 32 bit del ACR
 *         (registros D,E,F,G), sin ninguna conversion de unidades.
 *         Util si se quiere restaurar un valor leido previamente con
 *         una lectura cruda propia, o forzar el ACR a un valor especifico
 *         (p.ej. 0x80000000 para "vaciar" la cuenta neta).
 *
 * @param  dev      Driver inicializado
 * @param  acr_raw  Valor crudo de 32 bit a escribir en el ACR
 * @return 0 si OK, -1 si error
 */
int32_t ltc2959_set_charge_raw(ltc2959_t *dev, uint32_t acr_raw);

#endif /* LTC2959_H */
