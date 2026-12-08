#include "main.h"
#include "pong.h"
#include "OLED.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define SCR_W            128
#define SCR_H            64
#define FIELD_TOP        10
#define FIELD_BOTTOM     63
#define FIELD_H          (FIELD_BOTTOM - FIELD_TOP + 1)

#define PADDLE_H         14
#define PADDLE_W         2
#define PADDLE_L_X       2
#define PADDLE_R_X       (SCR_W - 2 - PADDLE_W)
#define BALL_SIZE        2

#define BALL_SPEED_START 0.6f
#define BALL_SPEED_MAX   1.6f
#define BALL_SPEEDUP     1.04f
#define MAX_BOUNCE_ANGLE 1.0472f

#define READY_TICKS      (3u * PONG_TICK_HZ)
#define GOAL_TICKS       (1u * PONG_TICK_HZ)
#define OVER_TICKS       (10u * PONG_TICK_HZ)

typedef enum { ST_READY, ST_PLAY, ST_PAUSE, ST_GOAL, ST_OVER } PongState;

typedef struct {
    PongState state;
    float    bx, by;
    float    vx, vy;
    float    speed;
    float    p1y, p2y;
    uint8_t  score1, score2;
    uint8_t  last_scorer;
    uint32_t timer;
} PongGame;

static PongGame g;
static volatile uint16_t in_p1 = 2048, in_p2 = 2048;
static volatile uint8_t  btn_flag = 0;
static uint32_t rng_state = 0x12345678u;

static uint32_t Rand(void)
{
    rng_state = rng_state * 1664525u + 1013904223u;
    return rng_state >> 8;
}

static float RandRange(float a, float b)
{
    return a + (b - a) * (float)(Rand() & 0xFFFFu) / 65535.0f;
}

