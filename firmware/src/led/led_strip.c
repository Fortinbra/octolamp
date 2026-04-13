#include "octolamp/led_strip.h"

#include "octolamp/config.h"
#include "hardware/clocks.h"
#include "hardware/pio.h"
#include "pico/stdlib.h"
#include "ws2812.pio.h"

#if defined(PLASMA2350_DATA_PIN)
#define OCTOLAMP_DEFAULT_LED_PIN PLASMA2350_DATA_PIN
#else
#define OCTOLAMP_DEFAULT_LED_PIN 2u
#endif

typedef struct octolamp_led_strip_state
{
    bool initialized;
    uint data_pin;
    PIO pio;
    uint sm;
    uint offset;
    size_t active_length;
} octolamp_led_strip_state_t;

static octolamp_led_strip_state_t s_state = { 0 };
static octolamp_rgb_t s_pixels[OCTOLAMP_LED_COUNT_MAX] = { 0 };
static const uint8_t s_gamma8[256] = {
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
    0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 1u, 1u, 1u,
    1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u, 2u, 2u, 2u,
    2u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 4u, 4u, 4u, 4u, 4u, 5u, 5u, 5u,
    5u, 6u, 6u, 6u, 6u, 7u, 7u, 7u, 7u, 8u, 8u, 8u, 9u, 9u, 9u, 10u,
    10u, 10u, 11u, 11u, 11u, 12u, 12u, 13u, 13u, 13u, 14u, 14u, 15u, 15u, 16u, 16u,
    17u, 17u, 18u, 18u, 19u, 19u, 20u, 20u, 21u, 21u, 22u, 22u, 23u, 24u, 24u, 25u,
    25u, 26u, 27u, 27u, 28u, 29u, 29u, 30u, 31u, 32u, 32u, 33u, 34u, 35u, 35u, 36u,
    37u, 38u, 39u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 50u,
    51u, 52u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u, 62u, 63u, 64u, 66u, 67u, 68u,
    69u, 70u, 72u, 73u, 74u, 75u, 77u, 78u, 79u, 81u, 82u, 83u, 85u, 86u, 87u, 89u,
    90u, 92u, 93u, 95u, 96u, 98u, 99u, 101u, 102u, 104u, 105u, 107u, 109u, 110u, 112u, 114u,
    115u, 117u, 119u, 120u, 122u, 124u, 126u, 127u, 129u, 131u, 133u, 135u, 137u, 138u, 140u, 142u,
    144u, 146u, 148u, 150u, 152u, 154u, 156u, 158u, 160u, 162u, 164u, 167u, 169u, 171u, 173u, 175u,
    177u, 180u, 182u, 184u, 186u, 189u, 191u, 193u, 196u, 198u, 200u, 203u, 205u, 208u, 210u, 213u,
    215u, 218u, 220u, 223u, 225u, 228u, 231u, 233u, 236u, 239u, 241u, 244u, 247u, 249u, 252u, 255u,
};
static const size_t s_rainbow_chase_head_count = 4u;
static const size_t s_rainbow_chase_tail_length = 12u;
static const size_t s_rainbow_chase_step_leds = 3u;
static const octolamp_rgb_t s_aurora_blue = { .r = 0u, .g = 64u, .b = 255u };
static const octolamp_rgb_t s_aurora_green = { .r = 0u, .g = 255u, .b = 128u };
static const octolamp_rgb_t s_aurora_purple = { .r = 144u, .g = 0u, .b = 255u };
static const octolamp_rgb_t s_sunset_gold = { .r = 255u, .g = 96u, .b = 0u };
static const octolamp_rgb_t s_sunset_rose = { .r = 255u, .g = 32u, .b = 128u };
static const octolamp_rgb_t s_sunset_violet = { .r = 80u, .g = 0u, .b = 160u };
static const octolamp_rgb_t s_twinkle_warm = { .r = 255u, .g = 196u, .b = 128u };
static const octolamp_rgb_t s_twinkle_cool = { .r = 208u, .g = 224u, .b = 255u };

static bool octolamp_led_strip_is_valid_length(size_t length)
{
    return (length > 0u) && (length <= OCTOLAMP_LED_COUNT_MAX);
}

static uint8_t octolamp_scale_value(uint8_t value, uint8_t scale)
{
    return (uint8_t)(((uint16_t)value * scale) / 255u);
}

