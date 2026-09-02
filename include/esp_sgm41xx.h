#ifndef ESP_SGM41XX_H_
#define ESP_SGM41XX_H_

#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>

#include "driver/gpio.h"
#include "driver/i2c.h"
#include "driver/i2c_master.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

// SGM41XX芯片版本枚举
enum sgm41xx_chip_ver {
    SGM41562 = 0x00,  // SGM41562芯片
    SGM41563 = 0x01,  // SGM41563芯片
    SGM41564 = 0x02,  // SGM41564芯片
};

// 7-bit I2C从机地址
#define SGM41XX_I2C_ADDR    0x03

// 寄存器地址定义
#define SGM41562_CHRG_REG_0     0x00    // VINDPM和IINDPM设置
#define SGM41562_CHRG_REG_1     0x01    // 充电设置和VBAT UVLO阈值
#define SGM41562_CHRG_REG_2     0x02    // 快速充电电流和系统控制
#define SGM41562_CHRG_REG_3     0x03    // 放电电流和终止电流
#define SGM41562_CHRG_REG_4     0x04    // 电池电压设置
#define SGM41562_CHRG_REG_5     0x05    // 系统控制
#define SGM41562_CHRG_REG_6     0x06    // 中断控制
#define SGM41562_CHRG_REG_7     0x07    // 系统控制
#define SGM41562_CHRG_REG_8     0x08    // 状态寄存器
#define SGM41562_CHRG_REG_9     0x09    // 故障状态寄存器
#define SGM41562_CHRG_REG_A     0x0A    // 系统控制
#define SGM41562_CHRG_REG_B     0x0B    // 设备ID

// 宏定义
#ifndef GENMASK
#define GENMASK(h, l) (((uint8_t) -1 >> (7 - (h))) & ~((1U << (l)) - 1))
#endif

#ifndef BIT
#define BIT(n) (1U << (n))
#endif

// REG00 - VINDPM电压设置
#define SGM41562_VINDPM_V_MASK      GENMASK(7, 4)
#define SGM41562_VINDPM_V_MIN_uV    3880000
#define SGM41562_VINDPM_V_MAX_uV    5080000
#define SGM41562_VINDPM_STEP_uV     80000
#define SGM41562_VINDPM_DEF_uV      4600000

// REG00 - IINDPM电流设置
#define SGM41562_IINDPM_I_MASK      GENMASK(3, 0)
#define SGM41562_IINDPM_I_MIN_uA   50000
#define SGM41562_IINDPM_I_MAX_uA   500000
#define SGM41562_IINDPM_STEP_uA    30000
#define SGM41562_IINDPM_DEF_uA     500000

// REG01 - 充电设置
#define SGM41562_RST_DGL            GENMASK(7, 6)
#define SGM41562_RST_DUR            BIT(5)
#define SGM41562_HIZ_EN             BIT(4)
#define SGM41562_EN_CEB             BIT(3)

// REG01 - VBAT UVLO阈值
#define SGM41562_VBAT_UVLO_MASK     GENMASK(2, 0)
#define SGM41562_VBAT_UVLO_MIN_uV  2400000
#define SGM41562_VBAT_UVLO_MAX_uV  3030000
#define SGM41562_VBAT_UVLO_STEP_uV 90000
#define SGM41562_VBAT_UVLO_DEF_uV  2760000

// REG02 - 系统控制
#define SGM41562_REG_RST            BIT(7)
#define SGM41562_WD_RST             BIT(6)
#define SGM41562_FAST_ICC_MASK      GENMASK(5, 0)
#define SGM41562_FAST_ICC_MIN_uA   8000
#define SGM41562_FAST_ICC_MAX_uA   456000
#define SGM41562_FAST_ICC_STEP_uA  8000
#define SGM41562_FAST_ICC_DEF_uA   128000

// REG03 - 放电电流
#define SGM41562_DSCHG_I_MASK      GENMASK(7, 4)
#define SGM41562_DSCHG_I_MIN_uA    400000
#define SGM41562_DSCHG_I_MAX_uA    3200000
#define SGM41562_DSCHG_I_STEP_uA   200000
#define SGM41562_DSCHG_I_DEF_uA    2000000

