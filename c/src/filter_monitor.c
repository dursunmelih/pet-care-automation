/* Filter flow monitor; port of src/petcare/filter_monitor.py. */
#include "petcare/filter_monitor.h"

#include <math.h>

#include "fmt.h"

void pc_filter_monitor_init(pc_filter_monitor_t *m, const pc_filter_config_t *config,
                            double max_age_s)
{
    m->config = *config;
    m->max_age_s = max_age_s;
    m->low = false;
    m->low_since = 0.0;
}

void pc_filter_monitor_step(pc_filter_monitor_t *m, const pc_reading_t *reading, double now,
                            bool pump_on, pc_alert_list_t *alerts)
{
    pc_alert_t alert;
    pc_strbuf_t sb;

    if (!m->config.enabled) {
        return;
    }
    /* Python: reading is None or now - timestamp > max_age. Written as
     * !(... <= ...) so a NaN timestamp is a fault too; a NaN flow value is
     * also treated as a sensor fault (Python would treat it as "flow ok"). */
    if (reading == NULL || !(now - reading->timestamp <= m->max_age_s) || isnan(reading->value)) {
        m->low = false;
        pc_alert_set(&alert, PC_LEVEL_WARNING, PC_ALERT_FLOW_SENSOR_FAULT,
                     "flow sensor not responding", now);
        pc_alert_list_push(alerts, &alert);
        return;
    }

    if (pump_on && reading->value < m->config.min_flow_lph) {
        if (!m->low) {
            m->low = true;
            m->low_since = now;
        }
        if (now - m->low_since >= m->config.no_flow_alert_after_s) {
            pc_alert_set(&alert, PC_LEVEL_CRITICAL, PC_ALERT_FILTER_NO_FLOW, NULL, now);
            pc_sb_init(&sb, alert.message, sizeof alert.message);
            pc_sb_str(&sb, "flow ");
            pc_sb_fixed(&sb, reading->value, 0);
            pc_sb_str(&sb, " L/h below ");
            pc_sb_fixed(&sb, m->config.min_flow_lph, 0);
            pc_sb_str(&sb, " for ");
            pc_sb_fixed(&sb, now - m->low_since, 0);
            pc_sb_str(&sb, "s");
            pc_alert_list_push(alerts, &alert);
        }
    } else {
        m->low = false;
    }
}
