/*
 * test_settings.c  Each configuration setting at each value, set through the test menu's keys and SAVE & EXIT, then
 * through test_setting_set (the MiSTer's OSD): the same EEPROM bytes and the same free play each time
 * (tools/maint/settings_check.sh builds and runs it with test_mode.c)
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_mode.h"

int host_country = 1, host_freeplay;
static unsigned char eeprom[20], saved[20], backup[28];
static char cfg_freeplay[8] = "off";
static int credit_reads;

void* host_user_eeprom(void) {
    return eeprom;
}

void* host_user_backup(void) {
    return backup;
}

void nlaUpdateUserEEPROM(void) {
    memcpy(saved, eeprom, sizeof saved);
}

void nlaUpdateUserBackup(void) {
}

const char* config_get(const char* key) {
    return strcmp(key, "freeplay") == 0 ? cfg_freeplay : NULL;
}

void config_set(const char* key, const char* value) {
    if (strcmp(key, "freeplay") == 0) {
        snprintf(cfg_freeplay, sizeof cfg_freeplay, "%s", value);
    }
}

void* nlaGetCreditConf(void) {
    credit_reads++;
    return NULL;
}

/* the row each setting is on in the menu */
static const int rows[TS_COUNT] = { 9, 10, 11, 14, 7, 16, 15, 5, 6, 17 };
enum { ROW_DEFAULT = 18, ROW_SAVE = 19 };

static int arrow_row(void) {
    const TEST_SCREEN* s = test_mode_screen();
    int y;
    for (y = 0; y < TM_ROWS; y++) {
        if (s->ch[y][1] == '-' && s->ch[y][2] == '>') {
            return y;
        }
    }
    return -1;
}

static int to_row(int row) {
    int i;
    for (i = 0; i < 16 && arrow_row() != row; i++) {
        test_mode_keys(TM_DOWN);
    }
    return arrow_row() == row;
}

/* a start: the board's own settings, or others with an event on */
static void start(int base) {
    static const unsigned char other[20] = { 0x30, 0x47, 0x42, 0x42, 1, 0, 1, 0, 0, 5, 2, 3, 0, 0, 2, 1, 1, 0, 0, 0 };
    memset(eeprom, 0, sizeof eeprom);
    if (base) {
        memcpy(eeprom, other, sizeof eeprom);
    } else {
        eeprom[0] = 0x30, eeprom[1] = 0x47, eeprom[2] = 0x42, eeprom[3] = 0x42;
        eeprom[4] = 1, eeprom[5] = 1, eeprom[7] = 1, eeprom[9] = 1, eeprom[10] = 1, eeprom[11] = 1;
    }
    memset(saved, 0xEE, sizeof saved);
    strcpy(cfg_freeplay, base ? "on" : "off");
    host_freeplay = base;
    test_settings_started();
}

/* through the menu, from the settings saved: the row's value stepped to value, or DEFAULT (which < 0), then SAVE &
   EXIT. CONTINUE is passed over while an event is on, as the menu does */
static int by_menu(int which, int value) {
    int i;
    test_mode_open("A", "B");
    test_mode_keys(TM_DOWN);
    test_mode_keys(TM_OK);              /* GAME CONFIGURATION */
    if (which < 0) {
        if (!to_row(ROW_DEFAULT)) {
            return 0;
        }
        test_mode_keys(TM_OK);
    } else if (to_row(rows[which])) {
        int n = test_setting_max(which) + 1, steps = ((value - test_setting(which)) % n + n) % n;
        for (i = 0; i < steps; i++) {
            test_mode_keys(TM_RIGHT);
        }
    } else if (which != TS_CONTINUE || test_setting(TS_EVENT) == 0) {
        return 0;
    }
    if (!to_row(ROW_SAVE)) {
        return 0;
    }
    test_mode_keys(TM_OK);
    return test_mode_keys(TM_BACK) == TM_RESTART;
}

static int same(const char* what, int base, int which, int value) {
    unsigned char menu_bytes[20];
    char menu_cfg[8];
    int menu_free, ok;
    start(base);
    if (!by_menu(which, value)) {
        printf("%s: base %d, setting %d = %d: the menu didn't take it\n", what, base, which, value);
        return 0;
    }
    memcpy(menu_bytes, saved, sizeof menu_bytes);
    strcpy(menu_cfg, cfg_freeplay);
    menu_free = test_setting(TS_FREEPLAY);
    start(base);
    if (!(which < 0 ? test_setting_defaults() : test_setting_set(which, value))) {
        printf("%s: base %d, setting %d = %d: refused\n", what, base, which, value);
        return 0;
    }
    ok = memcmp(menu_bytes, saved, sizeof saved) == 0 && strcmp(menu_cfg, cfg_freeplay) == 0 &&
         host_freeplay == menu_free;
    if (!ok) {
        int i;
        printf("%s: base %d, setting %d = %d: they differ:", what, base, which, value);
        for (i = 0; i < 20; i++) {
            printf(" %02x/%02x", menu_bytes[i], saved[i]);
        }
        printf(" %s/%s\n", menu_cfg, cfg_freeplay);
    }
    return ok;
}

int main(void) {
    int base, which, value, checks = 0, fails = 0;
    for (base = 0; base < 2; base++) {
        for (which = 0; which < TS_COUNT; which++) {
            for (value = 0; value <= test_setting_max(which); value++) {
                checks++;
                fails += !same("set", base, which, value);
            }
        }
        checks++;
        fails += !same("defaults", base, -1, 0);
    }
    start(1);
    test_setting_set(TS_DIFFICULTY, 2);
    value = test_settings_waiting();
    test_setting_set(TS_DIFFICULTY, 5);
    if (!value || test_settings_waiting()) {
        printf("waiting: wrong\n");
        fails++;
    }
    start(0);
    credit_reads = 0;
    test_setting_set(TS_FREEPLAY, 1);
    if (test_settings_waiting() || host_freeplay != 1 || credit_reads != 1) {
        printf("free play: not at once\n");
        fails++;
    }
    printf("settings: %d checks, %d differ\n", checks, fails);
    return fails != 0;
}
