/*
 * web_links.c  mvc2:// links, the website's buttons: the system told to start this copy with them, or not to. For this
 * user only, and only when the player asks (F1's WEB LINKS). The game is given --link and the link, and reads nothing else
 * from it (net_play.c).
 */
#include "web_links.h"
#include <stdio.h>
#include <string.h>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#define KEY L"Software\\Classes\\mvc2"

/* "C:\folder\mvc2.exe" --link "%1" */
static int command(wchar_t* out, size_t size) {
    static const wchar_t rest[] = L"\" --link \"%1\"";
    size_t room = size - 1 - sizeof rest / sizeof rest[0];
    DWORD n = GetModuleFileNameW(NULL, out + 1, (DWORD)room);
    if (n == 0 || n >= room) {
        return 0;
    }
    out[0] = L'"';
    wcscpy(out + 1 + n, rest);
    return 1;
}

int web_links_can(void) {
    return 1;
}

int web_links_on(void) {
    wchar_t mine[1100], now[1100];
    DWORD size = sizeof now - sizeof now[0];
    HKEY key;
    LONG r;
    if (!command(mine, 1100) || RegOpenKeyExW(HKEY_CURRENT_USER, KEY L"\\shell\\open\\command", 0, KEY_READ, &key) != 0) {
        return 0;
    }
    memset(now, 0, sizeof now);
    r = RegQueryValueExW(key, NULL, NULL, NULL, (BYTE*)now, &size);
    RegCloseKey(key);
    return r == 0 && wcscmp(now, mine) == 0;
}

static int put(const wchar_t* path, const wchar_t* name, const wchar_t* value) {
    HKEY key;
    LONG r;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, path, 0, NULL, 0, KEY_WRITE, NULL, &key, NULL) != 0) {
        return 0;
    }
    r = RegSetValueExW(key, name, 0, REG_SZ, (const BYTE*)value, (DWORD)((wcslen(value) + 1) * sizeof(wchar_t)));
    RegCloseKey(key);
    return r == 0;
}

static int take_out(void) {
    static const wchar_t* const keys[] = { KEY L"\\shell\\open\\command", KEY L"\\shell\\open", KEY L"\\shell", KEY };
    int i, done = 1;
    for (i = 0; i < 4; i++) {
        LONG r = RegDeleteKeyW(HKEY_CURRENT_USER, keys[i]);
        done &= r == 0 || r == ERROR_FILE_NOT_FOUND;
    }
    return done;
}

int web_links_set(int on) {
    wchar_t mine[1100];
    if (!on) {
        return !web_links_on() || take_out();       /* another copy's stay */
    }
    return command(mine, 1100) && put(KEY, NULL, L"URL:Marvel vs. Capcom 2") && put(KEY, L"URL Protocol", L"") &&
           put(KEY L"\\shell\\open\\command", NULL, mine);
}

#elif defined(__linux__)
#include "update_check.h"
#include <spawn.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define NAME "mvc2-link.desktop"

extern char** environ;

/* its folder, made when make is set */
static int folder(char* out, size_t size, int make) {
    const char *data = getenv("XDG_DATA_HOME"), *home = getenv("HOME");
    size_t i;
    int n = data != NULL && data[0] == '/' ? snprintf(out, size, "%s/applications", data)
            : home != NULL && home[0] == '/' ? snprintf(out, size, "%s/.local/share/applications", home)
            : -1;
    if (n < 0 || (size_t)n >= size) {
        return 0;
    }
    for (i = 1; make && i <= (size_t)n; i++) {
        if (out[i] == '/' || out[i] == 0) {
            char was = out[i];
            out[i] = 0;
            mkdir(out, 0755);
            out[i] = was;
        }
    }
    return 1;
}

/* the whole file; 0 for a path that would need marks of its own in it */
static int entry(char* out, size_t size) {
    const char* image = update_image();
    int n;
    if (image == NULL || strpbrk(image, "\"`$\\%\n\r") != NULL) {
        return 0;
    }
    n = snprintf(out, size, "[Desktop Entry]\nType=Application\nName=Marvel vs. Capcom 2\nExec=\"%s\" --link %%u\nNoDisplay=true\n"
                 "Terminal=false\nMimeType=x-scheme-handler/mvc2;\n", image);
    return n > 0 && (size_t)n < size;
}

static int run(char* const* argv) {
    pid_t pid;
    int status;
    return posix_spawnp(&pid, argv[0], NULL, NULL, argv, environ) == 0 && waitpid(pid, &status, 0) == pid && status == 0;
}

int web_links_can(void) {
    char text[1400];
    return entry(text, sizeof text);
}

int web_links_on(void) {
    char dir[1024], path[1100], mine[1400], now[1400];
    size_t n;
    FILE* f;
    if (!folder(dir, sizeof dir, 0) || !entry(mine, sizeof mine)) {
        return 0;
    }
    snprintf(path, sizeof path, "%s/" NAME, dir);
    f = fopen(path, "r");
    if (f == NULL) {
        return 0;
    }
    n = fread(now, 1, sizeof now - 1, f);
    now[n] = 0;
    fclose(f);
    return strcmp(now, mine) == 0;
}

int web_links_set(int on) {
    char dir[1024], path[1100], mine[1400];
    char *known[] = { "update-desktop-database", dir, NULL };
    char *ours[] = { "xdg-mime", "default", NAME, "x-scheme-handler/mvc2", NULL };
    FILE* f;
    int ok;
    if (!folder(dir, sizeof dir, on) || !entry(mine, sizeof mine)) {
        return 0;
    }
    snprintf(path, sizeof path, "%s/" NAME, dir);
    if (!on) {
        if (web_links_on()) {
            ok = remove(path) == 0;
            run(known);
            return ok;
        }
        return 1;       /* another copy's stay */
    }
    f = fopen(path, "w");
    if (f == NULL) {
        return 0;
    }
    ok = fputs(mine, f) >= 0;
    ok &= fclose(f) == 0;
    ok = ok && (run(known) | run(ours));    /* either is enough on most systems */
    if (!ok) {
        remove(path);
    }
    return ok;
}

#else
int web_links_can(void) {
    return 0;
}

int web_links_on(void) {
    return 0;
}

int web_links_set(int on) {
    (void)on;
    return 0;
}
#endif
