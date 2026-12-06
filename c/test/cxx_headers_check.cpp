// Compile-only check: the public headers must work from C++ (Arduino
// sketches and ESP-IDF components are often C++). Run: make cxx-check
// profile_example.h is C99 (designated initializers): define the profile in
// a .c file and declare it `extern "C" const pc_config_t config;` in C++.
#include "petcare/alerts.h"
#include "petcare/care.h"
#include "petcare/config.h"
#include "petcare/controller.h"
#include "petcare/feeding.h"
#include "petcare/filter_monitor.h"
#include "petcare/hal.h"

int petcare_cxx_check(pc_care_t *care, pc_alert_list_t *events)
{
    return pc_care_tick(care, 0.0, 0, 0, events) ? 1 : 0;
}
