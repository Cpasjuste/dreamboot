//
// Created by cpasjuste on 28/01/2020.
//

#include <string.h>
#include <stdlib.h>
#include "uthash/utlist.h"
#include "retrodream.h"
#include "retrolog.h"
#include "input.h"
#include "drawing.h"
#include "utility.h"
#include "menu.h"
#include "text.h"

static char dreamboot_version[MAX_PATH];
static int menu_id = MENU_MAIN;
static int line_height = 0;
static int line_max = 0;
static int list_index = 0;
static int highlight_index = 0;
static Rect menuRect;
static Rect pathRect;
static Rect filerRect;
static List menuList = {NULL, 0, "BOOT MENU"};
static List fileList;
extern List logList;

// stock bios window
typedef struct {
    const char *name;
    int patch;
} BiosOption;

static const BiosOption bios_options[] = {
        {"START BIOS", 0},
        {"NO GDROM DRIVE", BIOS_NO_GDROM},
        {"A+B+X+Y+START: BACK TO DREAMBOOT", BIOS_RETURN},
        {"PLAY BUTTON: BACK TO DREAMBOOT", BIOS_PLAY}
};
#define BIOS_OPTIONS_COUNT ((int) (sizeof(bios_options) / sizeof(bios_options[0])))
static ListItem *bios_file = NULL;
static int bios_index = 0;
static int bios_patches = 0;

static void menu_main_add_item(const char *name, int menu_id) {
    ListItem *item = (ListItem *) malloc(sizeof *item);
    memset(item, 0, sizeof(ListItem));
    item->type = menu_id;
    strcpy(item->name, name);
    DL_APPEND(menuList.head, item);
    menuList.size++;
}

static void menu_init() {

    Vec2 screenSize = draw_get_screen_size();

    menuRect = (Rect) {32, 32, screenSize.x - 64, screenSize.y - 64};

    pathRect = (Rect) {menuRect.left + 8, menuRect.top + 8,
                       menuRect.width - 16, DRAW_FONT_HEIGHT + 16};

    filerRect = (Rect) {menuRect.left + 8, pathRect.top + pathRect.height + 10,
                        menuRect.width - 16, menuRect.height - pathRect.height - 26};

    line_height = DRAW_FONT_HEIGHT + DRAW_FONT_LINE_SPACING;
    line_max = (int) filerRect.height / line_height;
    if (line_max * line_height < (int) filerRect.height) {
        line_height = (int) filerRect.height / line_max;
    }

    // build main menu
    menu_main_add_item("FILE BROWSER", MENU_FILER);
    menu_main_add_item("SERIAL SERVER", MENU_SERIAL_SERVER);
    menu_main_add_item("DCLOAD SERIAL", MENU_DCLOAD_SERIAL);
    menu_main_add_item("DCLOAD IP", MENU_DCLOAD_IP);
    menu_main_add_item("VIEW LOGS", MENU_LOGS);

    sprintf(dreamboot_version, "DREAMBOOT v%s @ CPASJUSTE", __DB_VERSION__);
}

static void menu_get_dir(char *path) {

    list_index = 0;
    highlight_index = 0;

    free_dir(&fileList);
    get_dir(&fileList, path);
}

static List *menu_get_list() {

    List *list = &menuList;
    if (menu_id == MENU_FILER || menu_id == MENU_BIOS) {
        list = &fileList;
    } else if (menu_id == MENU_LOGS) {
        list = &logList;
    }
    return list;
}

static void menu_draw_main() {

    List *list = &menuList;

    Rect topRect = (Rect) {menuRect.left + 160, menuRect.top + 96,
                           menuRect.width - 320, DRAW_FONT_HEIGHT + 16};

    Rect mainRect = (Rect) {topRect.left, topRect.top + topRect.height + 16,
                            topRect.width, (DRAW_FONT_HEIGHT + DRAW_FONT_LINE_SPACING + 2) * (float) list->size};

    draw_box_outline(topRect.left, topRect.top, topRect.width, topRect.height,
                     100, COL_BLUE, COL_YELLOW, 4);

    draw_string(topRect.left + 70, topRect.top + (topRect.height / 2) - (DRAW_FONT_HEIGHT / 2) + 2,
                103, COL_RED, list->path);

    draw_box_outline(mainRect.left, mainRect.top, mainRect.width, mainRect.height,
                     100, COL_BLUE, COL_RED, 4);

    for (int i = 0; i < (unsigned int) line_max; i++) {

        if (list_index + i < list->size) {

            if (i == highlight_index) {
                draw_box_outline(mainRect.left, mainRect.top + ((float) (i * line_height)),
                                 mainRect.width, (float) line_height,
                                 102, COL_RED, COL_WHITE, 2);
            }

            ListItem *item = get_item(list, list_index + i);
            if (item != NULL) {
                draw_string(mainRect.left + 4,
                            mainRect.top + (DRAW_FONT_LINE_SPACING / 2) + ((float) (i * line_height)) + 2,
                            103, COL_WHITE, item->name);
            }
        }
    }

    // version
    draw_string(16, draw_get_screen_size().y - DRAW_FONT_HEIGHT - 16,
                103, COL_RED, "DREAMBOOT BOOTLOADER v"__DB_VERSION__ " @ CPASJUSTE");
}

