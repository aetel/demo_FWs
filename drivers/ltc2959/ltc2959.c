/**
 * @file    ltc2959.c
 * @brief   Implementacion del driver LTC2959
 *
 * Correcciones respecto a la version original:
 *  1. Registros verificados contra el datasheet real (pags. 10-11)
 *  2. Direccion I2C corregida: 0xC6 (7-bit: 1100011, datasheet pag. 14)
 *  3. Formula de corriente con cast correcto a int16_t (complemento a 2)
 *  4. Modo ADC continuo en lugar de single-shot sin disparo
 *  5. Lectura ACR en burst read de 4 bytes (una sola transaccion I2C)
 *  6. Escala de carga ajustada segun Rsense real (no solo 50 mOhm)
 */
 
#include "ltc2959.h"
 
/* ---------------------------------------------------------------------------
 * API publica
 * --------------------------------------------------------------------------- */
 
int32_t ltc2959_init(ltc2959_t *dev)
{
    if (dev == NULL || dev->read == NULL || dev->write == NULL)
        return -1;
 
    /*
     * Registro B (ADC Control, addr 0x01) - datasheet pag. 12:
     *   B[7:5] = 110 -> modo continuo V+I+T (LTC2959_ADC_CONT_VIT)
     *   B[4:3] = 11  -> GPIO como entrada analogica 0-1.56V (por defecto)
     *   B[2]   = 0   -> tension medida en VDD (no en SENSEN)
     *   B[1:0] = 00  -> reservado
     *
     * Valor: 0b11011000 = 0xD8
     * Nota: en modo continuo el ADC mide V, I y T ciclicamente a 2.5kS/s.
     * No hace falta disparar conversiones manualmente.
     */
    uint8_t adc_ctrl = LTC2959_ADC_CONT_VIT |   /* bits 7:5 = 110 */
                       (0x03 << 3)           |   /* bits 4:3 = 11 (GPIO analogico) */
                       LTC2959_VOLT_SRC_VDD;     /* bit  2   = 0  */
 
    if (dev->write(dev->handle, LTC2959_REG_ADC_CTRL, &adc_ctrl, 1) != 0)
        return -1;
 
    /*
     * Registro C (Coulomb Counter Control, addr 0x02) - datasheet pag. 12:
     *   C[7:6] = 01 -> deadband 20uV (valor por defecto, previene drift)
     *   C[5:4] = 01 -> reservado (mantener valor por defecto)
     *   C[3]   = 0  -> coulomb counter activo (cuenta normalmente)
     *   C[2:0] = 000 -> reservado
     *
     * Valor por defecto del registro: 0x14 segun datasheet.
     * Lo escribimos explicitamente para asegurar estado conocido.
     */
    uint8_t cc_ctrl = LTC2959_DEADBAND_20UV | (0x01 << 4); /* 0x54 */
 
    if (dev->write(dev->handle, LTC2959_REG_CC_CTRL, &cc_ctrl, 1) != 0)
        return -1;
 
    return 0;
}
 
int32_t ltc2959_read_voltage(ltc2959_t *dev, float *voltage)
{
    if (dev == NULL || voltage == NULL)
        return -1;
 
    /*
     * Registros P (0x0F) y Q (0x10) - datos unsigned 16 bit.
     * Burst read de 2 bytes desde 0x0F.
     * Formula (datasheet pag. 13):
     *   V = 62.6 * RESULT / 65536
     */
    uint8_t buf[2] = {0, 0};
 
    if (dev->read(dev->handle, LTC2959_REG_VOLT_MSB, buf, 2) != 0)
        return -1;
 
    uint16_t raw = ((uint16_t)buf[0] << 8) | buf[1];
 
    *voltage = LTC2959_VOLT_FSR_V * ((float)raw / LTC2959_ADC_COUNTS);
 
    return 0;
}
 
