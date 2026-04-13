#pragma once

#include <stdbool.h>
#include <stddef.h>

typedef enum octolamp_animation_mode
{
    OCTOLAMP_ANIMATION_MODE_RAINBOW_CHASE = 0,
    OCTOLAMP_ANIMATION_MODE_RAINBOW_FADE,
    OCTOLAMP_ANIMATION_MODE_AURORA,
    OCTOLAMP_ANIMATION_MODE_SUNSET_PULSE,
    OCTOLAMP_ANIMATION_MODE_TWINKLE,
} octolamp_animation_mode_t;

typedef struct octolamp_animation_mode_option
{
    octolamp_animation_mode_t mode;
    const char *slug;
    const char *label;
    const char *description;
} octolamp_animation_mode_option_t;

bool octolamp_animation_mode_is_valid(octolamp_animation_mode_t mode);
const char *octolamp_animation_mode_label(octolamp_animation_mode_t mode);
const char *octolamp_animation_mode_slug(octolamp_animation_mode_t mode);
bool octolamp_animation_mode_from_slug(const char *slug, octolamp_animation_mode_t *mode);
size_t octolamp_animation_mode_option_count(void);
const octolamp_animation_mode_option_t *octolamp_animation_mode_option_at(size_t index);
