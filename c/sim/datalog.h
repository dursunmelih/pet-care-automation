/* CSV log of readings and actuator states (host only; port of datalog.py).
 *
 * One row per logged cycle, same columns and number format as the Python
 * CsvLogger, CRLF line endings like Python's csv module. Opens in Excel.
 */
#ifndef PETCARE_SIM_DATALOG_H
#define PETCARE_SIM_DATALOG_H

#include <stdbool.h>
#include <stdio.h>

#include "petcare/care.h"
#include "simtime.h"

#define PC_CSV_N_FIELDS 8
extern const char *const PC_CSV_FIELDS[PC_CSV_N_FIELDS];

typedef struct {
    FILE *file;
} pc_csv_logger_t;

/* Creates missing parent folders, appends to an existing file and writes
 * the header only if the file is new or empty. Returns false on error. */
bool pc_csv_logger_open(pc_csv_logger_t *logger, const char *path);

void pc_csv_logger_write(pc_csv_logger_t *logger, const pc_sim_datetime_t *when,
                         const pc_status_t *status);

void pc_csv_logger_close(pc_csv_logger_t *logger);

/* mkdir -p for the folder part of `path` (ignores errors; fopen reports). */
void pc_make_parent_dirs(const char *path);

#endif
