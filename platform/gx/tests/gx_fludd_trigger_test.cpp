#include "sms_gx/fludd_trigger.h"

#include <stdio.h>
#include <string.h>

int main()
{
    using namespace sms_fludd_trigger;
    uint8_t report[47];
    // All strengths, including an off and over-range value. The packet
    // must contain only the right trigger and its two endpoint bits (4, 7).
    for (int level = -1; level <= 9; ++level) {
        memset(report, 0xff, sizeof report);
        build_report(report, level);
        uint8_t expected[47] = {};
        expected[0] = 0x04;
        expected[10] = 0x05;
        if (level > 0) {
            expected[10] = 0x25;
            expected[11] = 0x90;
            expected[13] = uint8_t((level > 8 ? 8 : level) - 1);
        }
        if (memcmp(report, expected, sizeof report) != 0) {
            fprintf(stderr, "Incorrect effect report at level %d\n", level);
            return 1;
        }
    }

    // Digital click at 90% of SDL's axis, with the entire analog-only
    // range before it. Other controllers keep their original pressure.
    if (kClickAxis != 29491 || pressure(-1) != 0 || pressure(0) != 0
        || pressure(kClickAxis - 1) != 249 || pressure(kClickAxis) != 255
        || pressure(kAxisMax) != 255) {
        fprintf(stderr, "Incorrect trigger pressure at boundary\n");
        return 1;
    }
    for (int axis = 1; axis <= kAxisMax; ++axis) {
        const int value = controller_pressure(axis, true);
        if (value < pressure(axis - 1) || (value >= 250) != (axis >= kClickAxis)
            || controller_pressure(axis, false) != axis * 255 / 32767) {
            fprintf(stderr, "Incorrect trigger pressure at axis %d\n", axis);
            return 1;
        }
    }

    puts("FLUDD trigger report and click threshold passed");
}