int32_t ltc2959_read_current(ltc2959_t *dev, float *current){
    if (dev == NULL || current == NULL)
        return -1;
 
    /*
     * Registros Z (0x19) y AA (0x1A) - datos signed 16 bit, complemento a 2.
     * Burst read de 2 bytes desde 0x19.
     *
     * Formula (datasheet pag. 14):
     *   Si RESULT[15] = 0 (positivo, descarga):
     *     I = (97.5mV / Rsense) * RESULT[14:0] / 32768
     *   Si RESULT[15] = 1 (negativo, carga):
     *     I = (97.5mV / Rsense) * (-32768 + RESULT[14:0]) / 32768
     *
     * CRITICO: el cast a int16_t es obligatorio para que el complemento
     * a 2 funcione correctamente. Sin el cast, valores con bit 15=1
     * se interpretarian como positivos grandes en lugar de negativos.
     */
    uint8_t buf[2] = {0, 0};
 
    if (dev->read(dev->handle, LTC2959_REG_CURR_MSB, buf, 2) != 0)
        return -1;
 
    /* Cast a int16_t: interpreta correctamente el complemento a 2 */
    int16_t raw = (int16_t)(((uint16_t)buf[0] << 8) | buf[1]);
 
    /*
     * Con raw como int16_t la formula simplificada es valida para ambos
     * casos (positivo y negativo) porque el compilador C hace la
     * extension de signo automaticamente en la division:
     */
    *current = ((LTC2959_CURR_FSR_MV * 1e-3f) / dev->rsense) *
               ((float)raw / LTC2959_CURR_HALF);
 
    return 0;
}
 
int32_t ltc2959_read_temperature(ltc2959_t *dev, float *temp)
{
    if (dev == NULL || temp == NULL)
        return -1;
 
    /*
     * Registros AJ (0x23) y AK (0x24) - datos unsigned 16 bit.
     * Burst read de 2 bytes desde 0x23.
     * Formula (datasheet pag. 14):
     *   T(C) = 825 * RESULT / 65536 - 273.15
     */
    uint8_t buf[2] = {0, 0};
 
    if (dev->read(dev->handle, LTC2959_REG_TEMP_MSB, buf, 2) != 0)
        return -1;
 
    uint16_t raw = ((uint16_t)buf[0] << 8) | buf[1];
 
    *temp = (LTC2959_TEMP_FSR_K * ((float)raw / LTC2959_ADC_COUNTS)) - 273.15f;
 
    return 0;
}
 
int32_t ltc2959_read_charge(ltc2959_t *dev, float *charge){
    if (dev == NULL || charge == NULL)
        return -1;
 
    /*
     * Registros D(0x03), E(0x04), F(0x05), G(0x06) - ACR 32 bit unsigned.
     *
     * CRITICO: leer los 4 bytes en UNA SOLA transaccion I2C (burst read).
     * El datasheet (pag. 16) advierte que si se hacen lecturas separadas
     * el coulomb counter puede actualizar entre lecturas y los datos
     * quedaran corruptos.
     *
     * Formula (datasheet pag. 13):
     *   Q = ACR * QLSB
     *   QLSB = 533 nAh * (50mOhm / Rsense)   [nota 5 del datasheet]
     *
     * El ACR arranca en mid-scale (0x80000000) al encenderse.
     * Para obtener la carga neta hay que restar este offset:
     *   Q_neta = (ACR - 0x80000000) * QLSB
     */
    uint8_t buf[4] = {0, 0, 0, 0};
 
    /* Burst read: el LTC2959 incrementa automaticamente el puntero de registro */
    if (dev->read(dev->handle, LTC2959_REG_ACR_MSB, buf, 4) != 0)
        return -1;
 
    uint32_t acr_raw = ((uint32_t)buf[0] << 24) |
                       ((uint32_t)buf[1] << 16) |
                       ((uint32_t)buf[2] <<  8) |
                        (uint32_t)buf[3];
 
    /* Restar mid-scale para obtener carga neta (puede ser negativa) */
    int32_t acr_net = (int32_t)(acr_raw - 0x80000000UL);
 
    /* QLSB escalado segun Rsense real (datasheet nota 5, pag. 4) */
    float qlsb = LTC2959_CHARGE_LSB_NAH * (0.050f / dev->rsense);
 
    *charge = (float)acr_net * qlsb;
 
    return 0;
}
 
