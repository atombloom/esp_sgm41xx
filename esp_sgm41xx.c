#include "esp_sgm41xx.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_log.h"

#include "driver/gpio.h"
#include "driver/i2c_master.h"


static const char *TAG = "SGM41XX";

#define I2C_MASTER_FREQ_HZ 400000 // I2C频率.fix to 400KHz

// 全局设备结构
static struct sgm41562_device sgm41562_dev = {
    .i2c_port = I2C_NUM_0,
    .i2c_addr = SGM41XX_I2C_ADDR,
    .initialized = false
};

// 当项目已经有统一 I2C 主总线时，使用该设备句柄读写寄存器，避免重复安装 I2C 驱动。
static i2c_master_dev_handle_t sgm41xx_i2c_device_handle = NULL;
// 记录组件内部创建的 I2C 主总线，便于兼容独立使用场景。
static i2c_master_bus_handle_t sgm41xx_internal_i2c_bus_handle = NULL;

esp_err_t sgm41xx_bind_i2c_master_bus(i2c_master_bus_handle_t i2c_master_bus) {
    if (i2c_master_bus == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    if (sgm41xx_i2c_device_handle != NULL) {
        return ESP_OK;
    }

    i2c_device_config_t sgm41xx_i2c_device_config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = SGM41XX_I2C_ADDR,
        .scl_speed_hz = I2C_MASTER_FREQ_HZ,
    };

    esp_err_t bind_result = i2c_master_bus_add_device(
        i2c_master_bus,
        &sgm41xx_i2c_device_config,
        &sgm41xx_i2c_device_handle
    );
    if (bind_result != ESP_OK) {
        ESP_LOGE(TAG, "绑定外部I2C总线失败: %s", esp_err_to_name(bind_result));
        return bind_result;
    }

    ESP_LOGI(TAG, "已绑定到外部I2C主总线，地址: 0x%02X", SGM41XX_I2C_ADDR);
    return ESP_OK;
}

/**
 * @brief 初始化I2C主设备
 * @param scl_io SCL引脚
 * @param sda_io SDA引脚
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41xx_i2c_master_init(const int scl_io, const int sda_io) {
    if (sgm41xx_i2c_device_handle != NULL) {
        // 已经初始化/绑定过设备句柄时直接返回，避免重复创建。
        return ESP_OK;
    }

    if (scl_io < 0 || sda_io < 0 || scl_io == sda_io) {
        ESP_LOGE(TAG, "I2C参数无效: scl=%d, sda=%d", scl_io, sda_io);
        return ESP_ERR_INVALID_ARG;
    }

    i2c_master_bus_config_t i2c_master_bus_config = {
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .i2c_port = sgm41562_dev.i2c_port,
        .scl_io_num = scl_io,
        .sda_io_num = sda_io,
        .flags.enable_internal_pullup = true,
        .glitch_ignore_cnt = 7,
    };

    esp_err_t create_bus_result = i2c_new_master_bus(
        &i2c_master_bus_config,
        &sgm41xx_internal_i2c_bus_handle
    );
    if (create_bus_result != ESP_OK) {
        ESP_LOGE(TAG, "创建I2C主总线失败: %s", esp_err_to_name(create_bus_result));
        return create_bus_result;
    }

    esp_err_t bind_device_result = sgm41xx_bind_i2c_master_bus(sgm41xx_internal_i2c_bus_handle);
    if (bind_device_result != ESP_OK) {
        ESP_LOGE(TAG, "绑定SGM41XX设备失败: %s", esp_err_to_name(bind_device_result));
        (void)i2c_del_master_bus(sgm41xx_internal_i2c_bus_handle);
        sgm41xx_internal_i2c_bus_handle = NULL;
        return bind_device_result;
    }

    ESP_LOGI(TAG, "I2C初始化成功: SCL=%d, SDA=%d", scl_io, sda_io);
    return ESP_OK;
}

/**
 * @brief sgm41xx写寄存器操作
 * @note  根据芯片手册操作时序实现
 * @param [in]
 * @return
 */
esp_err_t sgm41562_write_reg(uint8_t reg, uint8_t value) {
    if (sgm41xx_i2c_device_handle == NULL) {
        ESP_LOGE(TAG, "i2c device未绑定，请先调用 sgm41xx_bind_i2c_master_bus");
        return ESP_ERR_INVALID_STATE;
    }

    uint8_t write_buffer[2] = {reg, value};
    esp_err_t write_result = i2c_master_transmit(
        sgm41xx_i2c_device_handle,
        write_buffer,
        sizeof(write_buffer),
        -1
    );
    if (write_result != ESP_OK) {
        ESP_LOGW(TAG, "i2c write fail!");
    }
    return write_result;
}

