/* Hardware interface the control core talks to (port of hardware.py).
 *
 * The core never includes Arduino, ESP-IDF or any driver header. A hardware
 * layer (and the host simulator) fills these structs with callbacks; `ctx`
 * is passed back unchanged so each callback can find its own device state.
 *
 * TODO(hardware): add a layer (e.g. hal_esp32.c / .cpp) that implements these
 * callbacks for the real sensors, relays and feeder once they are chosen.
 */
#ifndef PETCARE_HAL_H
#define PETCARE_HAL_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    double value;
    double timestamp; /* seconds, same clock as the controller's `now` */
} pc_reading_t;

/* Sensor. read() returns true and fills *out, or returns false when the
 * sensor could not be read ("no reading", None in Python). */
typedef struct {
    bool (*read)(void *ctx, pc_reading_t *out);
    void *ctx;
} pc_sensor_t;

/* An on/off actuator: heater, mister, filter pump (usually a relay).
 * is_on() reports the real state if the hardware can tell, otherwise the
 * last commanded state. */
typedef struct {
    void (*set)(void *ctx, bool on);
    bool (*is_on)(void *ctx);
    void *ctx;
} pc_switch_t;

typedef struct {
    void (*dispense)(void *ctx, int portions);
    void *ctx;
} pc_feeder_t;

/* Read a sensor; false if it has no callback or returns no reading. */
static inline bool pc_sensor_read(const pc_sensor_t *s, pc_reading_t *out)
{
    return s->read != 0 && s->read(s->ctx, out);
}

#ifdef __cplusplus
}
#endif

#endif