// REG03 - 终止电流
#define SGM41562_TERM_I_MASK       GENMASK(3, 0)
#define SGM41562_TERM_I_MIN_uA     1000
#define SGM41562_TERM_I_MAX_uA     31000
#define SGM41562_TERM_I_STEP_uA    2000
#define SGM41562_TERM_I_DEF_uA     3000

// REG04 - 电池电压设置
#define SGM41562_VBAT_REG_MASK     GENMASK(7, 2)
#define SGM41562_VBAT_REG_MIN_uV   3600000
#define SGM41562_VBAT_REG_MAX_uV   4545000
#define SGM41562_VBAT_REG_STEP_uV  15000
#define SGM41562_VBAT_REG_DEF_uV   4200000

#define SGM41562_VBAT_PRE_THRE_uV  BIT(1)
#define SGM41562_VRECH_THRE_uV     BIT(0)

// REG05 - 系统控制
#define SGM41562_EN_WD_DISCHG      BIT(7)
#define SGM41562_WD_TIMER_MASK     (BIT(6) | BIT(5))
#define SGM41562_EN_TERM           BIT(4)
#define SGM41562_EN_SAFETY_TIMER   BIT(3)
#define SGM41562_CHG_TIMER_MASK    (BIT(2) | BIT(1))
#define SGM41562_EN_TERM_TIMER     BIT(0)

// REG06 - 中断控制
#define SGM41562_EN_NTC            BIT(7)
#define SGM41562_EN_TMR2X          BIT(6)
#define SGM41562_FET_DIS           BIT(5)
#define SGM41562_PG_INT_CTL        BIT(4)
#define SGM41562_EOC_INT_CTL       BIT(3)
#define SGM41562_CHG_STATUS_INT_CTL BIT(2)
#define SGM41562_NTC_INT_CTL       BIT(1)
#define SGM41562_BATOVP_INT_CTL    BIT(0)

// REG07 - 系统控制
#define SGM41562_EN_PCB_OTP        BIT(7)
#define SGM41562_EN_VINLOOP        BIT(6)
#define SGM41562_TJ_REG_MASK       GENMASK(5, 4)
#define SGM41562_VSYS_REG_MASK     GENMASK(3, 0)
#define SGM41562_VSYS_MIN_uV       4200000
#define SGM41562_VSYS_MAX_uV       4950000
#define SGM41562_VSYS_STEP_uV      50000
#define SGM41562_VSYS_DEF_uV       4550000

// REG08 - 状态寄存器
#define SGM41562_WTD_FAULT         BIT(7)
#define SGM41562_IIN_LIM_REL       BIT(6)
#define SGM41562_IIN_LIM_ADD200    BIT(5)
#define SGM41562_CHG_STAT_MASK     GENMASK(4, 3)
#define SGM41562_NOT_CHRGING       0
#define SGM41562_PRECHRG           BIT(3)
#define SGM41562_FAST_CHRG         BIT(4)
#define SGM41562_TERM_CHRG         (BIT(3) | BIT(4))
#define SGM41562_PPM_STAT          BIT(2)
#define SGM41562_PG_STAT           BIT(1)
#define SGM41562_THERM_STAT        BIT(0)

// REG09 - 故障状态寄存器
#define SGM41562_EN_SHIP_DGL_MASK  GENMASK(7, 6)
#define SGM41562_VIN_FAULT         BIT(5)
#define SGM41562_THEM_SD           BIT(4)
#define SGM41562_BAT_FAULT         BIT(3)
#define SGM41562_STMR_FAULT        BIT(2)
#define SGM41562_NTC_HOT_FAULT     BIT(1)
#define SGM41562_NTC_COOL_FAULT    BIT(0)

// REG0A - 系统控制
#define SGM41562_SLAVE_ADDR_MASK   GENMASK(7, 5)
#define SGM41562_COLD_RESET        BIT(4)
#define SGM41562_SWITCH_MODE       BIT(3)
#define SGM41562_DIS_VDD           BIT(2)
#define SGM41562_DIS_VINOVP        BIT(1)
#define SGM41562_CC_FINE           BIT(0)

// REG0B - 设备ID
#define SGM41562_DEV_ID_MASK       GENMASK(7, 0)