/**
 * @brief sgm41xx读寄存器操作
 * @note  根据芯片手册操作时序实现
 * @param [in]
 * @return
 */
esp_err_t sgm41562_read_reg(uint8_t reg, uint8_t *value) {
    if (sgm41xx_i2c_device_handle == NULL) {
        ESP_LOGE(TAG, "i2c device未绑定，请先调用 sgm41xx_bind_i2c_master_bus");
        return ESP_ERR_INVALID_STATE;
    }

    esp_err_t read_result = i2c_master_transmit_receive(
        sgm41xx_i2c_device_handle,
        &reg,
        1,
        value,
        1,
        -1
    );
    if (read_result != ESP_OK) {
        ESP_LOGW(TAG, "i2c read fail!");
        return ESP_FAIL;
    }
    return ESP_OK;
}

/**
 * @brief 更新寄存器位
 * @param reg_addr 寄存器地址
 * @param mask 位掩码
 * @param value 位值
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_update_reg_bits(uint8_t reg_addr, uint8_t mask, uint8_t value) {
    uint8_t reg_val;
    esp_err_t ret;
    
    // 读取当前寄存器值
    ret = sgm41562_read_reg(reg_addr, &reg_val);
    if (ret != ESP_OK) {
        return ret;
    }
    
    // 清除要修改的位
    reg_val &= ~mask;
    // 设置新的位值
    reg_val |= (value & mask);
    
    // 写回寄存器
    return sgm41562_write_reg(reg_addr, reg_val);
}

/**
 * @brief 初始化SGM41562芯片
 * @note  默认参数:
          
 * @param chrg_voltage 充电截止电压 (mV)，当电池电压达到此值时停止充电
 * @param chrg_current 充电电流 (mA)
 * @param discharge_current 放电电流限制 (mA)
 * @param ntc_enable   使能NTC温度检测
                       note: 需要禁用NTC,未接入该电阻,改用主控检测
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_init(uint16_t chrg_voltage, uint16_t chrg_current, uint16_t discharge_current, bool ntc_enable) {
    esp_err_t ret;
    uint8_t device_id;
    
    ESP_LOGI(TAG, "初始化SGM41562，充电截止电压: %dmV，充电电流: %dmA，放电电流限制: %dmA",
              chrg_voltage, chrg_current, discharge_current);
    
    // 读取设备ID验证通信
    ret = sgm41562_read_device_id(&device_id);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Read device id failed, please check I2C connection");
        return ret;
    }
    ESP_LOGI(TAG, "Detect SGM41562, device id: 0x%02X", device_id);
    
    // 设置默认参数
    sgm41562_dev.init_data.ichg = chrg_current;
    sgm41562_dev.init_data.vreg = chrg_voltage;
    const int input_current_limit_ma = 500; // 500mA输入限制
    sgm41562_dev.init_data.ilim = input_current_limit_ma;
    sgm41562_dev.init_data.iterm = 31;      // 默认31mA终止电流
    sgm41562_dev.init_data.iprechg = 128;    // 默认128mA预充电电流
    sgm41562_dev.init_data.dischg = discharge_current; // 使用初始化入参设置放电电流
    sgm41562_dev.init_data.vlim = 3000;      // 默认3V最小系统电压
    sgm41562_dev.init_data.max_ichg = 2000;  // 最大2A充电电流
    sgm41562_dev.init_data.max_vreg = 4500;  // 最大4.5V调节电压
    
    // 配置充电参数
    ret = sgm41562_set_chrg_vbat_mV(chrg_voltage);
    if (ret != ESP_OK) return ret;
    
    ret = sgm41562_set_chrg_ichg_mA(chrg_current);
    if (ret != ESP_OK) return ret;
    
    ret = sgm41562_set_chrg_iterm_mA(31);
    if (ret != ESP_OK) return ret;
    
    ret = sgm41562_set_chrg_ipre_mA(128);
    if (ret != ESP_OK) return ret;
    
    // 设置放电电流限制为初始化传入值
    ret = sgm41562_set_discharge_current_mA(discharge_current);
    if (ret != ESP_OK) return ret;
    
    ret = sgm41562_set_iindpm_mA(input_current_limit_ma);
    if (ret != ESP_OK) return ret;
    
    ret = sgm41562_set_vindpm_mV(4600);
    if (ret != ESP_OK) return ret;
    
    ret = sgm41562_set_vsys_reg_mV(4550);
    if (ret != ESP_OK) return ret;
    
    ret = sgm41562_set_vbat_uvlo_mV(2800);
    if (ret != ESP_OK) return ret;
    
    // 配置系统控制
    ret = sgm41562_set_wdt_timer(SGM41562_WDT_TIMER_80S); 
    if (ret != ESP_OK) return ret;

    ret = sgm41562_set_chg_timer(SGM41562_CHG_TIMER_8H);
    if (ret != ESP_OK) return ret;
    
    // 使能功能
    ret = sgm41562_set_term_enable(true);
    if (ret != ESP_OK) return ret;
    
    ret = sgm41562_set_safety_timer_enable(true);
    if (ret != ESP_OK) return ret;

    // 使能NTC温度检测
    if (ntc_enable) {
        ret = sgm41562_set_ntc_enable(true);
        if (ret != ESP_OK) return ret;
    } else {
        ret = sgm41562_set_ntc_enable(false);
        if (ret != ESP_OK) return ret;
    }
    if (ret != ESP_OK) return ret;
    
    ret = sgm41562_set_pcb_otp_enable(true);
    if (ret != ESP_OK) return ret;
    
#if 0 // 使能中断
    ret = sgm41562_set_int_enable(SGM41562_PG_INT_CTL, true);
    if (ret != ESP_OK) return ret;
    
    ret = sgm41562_set_int_enable(SGM41562_EOC_INT_CTL, true);
    if (ret != ESP_OK) return ret;
    
    ret = sgm41562_set_int_enable(SGM41562_CHG_STATUS_INT_CTL, true);
    if (ret != ESP_OK) return ret;
    
    ret = sgm41562_set_int_enable(SGM41562_NTC_INT_CTL, true);
    if (ret != ESP_OK) return ret;
    
    ret = sgm41562_set_int_enable(SGM41562_BATOVP_INT_CTL, true);
    if (ret != ESP_OK) return ret;
#endif

    // 关闭看门狗放电控制
    ret = sgm41562_ctrl_setting(SGM41562_CTRL_EN_WD_DISCHG, false);
    if (ret != ESP_OK) return ret;

    // 关闭看门定时器
    ret = sgm41562_set_wdt_timer(SGM41562_WDT_TIMER_DISABLE);
    if (ret != ESP_OK) return ret;
    
    // 使能充电
    ret = sgm41562_set_charge_enable(true);
    if (ret != ESP_OK) return ret;
    
    sgm41562_dev.initialized = true;
    ESP_LOGI(TAG, "SGM41562初始化完成");
    
    return ESP_OK;
}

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
esp_err_t sgm41562_set_chrg_vbat_mV(uint16_t voltage) {
    if (voltage < 3600 || voltage > 4545) {
        ESP_LOGE(TAG, "充电截止电压超出范围: %dmV (3600-4545mV)", voltage);
        return ESP_ERR_INVALID_ARG;
    }
    
    // 转换为寄存器值 (电压-3600)/15
    uint8_t reg_val = (voltage - 3600) / 15;
    
    ESP_LOGI(TAG, "设置充电截止电压: %dmV -> 0x%02X", voltage, reg_val);
    return sgm41562_update_reg_bits(SGM41562_CHRG_REG_4, 
                                   SGM41562_VBAT_REG_MASK, 
                                   reg_val << 2);
}

/**
 * @brief 设置充电电流
 * @param current 电流值 (mA)
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_set_chrg_ichg_mA(uint16_t current) {
    if (current < 8 || current > 456) {
        ESP_LOGE(TAG, "充电电流超出范围: %dmA (8-456mA)", current);
        return ESP_ERR_INVALID_ARG;
    }
    
    // 转换为寄存器值 (电流-8)/8
    uint8_t reg_val = (current - 8) / 8;
    
    ESP_LOGI(TAG, "设置充电电流: %dmA -> 0x%02X", current, reg_val);
    return sgm41562_update_reg_bits(SGM41562_CHRG_REG_2, 
                                   SGM41562_FAST_ICC_MASK, 
                                   reg_val);
}

/**
 * @brief 设置终止电流
 * @param current 电流值 (mA)
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_set_chrg_iterm_mA(uint8_t current) {
    if (current < 1 || current > 31) {
        ESP_LOGE(TAG, "终止电流超出范围: %dmA (1-31mA)", current);
        return ESP_ERR_INVALID_ARG;
    }
    
    // 转换为寄存器值 (电流-1)/2
    uint8_t reg_val = (current - 1) / 2;
    
    ESP_LOGI(TAG, "设置终止电流: %dmA -> 0x%02X", current, reg_val);
    return sgm41562_update_reg_bits(SGM41562_CHRG_REG_3, 
                                   SGM41562_TERM_I_MASK, 
                                   reg_val);
}

/**
 * @brief 设置预充电电流
 * @param current 电流值 (mA)
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_set_chrg_ipre_mA(uint16_t current) {
    if (current < 8 || current > 456) {
        ESP_LOGE(TAG, "预充电电流超出范围: %dmA (8-456mA)", current);
        return ESP_ERR_INVALID_ARG;
    }
    
    // 转换为寄存器值 (电流-8)/8
    uint8_t reg_val = (current - 8) / 8;
    
    ESP_LOGI(TAG, "设置预充电电流: %dmA -> 0x%02X", current, reg_val);
    return sgm41562_update_reg_bits(SGM41562_CHRG_REG_2, 
                                   SGM41562_FAST_ICC_MASK, 
                                   reg_val);
}

/**
 * @brief 设置放电电流限制
 * @param current 放电电流值 (mA)
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_set_discharge_current_mA(uint16_t current) {
    if (current < 400 || current > 3200) {
        ESP_LOGE(TAG, "放电电流超出范围: %dmA (400-3200mA)", current);
        return ESP_ERR_INVALID_ARG;
    }
    
    // 转换为微安
    uint32_t current_uA = current * 1000;
    
    // 转换为寄存器值 (电流-400000)/200000
    uint8_t reg_val = (current_uA - SGM41562_DSCHG_I_MIN_uA) / SGM41562_DSCHG_I_STEP_uA;
    
    // 左移4位到高4位 (bit7-bit4)
    reg_val = reg_val << 4;
    
    ESP_LOGI(TAG, "设置放电电流: %dmA -> 0x%02X", current, reg_val);
    return sgm41562_update_reg_bits(SGM41562_CHRG_REG_3, 
                                   SGM41562_DSCHG_I_MASK, 
                                   reg_val);
}

/**
 * @brief 设置输入电流限制
 * @param current 电流值 (mA)
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_set_iindpm_mA(uint16_t current) {
    if (current < 50 || current > 500) {
        ESP_LOGE(TAG, "输入电流限制超出范围: %dmA (50-500mA)", current);
        return ESP_ERR_INVALID_ARG;
    }
    
    // 转换为寄存器值 (电流-50)/30
    uint8_t reg_val = (current - 50) / 30;
    
    ESP_LOGI(TAG, "设置输入电流限制: %dmA -> 0x%02X", current, reg_val);
    return sgm41562_update_reg_bits(SGM41562_CHRG_REG_0, 
                                   SGM41562_IINDPM_I_MASK, 
                                   reg_val);
}

/**
 * @brief 设置输入电压限制
 * @param voltage 电压值 (mV)
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_set_vindpm_mV(uint16_t voltage) {
    if (voltage < 3880 || voltage > 5080) {
        ESP_LOGE(TAG, "输入电压限制超出范围: %dmV (3880-5080mV)", voltage);
        return ESP_ERR_INVALID_ARG;
    }
    
    // 转换为寄存器值 (电压-3880)/80
    uint8_t reg_val = (voltage - 3880) / 80;
    
    ESP_LOGI(TAG, "设置输入电压限制: %dmV -> 0x%02X", voltage, reg_val);
    return sgm41562_update_reg_bits(SGM41562_CHRG_REG_0, 
                                   SGM41562_VINDPM_V_MASK, 
                                   reg_val << 4);
}

/**
 * @brief 设置系统电压调节
 * @param voltage 电压值 (mV)
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_set_vsys_reg_mV(uint16_t voltage) {
    if (voltage < 4200 || voltage > 4950) {
        ESP_LOGE(TAG, "系统电压调节超出范围: %dmV (4200-4950mV)", voltage);
        return ESP_ERR_INVALID_ARG;
    }
    
    // 转换为寄存器值 (电压-4200)/50
    uint8_t reg_val = (voltage - 4200) / 50;
    
    ESP_LOGI(TAG, "设置系统电压调节: %dmV -> 0x%02X", voltage, reg_val);
    return sgm41562_update_reg_bits(SGM41562_CHRG_REG_7, 
                                   SGM41562_VSYS_REG_MASK, 
                                   reg_val);
}

/**
 * @brief 设置电池UVLO阈值
 * @param voltage 电压值 (mV)
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_set_vbat_uvlo_mV(uint16_t voltage) {
    if (voltage < 2400 || voltage > 3030) {
        ESP_LOGE(TAG, "电池UVLO阈值超出范围: %dmV (2400-3030mV)", voltage);
        return ESP_ERR_INVALID_ARG;
    }
    
    // 转换为寄存器值 (电压-2400)/90
    uint8_t reg_val = (voltage - 2400) / 90;
    
    ESP_LOGI(TAG, "设置电池UVLO阈值: %dmV -> 0x%02X", voltage, reg_val);
    return sgm41562_update_reg_bits(SGM41562_CHRG_REG_1, 
                                   SGM41562_VBAT_UVLO_MASK, 
                                   reg_val);
}

/**
 * @brief 设置看门狗定时器
 * @param timer 定时器值
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_set_wdt_timer(enum sgm41562_wdt_timer timer) {
    if (timer >= SGM41562_WDT_TIMER_MAX) {
        ESP_LOGE(TAG, "无效的看门狗定时器值: %d", timer);
        return ESP_ERR_INVALID_ARG;
    }
    
    ESP_LOGI(TAG, "设置看门狗定时器: %d", timer);
    return sgm41562_update_reg_bits(SGM41562_CHRG_REG_5, 
                                   SGM41562_WD_TIMER_MASK, 
                                   timer << 5);
}

/**
 * @brief 设置充电定时器
 * @param timer 定时器值
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_set_chg_timer(enum sgm41562_chg_timer timer) {
    if (timer >= SGM41562_CHG_TIMER_MAX) {
        ESP_LOGE(TAG, "无效的充电定时器值: %d", timer);
        return ESP_ERR_INVALID_ARG;
    }
    
    ESP_LOGI(TAG, "设置充电定时器: %d", timer);
    return sgm41562_update_reg_bits(SGM41562_CHRG_REG_5, 
                                   SGM41562_CHG_TIMER_MASK, 
                                   timer << 1);
}

/**
 * @brief 使能/禁用充电
 * @param enable true使能，false禁用
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_set_charge_enable(bool enable) {
    ESP_LOGI(TAG, "%s充电", enable ? "使能" : "禁用");
    return sgm41562_update_reg_bits(SGM41562_CHRG_REG_1, 
                                   SGM41562_EN_CEB, 
                                   enable ? 0 : SGM41562_EN_CEB);
}

/**
 * @brief 使能/禁用高阻模式
 * @param enable true使能，false禁用
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_set_hiz_enable(bool enable) {
    ESP_LOGI(TAG, "%s高阻模式", enable ? "使能" : "禁用");
    return sgm41562_update_reg_bits(SGM41562_CHRG_REG_1, 
                                   SGM41562_HIZ_EN, 
                                   enable ? SGM41562_HIZ_EN : 0);
}

/**
 * @brief 使能/禁用终止
 * @param enable true使能，false禁用
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_set_term_enable(bool enable) {
    ESP_LOGI(TAG, "%s终止", enable ? "使能" : "禁用");
    return sgm41562_update_reg_bits(SGM41562_CHRG_REG_5, 
                                   SGM41562_EN_TERM, 
                                   enable ? SGM41562_EN_TERM : 0);
}

/**
 * @brief 使能/禁用安全定时器
 * @param enable true使能，false禁用
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_set_safety_timer_enable(bool enable) {
    ESP_LOGI(TAG, "%s安全定时器", enable ? "使能" : "禁用");
    return sgm41562_update_reg_bits(SGM41562_CHRG_REG_5, 
                                   SGM41562_EN_SAFETY_TIMER, 
                                   enable ? SGM41562_EN_SAFETY_TIMER : 0);
}

/**
 * @brief 使能/禁用NTC
 * @param enable true使能，false禁用
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_set_ntc_enable(bool enable) {
    ESP_LOGI(TAG, "%sNTC", enable ? "使能" : "禁用");
    return sgm41562_update_reg_bits(SGM41562_CHRG_REG_6, 
                                   SGM41562_EN_NTC, 
                                   enable ? SGM41562_EN_NTC : 0);
}

/**
 * @brief 使能/禁用PCB OTP
 * @param enable true使能，false禁用
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_set_pcb_otp_enable(bool enable) {
    ESP_LOGI(TAG, "%sPCB OTP", enable ? "使能" : "禁用");
    return sgm41562_update_reg_bits(SGM41562_CHRG_REG_7, 
                                   SGM41562_EN_PCB_OTP, 
                                   enable ? SGM41562_EN_PCB_OTP : 0);
}

/**
 * @brief 使能/禁用中断
 * @param int_type 中断类型
 * @param enable true使能，false禁用
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_set_int_enable(uint8_t int_type, bool enable) {
    ESP_LOGI(TAG, "%s中断类型0x%02X", enable ? "使能" : "禁用", int_type);
    return sgm41562_update_reg_bits(SGM41562_CHRG_REG_6, 
                                   int_type, 
                                   enable ? int_type : 0);
}

/**
 * @brief 读取充电状态
 * @return 充电状态枚举值
 */
