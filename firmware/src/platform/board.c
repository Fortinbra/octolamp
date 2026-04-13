#include "octolamp/board.h"

#include "pico/stdlib.h"

void octolamp_board_init(void)
{
    gpio_init(PICO_DEFAULT_LED_PIN);
    gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);
    octolamp_board_set_status_led(false);
}

void octolamp_board_set_status_led(bool enabled)
{
#if PICO_DEFAULT_LED_PIN_INVERTED
    gpio_put(PICO_DEFAULT_LED_PIN, !enabled);
#else
    gpio_put(PICO_DEFAULT_LED_PIN, enabled);
#endif
}