static void menu_draw_bios() {

    const float height = DRAW_FONT_HEIGHT + 12;
    const float margin = 12;
    Rect rect = (Rect) {80, 130, 480, height * (BIOS_OPTIONS_COUNT + 2) + margin};

    draw_box_outline(rect.left, rect.top, rect.width, rect.height, 120, COL_BLUE, COL_YELLOW, 4);
    char name[MAX_PATH];
    text_shorten(name, sizeof(name), bios_file->name, rect.width - margin * 2, TEXT_START);
    draw_string(rect.left + margin, rect.top + 8, 125, COL_RED, name);

    for (int i = 0; i < BIOS_OPTIONS_COUNT; i++) {
        const float y = rect.top + height * (float) (i + 1);
        float x = rect.left + margin;
        if (i == bios_index) {
            draw_box_outline(rect.left + 4, y, rect.width - 8, height, 122, COL_RED, COL_WHITE, 2);
        }
        if (bios_options[i].patch) {
            draw_box_outline(x + 2, y + 10, 16, 16, 124, COL_BLUE, COL_WHITE, 2);
            if (bios_patches & bios_options[i].patch) {
                draw_box(x + 5, y + 13, 10, 10, 125, COL_YELLOW);
            }
            x += 32;
        }
        draw_string(x, y + 8, 125, COL_WHITE, (char *) bios_options[i].name);
    }

    draw_string(rect.left + margin, rect.top + height * (BIOS_OPTIONS_COUNT + 1) + 10, 125, COL_YELLOW,
                bios_index == 0 ? "A: START   B: CANCEL" : "A: CHANGE   B: CANCEL");
}

static void menu_input_bios(uint32 input) {

    if (input & INPUT_UP) {
        bios_index = (bios_index + BIOS_OPTIONS_COUNT - 1) % BIOS_OPTIONS_COUNT;
    } else if (input & INPUT_DOWN) {
        bios_index = (bios_index + 1) % BIOS_OPTIONS_COUNT;
    } else if (input & INPUT_B) {
        menu_id = MENU_FILER;
    } else if (input & INPUT_A) {
        if (bios_index == 0) {
            menu_id = MENU_FILER;
            bios_boot(bios_file->path, bios_patches);
        } else {
            bios_patches ^= bios_options[bios_index].patch;
        }
    }
}

static void menu_draw() {

    if (menu_id == MENU_MAIN) {
        menu_draw_main();
        return;
    }

    List *list = menu_get_list();
    char text[MAX_PATH];

    // scroll the selected name if it's too long
    static ListItem *selected = NULL;
    static int selected_frame = 0;
    ListItem *current = get_item(list, list_index + highlight_index);
    selected_frame = current == selected ? selected_frame + 1 : 0;
    selected = current;

    draw_box_outline(pathRect.left, pathRect.top, pathRect.width, pathRect.height,
                     100, COL_BLUE, COL_YELLOW, 4);
    text_shorten(text, sizeof(text), list->path, pathRect.width - 8, TEXT_END);
    draw_string(pathRect.left + 4, pathRect.top + (DRAW_FONT_LINE_SPACING / 2) + 6, 103, COL_RED, text);

    draw_box_outline(filerRect.left, filerRect.top, filerRect.width, filerRect.height,
                     100, COL_BLUE, COL_RED, 4);

    for (int i = 0; i < (unsigned int) line_max; i++) {

        if (list_index + i < list->size) {

            if (list == &fileList && i == highlight_index) {
                draw_box_outline(filerRect.left, filerRect.top + ((float) (i * line_height)),
                                 filerRect.width, (float) line_height,
                                 102, COL_RED, COL_WHITE, 2);
            }

            ListItem *item = get_item(list, list_index + i);
            if (item != NULL) {
                Color color = COL_WHITE;
                if ((list == &fileList && item->type == TYPE_DIR)
                    || (menu_id == MENU_LOGS && item->type == TYPE_BIN)) {
                    color = COL_YELLOW;
                } else if (menu_id == MENU_LOGS && item->type == TYPE_DIR) {
                    color = COL_RED;
                }
                if (list == &fileList && item == current) {
                    text_scroll(text, sizeof(text), item->name, filerRect.width - 8, selected_frame);
                } else {
                    text_shorten(text, sizeof(text), item->name, filerRect.width - 8, TEXT_START);
                }
                draw_string(filerRect.left + 4,
                            filerRect.top + (DRAW_FONT_LINE_SPACING / 2) + ((float) (i * line_height)),
                            103, color, text);
            }
        }
    }

    if (menu_id == MENU_BIOS) {
        menu_draw_bios();
    }
}

