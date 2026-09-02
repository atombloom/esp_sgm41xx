# SGM41XX 电池管理芯片驱动组件

## 概述

本组件为 SGM41XX 系列电池管理芯片提供 ESP-IDF 驱动支持，目前支持 `SGM41562`。  
该芯片用于单节锂电池充电管理，支持充电参数配置、状态监控、故障检测等功能。

## 功能特性

- 支持 `SGM41562` 充电管理芯片
- 基于 I2C 通信接口
- 支持充电参数配置（电压、电流、定时器等）
- 支持充电状态与故障状态读取
- 支持温度保护与中断控制
- 提供寄存器调试接口

## 支持的芯片

- `SGM41562`: 单节锂电池充电管理芯片

## 硬件连接

### I2C 连接

- SCL: 连接到 ESP32 的 GPIO 引脚（如 GPIO22）
- SDA: 连接到 ESP32 的 GPIO 引脚（如 GPIO21）
- VCC: 连接到 3.3V 电源
- GND: 连接到地
- 上拉电阻: 建议使用 4.7kΩ 上拉电阻

### 电源连接

- VBUS: 连接到 USB 5V 输入
- VBAT: 连接到锂电池正极
- VSYS: 连接到系统电源
- GND: 连接到地

## 基本使用流程

### 1. 初始化 I2C

以下两种方式二选一：

- 方式 A：项目内已有 I2C 主总线时，绑定外部总线（推荐）
- 方式 B：由组件内部创建 I2C 主总线

#### 方式 A：绑定外部 I2C 主总线（推荐）

```c
// i2c_master_bus_handle_t i2c_master_bus 由项目其他模块创建
esp_err_t ret = sgm41xx_bind_i2c_master_bus(i2c_master_bus);
if (ret != ESP_OK) {
    ESP_LOGE(TAG, "绑定外部I2C总线失败: %s", esp_err_to_name(ret));
    return;
}
```

#### 方式 B：组件内部初始化 I2C 主设备

```c
#include "esp_sgm41xx.h"

// 初始化I2C主设备，指定SCL和SDA引脚
esp_err_t ret = sgm41xx_i2c_master_init(GPIO_NUM_22, GPIO_NUM_21);
if (ret != ESP_OK) {
    ESP_LOGE(TAG, "I2C初始化失败: %s", esp_err_to_name(ret));
    return;
}
```

### 2. 初始化 SGM41562 芯片

```c
// 初始化芯片，设置充电电压4.2V，充电电流320mA，放电电流1.5A，禁用NTC检测
esp_err_t ret = sgm41562_init(4200, 320, 1500, false);
if (ret != ESP_OK) {
    ESP_LOGE(TAG, "SGM41562初始化失败: %s", esp_err_to_name(ret));
    return;
}
```

### 3. 配置充电参数

```c
// 设置充电电压为4.2V
sgm41562_set_chrg_vbat_mV(4200);

// 设置充电电流为320mA
sgm41562_set_chrg_ichg_mA(320);

// 设置终止电流为31mA
sgm41562_set_chrg_iterm_mA(31);

// SGM41562 automatically controls the precharge current.

// 设置输入电流限制为500mA
sgm41562_set_iindpm_mA(500);

// 设置输入电压限制为4.6V
sgm41562_set_vindpm_mV(4600);
```

### 4. 配置系统控制

```c
// 使能终止
sgm41562_set_term_enable(true);

// 使能安全定时器
sgm41562_set_safety_timer_enable(true);

// 使能NTC温度保护
sgm41562_set_ntc_enable(true);

// 使能PCB OTP保护
sgm41562_set_pcb_otp_enable(true);
```

### 5. 使能中断

```c
// 使能各种中断
sgm41562_set_int_enable(SGM41562_PG_INT_CTL, true);         // 电源良好中断
sgm41562_set_int_enable(SGM41562_EOC_INT_CTL, true);        // 充电完成中断
sgm41562_set_int_enable(SGM41562_CHG_STATUS_INT_CTL, true); // 充电状态变化中断
sgm41562_set_int_enable(SGM41562_NTC_INT_CTL, true);        // NTC温度中断
sgm41562_set_int_enable(SGM41562_BATOVP_INT_CTL, true);     // 电池过压中断
```

### 6. 使能充电

```c
// 使能充电功能
sgm41562_set_charge_enable(true);
```

## 状态监控

### 读取充电状态

```c
enum sgm41562_chg_stat chg_stat = sgm41562_read_chrg_stat();
switch (chg_stat) {
    case SGM41562_CHG_STAT_NOT_CHRG:
        ESP_LOGI(TAG, "未充电");
        break;
    case SGM41562_CHG_STAT_PRECHRG:
        ESP_LOGI(TAG, "预充电");
        break;
    case SGM41562_CHG_STAT_FAST_CHRG:
        ESP_LOGI(TAG, "快速充电");
        break;
    case SGM41562_CHG_STAT_TERM_CHRG:
        ESP_LOGI(TAG, "终止充电");
        break;
}
```