enum sgm41562_chg_stat sgm41562_read_chrg_stat(void) {
    uint8_t reg_val;
    enum sgm41562_chg_stat chg_stat = SGM41562_CHG_STAT_NOT_CHRG;
    if (sgm41562_read_reg(SGM41562_CHRG_REG_8, &reg_val) == ESP_OK) {
        uint8_t stat_bits = (reg_val & SGM41562_CHG_STAT_MASK) >> 3;
        switch (stat_bits) {
            case 0:
                chg_stat = SGM41562_CHG_STAT_NOT_CHRG;
                break;
            case 1:
                chg_stat = SGM41562_CHG_STAT_PRECHRG;
                break;
            case 2:
                chg_stat = SGM41562_CHG_STAT_FAST_CHRG;
                break;
            case 3:
                chg_stat = SGM41562_CHG_STAT_TERM_CHRG;
                break;
            default:
                chg_stat = SGM41562_CHG_STAT_NOT_CHRG;
                break;
        }
    }
    return chg_stat;
}

/**
 * @brief 读取充电状态
 * @return 充电状态字符串
 */
const char* sgm41562_read_chrg_stat_str(void) {
    uint8_t reg_val;
    char* chg_stat_str = NULL;
    if (sgm41562_read_reg(SGM41562_CHRG_REG_8, &reg_val) == ESP_OK) {
        uint8_t stat_bits = (reg_val & SGM41562_CHG_STAT_MASK) >> 3;
        switch (stat_bits) {
            case 0:
                chg_stat_str = SGM41562_CHG_STAT_STR_NOT_CHRG;
                break;
            case 1:
                chg_stat_str = SGM41562_CHG_STAT_STR_PRECHRG;
                break;
            case 2:
                chg_stat_str = SGM41562_CHG_STAT_STR_FAST_CHRG;
                break;
            case 3:
                chg_stat_str = SGM41562_CHG_STAT_STR_TERM_CHRG;
                break;
            default:
                chg_stat_str = SGM41562_CHG_STAT_STR_NOT_CHRG;
                break;
        }
    }
    return chg_stat_str;
}

