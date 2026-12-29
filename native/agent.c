// One newline-delimited request per local connection. Only the window thread
// touches these descriptors. Never wait for a slow or disconnected client.
#define _GNU_SOURCE
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdint.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static int listener = -1, peer = -1;
static struct sockaddr_un address;
static uint8_t input[65536], *output;
static size_t used, sent, size;
static time_t started;

static int prepare(int fd) {
    return fd >= 0 && fcntl(fd, F_SETFD, FD_CLOEXEC) == 0 &&
           fcntl(fd, F_SETFL, O_NONBLOCK) == 0;
}

static void finish(void) {
    if (peer >= 0) close(peer);
    peer = -1;
    free(output);
    output = NULL;
    used = sent = size = 0;
}

void op_agent_close(void) {
    finish();
    if (listener >= 0) {
        close(listener);
        unlink(address.sun_path);
        listener = -1;
    }
}

int32_t op_agent_open(const uint8_t *dir, uint64_t n) {
    static const char suffix[] = "/player.sock";
    if (!n || n > sizeof address.sun_path - sizeof suffix || listener >= 0) return 0;
    address.sun_family = AF_UNIX;
    memcpy(address.sun_path, dir, n);
    address.sun_path[n] = 0;
    struct stat st;
    if (mkdir(address.sun_path, 0700) && errno != EEXIST) return 0;
    if (lstat(address.sun_path, &st) || !S_ISDIR(st.st_mode) ||
        st.st_uid != geteuid() || (st.st_mode & 077)) return 0;
    memcpy(address.sun_path + n, suffix, sizeof suffix);
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (!prepare(fd) || bind(fd, (struct sockaddr *)&address, sizeof address)) {
        if (fd >= 0) close(fd);
        return 0;
    }
    listener = fd;
    if (listen(fd, 8)) { op_agent_close(); return 0; }
    return 1;
}

static void flush_reply(void) {
    ssize_t count = send(peer, output + sent, size - sent, MSG_NOSIGNAL);
    if (count < 0 && (errno == EAGAIN || errno == EINTR)) return;
    if (count <= 0 || (sent += count) == size) finish();
}

void op_agent_reply(const uint8_t *bytes, uint64_t n) {
    if (peer < 0 || output) return;
    output = malloc(n);
    if (!output) { finish(); return; }
    memcpy(output, bytes, n);
    size = n;
    flush_reply();
}

uint64_t op_agent_read(uint8_t *into, uint64_t room) {
    if (peer >= 0 && time(NULL) - started > 10) finish();
    if (output) { flush_reply(); return 0; }
    if (peer < 0) {
        peer = accept(listener, NULL, NULL);
        if (!prepare(peer)) { finish(); return 0; }
        started = time(NULL);
    }
    ssize_t count = recv(peer, input + used, sizeof input - used, 0);
    if (count < 0 && (errno == EAGAIN || errno == EINTR)) return 0;
    if (count <= 0) { finish(); return 0; }
    used += count;
    if (!memchr(input, '\n', used)) {
        if (used == sizeof input) finish();
        return 0;
    }
    if (used > room) { finish(); return 0; }
    memcpy(into, input, used);
    return used;
}
