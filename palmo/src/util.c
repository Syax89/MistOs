/* Palmo — funzioni di utilità. */
#include "util.h"

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

char *file_read(const char *path, size_t *len)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    size_t cap = 4096, n = 0;
    char *buf = malloc(cap);
    size_t r;
    while (buf && (r = fread(buf + n, 1, cap - n - 1, f)) > 0) {
        n += r;
        if (n + 1 >= cap) {
            char *nb = realloc(buf, cap *= 2);
            if (!nb) { free(buf); buf = NULL; }
            else buf = nb;
        }
    }
    fclose(f);
    if (!buf) return NULL;
    buf[n] = 0;
    if (len) *len = n;
    return buf;
}

bool file_write(const char *path, const char *data)
{
    char tmp[512];
    snprintf(tmp, sizeof tmp, "%s.tmp%d", path, (int)getpid());   /* due processi non si pestano */
    FILE *f = fopen(tmp, "wb");
    if (!f) return false;
    size_t n = strlen(data);
    bool ok = fwrite(data, 1, n, f) == n;
    ok = (fflush(f) == 0) && ok;
    fsync(fileno(f));
    fclose(f);
    if (!ok || rename(tmp, path) != 0) { unlink(tmp); return false; }
    return true;
}

bool file_exists(const char *path) { struct stat st; return stat(path, &st) == 0 && S_ISREG(st.st_mode); }
bool dir_exists(const char *path)  { struct stat st; return stat(path, &st) == 0 && S_ISDIR(st.st_mode); }

bool mkdir_p(const char *path)
{
    char tmp[512];
    snprintf(tmp, sizeof tmp, "%s", path);
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = 0;
            if (mkdir(tmp, 0755) != 0 && errno != EEXIST) return false;
            *p = '/';
        }
    }
    return mkdir(tmp, 0755) == 0 || errno == EEXIST;
}

bool rm_rf(const char *path)
{
    if (!path || strlen(path) < 12 || strncmp(path, "/mnt/us/", 8) != 0) return false; /* paracadute */
    char *argv[] = { "rm", "-rf", (char *)path, NULL };
    return run_argv(argv, NULL) == 0;
}

static int collect(int fd, char **out)
{
    size_t cap = 4096, n = 0;
    char *buf = malloc(cap);
    ssize_t r;
    while (buf && (r = read(fd, buf + n, cap - n - 1)) > 0) {
        n += (size_t)r;
        if (n + 1 >= cap) {
            char *nb = realloc(buf, cap *= 2);
            if (!nb) { free(buf); buf = NULL; } else buf = nb;
        }
    }
    if (buf) buf[n] = 0;
    if (out) *out = buf; else free(buf);
    return 0;
}

int run_argv(char *const argv[], char **out)
{
    int pfd[2];
    /* O_CLOEXEC: un processo lanciato da un altro thread non deve ereditare questa pipe
     * (altrimenti chi lascia processi in background, es. rete.sh, bloccherebbe collect()) */
    if (pipe2(pfd, O_CLOEXEC) != 0) return -1;
    pid_t pid = fork();
    if (pid < 0) { close(pfd[0]); close(pfd[1]); return -1; }
    if (pid == 0) {
        close(pfd[0]);                    /* prima dei dup2: potrebbe essere 0-2 se lo stdio era chiuso */
        if (pfd[1] <= 2) fcntl(pfd[1], F_SETFD, 0);   /* dup2 su sé stesso non toglie CLOEXEC */
        dup2(pfd[1], 1);
        dup2(pfd[1], 2);
        if (pfd[1] > 2) close(pfd[1]);
        int devnull = open("/dev/null", O_RDONLY);
        if (devnull >= 0) dup2(devnull, 0);
        /* niente descrittori di Palmo nei figli (framebuffer, touch, pipe di altri lavori) */
        for (int fd = 3; fd < 256; fd++) close(fd);
        execvp(argv[0], argv);
        _exit(127);
    }
    close(pfd[1]);
    collect(pfd[0], out);
    close(pfd[0]);
    int st = 0;
    while (waitpid(pid, &st, 0) < 0 && errno == EINTR) {}
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

int run_cmd(const char *cmd, char **out)
{
    char *argv[] = { "/bin/sh", "-c", (char *)cmd, NULL };
    return run_argv(argv, out);
}

char *sh_quote(const char *s)
{
    size_t n = 2;
    for (const char *p = s; *p; p++) n += (*p == '\'') ? 4 : 1;
    char *r = malloc(n + 1), *w = r;
    *w++ = '\'';
    for (const char *p = s; *p; p++) {
        if (*p == '\'') { memcpy(w, "'\\''", 4); w += 4; }
        else *w++ = *p;
    }
    *w++ = '\'';
    *w = 0;
    return r;
}

char *str_trim(char *s)
{
    if (!s) return s;
    while (isspace((unsigned char)*s)) s++;
    char *e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1])) *--e = 0;
    return s;
}

char *xstrdup(const char *s) { return s ? strdup(s) : NULL; }

bool str_ends_with(const char *s, const char *suf)
{
    size_t a = strlen(s), b = strlen(suf);
    return a >= b && strcasecmp(s + a - b, suf) == 0;
}

bool str_icontains(const char *hay, const char *needle)
{
    if (!hay || !needle) return false;
    size_t n = strlen(needle);
    for (; *hay; hay++)
        if (strncasecmp(hay, needle, n) == 0) return true;
    return false;
}

int version_cmp(const char *a, const char *b)
{
    while (*a && !isdigit((unsigned char)*a)) a++;
    while (*b && !isdigit((unsigned char)*b)) b++;
    while (*a || *b) {
        long x = strtol(a, (char **)&a, 10), y = strtol(b, (char **)&b, 10);
        if (x != y) return x < y ? -1 : 1;
        while (*a && !isdigit((unsigned char)*a)) a++;
        while (*b && !isdigit((unsigned char)*b)) b++;
    }
    return 0;
}

void log_msg(const char *fmt, ...)
{
    /* chiamata anche dai thread dei lavori in background: una riga intera per volta */
    time_t t = time(NULL);
    struct tm tm;
    char ts[32];
    strftime(ts, sizeof ts, "%F %T", localtime_r(&t, &tm));
    flockfile(stderr);
    fprintf(stderr, "%s ", ts);
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
    fflush(stderr);
    funlockfile(stderr);
}