/**
 * @brief 读取电源良好状态
 * @return true电源良好，false电源异常
 */
bool sgm41562_read_pg_stat(void) {
    uint8_t reg_val;
    if (sgm41562_read_reg(SGM41562_CHRG_REG_8, &reg_val) == ESP_OK) {
        return (reg_val & SGM41562_PG_STAT) != 0;
    }
    return false;
}

/**
 * @brief 读取热状态
 * @return true过热，false正常
 */
bool sgm41562_read_therm_stat(void) {
    uint8_t reg_val;
    if (sgm41562_read_reg(SGM41562_CHRG_REG_8, &reg_val) == ESP_OK) {
        return (reg_val & SGM41562_THERM_STAT) != 0;
    }
    return false;
}

/**
 * @brief 读取PPM状态
 * @return true在PPM模式，false不在PPM模式
 */
bool sgm41562_read_ppm_stat(void) {
    uint8_t reg_val;
    if (sgm41562_read_reg(SGM41562_CHRG_REG_8, &reg_val) == ESP_OK) {
        return (reg_val & SGM41562_PPM_STAT) != 0;
    }
    return false;
}

/**
 * @brief 读取输入DPM状态
 * @return true在DPM模式，false不在DPM模式
 */
bool sgm41562_read_vindpm_stat(void) {
    uint8_t reg_val;
    if (sgm41562_read_reg(SGM41562_CHRG_REG_8, &reg_val) == ESP_OK) {
        return (reg_val & SGM41562_IIN_LIM_REL) != 0;
    }
    return false;
}

