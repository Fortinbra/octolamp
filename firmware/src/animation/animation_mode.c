#include "octolamp/animation_mode.h"

#include <string.h>

static const octolamp_animation_mode_option_t s_animation_mode_options[] = {
    {
        .mode = OCTOLAMP_ANIMATION_MODE_RAINBOW_CHASE,
        .slug = "rainbow-chase",
        .label = "Rainbow chase",
        .description = "Bright chase heads with dark gaps moving across the full strip.",
    },
    {
        .mode = OCTOLAMP_ANIMATION_MODE_RAINBOW_FADE,
        .slug = "rainbow-fade",
        .label = "Rainbow fade",
        .description = "A full-strip color wash that fades through the rainbow together.",
    },
    {
        .mode = OCTOLAMP_ANIMATION_MODE_AURORA,
        .slug = "aurora",
        .label = "Aurora",
        .description = "Cool green, blue, and violet bands drift with a soft shimmer.",
    },
    {
        .mode = OCTOLAMP_ANIMATION_MODE_SUNSET_PULSE,
        .slug = "sunset-pulse",
        .label = "Sunset pulse",
        .description = "A warm whole-lamp glow that breathes between gold, rose, and violet.",
    },
    {
        .mode = OCTOLAMP_ANIMATION_MODE_TWINKLE,
        .slug = "twinkle",
        .label = "Twinkle",
        .description = "Dim aurora tones with bright warm and cool sparkles across the strip.",
    },
};

static const octolamp_animation_mode_option_t *octolamp_animation_mode_find(octolamp_animation_mode_t mode)
{
    for (size_t index = 0u; index < octolamp_animation_mode_option_count(); ++index)
    {
        const octolamp_animation_mode_option_t *const option = octolamp_animation_mode_option_at(index);

        if ((option != NULL) && (option->mode == mode))
        {
            return option;
        }
    }

    return NULL;
}

bool octolamp_animation_mode_is_valid(octolamp_animation_mode_t mode)
{
    return octolamp_animation_mode_find(mode) != NULL;
}

const char *octolamp_animation_mode_label(octolamp_animation_mode_t mode)
{
    const octolamp_animation_mode_option_t *const option = octolamp_animation_mode_find(mode);

    return option != NULL ? option->label : "unknown";
}

const char *octolamp_animation_mode_slug(octolamp_animation_mode_t mode)
{
    const octolamp_animation_mode_option_t *const option = octolamp_animation_mode_find(mode);

    return option != NULL ? option->slug : "unknown";
}

bool octolamp_animation_mode_from_slug(const char *slug, octolamp_animation_mode_t *mode)
{
    if (slug == NULL)
    {
        return false;
    }

    for (size_t index = 0u; index < octolamp_animation_mode_option_count(); ++index)
    {
        const octolamp_animation_mode_option_t *const option = octolamp_animation_mode_option_at(index);

        if ((option != NULL) && (strcmp(option->slug, slug) == 0))
        {
            if (mode != NULL)
            {
                *mode = option->mode;
            }

            return true;
        }
    }

    return false;
}

size_t octolamp_animation_mode_option_count(void)
{
    return sizeof(s_animation_mode_options) / sizeof(s_animation_mode_options[0]);
}

const octolamp_animation_mode_option_t *octolamp_animation_mode_option_at(size_t index)
{
    if (index >= octolamp_animation_mode_option_count())
    {
        return NULL;
    }

    return &s_animation_mode_options[index];
}
