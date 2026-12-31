//
// Created by cpasjuste on 03/02/2020.
//

#include <arch/types.h>
#include <kos.h>

// keep up or down pressed to scroll
#define REPEAT_BUTTONS (CONT_DPAD_UP | CONT_DPAD_DOWN)
#define REPEAT_DELAY_MS 400
#define REPEAT_MS 60

static uint32 last_buttons = 0;
static uint64_t repeat_time = 0;

uint32 get_buttons() {

    maple_device_t *cont = maple_enum_type(0, MAPLE_FUNC_CONTROLLER);
    if (cont == NULL) {
        return 0;
    }

    cont_state_t *state = (cont_state_t *) maple_dev_status(cont);
    return state != NULL ? state->buttons : 0;
}

uint32 get_input() {

    const uint32 buttons = get_buttons();
    const uint64_t now = timer_ms_gettime64();

    if (last_buttons != buttons) {
        last_buttons = buttons;
        repeat_time = now + REPEAT_DELAY_MS;
        return buttons;
    }

    if ((buttons & REPEAT_BUTTONS) && now >= repeat_time) {
        repeat_time = now + REPEAT_MS;
        return buttons & REPEAT_BUTTONS;
    }

    return 0;
}
