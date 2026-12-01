#include <stdio.h>
#include <string.h>

#include "network/mp_internal.h"

static char *trim_server_line(char *text) {
    while (*text == ' ' || *text == '\t' || *text == '\r' || *text == '\n') text++;
    char *end = text + strlen(text);
    while (end > text) {
        const char c = end[-1];
        if (c != ' ' && c != '\t' && c != '\r' && c != '\n') break;
        *--end = '\0';
    }
    return text;
}

int mp_browser_query_file(MultiplayerServerBrowser *browser) {
    const unsigned char packet[] = {MP_PACKET_INFO};
    char line[MULTIPLAYER_SERVER_FILE_MAX + 2];
    int count = 0;

    if (browser->server_file[0] == '\0') return 0;
    FILE *file = fopen(browser->server_file, "rb");
    if (!file) return 0;

    while (fgets(line, sizeof line, file)) {
        char *comment = strchr(line, '#');

        if (!strchr(line, '\n') && !feof(file)) {
            int c;
            while ((c = fgetc(file)) != '\n' && c != EOF) { }
            continue;
        }
        if (comment) *comment = '\0';

        char *endpoint = trim_server_line(line);
        const size_t length = strlen(endpoint);
        if (length == 0 || length > MULTIPLAYER_ENDPOINT_MAX) continue;
        if (sockg_send_to_endpoint(&browser->socket, endpoint,
                                   MULTIPLAYER_DEFAULT_PORT,
                                   packet, sizeof packet)) {
            count++;
        }
    }

    fclose(file);
    return count;
}