/**
 * @brief 读取输入电流限制状态
 * @return true在电流限制，false不在电流限制
 */
bool sgm41562_read_iindpm_stat(void) {
    uint8_t reg_val;
    if (sgm41562_read_reg(SGM41562_CHRG_REG_8, &reg_val) == ESP_OK) {
        return (reg_val & SGM41562_IIN_LIM_ADD200) != 0;
    }
    return false;
}

/**
 * @brief 读取故障状态
 * @param fault_type 故障类型
 * @return true有故障，false无故障
 */
bool sgm41562_read_fault_stat(uint8_t fault_type) {
    uint8_t reg_val;
    if (sgm41562_read_reg(SGM41562_CHRG_REG_9, &reg_val) == ESP_OK) {
        return (reg_val & fault_type) != 0;
    }
    return false;
}

/**
 * @brief 重置芯片
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_reset(void) {
    ESP_LOGI(TAG, "重置芯片");
    return sgm41562_update_reg_bits(SGM41562_CHRG_REG_2, 
                                   SGM41562_REG_RST, 
                                   SGM41562_REG_RST);
}

/**
 * @brief 重置看门狗
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_wdt_reset(void) {
    ESP_LOGI(TAG, "重置看门狗");
    return sgm41562_update_reg_bits(SGM41562_CHRG_REG_2, 
                                   SGM41562_WD_RST, 
                                   SGM41562_WD_RST);
}

/**
 * @brief 进入船运模式
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_enter_ship_mode(void) {
    ESP_LOGI(TAG, "进入船运模式");
    return sgm41562_update_reg_bits(SGM41562_CHRG_REG_9, 
                                   SGM41562_EN_SHIP_DGL_MASK, 
                                   0x03 << 6);  // 设置船运模式
}

/**
 * @brief 读取设备ID
 * @param device_id 设备ID指针
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_read_device_id(uint8_t *device_id) {
    if (!device_id) {
        return ESP_ERR_INVALID_ARG;
    }
    return sgm41562_read_reg(SGM41562_CHRG_REG_B, device_id);
}

/**
 * @brief 打印所有寄存器值
 */
