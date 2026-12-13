#include <platform/mt_typedefs.h>
#include <platform/mt_i2c.h>
#include <platform/mt_gpio.h>
#include <platform/mt_pmic.h>
#include <platform/mt_reg_base.h>
#include <platform/mt_gpt.h>
#include <printf.h>
#include <sys/types.h>
#include <string.h>

#define GT911_I2C_BUS        I2C0
#define GT911_I2C_ADDR       0x5D
#define GT911_RST_GPIO       140
#define GT911_INT_GPIO       124
#define GT911_SDA_GPIO       118
#define GT911_SCL_GPIO       119

#define GT911_REG_ID         0x8140
#define GT911_REG_STATUS     0x814E
#define GT911_REG_POINT      0x8150

static int gt911_ready;
static struct mt_i2c_t gt911_i2c;

static void gt911_i2c_setup(void)
{
    gt911_i2c.id = GT911_I2C_BUS;
    gt911_i2c.dir = 0;
    gt911_i2c.addr = GT911_I2C_ADDR;
    gt911_i2c.mode = ST_MODE;
    gt911_i2c.speed = 100;
    gt911_i2c.is_rs_enable = 0;
    gt911_i2c.is_push_pull_enable = 0;
    gt911_i2c.is_clk_ext_disable = 0;
    gt911_i2c.delay_len = 0;
    gt911_i2c.is_dma_enabled = 0;
}

static void gt911_i2c_pins(void)
{
    mt_set_gpio_mode(GT911_SDA_GPIO, GPIO_MODE_01);
    mt_set_gpio_pull_enable(GT911_SDA_GPIO, GPIO_PULL_ENABLE);
    mt_set_gpio_pull_select(GT911_SDA_GPIO, GPIO_PULL_UP);

    mt_set_gpio_mode(GT911_SCL_GPIO, GPIO_MODE_01);
    mt_set_gpio_pull_enable(GT911_SCL_GPIO, GPIO_PULL_ENABLE);
    mt_set_gpio_pull_select(GT911_SCL_GPIO, GPIO_PULL_UP);
}

static int gt911_write_reg(unsigned short reg, const unsigned char *buf, int len)
{
    unsigned char tmp[16];
    unsigned long ret;

    if (len < 0 || len > 14)
        return -1;

    tmp[0] = (reg >> 8) & 0xff;
    tmp[1] = reg & 0xff;
    if (len)
        memcpy(&tmp[2], buf, len);

    gt911_i2c_setup();
    ret = mt_i2c_write_new(&gt911_i2c, tmp, len + 2);
    if (ret != I2C_OK) {
        printf("[NOVA] touch: wr 0x%04x failed (%lu)\n", reg, ret);
        return -1;
    }
    return 0;
}

static int gt911_read_reg(unsigned short reg, unsigned char *buf, int len)
{
    unsigned char tmp[2];
    unsigned long ret;

    if (len < 0 || len > 16)
        return -1;

    tmp[0] = (reg >> 8) & 0xff;
    tmp[1] = reg & 0xff;

    gt911_i2c_setup();
    ret = mt_i2c_write_new(&gt911_i2c, tmp, 2);
    if (ret != I2C_OK) {
        printf("[NOVA] touch: reg 0x%04x failed (%lu)\n", reg, ret);
        return -1;
    }

    gt911_i2c_setup();
    ret = mt_i2c_read_new(&gt911_i2c, buf, len);
    if (ret != I2C_OK) {
        printf("[NOVA] touch: rd 0x%04x failed (%lu)\n", reg, ret);
        return -1;
    }
    return 0;
}

static void gt911_power_on(void)
{
    upmu_set_rg_vgp5_vosel(0x7);
    upmu_set_rg_vgp5_en(1);

    if (!upmu_get_status_vgp6_en()) {
        upmu_set_rg_vgp6_vosel(0x7);
        upmu_set_rg_vgp6_en(1);
    }

    mdelay(120);
}

static void gt911_reset(void)
{
    mt_set_gpio_mode(GT911_INT_GPIO, GPIO_MODE_00);
    mt_set_gpio_dir(GT911_INT_GPIO, GPIO_DIR_OUT);
    mt_set_gpio_out(GT911_INT_GPIO, 0);

    mt_set_gpio_mode(GT911_RST_GPIO, GPIO_MODE_00);
    mt_set_gpio_dir(GT911_RST_GPIO, GPIO_DIR_OUT);
    mt_set_gpio_out(GT911_RST_GPIO, 0);
    mdelay(20);

    mt_set_gpio_out(GT911_RST_GPIO, 1);
    mdelay(60);

    mt_set_gpio_mode(GT911_INT_GPIO, GPIO_MODE_01);
    mt_set_gpio_dir(GT911_INT_GPIO, GPIO_DIR_IN);
    mt_set_gpio_pull_enable(GT911_INT_GPIO, GPIO_PULL_ENABLE);
    mt_set_gpio_pull_select(GT911_INT_GPIO, GPIO_PULL_UP);
    mdelay(10);
}

static int gt911_read_id(void)
{
    unsigned char id[4];
    int i;

    for (i = 0; i < 5; i++) {
        memset(id, 0, sizeof(id));
        if (gt911_read_reg(GT911_REG_ID, id, sizeof(id)) == 0) {
            printf("[NOVA] touch: id %02x %02x %02x %02x\n",
                   id[0], id[1], id[2], id[3]);
            if (id[0] == '9' && id[1] == '1' && id[2] == '1')
                return 0;
        }
        mdelay(20);
    }
    return -1;
}

static int gt911_probe(void)
{
    gt911_i2c_pins();
    gt911_power_on();
    gt911_reset();

    printf("[NOVA] touch: int %d vgp5 %d vgp6 %d\n",
           mt_get_gpio_in(GT911_INT_GPIO),
           upmu_get_status_vgp5_en(), upmu_get_status_vgp6_en());

    if (gt911_read_id() == 0)
        return 0;

    mdelay(120);
    gt911_reset();
    return gt911_read_id();
}

int nova_touch_init(void)
{
    gt911_ready = 0;
    gt911_i2c_setup();

    if (gt911_probe() != 0) {
        printf("[NOVA] touch: GT911 not responding\n");
        return -1;
    }

    gt911_ready = 1;
    printf("[NOVA] touch: ready\n");
    return 0;
}

int nova_touch_poll(int *x, int *y, int *pressed)
{
    unsigned char st = 0;
    unsigned char p[8];

    *pressed = 0;
    if (!gt911_ready)
        return -1;

    if (gt911_read_reg(GT911_REG_STATUS, &st, 1) != 0)
        return -1;

    if (!(st & 0x80))
        return 0;

    if ((st & 0x0f) && gt911_read_reg(GT911_REG_POINT, p, sizeof(p)) == 0) {
        *x = p[1] | (p[2] << 8);
        *y = p[3] | (p[4] << 8);
        *pressed = 1;
    }

    st = 0;
    gt911_write_reg(GT911_REG_STATUS, &st, 1);
    return 0;
}