static uint8_t octolamp_scale_channel(uint8_t value)
{
    return octolamp_scale_value(value, OCTOLAMP_LED_BRIGHTNESS);
}

static uint8_t octolamp_gamma_correct_channel(uint8_t value)
{
    return s_gamma8[value];
}

static octolamp_rgb_t octolamp_scale_color(octolamp_rgb_t color, uint8_t scale)
{
    return (octolamp_rgb_t){
        .r = octolamp_scale_value(color.r, scale),
        .g = octolamp_scale_value(color.g, scale),
        .b = octolamp_scale_value(color.b, scale),
    };
}

static octolamp_rgb_t octolamp_blend_color(octolamp_rgb_t from, octolamp_rgb_t to, uint8_t amount)
{
    const uint32_t blend_amount = amount;
    const uint32_t inverse_amount = 255u - blend_amount;

    return (octolamp_rgb_t){
        .r = (uint8_t)((((uint32_t)from.r * inverse_amount) + ((uint32_t)to.r * blend_amount)) / 255u),
        .g = (uint8_t)((((uint32_t)from.g * inverse_amount) + ((uint32_t)to.g * blend_amount)) / 255u),
        .b = (uint8_t)((((uint32_t)from.b * inverse_amount) + ((uint32_t)to.b * blend_amount)) / 255u),
    };
}

static octolamp_rgb_t octolamp_color_wheel(uint8_t position)
{
    if (position < 85u)
    {
        return (octolamp_rgb_t){
            .r = (uint8_t)(255u - (position * 3u)),
            .g = (uint8_t)(position * 3u),
            .b = 0u,
        };
    }

    if (position < 170u)
    {
        const uint8_t adjusted = (uint8_t)(position - 85u);

        return (octolamp_rgb_t){
            .r = 0u,
            .g = (uint8_t)(255u - (adjusted * 3u)),
            .b = (uint8_t)(adjusted * 3u),
        };
    }

    const uint8_t adjusted = (uint8_t)(position - 170u);

    return (octolamp_rgb_t){
        .r = (uint8_t)(adjusted * 3u),
        .g = 0u,
        .b = (uint8_t)(255u - (adjusted * 3u)),
    };
}

static uint8_t octolamp_triangle_wave(uint8_t position)
{
    if (position < 128u)
    {
        return (uint8_t)(position * 2u);
    }

    return (uint8_t)((255u - position) * 2u);
}

static octolamp_rgb_t octolamp_aurora_palette(uint8_t position)
{
    if (position < 128u)
    {
        return octolamp_blend_color(s_aurora_blue, s_aurora_green, (uint8_t)(position * 2u));
    }

    return octolamp_blend_color(s_aurora_green, s_aurora_purple, (uint8_t)((position - 128u) * 2u));
}

static octolamp_rgb_t octolamp_sunset_palette(uint8_t position)
{
    if (position < 128u)
    {
        return octolamp_blend_color(s_sunset_gold, s_sunset_rose, (uint8_t)(position * 2u));
    }

    return octolamp_blend_color(s_sunset_rose, s_sunset_violet, (uint8_t)((position - 128u) * 2u));
}

static uint8_t octolamp_hash8(size_t value)
{
    uint32_t hash = (uint32_t)value;
    hash ^= hash >> 7u;
    hash *= 37u;
    hash ^= hash >> 11u;
    hash *= 73u;
    hash ^= hash >> 13u;

    return (uint8_t)hash;
}

static uint32_t octolamp_pack_grb(octolamp_rgb_t color)
{
    const uint8_t red = octolamp_gamma_correct_channel(octolamp_scale_channel(color.r));
    const uint8_t green = octolamp_gamma_correct_channel(octolamp_scale_channel(color.g));
    const uint8_t blue = octolamp_gamma_correct_channel(octolamp_scale_channel(color.b));

    return ((uint32_t)red << 8u) | ((uint32_t)green << 16u) | (uint32_t)blue;
}

static void octolamp_put_pixel(uint32_t pixel_grb)
{
    pio_sm_put_blocking(s_state.pio, s_state.sm, pixel_grb << 8u);
}

