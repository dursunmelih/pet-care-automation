/* One control cycle; port of src/petcare/app.py (CareController). */
#include "petcare/care.h"

#include "fmt.h"

static pc_care_error_t fail(pc_care_error_t err, const char *text, char *msg, size_t msg_size)
{
    pc_strbuf_t sb;
    if (msg != NULL && msg_size > 0) {
        pc_sb_init(&sb, msg, msg_size);
        pc_sb_str(&sb, text);
    }
    return err;
}

static bool switch_ok(const pc_switch_t *s)
{
    return s->set != NULL && s->is_on != NULL;
}

pc_care_error_t pc_care_init(pc_care_t *care, const pc_config_t *config,
                             const pc_hardware_t *hw, char *msg, size_t msg_size)
{
    if (pc_config_validate(config, msg, msg_size) != PC_CONFIG_OK) {
        return PC_CARE_ERR_CONFIG;
    }
    if (hw->temp_sensor.read == NULL || hw->humidity_sensor.read == NULL ||
        !switch_ok(&hw->heater) || !switch_ok(&hw->mister) || hw->feeder.dispense == NULL) {
        return fail(PC_CARE_ERR_HARDWARE, "a required hardware callback is missing",
                    msg, msg_size);
    }
    if (config->filter.enabled && (hw->flow_sensor.read == NULL || !switch_ok(&hw->pump))) {
        return fail(PC_CARE_ERR_FILTER_HARDWARE,
                    "filter is enabled in config but no pump/flow sensor was given", msg, msg_size);
    }

    care->config = *config;
    care->hw = *hw;
    if (!pc_range_controller_init(&care->temperature, PC_RANGE_TEMP, &config->temperature,
                                  config->sensor_max_age_s) ||
        !pc_range_controller_init(&care->humidity, PC_RANGE_HUMIDITY, &config->humidity,
                                  config->sensor_max_age_s) ||
        !pc_feeding_init(&care->feeding, &config->feeding)) {
        return fail(PC_CARE_ERR_CONFIG, "invalid profile", msg, msg_size); /* unreachable after validate */
    }
    pc_filter_monitor_init(&care->filter, &config->filter, config->sensor_max_age_s);
    pc_alert_tracker_init(&care->tracker);
    pc_alert_list_clear(&care->active);
    care->status.has_temp_c = false;
    care->status.has_humidity_pct = false;
    care->status.has_heater_on = false;
    care->status.has_mister_on = false;
    care->status.has_pump_on = false;
    care->status.has_flow_lph = false;
    care->status.n_active_alerts = 0;
    if (msg != NULL && msg_size > 0) {
        msg[0] = '\0';
    }
    return PC_CARE_OK;
}

bool pc_care_tick(pc_care_t *care, double now_s, int32_t day, int32_t second_of_day,
                  pc_alert_list_t *events)
{
    pc_hardware_t *hw = &care->hw;
    pc_status_t *st = &care->status;
    pc_reading_t temp, hum, flow;
    bool has_temp, has_hum, has_flow = false;
    bool on;
    int portions;

    pc_alert_list_clear(&care->active);
    pc_alert_list_clear(events);

    has_temp = pc_sensor_read(&hw->temp_sensor, &temp);
    on = pc_range_controller_step(&care->temperature, has_temp ? &temp : NULL, now_s,
                                  &care->active);
    hw->heater.set(hw->heater.ctx, on);

    has_hum = pc_sensor_read(&hw->humidity_sensor, &hum);
    on = pc_range_controller_step(&care->humidity, has_hum ? &hum : NULL, now_s, &care->active);
    hw->mister.set(hw->mister.ctx, on);

    if (care->config.filter.enabled) {
        hw->pump.set(hw->pump.ctx, true);
        has_flow = pc_sensor_read(&hw->flow_sensor, &flow);
        pc_filter_monitor_step(&care->filter, has_flow ? &flow : NULL, now_s,
                               hw->pump.is_on(hw->pump.ctx), &care->active);
    }

    /* Python computes the feeding step before the tracker update and then
     * returns tracker events + feeding events. The tracker touches no
     * hardware, so updating it first gives the same events in the same order
     * without a second list on the stack. */
    pc_alert_tracker_update(&care->tracker, &care->active, now_s, events);
    portions = pc_feeding_step(&care->feeding, day, second_of_day, now_s, events);
    if (portions > 0) {
        hw->feeder.dispense(hw->feeder.ctx, portions);
    }

    st->has_temp_c = has_temp;
    st->temp_c = has_temp ? temp.value : 0.0;
    st->has_humidity_pct = has_hum;
    st->humidity_pct = has_hum ? hum.value : 0.0;
    st->has_heater_on = true;
    st->heater_on = hw->heater.is_on(hw->heater.ctx);
    st->has_mister_on = true;
    st->mister_on = hw->mister.is_on(hw->mister.ctx);
    st->has_pump_on = hw->pump.is_on != NULL;
    st->pump_on = st->has_pump_on ? hw->pump.is_on(hw->pump.ctx) : false;
    st->has_flow_lph = has_flow;
    st->flow_lph = has_flow ? flow.value : 0.0;
    st->n_active_alerts = pc_alert_tracker_sorted_codes(&care->tracker, st->active_alerts);

    /* TODO(alerts): events are only returned to the caller today; send
     * critical ones to a person (phone notification, buzzer). */
    return events->dropped == 0 && care->active.dropped == 0;
}
