#include "max30100.h"

#include "FreeRTOS.h"
#include "task.h"
#include "i2c_bus.h"
#include "log.h"

#define ADDR             0x57u

/* Register map (MAX30100 datasheet) */
#define REG_INT_STATUS   0x00u
#define REG_INT_ENABLE   0x01u
#define REG_FIFO_WR_PTR  0x02u
#define REG_OVF_COUNTER  0x03u
#define REG_FIFO_RD_PTR  0x04u
#define REG_FIFO_DATA    0x05u
#define REG_MODE_CONFIG  0x06u
#define REG_SPO2_CONFIG  0x07u
#define REG_LED_CONFIG   0x09u   /* high nibble = red current, low nibble = IR current */
#define REG_REV_ID       0xFEu
#define REG_PART_ID      0xFFu

#define PART_ID          0x11u

bool max30100_init(void)
{
	uint8_t id = 0 , v;

	//check if max30100 present

	if (!i2c_read(ADDR, REG_PART_ID, &id, 1) || id != PART_ID) {
	    log_print("MAX30100: not found or wrong chip\r\n");
	    return false;
	}

    /* Software reset; the RESET bit clears itself when done. */
	//RESET bit = 1
    if (!i2c_write(ADDR, REG_MODE_CONFIG, 0x40)) {
        log_print("MAX30100: reset write failed\r\n");
        return false;
    }

    // wait for reset to complete
    //when reset is compleate the sensor clears that bit.

    for (int i = 0; i < 10; i++) {
        vTaskDelay(pdMS_TO_TICKS(2));
        if (i2c_read(ADDR, REG_MODE_CONFIG, &v, 1) && (v & 0x40u) == 0u) break;
    }

    bool ok = true;
    ok &= i2c_write(ADDR, REG_INT_ENABLE,  0x00);   //no intrrupt needed
    ok &= i2c_write(ADDR, REG_FIFO_WR_PTR, 0x00);   /* empty the FIFO                       */
    ok &= i2c_write(ADDR, REG_OVF_COUNTER, 0x00);
    ok &= i2c_write(ADDR, REG_FIFO_RD_PTR, 0x00);
    ok &= i2c_write(ADDR, REG_SPO2_CONFIG, 0x47);   /* hi-res | 100 sps | 1600 us (16-bit)  */
    ok &= i2c_write(ADDR, REG_LED_CONFIG,  MAX30100_IR_CURRENT);   /* red off, IR on        */
    ok &= i2c_write(ADDR, REG_MODE_CONFIG, 0x02);   /* heart-rate mode (IR only), start     */

    uint8_t status;
    ok &= i2c_read(ADDR, REG_INT_STATUS, &status, 1);   /* clear power-ready flag */
    if (!ok) {
        log_print("MAX30100: a configuration write failed\r\n");
    }
    return ok;
}

uint8_t max30100_read_ir(uint32_t *ir, uint8_t max, uint8_t *lost)
{
    static uint8_t buf[MAX30100_FIFO_DEPTH * 4u];

    /* Registers 0x02..0x04 in one read: WR_PTR, OVF_COUNTER, RD_PTR (4 bits each). */
    uint8_t r[3];
    *lost = 0;
    if (!i2c_read(ADDR, REG_FIFO_WR_PTR, r, sizeof r)) return 0;

    uint8_t wr  = r[0] & 0x0Fu;
    uint8_t ovf = r[1] & 0x0Fu;
    uint8_t rd  = r[2] & 0x0Fu;
    uint8_t n   = (uint8_t)((wr - rd) & 0x0Fu);        /* samples waiting */
    if (n == 0 && ovf != 0) n = MAX30100_FIFO_DEPTH;    /* full and overflowing */
    if (n > max) n = max;
    *lost = ovf;
    if (n == 0) return 0;

    /* FIFO_DATA does not auto-increment: each byte read pops the next byte.
     * Each sample is 4 bytes: IR high, IR low, red high, red low. */
    if (!i2c_read(ADDR, REG_FIFO_DATA, buf, (uint16_t)(n * 4u))) return 0;

    for (uint8_t i = 0; i < n; i++) {
        ir[i] = ((uint32_t)buf[i * 4u] << 8) | buf[i * 4u + 1u];
    }
    return n;
}
