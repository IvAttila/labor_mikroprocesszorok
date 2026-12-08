#ifndef PONG_H
#define PONG_H

#include "main.h"
#include <stdint.h>

#define PONG_TICK_HZ     100u
#define PONG_WIN_SCORE   5u

#ifndef LED_P1_Pin
#define LED_P1_Pin           GPIO_PIN_14
#define LED_P1_GPIO_Port     GPIOD
#endif
#ifndef LED_P2_Pin
#define LED_P2_Pin           GPIO_PIN_15
#define LED_P2_GPIO_Port     GPIOD
#endif
#ifndef BTN_START_Pin
#define BTN_START_Pin        GPIO_PIN_12
#define BTN_START_GPIO_Port  GPIOF
#endif

#define PONG_LED_P1_PORT     LED_P1_GPIO_Port
#define PONG_LED_P1_PIN      LED_P1_Pin
#define PONG_LED_P2_PORT     LED_P2_GPIO_Port
#define PONG_LED_P2_PIN      LED_P2_Pin
#define PONG_BTN_START_PORT  BTN_START_GPIO_Port
#define PONG_BTN_START_PIN   BTN_START_Pin

#define POT_P1_ADC_CHANNEL   ADC_CHANNEL_3
#define POT_P2_ADC_CHANNEL   ADC_CHANNEL_10

#define POT_P1_INVERT        0
#define POT_P2_INVERT        0

void Pong_Init(void);
void Pong_Seed(uint32_t seed);
void Pong_Tick(void);
void Pong_SetPaddleInputs(uint16_t adc_p1, uint16_t adc_p2);
void Pong_ButtonPressed(void);
void Pong_Render(void);

#endif
