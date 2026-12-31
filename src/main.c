//
// Created by cpasjuste on 28/01/2020.
//

#include "retrodream.h"
#include "menu.h"
#include "input.h"
#include "utility.h"
#include "drawing.h"

int main(int argc, char **argv) {

    // the controller state may not be available yet
    uint32 keys = get_input();
    for (int i = 0; i < 10 && keys == 0; i++) {
        wait_ms(10);
        keys = get_input();
    }

    // coming back from a game or a stock bios (a+b+x+y+start): not a shortcut, wait for the buttons to be released
    const uint32 combo = INPUT_A | INPUT_B | INPUT_X | INPUT_Y;
    if ((keys & combo) == combo) {
        for (int i = 0; i < 200 && get_buttons() != 0; i++) {
            wait_ms(10);
        }
        keys = 0;
    }

    if (keys & INPUT_A && keys & INPUT_B) {
        dc_load_serial();
    } else if (keys & INPUT_X && keys & INPUT_Y) {
        dc_load_ip();
    }

    draw_init();
    loader_init();

    if (keys & INPUT_START) {
        menu_run();
    } else {
#ifndef __DEBUG_EMU__
        try_boot();
#endif
        menu_run();
    }

    draw_exit();

    return 0;
}
