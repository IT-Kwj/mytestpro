#include <stdio.h>
#include <stdlib.h>

int dm_launcher_probe_eglantine(const char *host, unsigned port, const char *nickname,
                                const char *password, const char *token,
                                int *error_code, char *message, unsigned long message_size);

int main(int argc, char **argv) {
    if (argc < 3) {
        fprintf(stderr, "usage: %s <host> <port> [nickname] [password]\n", argv[0]);
        return 2;
    }
    char *end = NULL;
    unsigned long port = strtoul(argv[2], &end, 10);
    if (!end || *end || !port || port > 65535) {
        fprintf(stderr, "invalid port: %s\n", argv[2]);
        return 2;
    }
    int error = 0;
    char message[512] = "";
    int result = dm_launcher_probe_eglantine(argv[1], (unsigned)port,
                                             argc > 3 ? argv[3] : "IT_K",
                                             argc > 4 ? argv[4] : "",
                                             "", &error, message, sizeof message);
    printf("%s\n", message);
    return result ? 1 : 0;
}