int32_t ltc2959_read_status(ltc2959_t *dev, uint8_t *status)
{
    if (dev == NULL || status == NULL)
        return -1;
 
    /*
     * Registro A (0x00) - Status, Clear on Read.
     * ATENCION: leerlo borra todos los flags de alerta.
     * Solo leerlo cuando se quiera comprobar el estado del sistema.
     */
    return dev->read(dev->handle, LTC2959_REG_STATUS, status, 1);
}
 
 
/* ---------------------------------------------------------------------------
 * Umbrales de alerta
 * --------------------------------------------------------------------------- */
 
int32_t ltc2959_set_voltage_thresholds(ltc2959_t *dev, float v_low, float v_high)
{
	if (dev == NULL)
		return -1;
 
	/* Inverse of read: raw = V * 65536 / 62.6, saturate to uint16 range */
	float scale = LTC2959_ADC_COUNTS / LTC2959_VOLT_FSR_V;
 
	float fh = v_high * scale;
	float fl = v_low  * scale;
 
	uint16_t rh = (fh >= 65535.0f) ? 0xFFFFU : (fh <= 0.0f) ? 0U : (uint16_t)fh;
	uint16_t rl = (fl >= 65535.0f) ? 0xFFFFU : (fl <= 0.0f) ? 0U : (uint16_t)fl;
 
	/*
	 * High threshold first (R,S), then Low (T,U) - contiguous, one burst write.
	 * High lives at 0x11, Low at 0x13; NOT contiguous (gap), so two writes.
	 */
	uint8_t buf_h[2] = { (uint8_t)(rh >> 8), (uint8_t)(rh & 0xFF) };
	uint8_t buf_l[2] = { (uint8_t)(rl >> 8), (uint8_t)(rl & 0xFF) };
 
	if (dev->write(dev->handle, LTC2959_REG_VOLT_THH_MSB, buf_h, 2) != 0)
		return -1;
	if (dev->write(dev->handle, LTC2959_REG_VOLT_THL_MSB, buf_l, 2) != 0)
		return -1;
 
	return 0;
}
 
int32_t ltc2959_set_current_thresholds(ltc2959_t *dev, float i_low, float i_high)
{
	if (dev == NULL)
		return -1;
 
	/* Inverse of read: raw = I * Rsense * 32768 / 97.5mV */
	float scale = LTC2959_CURR_HALF / ((LTC2959_CURR_FSR_MV * 1e-3f) / dev->rsense);
 
	float fh = i_high * scale;
	float fl = i_low  * scale;
 
	/* Saturate to int16 range */
	int16_t rh = (fh >= 32767.0f) ? INT16_MAX : (fh <= -32768.0f) ? INT16_MIN : (int16_t)fh;
	int16_t rl = (fl >= 32767.0f) ? INT16_MAX : (fl <= -32768.0f) ? INT16_MIN : (int16_t)fl;
 
	uint8_t buf_h[2] = { (uint8_t)((uint16_t)rh >> 8), (uint8_t)((uint16_t)rh & 0xFF) };
	uint8_t buf_l[2] = { (uint8_t)((uint16_t)rl >> 8), (uint8_t)((uint16_t)rl & 0xFF) };
 
	if (dev->write(dev->handle, LTC2959_REG_CURR_THH_MSB, buf_h, 2) != 0)
		return -1;
	if (dev->write(dev->handle, LTC2959_REG_CURR_THL_MSB, buf_l, 2) != 0)
		return -1;
 
	return 0;
}
 
