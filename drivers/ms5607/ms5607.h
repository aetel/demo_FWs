/**
 * @file    ms5607.h
 * @brief   Driver para MS5607-02BA03 - Sensor barometrico (presion + temperatura)
 *          Interfaz abstracta con punteros a funciones (compatible SPI e I2C)
 *
 * Datasheet: TE Connectivity MS5607-02BA03 (03/2024)
 *
 * Ejemplo de uso:
 *   ms5607_t sensor;
 *   sensor.read   = ms5607_spi_read;
 *   sensor.write  = ms5607_spi_write;
 *   sensor.handle = &mi_spi_handle;
 *   ms5607_init(&sensor, HAL_Delay);
 */

#ifndef MS5607_H
#define MS5607_H

#include <stdint.h>
#include <stddef.h>

/* ---------------------------------------------------------------------------
 * Comandos del sensor (datasheet pag. 10)
 * --------------------------------------------------------------------------- */
#define MS5607_CMD_RESET            0x1E

#define MS5607_CMD_ADC_READ         0x00

/* Conversion D1 (presion) - un comando por OSR */
#define MS5607_CMD_CONV_D1_OSR256   0x40
#define MS5607_CMD_CONV_D1_OSR512   0x42
#define MS5607_CMD_CONV_D1_OSR1024  0x44
#define MS5607_CMD_CONV_D1_OSR2048  0x46
#define MS5607_CMD_CONV_D1_OSR4096  0x48

/* Conversion D2 (temperatura) - un comando por OSR */
#define MS5607_CMD_CONV_D2_OSR256   0x50
#define MS5607_CMD_CONV_D2_OSR512   0x52
#define MS5607_CMD_CONV_D2_OSR1024  0x54
#define MS5607_CMD_CONV_D2_OSR2048  0x56
#define MS5607_CMD_CONV_D2_OSR4096  0x58

/* Lectura de PROM: la direccion se codifica en el comando
 * Addr 0: datos de fabrica (reservado)
 * Addr 1-6: coeficientes C1-C6
 * Addr 7: CRC (datasheet pag. 12)
 */
#define MS5607_CMD_PROM_READ(addr)  (0xA0 | ((addr) << 1))

/* Tiempos de conversion maximos por OSR (datasheet pag. 3, tabla ADC)
 * Usados con la funcion delay_ms del port */
#define MS5607_TCONV_OSR256_MS      1    /* max 0.60 ms  */
#define MS5607_TCONV_OSR512_MS      2    /* max 1.17 ms  */
#define MS5607_TCONV_OSR1024_MS     3    /* max 2.28 ms  */
#define MS5607_TCONV_OSR2048_MS     5    /* max 4.54 ms  */
#define MS5607_TCONV_OSR4096_MS     10   /* max 9.04 ms  */

/* ---------------------------------------------------------------------------
 * Estructura principal del driver
 * --------------------------------------------------------------------------- */
typedef struct {
    /**
     * Funcion de lectura hardware.
     * Debe enviar 'cmd' y luego leer 'len' bytes en 'data'.
     * @return 0 si OK, distinto de 0 si error
     */
    int32_t (*read)(void *handle, uint8_t cmd, void *data, size_t len);

    /**
     * Funcion de escritura hardware.
     * Debe enviar 'cmd'. El parametro data/len se reserva para futuros usos
     * (en este sensor siempre es NULL/0).
     * @return 0 si OK, distinto de 0 si error
     */
    int32_t (*write)(void *handle, uint8_t cmd, const void *data, size_t len);
    void (*delay_ms)(uint32_t ms);

    /** Contexto hardware opaco (p.ej. puntero a ms5607_spi_t) */
    void *handle;

    /**
     * Coeficientes de calibracion C1..C6 leidos de la PROM.
     * Indices 0..5 corresponden a C1..C6 del datasheet (pag. 8).
     * Rellenado automaticamente por ms5607_init(). No modificar.
     */
    uint16_t C[6];

} ms5607_t;

/* ---------------------------------------------------------------------------
 * API publica
 * --------------------------------------------------------------------------- */

/**
 * @brief  Inicializa el sensor: envia reset y lee los 6 coeficientes de la PROM.
 *
 * @param  dev       Puntero a ms5607_t con read/write/handle ya asignados
 * @param  delay_ms  Funcion de delay en ms (p.ej. HAL_Delay).
 *                   Se usa para esperar 3 ms tras el reset (datasheet fig. 5).
 * @return 0 si OK, -1 si error de comunicacion
 */
int32_t ms5607_init(ms5607_t *dev);

/**
 * @brief  Lanza las conversiones de presion y temperatura y lee los valores RAW.
 *         Usa OSR=4096 (maxima precision). Tiempo total ~20 ms (2 x 10 ms).
 *
 * @param  dev       Driver inicializado
 * @param  D1        [out] Valor RAW de presion (24 bit sin signo)
 * @param  D2        [out] Valor RAW de temperatura (24 bit sin signo)
 * @param  delay_ms  Funcion de delay (misma que en init)
 * @return 0 si OK, -1 si error
 */
int32_t ms5607_read_raw(ms5607_t *dev, uint32_t *D1, uint32_t *D2);

/**
 * @brief  Calcula temperatura y presion compensadas a partir de D1, D2 y C[].
 *         Implementa exactamente las formulas del datasheet (pag. 8).
 *         Usa int64_t para evitar overflow en los calculos intermedios.
 *
 * @param  dev    Driver con C[] ya cargados
 * @param  D1     Valor RAW de presion
 * @param  D2     Valor RAW de temperatura
 * @param  temp   [out] Temperatura en grados Celsius
 * @param  press  [out] Presion en mbar
 */
void ms5607_convert(const ms5607_t *dev, uint32_t D1, uint32_t D2,
                    float *temp, float *press);

#endif /* MS5607_H */