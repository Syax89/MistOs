/* Palmo — avvio delle app esterne. */
#include "launcher.h"
#include "lingua.h"
#include "hal.h"
#include "power.h"
#include "sys.h"
#include "ui.h"
#include "util.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define AMAZON_UI PALMO_DIR "/sistema/amazon-ui.sh"

static void amazon_ui(const char *what)
{
    if (!file_exists(AMAZON_UI)) return;
    char cmd[256];
    snprintf(cmd, sizeof cmd, "/bin/sh %s %s", AMAZON_UI, what);
    run_cmd(cmd, NULL);
}

void launcher_run_cmd(const char *title, const char *cmd, bool needs_x)
{
    log_msg("avvio '%s': %s", title, cmd);
    if (needs_x) amazon_ui("x-on");

    hal_pause(true);
    power_external_app(true);
    pid_t pid = fork();
    if (pid == 0) {
        setsid();
        int fd = open(PALMO_DIR "/log/app.log", O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (fd >= 0) { dup2(fd, 1); dup2(fd, 2); close(fd); }
        setenv("PALMO", "1", 1);
        execl("/bin/sh", "sh", "-c", cmd, (char *)NULL);
        _exit(127);
    }
    if (pid < 0) {
        power_external_app(false);
        hal_pause(false);
        ui_toast(_("Impossibile avviare %s"), title);
        return;
    }

    time_t started = time(NULL);
    int status = 0;
    bool killed = false;
    for (;;) {
        pid_t r = waitpid(pid, &status, WNOHANG);
        if (r == pid || (r < 0 && errno == ECHILD)) break;
        if (hal_wait_home_gesture(250)) {
            log_msg("gesto home: chiudo '%s'", title);
            kill(-pid, SIGTERM);
            for (int i = 0; i < 20 && waitpid(pid, &status, WNOHANG) == 0; i++) usleep(100000);
            kill(-pid, SIGKILL);
            waitpid(pid, &status, 0);
            killed = true;
            break;
        }
    }
    /* uccide eventuali processi rimasti nel gruppo dell'app */
    kill(-pid, SIGTERM);

    if (needs_x) amazon_ui("x-off");
    if (!sys_boot_mode()) amazon_ui("pausa");   /* alcune app (es. KOReader) riattivano l'UI Amazon */
    hal_pause(false);
    power_external_app(false);
    hal_power_pressed();      /* le pressioni fatte dentro l'app non contano */
    hal_redraw_all();

    int code = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
    log_msg("'%s' terminata (codice %d, %ld s)", title, code, (long)(time(NULL) - started));
    if (killed) ui_toast(_("%s chiusa"), title);
    else if (time(NULL) - started < 3) ui_toast(code == 0 ? _("%s: fatto") : _("%s: errore (vedi log)"), title);
}

void launcher_run(app_t *a, int action)
{
    if (!a || action < 0 || action >= a->n_actions) return;
    launcher_run_cmd(a->n_actions > 1 ? a->actions[action].name : a->name, a->actions[action].cmd, a->needs_x);
}