int32_t ltc2959_set_temperature_thresholds(ltc2959_t *dev, float t_low_c, float t_high_c)
{
	if (dev == NULL)
		return -1;
 
	/* Inverse of read: raw = (T_C + 273.15) * 65536 / 825 */
	float scale = LTC2959_ADC_COUNTS / LTC2959_TEMP_FSR_K;
 
	float fh = (t_high_c + 273.15f) * scale;
	float fl = (t_low_c  + 273.15f) * scale;
 
	uint16_t rh = (fh >= 65535.0f) ? 0xFFFFU : (fh <= 0.0f) ? 0U : (uint16_t)fh;
	uint16_t rl = (fl >= 65535.0f) ? 0xFFFFU : (fl <= 0.0f) ? 0U : (uint16_t)fl;
 
	uint8_t buf_h[2] = { (uint8_t)(rh >> 8), (uint8_t)(rh & 0xFF) };
	uint8_t buf_l[2] = { (uint8_t)(rl >> 8), (uint8_t)(rl & 0xFF) };
 
	if (dev->write(dev->handle, LTC2959_REG_TEMP_THH_MSB, buf_h, 2) != 0)
		return -1;
	if (dev->write(dev->handle, LTC2959_REG_TEMP_THL_MSB, buf_l, 2) != 0)
		return -1;
 
	return 0;
}
 
int32_t ltc2959_set_charge_thresholds(ltc2959_t *dev, float q_low_ah, float q_high_ah)
{
	if (dev == NULL)
		return -1;
 
	/* Inverse of read_charge: acr_net = Q / qlsb, then add mid-scale */
	float qlsb = LTC2959_CHARGE_LSB_NAH * (0.050f / dev->rsense);
 
	float fh = (q_high_ah / qlsb) + 2147483648.0f; /* + 0x80000000 */
	float fl = (q_low_ah  / qlsb) + 2147483648.0f;
 
	/* Saturate to uint32 range */
	uint32_t rh = (fh >= 4294967295.0f) ? 0xFFFFFFFFUL : (fh <= 0.0f) ? 0UL : (uint32_t)fh;
	uint32_t rl = (fl >= 4294967295.0f) ? 0xFFFFFFFFUL : (fl <= 0.0f) ? 0UL : (uint32_t)fl;
 
	/*
	 * Low threshold (H,I,J,K) at 0x07, High (L,M,N,O) at 0x0B.
	 * Contiguous in register map, Low first then High: one 8-byte burst write.
	 */
	uint8_t buf[8] = {
		(uint8_t)(rl >> 24), (uint8_t)(rl >> 16),
		(uint8_t)(rl >>  8), (uint8_t)(rl & 0xFF),
		(uint8_t)(rh >> 24), (uint8_t)(rh >> 16),
		(uint8_t)(rh >>  8), (uint8_t)(rh & 0xFF),
	};
 
	return dev->write(dev->handle, LTC2959_REG_CHG_THL_MSB, buf, 8);
}
 
/* ---------------------------------------------------------------------------
 * Coulomb counter ACR write
 * --------------------------------------------------------------------------- */
 
int32_t ltc2959_set_charge(ltc2959_t *dev, float charge_ah)
{
	if (dev == NULL)
		return -1;
 
	float qlsb = LTC2959_CHARGE_LSB_NAH * (0.050f / dev->rsense);
	float fraw = (charge_ah / qlsb) + 2147483648.0f; /* + mid-scale */
 
	uint32_t acr_raw;
	if (fraw >= 4294967295.0f)
		acr_raw = 0xFFFFFFFFUL;
	else if (fraw <= 0.0f)
		acr_raw = 0UL;
	else
		acr_raw = (uint32_t)fraw;
 
	return ltc2959_set_charge_raw(dev, acr_raw);
}
 
int32_t ltc2959_set_charge_raw(ltc2959_t *dev, uint32_t acr_raw)
{
	if (dev == NULL)
		return -1;
 
	uint8_t buf[4] = {
		(uint8_t)(acr_raw >> 24),
		(uint8_t)(acr_raw >> 16),
		(uint8_t)(acr_raw >>  8),
		(uint8_t)(acr_raw & 0xFF),
	};
 
	return dev->write(dev->handle, LTC2959_REG_ACR_MSB, buf, 4);
}

