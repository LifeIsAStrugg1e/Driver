#ifndef __DHT22_H
#define __DHT22_H

#include "stm32f4xx_hal.h"   /* 根据你的芯片系列修改，如 stm32f4xx_hal.h */

/* ================== 引脚宏定义（根据实际接线修改） ================== */
#define DHT22_GPIO_PORT     GPIOA
#define DHT22_GPIO_PIN      GPIO_PIN_5
#define DHT22_GPIO_CLK_EN() __HAL_RCC_GPIOA_CLK_ENABLE()

/* ================== 数据结构定义 ================== */
typedef struct
{
    float temperature;   /* 温度：-40.0 ~ 80.0 ℃，精度 0.1℃ */
    float humidity;      /* 湿度：0.0 ~ 100.0 %RH，精度 0.1%RH */
    uint8_t status;      /* 0 = 成功, 其他 = 错误码 */
} DHT22_DataTypeDef;

/* 错误码定义 */
#define DHT22_OK            0x00
#define DHT22_ERR_NO_RESPONSE   0x01   /* 传感器无响应 */
#define DHT22_ERR_TIMEOUT       0x02   /* 读取超时 */
#define DHT22_ERR_CHECKSUM      0x03   /* 校验和错误 */

/* ================== 函数声明 ================== */
void        DHT22_Init(void);
uint8_t     DHT22_Read(DHT22_DataTypeDef *data);

#endif /* __DHT22_H */
