/* Command line of the host simulator (port of src/petcare/__main__.py).
 *
 *   petcare_sim simulate [--hours H] [--fault KIND@HOURS ...] [--log FILE.csv]
 *
 * Same output and exit codes as `python -m petcare simulate`:
 * 0 = no critical alert, 1 = a critical alert was raised, 2 = usage or
 * profile error. The profile is the compiled-in example profile; there is no
 * TOML parser, so --config is refused.
 *
 * TODO(hardware): a "run" command that drives the real hardware belongs to
 * the device firmware, not to this host tool.
 */
#ifndef PETCARE_SIM_CLI_H
#define PETCARE_SIM_CLI_H

#include <stdio.h>

/* argv[0] is the program name, like main(). Output goes to out/err so
 * tests can capture it. Returns the exit code. */
int pc_sim_cli_main(int argc, char **argv, FILE *out, FILE *err);

#endif
