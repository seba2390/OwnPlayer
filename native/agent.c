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
#include <spawn.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

extern char **environ;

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

// The client side, for `ownplayer --mcp`: one blocking request per connection. Returns the reply's
// length, -1 when no player listens yet, -2 on a failed or overlong exchange and -3 when the
// directory is not private. A socket nobody answers on is left over from a crash and removed.
int64_t op_agent_call(const uint8_t *dir, uint64_t n, const uint8_t *req, uint64_t len,
                      uint8_t *out, uint64_t cap) {
    static const char suffix[] = "/player.sock";
    struct sockaddr_un to;
    memset(&to, 0, sizeof to);
    to.sun_family = AF_UNIX;
    if (!n || n > sizeof to.sun_path - sizeof suffix) return -2;
    memcpy(to.sun_path, dir, n);
    struct stat st;
    if (lstat(to.sun_path, &st)) return errno == ENOENT ? -1 : -2;
    if (!S_ISDIR(st.st_mode) || st.st_uid != geteuid() || (st.st_mode & 077)) return -3;
    memcpy(to.sun_path + n, suffix, sizeof suffix);
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) return -2;
    fcntl(fd, F_SETFD, FD_CLOEXEC);
    struct timeval wait = { .tv_sec = 20 };
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &wait, sizeof wait);
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &wait, sizeof wait);
    if (connect(fd, (struct sockaddr *)&to, sizeof to)) {
        int e = errno;
        close(fd);
        if (e == ECONNREFUSED) unlink(to.sun_path);
        return e == ENOENT || e == ECONNREFUSED ? -1 : -2;
    }
    int64_t got = -2;
    for (uint64_t sent = 0; sent < len;) {
        ssize_t k = send(fd, req + sent, len - sent, MSG_NOSIGNAL);
        if (k <= 0) goto done;
        sent += (uint64_t)k;
    }
    for (uint64_t used = 0;;) {
        if (used == cap) goto done;
        ssize_t k = recv(fd, out + used, cap - used, 0);
        if (k < 0) goto done;
        if (k == 0) { got = (int64_t)used; goto done; }
        used += (uint64_t)k;
    }
done:
    close(fd);
    return got;
}

// Starts this program again, detached and without a terminal, with `args`: NUL-separated
// arguments after the program's name.
int32_t op_agent_launch(const uint8_t *args, uint64_t n) {
    char path[4096];
#ifdef __APPLE__
    uint32_t size = sizeof path;
    if (_NSGetExecutablePath(path, &size)) return 0;
#else
    ssize_t k = readlink("/proc/self/exe", path, sizeof path - 1);
    if (k <= 0) return 0;
    path[k] = 0;
#endif
    char *copy = malloc(n + 1);
    if (!copy) return 0;
    memcpy(copy, args, n);
    copy[n] = 0;
    char *argv[64];
    int argc = 0;
    argv[argc++] = path;
    for (char *p = copy; p < copy + n && argc < 63; p += strlen(p) + 1) argv[argc++] = p;
    argv[argc] = NULL;
    posix_spawn_file_actions_t io;
    posix_spawn_file_actions_init(&io);
    posix_spawn_file_actions_addopen(&io, 0, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_addopen(&io, 1, "/dev/null", O_WRONLY, 0);
    posix_spawn_file_actions_addopen(&io, 2, "/dev/null", O_WRONLY, 0);
    posix_spawnattr_t attr;
    posix_spawnattr_init(&attr);
#ifdef POSIX_SPAWN_SETSID
    posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETSID);
#endif
    pid_t pid;
    int failed = posix_spawn(&pid, path, &io, &attr, argv, environ);
    posix_spawnattr_destroy(&attr);
    posix_spawn_file_actions_destroy(&io);
    free(copy);
    return failed ? 0 : 1;
}
