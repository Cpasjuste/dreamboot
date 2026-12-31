//
// Created by cpasjuste on 28/01/2020.
//

#ifndef LOADER_MENU_H
#define LOADER_MENU_H

enum Menu {
    MENU_MAIN,
    MENU_FILER,
    MENU_SERIAL_SERVER,
    MENU_DCLOAD_SERIAL,
    MENU_DCLOAD_IP,
    MENU_LOGS,
    MENU_BIOS
};

void menu_run();

#endif //LOADER_MENU_H
