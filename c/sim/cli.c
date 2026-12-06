/* Simulator CLI; port of src/petcare/__main__.py. */
#include "cli.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "petcare/config.h"
#include "profile_example.h"
#include "sim.h"

#define PC_CLI_MAX_FAULTS 64

static const char USAGE[] =
    "usage: petcare_sim simulate [-h] [--hours HOURS] [--fault KIND@HOURS] [--log CSV]\n";

static void print_help(FILE *out)
{
    int i;
    fputs(USAGE, out);
    fputs("\nrun the controller against a simulated habitat (C port)\n\n"
          "options:\n"
          "  -h, --help          show this help message and exit\n"
          "  --hours HOURS       simulated time (default 24)\n"
          "  --fault KIND@HOURS  inject a fault, KIND@HOURS. Kinds: ", out);
    for (i = 0; i < PC_FAULT_KIND_COUNT; i++) {
        fprintf(out, "%s%s", i ? ", " : "", pc_fault_kind_name((pc_fault_kind_t)i));
    }
    fputs("\n  --log CSV           write one row per simulated minute to this CSV file\n"
          "\nThe habitat profile is compiled in (c/profiles/profile_example.h).\n", out);
}

static int usage_error(FILE *err, const char *what, const char *detail)
{
    fputs(USAGE, err);
    fprintf(err, "petcare_sim simulate: error: %s%s\n", what, detail ? detail : "");
    return 2;
}

/* float(text) for the whole string */
static bool parse_double(const char *text, double *out)
{
    char *end;
    if (*text == '\0') {
        return false;
    }
    *out = strtod(text, &end);
    return *end == '\0';
}

static bool parse_fault(const char *text, pc_fault_t *fault, char *why, size_t why_size)
{
    const char *at = strchr(text, '@');
    char kind[64];
    double hours;
    size_t len;
    pc_fault_kind_t k;
    int i;

    if (at == NULL || strchr(at + 1, '@') != NULL || (len = (size_t)(at - text)) >= sizeof kind ||
        !parse_double(at + 1, &hours)) {
        snprintf(why, why_size, "expected KIND@HOURS, e.g. heater_stuck_on@6");
        return false;
    }
    memcpy(kind, text, len);
    kind[len] = '\0';
    if (!pc_fault_kind_parse(kind, &k)) {
        size_t n = (size_t)snprintf(why, why_size,
                                    "expected KIND@HOURS, e.g. heater_stuck_on@6 "
                                    "(unknown fault '%s', choose from ", kind);
        for (i = 0; i < PC_FAULT_KIND_COUNT && n < why_size; i++) {
            n += (size_t)snprintf(why + n, why_size - n, "%s%s", i ? ", " : "",
                                  pc_fault_kind_name((pc_fault_kind_t)i));
        }
        if (n < why_size) {
            snprintf(why + n, why_size - n, ")");
        }
        return false;
    }
    fault->kind = k;
    fault->at_s = hours * 3600;
    return true;
}

/* (start + timedelta(seconds=s)).strftime("%d %H:%M") */
static void print_clock(FILE *out, const pc_sim_datetime_t *start, double seconds)
{
    pc_sim_datetime_t t = pc_sim_from_epoch(pc_sim_to_epoch(start) + (int64_t)floor(seconds));
    fprintf(out, "%02d %02d:%02d", t.day, t.hour, t.minute);
}

/* Value of "--name VALUE" or "--name=VALUE"; advances *i. NULL if missing. */
static const char *option_value(int argc, char **argv, int *i, const char *name)
{
    size_t n = strlen(name);
    const char *arg = argv[*i];
    if (strncmp(arg, name, n) != 0) {
        return NULL;
    }
    if (arg[n] == '=') {
        return arg + n + 1;
    }
    if (arg[n] == '\0' && *i + 1 < argc) {
        (*i)++;
        return argv[*i];
    }
    return NULL;
}

static bool is_option(const char *arg, const char *name)
{
    size_t n = strlen(name);
    return strncmp(arg, name, n) == 0 && (arg[n] == '\0' || arg[n] == '=');
}

