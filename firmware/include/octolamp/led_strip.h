#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "octolamp/animation_mode.h"

typedef struct octolamp_rgb
{
    uint8_t r;
    uint8_t g;
    uint8_t b;
} octolamp_rgb_t;

bool octolamp_led_strip_init(void);
size_t octolamp_led_strip_max_length(void);
size_t octolamp_led_strip_length(void);
bool octolamp_led_strip_set_length(size_t length);
void octolamp_led_strip_fill(octolamp_rgb_t color);
void octolamp_led_strip_render_animation(octolamp_animation_mode_t mode, size_t phase);
void octolamp_led_strip_render_rainbow_fade(size_t phase);
void octolamp_led_strip_render_rainbow_chase(size_t phase);
void octolamp_led_strip_render_aurora(size_t phase);
void octolamp_led_strip_render_sunset_pulse(size_t phase);
void octolamp_led_strip_render_twinkle(size_t phase);
void octolamp_led_strip_set_pixel(size_t index, octolamp_rgb_t color);
void octolamp_led_strip_show(void);
