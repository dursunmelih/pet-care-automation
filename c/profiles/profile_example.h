/* EXAMPLE PROFILE - the numbers below are placeholders for testing the software.
 * They are NOT care advice for any species. When the animal is chosen, replace
 * them with values from a reliable care source (vet, breeder, species care sheet).
 *
 * C version of config/example.toml; keep both files in step. The device has
 * no TOML parser, so the profile is compiled in. Use it like this:
 *
 *     #include "petcare/config.h"
 *     #include "profile_example.h"
 *     static const pc_config_t config = PC_PROFILE_EXAMPLE;
 *
 * (static const lets the ESP32 keep it in flash.) Check it at start-up with
 * pc_config_validate(); pc_care_init() refuses an invalid profile.
 *
 * Every field must be set: there are no defaults. A field left out is 0,
 * which pc_config_validate() rejects where 0 is invalid.
 *
 * Tags used in this repo (find them all with: git grep -n "TODO(")
 *   TODO(species)  - depends on the animal; fill in when it is chosen
 *   TODO(hardware) - depends on the hardware; fill in when it is chosen
 *   TODO(alerts)   - depends on how alerts will reach a person
 */
#ifndef PETCARE_PROFILE_EXAMPLE_H
#define PETCARE_PROFILE_EXAMPLE_H

#include "petcare/config.h"

/* Comments inside the macro must be block comments (line continuations). */
#define PC_PROFILE_EXAMPLE {                                                    \
    /* [profile] */                                                             \
    /* TODO(species): rename the profile after the species */                   \
    .profile_name = "example",                                                  \
    .note = "Placeholder values. Not care advice.",                             \
                                                                                \
    /* [temperature] */                                                         \
    /* TODO(species): every value in this section is a placeholder */           \
    .temperature = {                                                            \
        .target_low = 26.0,     /* heater turns on below this */                \
        .target_high = 30.0,    /* heater turns off above this */               \
        .plausible_min = 0.0,   /* readings outside 0..60 = broken sensor */    \
        .plausible_max = 60.0,                                                  \
        .has_hard_min = true,                                                   \
        .hard_min = 20.0,       /* critical alert at or below */                \
        .has_hard_max = true,                                                   \
        .hard_max = 33.0,       /* critical alert at or above, heater forced off */ \
    },                                                                          \
                                                                                \
    /* [humidity] */                                                            \
    /* TODO(species): placeholder range */                                      \
    .humidity = {                                                               \
        .target_low = 60.0,                                                     \
        .target_high = 80.0,                                                    \
        .plausible_min = 0.0,   /* config.py default for humidity */            \
        .plausible_max = 100.0, /* config.py default for humidity */            \
        .has_hard_min = false,                                                  \
        .hard_min = 0.0,                                                        \
        .has_hard_max = false,                                                  \
        .hard_max = 0.0,                                                        \
    },                                                                          \
                                                                                \
    /* [feeding] */                                                             \
    /* TODO(species): feeding times, portion size and grace period */           \
    .feeding = {                                                                \
        .times = { {9, 0}, {18, 0} },                                           \
        .n_times = 2,           /* number of entries used in .times */          \
        .portions = 1,                                                          \
        .grace_minutes = 30,    /* a slot missed by more than this is skipped, not fed late */ \
    },                                                                          \
                                                                                \
    /* [filter] */                                                              \
    /* TODO(species): enabled only if the habitat is an aquarium */             \
    /* TODO(hardware): min_flow_lph depends on the pump and flow sensor */      \
    .filter = {                                                                 \
        .enabled = true,                                                        \
        .min_flow_lph = 100.0,                                                  \
        .no_flow_alert_after_s = 120.0,                                         \
    },                                                                          \
                                                                                \
    /* [sensors] */                                                             \
    /* TODO(hardware): depends on how often the real sensors report */          \
    .sensor_max_age_s = 60.0,   /* a reading older than this counts as a fault */ \
}

#endif