void octolamp_led_strip_render_animation(octolamp_animation_mode_t mode, size_t phase)
{
    switch (mode)
    {
    case OCTOLAMP_ANIMATION_MODE_RAINBOW_CHASE:
        octolamp_led_strip_render_rainbow_chase(phase);
        return;
    case OCTOLAMP_ANIMATION_MODE_RAINBOW_FADE:
        octolamp_led_strip_render_rainbow_fade(phase);
        return;
    case OCTOLAMP_ANIMATION_MODE_AURORA:
        octolamp_led_strip_render_aurora(phase);
        return;
    case OCTOLAMP_ANIMATION_MODE_SUNSET_PULSE:
        octolamp_led_strip_render_sunset_pulse(phase);
        return;
    case OCTOLAMP_ANIMATION_MODE_TWINKLE:
        octolamp_led_strip_render_twinkle(phase);
        return;
    default:
        octolamp_led_strip_render_rainbow_chase(phase);
        return;
    }
}

static uint8_t octolamp_rainbow_chase_intensity(size_t chase_offset)
{
    if (chase_offset >= s_rainbow_chase_tail_length)
    {
        return 0u;
    }

    const size_t remaining = s_rainbow_chase_tail_length - chase_offset;

    return (uint8_t)((remaining * 255u) / s_rainbow_chase_tail_length);
}

static size_t octolamp_rainbow_chase_head_spacing(size_t length)
{
    const size_t spacing = length / s_rainbow_chase_head_count;

    return spacing == 0u ? 1u : spacing;
}

bool octolamp_led_strip_init(void)
{
    if (s_state.initialized)
    {
        return true;
    }

    PIO pio = pio0;
    uint sm = 0u;
    uint offset = 0u;
    const bool success = pio_claim_free_sm_and_add_program_for_gpio_range(
        &ws2812_program,
        &pio,
        &sm,
        &offset,
        OCTOLAMP_DEFAULT_LED_PIN,
        1u,
        true
    );

    if (!success)
    {
        return false;
    }

    s_state.initialized = true;
    s_state.data_pin = OCTOLAMP_DEFAULT_LED_PIN;
    s_state.pio = pio;
    s_state.sm = sm;
    s_state.offset = offset;
    if (!octolamp_led_strip_is_valid_length(s_state.active_length))
    {
        s_state.active_length = OCTOLAMP_DEFAULT_LED_COUNT;
    }

    ws2812_program_init(s_state.pio, s_state.sm, s_state.offset, s_state.data_pin, 800000.0f, false);
    octolamp_led_strip_fill((octolamp_rgb_t){ 0u, 0u, 0u });
    octolamp_led_strip_show();

    return true;
}

size_t octolamp_led_strip_max_length(void)
{
    return OCTOLAMP_LED_COUNT_MAX;
}

size_t octolamp_led_strip_length(void)
{
    if (!octolamp_led_strip_is_valid_length(s_state.active_length))
    {
        s_state.active_length = OCTOLAMP_DEFAULT_LED_COUNT;
    }

    return s_state.active_length;
}

bool octolamp_led_strip_set_length(size_t length)
{
    if (!octolamp_led_strip_is_valid_length(length))
    {
        return false;
    }

    const size_t previous_length = octolamp_led_strip_length();
    s_state.active_length = length;

    const size_t clear_from = previous_length < length ? previous_length : length;
    for (size_t index = clear_from; index < OCTOLAMP_LED_COUNT_MAX; ++index)
    {
        s_pixels[index] = (octolamp_rgb_t){ 0u, 0u, 0u };
    }

    return true;
}

void octolamp_led_strip_fill(octolamp_rgb_t color)
{
    const size_t length = octolamp_led_strip_length();

    for (size_t i = 0u; i < length; ++i)
    {
        s_pixels[i] = color;
    }

    for (size_t i = length; i < OCTOLAMP_LED_COUNT_MAX; ++i)
    {
        s_pixels[i] = (octolamp_rgb_t){ 0u, 0u, 0u };
    }
}

void octolamp_led_strip_render_rainbow_fade(size_t phase)
{
    const octolamp_rgb_t color = octolamp_color_wheel((uint8_t)(phase & 0xffu));
    octolamp_led_strip_fill(color);
}

