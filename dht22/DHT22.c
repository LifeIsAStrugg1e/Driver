#include "dht22.h"

/* ================== 内部辅助函数 ================== */

/* 微秒级延时（基于 DWT，主频无关） */
static void DHT22_DelayUs(uint32_t us)
{
    uint32_t start = DWT->CYCCNT;
    uint32_t ticks = us * (SystemCoreClock / 1000000U);
    while ((DWT->CYCCNT - start) < ticks);
}

/* 使能 DWT 计数器（在 Init 中调用一次即可） */
static void DHT22_DWT_Init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

/* 引脚输出模式 */
static void DHT22_PinOutput(void)
{
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin   = DHT22_GPIO_PIN;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(DHT22_GPIO_PORT, &gpio);
}

/* 引脚输入模式 */
static void DHT22_PinInput(void)
{
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin  = DHT22_GPIO_PIN;
    gpio.Mode = GPIO_MODE_INPUT;
    gpio.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(DHT22_GPIO_PORT, &gpio);
}

#define DHT22_PIN_HIGH()  HAL_GPIO_WritePin(DHT22_GPIO_PORT, DHT22_GPIO_PIN, GPIO_PIN_SET)
#define DHT22_PIN_LOW()   HAL_GPIO_WritePin(DHT22_GPIO_PORT, DHT22_GPIO_PIN, GPIO_PIN_RESET)
#define DHT22_PIN_READ()  HAL_GPIO_ReadPin(DHT22_GPIO_PORT, DHT22_GPIO_PIN)

/* 等待电平变化，返回 0 成功，超时返回 1。timeout 单位 us */
static uint8_t DHT22_WaitLevel(GPIO_PinState level, uint32_t timeout_us)
{
    uint32_t t = 0;
    while (DHT22_PIN_READ() != level) {
        if (++t > timeout_us) return 1;
        DHT22_DelayUs(1);
    }
    return 0;
}

/* 测量当前电平持续时间（us），用于区分 0 和 1 */
static uint32_t DHT22_MeasureHighTime(void)
{
    uint32_t t = 0;
    while (DHT22_PIN_READ() == GPIO_PIN_SET) {
        if (++t > 200) break;  /* 超时保护 */
        DHT22_DelayUs(1);
    }
    return t;
}

/* ================== 对外接口 ================== */

void DHT22_Init(void)
{
    DHT22_GPIO_CLK_EN();
    DHT22_DWT_Init();
    DHT22_PinOutput();
    DHT22_PIN_HIGH();          /* 总线空闲为高电平 */
    HAL_Delay(1500);           /* 上电后等待传感器稳定 */
}

/**
 * @brief  读取 DHT22 温湿度数据
 * @param  data: 输出的数据结构体指针
 * @retval DHT22_OK 表示成功，其他为错误码
 */
uint8_t DHT22_Read(DHT22_DataTypeDef *data)
{
    uint8_t buf[5] = {0};
    uint8_t i, j;

    data->status = DHT22_OK;

    /* ---------- 主机发送起始信号 ---------- */
    DHT22_PinOutput();
    DHT22_PIN_LOW();
    DHT22_DelayUs(1100);           /* 拉低至少 1ms */
    DHT22_PIN_HIGH();
    DHT22_DelayUs(30);             /* 拉高 20~40us 后释放总线 */
    DHT22_PinInput();

    /* ---------- 等待传感器响应 ---------- */
    if (DHT22_WaitLevel(GPIO_PIN_RESET, 100)) {   /* 响应：低 80us */
        data->status = DHT22_ERR_NO_RESPONSE;
        return data->status;
    }
    if (DHT22_WaitLevel(GPIO_PIN_SET, 120)) {     /* 响应：高 80us */
        data->status = DHT22_ERR_NO_RESPONSE;
        return data->status;
    }

    /* ---------- 接收 40bit 数据 ---------- */
    for (i = 0; i < 5; i++) {
        for (j = 0; j < 8; j++) {
            if (DHT22_WaitLevel(GPIO_PIN_RESET, 150)) {   /* 每位以 50us 低电平开始 */
                data->status = DHT22_ERR_TIMEOUT;
                return data->status;
            }
            if (DHT22_WaitLevel(GPIO_PIN_SET, 80)) {     /* 随后是高电平 */
                data->status = DHT22_ERR_TIMEOUT;
                return data->status;
            }
            DHT22_DelayUs(40);                    /* 40us 后采样判断 */
            buf[i] <<= 1;
            if (DHT22_PIN_READ() == GPIO_PIN_SET) {
                buf[i] |= 1;                      /* 高电平 70us = 1, 26us = 0 */
            }
            /* 等待本位剩余高电平结束 */
            if (DHT22_WaitLevel(GPIO_PIN_RESET, 150)) {
                data->status = DHT22_ERR_TIMEOUT;
                return data->status;
            }
        }
    }

    /* ---------- 校验和检查 ---------- */
    if (((buf[0] + buf[1] + buf[2] + buf[3]) & 0xFF) != buf[4]) {
        data->status = DHT22_ERR_CHECKSUM;
        return data->status;
    }

    /* ---------- 数据解析 ----------
     * 湿度: buf[0]<<8 | buf[1]，单位 0.1%RH
     * 温度: buf[2]<<8 | buf[3]，单位 0.1℃，最高位为符号位
     */
    data->humidity = ((buf[0] << 8) | buf[1]) * 0.1f;

    uint16_t raw_temp = ((uint16_t)(buf[2] & 0x7F) << 8) | buf[3];
    data->temperature = raw_temp * 0.1f;
    if (buf[2] & 0x80) {           /* 负温度 */
        data->temperature = -data->temperature;
    }

    data->status = DHT22_OK;
    return DHT22_OK;
}