void sgm41562_show_all_regs(void) {
    uint8_t reg_val;
    const char *reg_names[] = {
        "REG00(VINDPM/IINDPM)", "REG01(充电设置)", "REG02(快速充电电流)",
        "REG03(放电/终止电流)", "REG04(电池电压)", "REG05(系统控制)",
        "REG06(中断控制)", "REG07(系统控制)", "REG08(状态)",
        "REG09(故障状态)", "REG0A(系统控制)", "REG0B(设备ID)"
    };
    ESP_LOGI(TAG, "=== SGM41562 寄存器值 ===");
    for (int i = 0; i < 12; i++) {
        if (sgm41562_read_reg(i, &reg_val) == ESP_OK) {
            ESP_LOGI(TAG, "%s: 0x%02X", reg_names[i], reg_val);
        } else {
            ESP_LOGE(TAG, "%s: 读取失败", reg_names[i]);
        }
    }
    ESP_LOGI(TAG, "=========================");
}

/**
 * @brief 控制各种设置位
 * @param option 控制选项
 * @param enable true使能，false禁用
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_ctrl_setting(enum sgm41562_ctrl_option option, bool enable) {
    uint8_t reg_addr = 0;
    uint8_t mask = 0;
    
    // 根据选项确定寄存器地址和掩码
    switch (option) {
        case SGM41562_CTRL_RST_DUR:        // 复位持续时间控制
            reg_addr = SGM41562_CHRG_REG_1;
            mask = SGM41562_RST_DUR;
            break;
        case SGM41562_CTRL_HIZ_EN:         // 高阻模式控制
            reg_addr = SGM41562_CHRG_REG_1;
            mask = SGM41562_HIZ_EN;
            break;
        case SGM41562_CTRL_EN_CEB:         // 充电使能控制
            reg_addr = SGM41562_CHRG_REG_1;
            mask = SGM41562_EN_CEB;
            break;
        case SGM41562_CTRL_REG_RST:        // 寄存器复位控制
            reg_addr = SGM41562_CHRG_REG_2;
            mask = SGM41562_REG_RST;
            break;
        case SGM41562_CTRL_WD_RST:         // 看门狗复位控制
            reg_addr = SGM41562_CHRG_REG_2;
            mask = SGM41562_WD_RST;
            break;
        case SGM41562_CTRL_VBAT_PRE:       // VBAT预充电阈值控制
            reg_addr = SGM41562_CHRG_REG_4;
            mask = SGM41562_VBAT_PRE_THRE_uV;
            break;
        case SGM41562_CTRL_VRECH:          // 再充电阈值控制
            reg_addr = SGM41562_CHRG_REG_4;
            mask = SGM41562_VRECH_THRE_uV;
            break;
        case SGM41562_CTRL_EN_WD_DISCHG:   // 看门狗放电控制
            reg_addr = SGM41562_CHRG_REG_5;
            mask = SGM41562_EN_WD_DISCHG;
            break;
        case SGM41562_CTRL_EN_TERM:        // 终止控制
            reg_addr = SGM41562_CHRG_REG_5;
            mask = SGM41562_EN_TERM;
            break;
        case SGM41562_CTRL_EN_SAFETY_TIMER: // 安全定时器控制
            reg_addr = SGM41562_CHRG_REG_5;
            mask = SGM41562_EN_SAFETY_TIMER;
            break;
        case SGM41562_CTRL_EN_TERM_TIMER:   // 终止定时器控制
            reg_addr = SGM41562_CHRG_REG_5;
            mask = SGM41562_EN_TERM_TIMER;
            break;
        case SGM41562_CTRL_EN_NTC:          // NTC控制
            reg_addr = SGM41562_CHRG_REG_6;
            mask = SGM41562_EN_NTC;
            break;
        case SGM41562_CTRL_EN_TMR2X:        // 定时器2X控制
            reg_addr = SGM41562_CHRG_REG_6;
            mask = SGM41562_EN_TMR2X;
            break;
        case SGM41562_CTRL_FET_DIS:         // FET禁用控制
            reg_addr = SGM41562_CHRG_REG_6;
            mask = SGM41562_FET_DIS;
            break;
        case SGM41562_CTRL_PG_INT_CTL:      // PG中断控制
            reg_addr = SGM41562_CHRG_REG_6;
            mask = SGM41562_PG_INT_CTL;
            break;
        case SGM41562_CTRL_EOC_INT_CTL:     // EOC中断控制
            reg_addr = SGM41562_CHRG_REG_6;
            mask = SGM41562_EOC_INT_CTL;
            break;
        case SGM41562_CTRL_CHG_STATUS_INT_CTL: // 充电状态中断控制
            reg_addr = SGM41562_CHRG_REG_6;
            mask = SGM41562_CHG_STATUS_INT_CTL;
            break;
        case SGM41562_CTRL_NTC_INT_CTL:     // NTC中断控制
            reg_addr = SGM41562_CHRG_REG_6;
            mask = SGM41562_NTC_INT_CTL;
            break;
        case SGM41562_CTRL_BATOVP_INT_CTL:  // 电池过压中断控制
            reg_addr = SGM41562_CHRG_REG_6;
            mask = SGM41562_BATOVP_INT_CTL;
            break;
        case SGM41562_CTRL_EN_PCB_OTP:      // PCB OTP控制
            reg_addr = SGM41562_CHRG_REG_7;
            mask = SGM41562_EN_PCB_OTP;
            break;
        case SGM41562_CTRL_EN_VINLOOP:      // VIN环路控制
            reg_addr = SGM41562_CHRG_REG_7;
            mask = SGM41562_EN_VINLOOP;
            break;
        case SGM41562_CTRL_IIN_LIM_REL:     // 输入电流限制释放控制
            reg_addr = SGM41562_CHRG_REG_8;
            mask = SGM41562_IIN_LIM_REL;
            break;
        case SGM41562_CTRL_IIN_LIM_ADD200:  // 输入电流限制增加200mA控制
            reg_addr = SGM41562_CHRG_REG_8;
            mask = SGM41562_IIN_LIM_ADD200;
            break;
        case SGM41562_CTRL_COLD_RESET:      // 冷复位控制
            reg_addr = SGM41562_CHRG_REG_A;
            mask = SGM41562_COLD_RESET;
            break;
        case SGM41562_CTRL_SWITCH_MODE:     // 开关模式控制
            reg_addr = SGM41562_CHRG_REG_A;
            mask = SGM41562_SWITCH_MODE;
            break;
        case SGM41562_CTRL_DIS_VDD:         // 禁用VDD控制
            reg_addr = SGM41562_CHRG_REG_A;
            mask = SGM41562_DIS_VDD;
            break;
        case SGM41562_CTRL_DIS_VINOVP:      // 禁用VIN OVP控制
            reg_addr = SGM41562_CHRG_REG_A;
            mask = SGM41562_DIS_VINOVP;
            break;
        case SGM41562_CTRL_CC_FINE:          // CC精细控制
            reg_addr = SGM41562_CHRG_REG_A;
            mask = SGM41562_CC_FINE;
            break;
        default:
            ESP_LOGE(TAG, "无效的控制选项: %d", option);
            return ESP_ERR_INVALID_ARG;
    }
    
    // 根据使能状态设置或清除位
    uint8_t value = enable ? mask : 0;
    
    ESP_LOGI(TAG, "%s控制选项 %d", enable ? "使能" : "禁用", option);
    return sgm41562_update_reg_bits(reg_addr, mask, value);
}

/**
 * @brief 设置看门狗定时器
 * @param timer 定时器值
 * @return ESP_OK成功，其他失败
 */
esp_err_t sgm41562_set_watchdog_timer(enum sgm41562_wdt_timer timer) {
    if (timer >= SGM41562_WDT_TIMER_MAX) {
        ESP_LOGE(TAG, "无效的看门狗定时器值: %d", timer);
        return ESP_ERR_INVALID_ARG;
    }
    
    ESP_LOGI(TAG, "设置看门狗定时器: %d", timer);
    return sgm41562_update_reg_bits(SGM41562_CHRG_REG_5, 
                                   SGM41562_WD_TIMER_MASK, 
                                   timer << 5);
}