#define SGM41562_CHG_STAT_STR_NOT_CHRG  "NOT_CHRG"    // 未充电
#define SGM41562_CHG_STAT_STR_PRECHRG   "PRECHRG"    // 预充电
#define SGM41562_CHG_STAT_STR_FAST_CHRG "FAST_CHRG"    // 快速充电
#define SGM41562_CHG_STAT_STR_TERM_CHRG "TERM_CHRG"    // 终止充电

// 充电状态枚举
enum sgm41562_chg_stat {
    SGM41562_CHG_STAT_NOT_CHRG = 0,    // 未充电
    SGM41562_CHG_STAT_PRECHRG,         // 预充电
    SGM41562_CHG_STAT_FAST_CHRG,       // 快速充电
    SGM41562_CHG_STAT_TERM_CHRG,       // 终止充电
};

// 看门狗定时器枚举
enum sgm41562_wdt_timer {
    SGM41562_WDT_TIMER_DISABLE = 0,    // 禁用
    SGM41562_WDT_TIMER_40S,            // 40秒
    SGM41562_WDT_TIMER_80S,            // 80秒
    SGM41562_WDT_TIMER_160S,           // 160秒
    SGM41562_WDT_TIMER_MAX = 4,        // 最大值
};

// 充电定时器枚举
enum sgm41562_chg_timer {
    SGM41562_CHG_TIMER_3H = 0,         // 3小时
    SGM41562_CHG_TIMER_5H,             // 5小时
    SGM41562_CHG_TIMER_8H,             // 8小时
    SGM41562_CHG_TIMER_12H,            // 12小时
    SGM41562_CHG_TIMER_MAX = 4,        // 最大值
};

// 控制选项枚举
enum sgm41562_ctrl_option {
    SGM41562_CTRL_RST_DUR = 0,         // 复位持续时间控制
    SGM41562_CTRL_HIZ_EN,              // 高阻模式控制
    SGM41562_CTRL_EN_CEB,              // 充电使能控制
    SGM41562_CTRL_REG_RST,             // 寄存器复位控制
    SGM41562_CTRL_WD_RST,              // 看门狗复位控制
    SGM41562_CTRL_VBAT_PRE,            // VBAT预充电阈值控制
    SGM41562_CTRL_VRECH,               // 再充电阈值控制
    SGM41562_CTRL_EN_WD_DISCHG,        // 看门狗放电控制
    SGM41562_CTRL_EN_TERM,             // 终止控制
    SGM41562_CTRL_EN_SAFETY_TIMER,     // 安全定时器控制
    SGM41562_CTRL_EN_TERM_TIMER,       // 终止定时器控制
    SGM41562_CTRL_EN_NTC,              // NTC控制
    SGM41562_CTRL_EN_TMR2X,            // 定时器2X控制
    SGM41562_CTRL_FET_DIS,             // FET禁用控制
    SGM41562_CTRL_PG_INT_CTL,          // PG中断控制
    SGM41562_CTRL_EOC_INT_CTL,         // EOC中断控制
    SGM41562_CTRL_CHG_STATUS_INT_CTL,  // 充电状态中断控制
    SGM41562_CTRL_NTC_INT_CTL,         // NTC中断控制
    SGM41562_CTRL_BATOVP_INT_CTL,      // 电池过压中断控制
    SGM41562_CTRL_EN_PCB_OTP,          // PCB OTP控制
    SGM41562_CTRL_EN_VINLOOP,          // VIN环路控制
    SGM41562_CTRL_IIN_LIM_REL,         // 输入电流限制释放控制
    SGM41562_CTRL_IIN_LIM_ADD200,      // 输入电流限制增加200mA控制
    SGM41562_CTRL_COLD_RESET,          // 冷复位控制
    SGM41562_CTRL_SWITCH_MODE,         // 开关模式控制
    SGM41562_CTRL_DIS_VDD,             // 禁用VDD控制
    SGM41562_CTRL_DIS_VINOVP,          // 禁用VIN OVP控制
    SGM41562_CTRL_CC_FINE,             // CC精细控制
    SGM41562_CTRL_MAX,                 // 最大值
};

// 初始化数据结构
struct sgm41562_init_data {
    uint32_t ichg;      // 充电电流 (mA)
    uint32_t ilim;      // 输入电流限制 (mA)
    uint32_t vreg;      // 调节电压 (mV)
    uint32_t iterm;     // 终止电流 (mA)
    uint32_t iprechg;   // 预充电电流由芯片自动控制
    uint32_t dischg;    // 放电电流限制 (mA)
    uint32_t vlim;      // 最小系统电压限制 (mV)
    uint32_t max_ichg;  // 最大充电电流 (mA)
    uint32_t max_vreg;  // 最大调节电压 (mV)
};