### 读取电源状态

```c
bool pg_stat = sgm41562_read_pg_stat();
ESP_LOGI(TAG, "电源状态: %s", pg_stat ? "良好" : "异常");
```

### 读取热状态

```c
bool therm_stat = sgm41562_read_therm_stat();
if (therm_stat) {
    ESP_LOGW(TAG, "过热警告！");
}
```

### 读取故障状态

```c
if (sgm41562_read_fault_stat(SGM41562_VIN_FAULT)) {
    ESP_LOGW(TAG, "输入故障");
}
if (sgm41562_read_fault_stat(SGM41562_BAT_FAULT)) {
    ESP_LOGW(TAG, "电池故障");
}
if (sgm41562_read_fault_stat(SGM41562_NTC_HOT_FAULT)) {
    ESP_LOGW(TAG, "NTC过热故障");
}
if (sgm41562_read_fault_stat(SGM41562_NTC_COOL_FAULT)) {
    ESP_LOGW(TAG, "NTC过冷故障");
}
```

## 高级功能

### 看门狗定时器设置

```c
// 设置看门狗定时器
sgm41562_set_wdt_timer(SGM41562_WDT_TIMER_80S);  // 80秒
sgm41562_set_wdt_timer(SGM41562_WDT_TIMER_160S); // 160秒

// 重置看门狗
sgm41562_wdt_reset();
```

### 充电定时器设置

```c
// 设置充电定时器
sgm41562_set_chg_timer(SGM41562_CHG_TIMER_8H);   // 8小时
sgm41562_set_chg_timer(SGM41562_CHG_TIMER_12H);  // 12小时
```

### 高阻模式控制

```c
// 进入高阻模式（降低功耗）
sgm41562_set_hiz_enable(true);

// 退出高阻模式
sgm41562_set_hiz_enable(false);
```

### 船运模式

```c
// 进入船运模式（深度睡眠）
sgm41562_enter_ship_mode();
// 注意：进入船运模式后需要重新上电才能退出
```

## 参数范围

### 充电电压

- 范围: 3600mV - 4545mV
- 步长: 15mV
- 默认值: 4200mV

### 充电电流

- 范围: 8mA - 456mA
- 步长: 8mA
- 默认值: 128mA

### 输入电流限制

- 范围: 50mA - 500mA
- 步长: 30mA
- 默认值: 500mA

### 输入电压限制

- 范围: 3880mV - 5080mV
- 步长: 80mV
- 默认值: 4600mV

### 系统电压调节

- 范围: 4200mV - 4950mV
- 步长: 50mV
- 默认值: 4550mV

### 电池 UVLO 阈值

- 范围: 2400mV - 3030mV
- 步长: 90mV
- 默认值: 2760mV

## 错误处理

### 常见错误码

- `ESP_ERR_INVALID_ARG`: 参数无效（超出范围）
- `ESP_ERR_INVALID_STATE`: 设备未初始化
- `ESP_ERR_TIMEOUT`: I2C 通信超时
- `ESP_ERR_NOT_FOUND`: 设备未找到

### 错误处理示例

```c
esp_err_t ret = sgm41562_set_chrg_vbat_mV(voltage);
if (ret != ESP_OK) {
    switch (ret) {
        case ESP_ERR_INVALID_ARG:
            ESP_LOGE(TAG, "电压值超出范围");
            break;
        case ESP_ERR_INVALID_STATE:
            ESP_LOGE(TAG, "设备未初始化");
            break;
        case ESP_ERR_TIMEOUT:
            ESP_LOGE(TAG, "I2C通信超时");
            break;
        default:
            ESP_LOGE(TAG, "未知错误: %s", esp_err_to_name(ret));
            break;
    }
    return;
}
```

## 调试功能

### 显示所有寄存器值

```c
// 打印所有寄存器的当前值
sgm41562_show_all_regs();
```

### 读取设备 ID

```c
uint8_t device_id;
esp_err_t ret = sgm41562_read_device_id(&device_id);
if (ret == ESP_OK) {
    ESP_LOGI(TAG, "设备ID: 0x%02X", device_id);
}
```

## 注意事项

1. **初始化顺序**: 必须先初始化 I2C，再初始化 SGM41562 芯片
2. **I2C接入方式**: `sgm41xx_bind_i2c_master_bus` 和 `sgm41xx_i2c_master_init` 二选一
3. **参数范围**: 所有参数都有有效范围，超出范围会返回错误
4. **温度保护**: 建议使能 NTC 温度保护功能
5. **安全定时器**: 建议使能安全定时器，防止过充
6. **看门狗**: 定期重置看门狗，避免系统复位
7. **船运模式**: 进入船运模式后需要重新上电才能退出

## 示例代码

完整使用示例请参考 `components/esp_sgm41xx/examples/example_usage.c`。

## 更新

### 1.0.0
* 修复充电参数设置bug. 


