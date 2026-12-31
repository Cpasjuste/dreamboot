//
// Serial server screen
//

#include <cctype>
#include <cstdio>
#include <memory>
#include <string>
#include "serialport.h"

extern "C" {
#include <arch/types.h>
#include <kos.h>
#include "retrodream.h"
#include "drawing.h"
#include "input.h"
#include "text.h"
#include "utility.h"
#include "dc/biosboot.h"
#include "dc/devices.h"
}

// drawing waits for vsync: draw less while the client is sending requests
#define ACTIVE_MS 300
#define ACTIVE_DRAW_MS 250
#define INPUT_MS 16
#define TEXT_WIDTH 512
// characters by line for the error messages
#define MAX_TEXT 38

static void drawText(float x, float y, Color color, const std::string &text) {
    // the end of a path is the interesting part
    char str[128];
    text_shorten(str, sizeof(str), text.c_str(), TEXT_WIDTH, TEXT_END);
    draw_string(x, y, 125, color, str);
}

static void draw(const std::string &title, const std::string &line1, const std::string &line2, float progress,
                 const std::string &help) {
    const Rect rect = {48, 130, 544, 200};
    const float x = rect.left + 16;
    const float width = TEXT_WIDTH;

    draw_start();
    draw_box_outline(rect.left, rect.top, rect.width, rect.height, 120, COL_BLUE, COL_YELLOW, 4);
    drawText(x, rect.top + 12, COL_RED, title);
    drawText(x, rect.top + 50, COL_WHITE, line1);
    drawText(x, rect.top + 82, COL_WHITE, line2);
    draw_box_outline(x, rect.top + 120, width, 16, 122, COL_BLUE, COL_WHITE, 2);
    if (progress > 0) {
        draw_box(x + 3, rect.top + 123, (width - 6) * (progress < 1 ? progress : 1), 10, 124, COL_RED);
    }
    drawText(x, rect.top + 160, COL_YELLOW, help);
    draw_end();
}

// start the received binary, or a program on the disk, or reboot if there is none
static void restart(SerialPort *port, const uint8_t *binary, size_t size, const std::string &path) {
    for (int i = 0; i < 3; i++) {
        // visible after a few frames
        draw("SERIAL SERVER", binary != nullptr || !path.empty() ? "STARTING..." : "REBOOTING...", path, 0, "");
    }
    // waits for the end of the transmission
    port->stop();
    if (binary != nullptr) {
        devices_release();
        arch_exec(binary, (size + 3) & ~3);
    }
    if (!path.empty()) {
        // only returns if it could not be loaded
        exec(path.c_str());
    }
    bios_reboot();
}

extern "C" void serial_server() {
    SerialPort port;

    std::string error = port.start();
    if (!error.empty()) {
        while (!(get_input() & (INPUT_A | INPUT_B))) {
            draw("SERIAL SERVER", error.substr(0, MAX_TEXT), error.size() > MAX_TEXT ? error.substr(MAX_TEXT) : "",
                 0, "PRESS B TO GO BACK");
        }
        return;
    }

    // too big for the stack
    auto proto = std::make_unique<SerialProto>(&port, std::string(__DB_VERSION__) + " (dreamboot)");
    port.setLogProto(proto.get());

    uint64_t activeTime = 0, drawTime = 0, inputTime = 0;
    while (true) {
        const bool handled = proto->poll();
        const uint64_t now = port.getMs();
        if (handled) {
            activeTime = now;
            size_t size = 0;
            const uint8_t *binary = proto->getExec(&size);
            if (binary != nullptr || proto->isRebootRequested()) {
                restart(&port, binary, size, proto->getRebootPath());
            }
        }

        if (now - inputTime >= INPUT_MS) {
            inputTime = now;
            if (get_input() & INPUT_B) {
                break;
            }
        }

        const bool connected = proto->getRequestCount() > 0;
        const bool active = connected && now - activeTime < ACTIVE_MS;
        if (!active || now - drawTime >= ACTIVE_DRAW_MS) {
            drawTime = now;
            char stats[64];
            snprintf(stats, sizeof(stats), "%u REQUESTS, %u KB, %u ERRORS", (unsigned int) proto->getRequestCount(),
                     (unsigned int) (proto->getByteCount() / 1024), (unsigned int) proto->getErrorCount());
            draw("SERIAL SERVER", !connected ? "WAITING FOR CLIENT..." : active ? proto->getAction() : "READY",
                 active ? proto->getPath() : connected ? stats : "", active ? proto->getProgress() : 0,
                 "PRESS B TO STOP");
        }
    }

    port.stop();
}