static int menu_input() {

    uint32 input = get_input();
    List *list = menu_get_list();

    if (input & INPUT_QUIT) {
        return INPUT_QUIT;
    }

    if (menu_id == MENU_BIOS) {
        menu_input_bios(input);
        return 0;
    }

    if (input & INPUT_UP) {
        if (highlight_index <= line_max / 2 && list_index > 0) {
            list_index--;
        } else {
            highlight_index--;
            if (highlight_index < 0) {
                highlight_index = line_max / 2;
                if (highlight_index >= list->size) {
                    highlight_index = list->size - 1;
                    list_index = 0;
                } else {
                    list_index = (list->size - 1) - highlight_index;
                }
            }
        }
    } else if (input & INPUT_DOWN) {
        if (highlight_index >= line_max / 2) {
            list_index++;
            if (list_index + highlight_index >= list->size) {
                list_index = 0;
                highlight_index = 0;
            }
        } else {
            highlight_index++;
            if (highlight_index >= list->size) {
                highlight_index = 0;
            }
        }
    }

    if (menu_id == MENU_MAIN) {
        if (input & INPUT_A) {
            ListItem *item = get_item(list, list_index + highlight_index);
            if (item != NULL) {
                if (item->type == MENU_FILER) {
                    menu_id = MENU_FILER;
                    menu_get_dir("/");
                } else if (item->type == MENU_LOGS) {
                    list_index = 0;
                    highlight_index = 0;
                    menu_id = MENU_LOGS;
                } else if (item->type == MENU_SERIAL_SERVER) {
                    serial_server();
                } else if (item->type == MENU_DCLOAD_IP) {
                    dc_load_ip();
                } else if (item->type == MENU_DCLOAD_SERIAL) {
                    dc_load_serial();
                }
            }
        }
    } else if (menu_id == MENU_LOGS) {
        if (input & INPUT_B) {
            list_index = 0;
            highlight_index = 0;
            menu_id = MENU_MAIN;
        }
    } else if (menu_id == MENU_FILER) {
        if (input & INPUT_A) {
            ListItem *file = get_item(list, list_index + highlight_index);
            if (file != NULL) {
                if (file->type == TYPE_DIR) {
                    menu_get_dir(file->path);
                } else if (file->type == TYPE_BIN) {
                    exec(file->path);
                } else if (file->type == TYPE_BIOS) {
                    bios_file = file;
                    bios_index = 0;
                    bios_patches = bios_get_patches();
                    if (bios_is_stock(file->path)) {
                        menu_id = MENU_BIOS;
                    } else {
                        // shows the error, or starts a program with the size of a bios
                        bios_boot(file->path, bios_patches);
                    }
                }
            }
        } else if (input & INPUT_B) {
            if (strlen(list->path) > 1) {
                char *pos = strrchr(list->path, '/');
                if (pos != NULL) {
                    if (strlen(pos) == 1) {
                        menu_get_dir("/");
                    } else {
                        char prev[MAX_PATH];
                        memset(prev, 0, MAX_PATH);
                        strncpy(prev, list->path, strlen(list->path) - strlen(pos) + 1);
                        menu_get_dir(prev);
                    }
                }
            } else {
                list_index = 0;
                highlight_index = 0;
                menu_id = MENU_MAIN;
            }
        }
    }

    return 0;
}

void menu_run() {

    uint32 input = 0;

    menu_init();

    while (1) {

        input = menu_input();
        if (input & INPUT_QUIT) {
            break;
        }

        draw_start();

        menu_draw();

        draw_end();
    }
}