void octolamp_led_strip_render_aurora(size_t phase)
{
    const size_t length = octolamp_led_strip_length();

    if (length == 0u)
    {
        return;
    }

    for (size_t index = 0u; index < length; ++index)
    {
        const uint8_t color_position =
            (uint8_t)((((index * 256u) / length) + (phase * 2u)) & 0xffu);
        const uint8_t shimmer_position =
            (uint8_t)((((index * 256u) / length) + (phase * 5u)) & 0xffu);
        const uint8_t shimmer = octolamp_triangle_wave(shimmer_position);
        const uint8_t intensity = (uint8_t)(64u + octolamp_scale_value(shimmer, 191u));
        s_pixels[index] = octolamp_scale_color(octolamp_aurora_palette(color_position), intensity);
    }
}

void octolamp_led_strip_render_sunset_pulse(size_t phase)
{
    const octolamp_rgb_t color = octolamp_sunset_palette((uint8_t)((phase * 2u) & 0xffu));
    const uint8_t pulse = octolamp_triangle_wave((uint8_t)((phase * 5u) & 0xffu));
    const uint8_t intensity = (uint8_t)(96u + octolamp_scale_value(pulse, 159u));
    octolamp_led_strip_fill(octolamp_scale_color(color, intensity));
}

void octolamp_led_strip_render_rainbow_chase(size_t phase)
{
    const size_t length = octolamp_led_strip_length();

    if (length == 0u)
    {
        return;
    }

    const size_t head_spacing = octolamp_rainbow_chase_head_spacing(length);
    const size_t lead_head_position = (phase * s_rainbow_chase_step_leds) % length;

    for (size_t index = 0u; index < length; ++index)
    {
        uint8_t intensity = 0u;

        for (size_t head = 0u; head < s_rainbow_chase_head_count; ++head)
        {
            const size_t head_position = (lead_head_position + (head * head_spacing)) % length;
            const size_t chase_offset = (head_position + length - index) % length;
            const uint8_t head_intensity = octolamp_rainbow_chase_intensity(chase_offset);

            if (head_intensity > intensity)
            {
                intensity = head_intensity;
            }
        }

        if (intensity == 0u)
        {
            s_pixels[index] = (octolamp_rgb_t){ 0u, 0u, 0u };
            continue;
        }

        const size_t wheel_index =
            ((((index * 256u) / length) + (phase * s_rainbow_chase_step_leds * 2u))) & 0xffu;
        const octolamp_rgb_t rainbow_color = octolamp_color_wheel((uint8_t)wheel_index);
        s_pixels[index] = octolamp_scale_color(rainbow_color, intensity);
    }
}

void octolamp_led_strip_render_twinkle(size_t phase)
{
    const size_t length = octolamp_led_strip_length();

    if (length == 0u)
    {
        return;
    }

    for (size_t index = 0u; index < length; ++index)
    {
        const uint8_t background_position =
            (uint8_t)((((index * 256u) / length) + phase) & 0xffu);
        const octolamp_rgb_t base_color = octolamp_scale_color(
            octolamp_blend_color(s_aurora_blue, s_aurora_purple, background_position),
            48u
        );
        const uint8_t twinkle_offset = octolamp_hash8(index * 41u);
        const uint8_t twinkle_wave =
            octolamp_triangle_wave((uint8_t)(((phase * 7u) + twinkle_offset) & 0xffu));
        uint8_t sparkle_intensity = 0u;

        if (twinkle_wave > 180u)
        {
            sparkle_intensity = (uint8_t)((((uint16_t)(twinkle_wave - 180u)) * 255u) / 74u);
        }

        if (sparkle_intensity == 0u)
        {
            s_pixels[index] = base_color;
            continue;
        }

        s_pixels[index] = octolamp_blend_color(
            base_color,
            (octolamp_hash8((index * 97u) + phase) & 0x01u) == 0u ? s_twinkle_warm : s_twinkle_cool,
            sparkle_intensity
        );
    }
}

void octolamp_led_strip_set_pixel(size_t index, octolamp_rgb_t color)
{
    if (index >= octolamp_led_strip_length())
    {
        return;
    }

    s_pixels[index] = color;
}

void octolamp_led_strip_show(void)
{
    if (!s_state.initialized)
    {
        return;
    }

    for (size_t i = 0u; i < OCTOLAMP_LED_COUNT_MAX; ++i)
    {
        octolamp_put_pixel(octolamp_pack_grb(s_pixels[i]));
    }

    sleep_us(80u);
}