int pc_sim_cli_main(int argc, char **argv, FILE *out, FILE *err)
{
    static const pc_config_t config = PC_PROFILE_EXAMPLE;
    pc_fault_t faults[PC_CLI_MAX_FAULTS];
    size_t n_faults = 0;
    double hours = 24.0;
    const char *log_path = NULL;
    pc_sim_options_t options;
    pc_sim_result_t result;
    char msg[PC_CONFIG_MSG_MAX];
    char why[256];
    size_t k;
    int i;

    if (argc < 2) {
        return usage_error(err, "the following arguments are required: command", NULL);
    }
    if (strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0) {
        print_help(out);
        return 0;
    }
    if (strcmp(argv[1], "simulate") != 0) {
        return usage_error(err, "invalid choice: ", argv[1]);
    }

    for (i = 2; i < argc; i++) {
        const char *arg = argv[i];
        const char *value;
        if (strcmp(arg, "-h") == 0 || strcmp(arg, "--help") == 0) {
            print_help(out);
            return 0;
        } else if (is_option(arg, "--hours")) {
            value = option_value(argc, argv, &i, "--hours");
            if (value == NULL) {
                return usage_error(err, "argument --hours: expected one argument", NULL);
            }
            if (!parse_double(value, &hours)) {
                snprintf(why, sizeof why, "argument --hours: invalid float value: '%s'", value);
                return usage_error(err, why, NULL);
            }
            /* Python crashes on inf/nan and runs "forever" on huge values. */
            if (!isfinite(hours) || fabs(hours) > 1e9) {
                return usage_error(err, "argument --hours: value out of range: ", value);
            }
        } else if (is_option(arg, "--fault")) {
            value = option_value(argc, argv, &i, "--fault");
            if (value == NULL) {
                return usage_error(err, "argument --fault: expected one argument", NULL);
            }
            if (n_faults == PC_CLI_MAX_FAULTS) {
                return usage_error(err, "argument --fault: too many faults", NULL);
            }
            if (!parse_fault(value, &faults[n_faults], why, sizeof why)) {
                return usage_error(err, "argument --fault: ", why);
            }
            n_faults++;
        } else if (is_option(arg, "--log")) {
            value = option_value(argc, argv, &i, "--log");
            if (value == NULL) {
                return usage_error(err, "argument --log: expected one argument", NULL);
            }
            log_path = value;
        } else if (is_option(arg, "--config")) {
            fprintf(err, "config error: the C simulator has no TOML parser; it uses the "
                         "compiled-in profile (c/profiles/profile_example.h)\n");
            return 2;
        } else {
            return usage_error(err, "unrecognized arguments: ", arg);
        }
    }

    if (pc_config_validate(&config, msg, sizeof msg) != PC_CONFIG_OK) {
        fprintf(err, "config error: %s\n", msg);
        return 2;
    }

    pc_sim_options_default(&options, hours);
    options.faults = faults;
    options.n_faults = n_faults;
    options.log_path = log_path;
    switch (pc_sim_run(&config, &options, &result, msg, sizeof msg)) {
    case PC_SIM_OK:
        break;
    case PC_SIM_ERR_CONFIG:
        fprintf(err, "config error: %s\n", msg);
        return 2;
    default:
        fprintf(err, "error: %s\n", msg);
        return 2;
    }

    fprintf(out, "profile: %s  (%s)\n", config.profile_name, config.note);
    fprintf(out, "simulated %.1f h from %04d-%02d-%02d %02d:%02d\n", result.duration_s / 3600,
            result.start.year, result.start.month, result.start.day, result.start.hour,
            result.start.minute);
    fprintf(out, "temperature in target: %.0f%%  (min %.1f C, max %.1f C)\n",
            result.temp_in_target * 100, result.temp_min, result.temp_max);
    fprintf(out, "humidity in target:    %.0f%%\n", result.humidity_in_target * 100);
    fputs("feedings: ", out);
    for (k = 0; k < result.n_feedings; k++) {
        if (k > 0) {
            fputs(", ", out);
        }
        print_clock(out, &result.start, result.feedings[k].at);
    }
    fputs(result.n_feedings ? "\n" : "none\n", out);
    fputs(result.n_events ? "events:\n" : "events: none\n", out);
    for (k = 0; k < result.n_events; k++) {
        const pc_alert_t *e = &result.events[k];
        fputs("  [", out);
        print_clock(out, &result.start, e->at);
        fprintf(out, "] %-8s %s: %s\n", pc_level_name(e->level), pc_alert_name(e), e->message);
    }

    i = pc_sim_any_critical(&result) ? 1 : 0;
    pc_sim_result_free(&result);
    return i;
}