// 状态结构
struct sgm41562_state {
    bool ppm_stat;      // PPM状态
    bool therm_stat;    // 热状态
    bool pg_stat;       // 电源良好状态
    uint8_t chrg_stat;  // 充电状态
    
    bool chrg_en;       // 充电使能
    bool hiz_en;        // 高阻模式使能
    bool term_en;       // 终止使能
    bool bat_fault;     // 电池故障
    
    uint8_t health;     // 健康状态
    uint8_t ntc_fault_0; // NTC故障0
    uint8_t ntc_fault_1; // NTC故障1
};

// 设备结构
struct sgm41562_device {
    int i2c_port;                            // I2C端口
    uint8_t i2c_addr;                       // I2C地址
    struct sgm41562_init_data init_data;    // 初始化数据
    struct sgm41562_state state;            // 状态信息
    bool initialized;                        // 初始化标志
};

// 函数声明

/**
 * @brief 绑定外部已初始化的 I2C 主总线（用于复用项目内已有 I2C）
 * @param i2c_master_bus 已创建的 I2C 主总线句柄
 * @return ESP_OK 成功，其他失败
 * @note 与 sgm41xx_i2c_master_init 二选一，禁止重复调用两种初始化路径
 */
esp_err_t sgm41xx_bind_i2c_master_bus(i2c_master_bus_handle_t i2c_master_bus);

/**
 * @brief 初始化I2C主设备
 * @param scl_io SCL引脚
 * @param sda_io SDA引脚
 * @return ESP_OK成功，其他失败
 * @note 与 sgm41xx_bind_i2c_master_bus 二选一；若项目已有全局 I2C 总线，优先使用 bind 接口
 */
esp_err_t sgm41xx_i2c_master_init(const int scl_io, const int sda_io);

/**
 * @brief 初始化SGM41562芯片
 * @param chrg_voltage 充电截止电压 (mV)，当电池电压达到此值时停止充电
 * @param chrg_current 充电电流 (mA)
 * @param discharge_current 放电电流限制 (mA)
 * @param ntc_enable   使能NTC温度检测
                       note: 需要禁用NTC,未接入该电阻,改用主控检测
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_init(uint16_t chrg_voltage, uint16_t chrg_current, uint16_t discharge_current, bool ntc_enable);

/**
 * @brief 设置充电截止电压（电池电压调节值，CV模式）
 * @param voltage 恒压充电模式的目标电压值 (mV)
 * @return ESP_OK成功，其他失败
 * @note 这是电池电压调节值(regulation voltage)，用于恒压充电模式(CV Mode)
 *       公式：VBAT_REG = 3.6V + 0.015n (V)，范围：3.60V - 4.545V
 *       充电过程：预充电 → 恒流充电(CC) → 恒压充电(CV，电压=VBAT_REG) → 终止(电流降到TERM_I)
 *       当电池电压达到此设定值时，充电器进入恒压模式，电流逐渐减小
 *       当充电电流降到终止电流(TERM_I)时，充电才会停止
 */
esp_err_t sgm41562_set_chrg_vbat_mV(uint16_t voltage);

/**
 * @brief 设置充电电流
 * @param current 电流值 (mA)
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_set_chrg_ichg_mA(uint16_t current);

/**
 * @brief 设置终止电流
 * @param current 电流值 (mA)
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_set_chrg_iterm_mA(uint8_t current);

/**
 * @brief 设置预充电电流
 * @param current 电流值 (mA)，SGM41562 不支持独立设置
 * @return ESP_ERR_NOT_SUPPORTED
 */
esp_err_t sgm41562_set_chrg_ipre_mA(uint16_t current);

