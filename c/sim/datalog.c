/* CSV logger; port of src/petcare/datalog.py. Host only (uses stdio). */
#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L /* mkdir() under -std=c99 */
#endif

#include "datalog.h"

#include <string.h>

#ifdef _WIN32
#include <direct.h>
#define PC_MKDIR(path) _mkdir(path)
#else
#include <sys/stat.h>
#include <sys/types.h>
#define PC_MKDIR(path) mkdir((path), 0777)
#endif

const char *const PC_CSV_FIELDS[PC_CSV_N_FIELDS] = {
    "time", "temp_c", "humidity_pct", "heater_on", "mister_on", "pump_on", "flow_lph",
    "active_alerts",
};

/* Python's csv module ends rows with \r\n by default. */
#define CSV_EOL "\r\n"

void pc_make_parent_dirs(const char *path)
{
    char buf[1024];
    size_t i, len = strlen(path);

    if (len >= sizeof buf) {
        return;
    }
    memcpy(buf, path, len + 1);
    for (i = 1; i < len; i++) {
        if (buf[i] == '/' || buf[i] == '\\') {
            char saved = buf[i];
            if (buf[i - 1] == ':' || buf[i - 1] == '/' || buf[i - 1] == '\\') {
                continue; /* "C:\", "//" */
            }
            buf[i] = '\0';
            (void)PC_MKDIR(buf); /* already exists: fine */
            buf[i] = saved;
        }
    }
}

bool pc_csv_logger_open(pc_csv_logger_t *logger, const char *path)
{
    FILE *existing;
    bool new_file = true;
    size_t i;

    pc_make_parent_dirs(path);
    existing = fopen(path, "rb");
    if (existing != NULL) {
        if (fseek(existing, 0, SEEK_END) == 0 && ftell(existing) > 0) {
            new_file = false;
        }
        fclose(existing);
    }
    /* binary mode: we write \r\n ourselves, also on Windows */
    logger->file = fopen(path, "ab");
    if (logger->file == NULL) {
        return false;
    }
    if (new_file) {
        for (i = 0; i < PC_CSV_N_FIELDS; i++) {
            fprintf(logger->file, "%s%s", i ? "," : "", PC_CSV_FIELDS[i]);
        }
        fputs(CSV_EOL, logger->file);
    }
    return true;
}

static void put_double(FILE *f, bool has, double value)
{
    fputc(',', f);
    if (has) {
        fprintf(f, "%.2f", value);
    }
}

static void put_bool(FILE *f, bool has, bool value)
{
    fputc(',', f);
    if (has) {
        fputc(value ? '1' : '0', f);
    }
}

void pc_csv_logger_write(pc_csv_logger_t *logger, const pc_sim_datetime_t *when,
                         const pc_status_t *st)
{
    FILE *f = logger->file;
    size_t i;

    if (f == NULL) {
        return;
    }
    /* datetime.isoformat(timespec="seconds") */
    fprintf(f, "%04d-%02d-%02dT%02d:%02d:%02d", when->year, when->month, when->day,
            when->hour, when->minute, when->second);
    put_double(f, st->has_temp_c, st->temp_c);
    put_double(f, st->has_humidity_pct, st->humidity_pct);
    put_bool(f, st->has_heater_on, st->heater_on);
    put_bool(f, st->has_mister_on, st->mister_on);
    put_bool(f, st->has_pump_on, st->pump_on);
    put_double(f, st->has_flow_lph, st->flow_lph);
    fputc(',', f);
    for (i = 0; i < st->n_active_alerts; i++) {
        fprintf(f, "%s%s", i ? " " : "", pc_alert_code_name(st->active_alerts[i], false));
    }
    fputs(CSV_EOL, f);
}

void pc_csv_logger_close(pc_csv_logger_t *logger)
{
    if (logger->file != NULL) {
        fclose(logger->file);
        logger->file = NULL;
    }
}