static void SetLeds(uint8_t p1_on, uint8_t p2_on)
{
    HAL_GPIO_WritePin(PONG_LED_P1_PORT, PONG_LED_P1_PIN, p1_on ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(PONG_LED_P2_PORT, PONG_LED_P2_PIN, p2_on ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

static float AdcToPaddleY(uint16_t adc, uint8_t invert)
{
    if (adc > 4095u) adc = 4095u;
    if (invert) adc = (uint16_t)(4095u - adc);
    return (float)FIELD_TOP + (float)adc * (float)(FIELD_H - PADDLE_H) / 4095.0f;
}

static void ServeBall(int8_t dir)
{
    g.bx    = (SCR_W - BALL_SIZE) / 2.0f;
    g.by    = FIELD_TOP + (FIELD_H - BALL_SIZE) / 2.0f + RandRange(-15.0f, 15.0f);
    g.speed = BALL_SPEED_START;
    float a = RandRange(-0.5f, 0.5f);
    g.vx    = (float)dir * g.speed * cosf(a);
    g.vy    = g.speed * sinf(a);
}

static void NewMatch(void)
{
    g.score1 = 0;
    g.score2 = 0;
    g.state  = ST_READY;
    g.timer  = 0;
    SetLeds(0, 0);
    ServeBall((Rand() & 1u) ? 1 : -1);
}

static void BounceFromPaddle(float paddle_y, int8_t new_dir)
{
    float ball_c = g.by + BALL_SIZE / 2.0f;
    float pad_c  = paddle_y + PADDLE_H / 2.0f;
    float rel    = (ball_c - pad_c) / (PADDLE_H / 2.0f + BALL_SIZE / 2.0f);
    if (rel >  1.0f) rel =  1.0f;
    if (rel < -1.0f) rel = -1.0f;

    float angle = rel * MAX_BOUNCE_ANGLE;
    g.speed *= BALL_SPEEDUP;
    if (g.speed > BALL_SPEED_MAX) g.speed = BALL_SPEED_MAX;

    g.vx = (float)new_dir * g.speed * cosf(angle);
    g.vy = g.speed * sinf(angle);
}

static void Goal(uint8_t scorer)
{
    if (scorer == 1) g.score1++; else g.score2++;
    g.last_scorer = scorer;
    g.timer = 0;
    SetLeds(scorer == 1, scorer == 2);

    if (g.score1 >= PONG_WIN_SCORE || g.score2 >= PONG_WIN_SCORE)
        g.state = ST_OVER;
    else
        g.state = ST_GOAL;
}

static void StepBall(void)
{
    float prev_x = g.bx;
    g.bx += g.vx;
    g.by += g.vy;

    const float min_y = (float)FIELD_TOP;
    const float max_y = (float)(FIELD_BOTTOM + 1 - BALL_SIZE);
    if (g.by < min_y) { g.by = 2.0f * min_y - g.by; g.vy = -g.vy; }
    if (g.by > max_y) { g.by = 2.0f * max_y - g.by; g.vy = -g.vy; }

    const float l_edge = (float)(PADDLE_L_X + PADDLE_W);
    if (g.vx < 0.0f && prev_x >= l_edge && g.bx < l_edge) {
        if (g.by + BALL_SIZE >= g.p1y && g.by <= g.p1y + PADDLE_H) {
            g.bx = l_edge;
            BounceFromPaddle(g.p1y, +1);
        }
    }

    const float r_edge = (float)(PADDLE_R_X - BALL_SIZE);
    if (g.vx > 0.0f && prev_x <= r_edge && g.bx > r_edge) {
        if (g.by + BALL_SIZE >= g.p2y && g.by <= g.p2y + PADDLE_H) {
            g.bx = r_edge;
            BounceFromPaddle(g.p2y, -1);
        }
    }

    if (g.bx < -(float)BALL_SIZE)      Goal(2);
    else if (g.bx > (float)SCR_W)      Goal(1);
}

void Pong_Seed(uint32_t seed)
{
    rng_state ^= seed * 2654435761u;
}

void Pong_Init(void)
{
    memset(&g, 0, sizeof(g));
    g.p1y = g.p2y = AdcToPaddleY(2048, 0);
    NewMatch();
}

void Pong_SetPaddleInputs(uint16_t adc_p1, uint16_t adc_p2)
{
    in_p1 = adc_p1;
    in_p2 = adc_p2;
}

void Pong_ButtonPressed(void)
{
    btn_flag = 1;
}

void Pong_Tick(void)
{
    uint8_t btn = btn_flag;
    btn_flag = 0;
    g.timer++;

    g.p1y = AdcToPaddleY(in_p1, POT_P1_INVERT);
    g.p2y = AdcToPaddleY(in_p2, POT_P2_INVERT);

    switch (g.state) {
    case ST_READY:
        if (btn || g.timer >= READY_TICKS) { g.state = ST_PLAY; g.timer = 0; }
        break;

    case ST_PLAY:
        if (btn) { g.state = ST_PAUSE; g.timer = 0; break; }
        StepBall();
        break;

    case ST_PAUSE:
        if (btn) { g.state = ST_PLAY; g.timer = 0; }
        break;

    case ST_GOAL:
        if (g.timer >= GOAL_TICKS) {
            SetLeds(0, 0);
            ServeBall(g.last_scorer == 1 ? +1 : -1);
            g.state = ST_PLAY;
            g.timer = 0;
        }
        break;

    case ST_OVER: {
        uint8_t on = (uint8_t)((g.timer / (PONG_TICK_HZ / 4u)) & 1u);
        SetLeds(g.last_scorer == 1 ? on : 0, g.last_scorer == 2 ? on : 0);
        if (btn || g.timer >= OVER_TICKS) NewMatch();
        break;
    }
    }
}

static void FillRect(int x, int y, int w, int h, OLED_Color color)
{
    for (int yy = y; yy < y + h; yy++) {
        if (yy < 0 || yy >= SCR_H) continue;
        for (int xx = x; xx < x + w; xx++) {
            if (xx < 0 || xx >= SCR_W) continue;
            OLED_DrawPixel((uint8_t)xx, (uint8_t)yy, color);
        }
    }
}

static void TextAt(int x, int y, const char *s, FontDef font)
{
    OLED_SetCursor((uint8_t)x, (uint8_t)y);
    OLED_WriteString((char *)s, font, WHITE);
}

static int TextWidth(const char *s, FontDef font)
{
    return (int)strlen(s) * font.FontWidth;
}

static void OverlayText(int y, const char *s, FontDef font)
{
    int w = TextWidth(s, font);
    int x = (SCR_W - w) / 2;
    FillRect(x - 2, y - 2, w + 4, font.FontHeight + 4, BLACK);
    TextAt(x, y, s, font);
}

void Pong_Render(void)
{
    PongGame s;
    char buf[24];

    __disable_irq();
    s = g;
    __enable_irq();

    OLED_Fill(BLACK);

    TextAt(0, 0, "P1", Font_6x8);
    TextAt(SCR_W - 12, 0, "P2", Font_6x8);
    snprintf(buf, sizeof(buf), "%u : %u", (unsigned)s.score1, (unsigned)s.score2);
    TextAt((SCR_W - TextWidth(buf, Font_6x8)) / 2, 0, buf, Font_6x8);
    OLED_DrawLine(0, 8, SCR_W - 1, 8, WHITE);

    for (int y = FIELD_TOP; y <= FIELD_BOTTOM; y += 4)
        FillRect(SCR_W / 2 - 1, y, 1, 2, WHITE);

    FillRect(PADDLE_L_X, (int)(s.p1y + 0.5f), PADDLE_W, PADDLE_H, WHITE);
    FillRect(PADDLE_R_X, (int)(s.p2y + 0.5f), PADDLE_W, PADDLE_H, WHITE);

    if (s.state == ST_PLAY || s.state == ST_PAUSE || s.state == ST_READY)
        FillRect((int)(s.bx + 0.5f), (int)(s.by + 0.5f), BALL_SIZE, BALL_SIZE, WHITE);

    switch (s.state) {
    case ST_READY: {
        uint32_t left = (READY_TICKS - s.timer + PONG_TICK_HZ - 1u) / PONG_TICK_HZ;
        OverlayText(13, "PONG", Font_16x26);
        snprintf(buf, sizeof(buf), "START: GOMB  %lu", (unsigned long)left);
        OverlayText(47, buf, Font_6x8);
        break;
    }
    case ST_PAUSE:
        OverlayText(28, "SZUNET", Font_11x18);
        break;
    case ST_GOAL:
        snprintf(buf, sizeof(buf), "GOL! P%u", (unsigned)s.last_scorer);
        OverlayText(28, buf, Font_11x18);
        break;
    case ST_OVER:
        snprintf(buf, sizeof(buf), "P%u NYERT!", (unsigned)s.last_scorer);
        OverlayText(18, buf, Font_11x18);
        OverlayText(46, "Uj jatek: GOMB", Font_6x8);
        break;
    default:
        break;
    }

    OLED_UpdateScreen();
}