/**
 * @brief 设置放电电流限制
 * @param current 放电电流值 (mA)
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_set_discharge_current_mA(uint16_t current);

/**
 * @brief 设置输入电流限制
 * @param current 电流值 (mA)
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_set_iindpm_mA(uint16_t current);

/**
 * @brief 设置输入电压限制
 * @param voltage 电压值 (mV)
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_set_vindpm_mV(uint16_t voltage);

/**
 * @brief 设置系统电压调节
 * @param voltage 电压值 (mV)
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_set_vsys_reg_mV(uint16_t voltage);

/**
 * @brief 设置电池UVLO阈值
 * @param voltage 电压值 (mV)
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_set_vbat_uvlo_mV(uint16_t voltage);

/**
 * @brief 设置看门狗定时器
 * @param timer 定时器值
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_set_wdt_timer(enum sgm41562_wdt_timer timer);

/**
 * @brief 设置充电定时器
 * @param timer 定时器值
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_set_chg_timer(enum sgm41562_chg_timer timer);

/**
 * @brief 使能/禁用充电
 * @param enable true使能，false禁用
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_set_charge_enable(bool enable);

/**
 * @brief 使能/禁用高阻模式
 * @param enable true使能，false禁用
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_set_hiz_enable(bool enable);

/**
 * @brief 使能/禁用终止
 * @param enable true使能，false禁用
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_set_term_enable(bool enable);

/**
 * @brief 使能/禁用安全定时器
 * @param enable true使能，false禁用
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_set_safety_timer_enable(bool enable);

/**
 * @brief 使能/禁用NTC
 * @param enable true使能，false禁用
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_set_ntc_enable(bool enable);

/**
 * @brief 使能/禁用PCB OTP
 * @param enable true使能，false禁用
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_set_pcb_otp_enable(bool enable);

/**
 * @brief 使能/禁用中断
 * @param int_type 中断类型
 * @param enable true使能，false禁用
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_set_int_enable(uint8_t int_type, bool enable);

/**
 * @brief 读取充电状态
 * @return 充电状态枚举值
 */
enum sgm41562_chg_stat sgm41562_read_chrg_stat(void);

/**
 * @brief 读取充电状态
 * @return 充电状态字符串
 */
const char* sgm41562_read_chrg_stat_str(void);

/**
 * @brief 读取电源良好状态
 * @return true电源良好，false电源异常
 */
bool sgm41562_read_pg_stat(void);

/**
 * @brief 读取热状态
 * @return true过热，false正常
 */
bool sgm41562_read_therm_stat(void);

/**
 * @brief 读取PPM状态
 * @return true在PPM模式，false不在PPM模式
 */
bool sgm41562_read_ppm_stat(void);

/**
 * @brief 读取输入DPM状态
 * @return true在DPM模式，false不在DPM模式
 */
bool sgm41562_read_vindpm_stat(void);

/**
 * @brief 读取输入电流限制状态
 * @return true在电流限制，false不在电流限制
 */
bool sgm41562_read_iindpm_stat(void);

/**
 * @brief 读取故障状态
 * @param fault_type 故障类型
 * @return true有故障，false无故障
 */
bool sgm41562_read_fault_stat(uint8_t fault_type);

/**
 * @brief 重置芯片
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_reset(void);

/**
 * @brief 重置看门狗
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_wdt_reset(void);

/**
 * @brief 进入船运模式
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_enter_ship_mode(void);

/**
 * @brief 读取设备ID
 * @param device_id 设备ID指针
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_read_device_id(uint8_t *device_id);

/**
 * @brief 打印所有寄存器值
 */
void sgm41562_show_all_regs(void);

/**
 * @brief 读取寄存器值
 * @param reg_addr 寄存器地址
 * @param value 寄存器值指针
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_read_reg(uint8_t reg_addr, uint8_t *value);

/**
 * @brief 写入寄存器值
 * @param reg_addr 寄存器地址
 * @param value 要写入的值
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_write_reg(uint8_t reg_addr, uint8_t value);

/**
 * @brief 控制各种设置位
 * @param option 控制选项
 * @param enable true使能，false禁用
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_ctrl_setting(enum sgm41562_ctrl_option option, bool enable);

/**
 * @brief 设置看门狗定时器
 * @param timer 定时器值
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_set_watchdog_timer(enum sgm41562_wdt_timer timer);

/**
 * @brief 更新寄存器位
 * @param reg_addr 寄存器地址
 * @param mask 位掩码
 * @param value 位值
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_update_reg_bits(uint8_t reg_addr, uint8_t mask, uint8_t value);

#ifdef __cplusplus
}
#endif

#endif // ESP_SGM41XX_H_
