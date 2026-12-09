/**
 * @file    ms5607.c
 * @brief   Implementacion del driver MS5607-02BA03
 *
 * Correcciones respecto a la version original:
 *  1. Coeficientes C[] almacenados en el struct, no como variable global
 *  2. Cast explicito a int64_t en los calculos de conversion (evita overflow)
 *  3. ms5607_convert usa dev->C[] en lugar de variable global
 *  4. delay_ms pasado como parametro (driver no acopla al HAL)
 *  5. Comandos OSR separados (no mascara OR) segun tabla del datasheet
 */

#include "ms5607.h"

/* ---------------------------------------------------------------------------
 * Funciones privadas
 * --------------------------------------------------------------------------- */

/**
 * Envia un comando de 1 byte al sensor (sin datos adicionales).
 */
static int32_t ms5607_send_cmd(ms5607_t *dev, uint8_t cmd)
{
    return dev->write(dev->handle, cmd, NULL, 0);
}

/**
 * Envia un comando y lee 'len' bytes de respuesta.
 */
static int32_t ms5607_read_bytes(ms5607_t *dev, uint8_t cmd,
                                  uint8_t *data, size_t len)
{
    return dev->read(dev->handle, cmd, data, len);
}

/* ---------------------------------------------------------------------------
 * API publica
 * --------------------------------------------------------------------------- */

int32_t ms5607_init(ms5607_t *dev){
    if (dev == NULL || dev->read == NULL || dev->write == NULL)
        return -1;

    /* --- Reset --- */
    /* Datasheet fig. 5 (pag. 10): tras el reset hay que esperar 2.8 ms
     * para que se cargue la PROM interna. Usamos 3 ms por margen. */
    if (ms5607_send_cmd(dev, MS5607_CMD_RESET) != 0)
        return -1;

    dev->delay_ms(3);

    /* --- Leer coeficientes de calibracion PROM (C1..C6) ---
     * Datasheet pag. 12: direcciones 1..6, cada una devuelve 16 bits MSB first.
     * Direccion 0: reservada para datos de fabrica (no se usa).
     * Direccion 7: CRC (no se verifica aqui, mejora futura recomendada).
     */
    for (int i = 0; i < 6; i++)
    {
        uint8_t buf[2] = {0, 0};

        /* Comando PROM_READ para la direccion i+1 (C1 esta en addr 1) */
        if (ms5607_read_bytes(dev, MS5607_CMD_PROM_READ(i + 1), buf, 2) != 0)
            return -1;

        /* Los coeficientes son unsigned 16 bit, MSB primero */
        dev->C[i] = ((uint16_t)buf[0] << 8) | buf[1];
    }

    return 0;
}

int32_t ms5607_read_raw(ms5607_t *dev, uint32_t *D1, uint32_t *D2){
    if (dev == NULL || D1 == NULL || D2 == NULL)
        return -1;

    uint8_t buf[3] = {0, 0, 0};

    /* --- Conversion D1: presion con OSR=4096 ---
     * Comando: 0x48 (datasheet pag. 10)
     * Tiempo maximo de conversion: 9.04 ms -> usamos 10 ms
     * IMPORTANTE: no leer antes de que termine la conversion
     * (el sensor devolveria 0 si se lee durante la conversion)
     */
    if (ms5607_send_cmd(dev, MS5607_CMD_CONV_D1_OSR4096) != 0)
        return -1;

    dev->delay_ms(MS5607_TCONV_OSR4096_MS);

    if (ms5607_read_bytes(dev, MS5607_CMD_ADC_READ, buf, 3) != 0)
        return -1;

    /* Resultado es 24 bit, MSB first */
    *D1 = ((uint32_t)buf[0] << 16) | ((uint32_t)buf[1] << 8) | buf[2];

    /* --- Conversion D2: temperatura con OSR=4096 ---
     * Comando: 0x58 (datasheet pag. 10)
     */
    if (ms5607_send_cmd(dev, MS5607_CMD_CONV_D2_OSR4096) != 0)
        return -1;

    dev->delay_ms(MS5607_TCONV_OSR4096_MS);

    if (ms5607_read_bytes(dev, MS5607_CMD_ADC_READ, buf, 3) != 0)
        return -1;

    *D2 = ((uint32_t)buf[0] << 16) | ((uint32_t)buf[1] << 8) | buf[2];

    return 0;
}

void ms5607_convert(const ms5607_t *dev, uint32_t D1, uint32_t D2,
                    float *temp, float *press)
{
    /*
     * Formulas exactas del datasheet (pag. 8):
     *
     * Variables del datasheet -> variables de codigo:
     *   C1 = SENST1    = dev->C[0]
     *   C2 = OFFT1     = dev->C[1]
     *   C3 = TCS       = dev->C[2]
     *   C4 = TCO       = dev->C[3]
     *   C5 = TREF      = dev->C[4]
     *   C6 = TEMPSENS  = dev->C[5]
     *
     * Calculo de temperatura:
     *   dT   = D2 - C5 * 2^8
     *   TEMP = 2000 + dT * C6 / 2^23
     *
     * Calculo de presion:
     *   OFF  = C2 * 2^17 + (C4 * dT) / 2^6
     *   SENS = C1 * 2^16 + (C3 * dT) / 2^7
     *   P    = (D1 * SENS / 2^21 - OFF) / 2^15
     *
     * CRITICO: todos los intermedios usan int64_t para evitar overflow.
     * (datasheet indica rangos de hasta 58 bits en los calculos)
     */

    /* dT: diferencia entre temperatura real y temperatura de referencia */
    int32_t dT = (int32_t)D2 - ((int32_t)dev->C[4] << 8);

    /* TEMP en centesimas de grado (2000 = 20.00 C) */
    int32_t TEMP = 2000 + (int32_t)(((int64_t)dT * dev->C[5]) >> 23);

    /* OFF: offset a la temperatura actual */
    int64_t OFF  = ((int64_t)dev->C[1] << 17) +
                   (((int64_t)dev->C[3] * dT) >> 6);

    /* SENS: sensibilidad a la temperatura actual */
    int64_t SENS = ((int64_t)dev->C[0] << 16) +
                   (((int64_t)dev->C[2] * dT) >> 7);

    /* P: presion compensada en centesimas de mbar */
    int32_t P = (int32_t)((((int64_t)D1 * SENS >> 21) - OFF) >> 15);

    /* Convertir a unidades fisicas */
    *temp  = (float)TEMP / 100.0f;   /* grados Celsius */
    *press = (float)P    / 100.0f;   /* mbar            */
}
