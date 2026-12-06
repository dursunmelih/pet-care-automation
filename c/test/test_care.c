/* C-only tests for the care cycle (app.py has no direct Python tests; it is
 * covered there through the simulation tests, which are ported too). */
#include <string.h>

#include "unity.h"
#include "test_suites.h"

#include "petcare/care.h"
#include "profile_example.h"

typedef struct {
    bool ok;
    double value;
    double timestamp;
} fake_sensor_t;

typedef struct {
    bool on;
} fake_switch_t;

typedef struct {
    int calls;
    int portions;
} fake_feeder_t;

static bool fake_read(void *ctx, pc_reading_t *out)
{
    fake_sensor_t *s = (fake_sensor_t *)ctx;
    if (!s->ok) {
        return false;
    }
    out->value = s->value;
    out->timestamp = s->timestamp;
    return true;
}

static void fake_set(void *ctx, bool on)
{
    ((fake_switch_t *)ctx)->on = on;
}

static bool fake_is_on(void *ctx)
{
    return ((fake_switch_t *)ctx)->on;
}

static void fake_dispense(void *ctx, int portions)
{
    fake_feeder_t *f = (fake_feeder_t *)ctx;
    f->calls++;
    f->portions += portions;
}

static fake_sensor_t temp, hum, flow;
static fake_switch_t heater, mister, pump;
static fake_feeder_t feeder;
static pc_care_t care;
static pc_alert_list_t events;
static char msg[PC_CONFIG_MSG_MAX];

static pc_hardware_t fake_hardware(bool with_filter)
{
    pc_hardware_t hw;
    memset(&hw, 0, sizeof hw);
    temp.ok = hum.ok = flow.ok = true;
    temp.value = 24.0;
    hum.value = 70.0;
    flow.value = 400.0;
    temp.timestamp = hum.timestamp = flow.timestamp = 0.0;
    heater.on = mister.on = pump.on = false;
    feeder.calls = feeder.portions = 0;

    hw.temp_sensor.read = fake_read;
    hw.temp_sensor.ctx = &temp;
    hw.humidity_sensor.read = fake_read;
    hw.humidity_sensor.ctx = &hum;
    hw.heater.set = fake_set;
    hw.heater.is_on = fake_is_on;
    hw.heater.ctx = &heater;
    hw.mister.set = fake_set;
    hw.mister.is_on = fake_is_on;
    hw.mister.ctx = &mister;
    hw.feeder.dispense = fake_dispense;
    hw.feeder.ctx = &feeder;
    if (with_filter) {
        hw.flow_sensor.read = fake_read;
        hw.flow_sensor.ctx = &flow;
        hw.pump.set = fake_set;
        hw.pump.is_on = fake_is_on;
        hw.pump.ctx = &pump;
    }
    return hw;
}

static void test_filter_enabled_without_pump_is_rejected(void)
{
    const pc_config_t cfg = PC_PROFILE_EXAMPLE;
    pc_hardware_t hw = fake_hardware(false);
    TEST_ASSERT_EQUAL_INT(PC_CARE_ERR_FILTER_HARDWARE, pc_care_init(&care, &cfg, &hw, msg, sizeof msg));
    TEST_ASSERT_EQUAL_STRING("filter is enabled in config but no pump/flow sensor was given", msg);
}

static void test_invalid_profile_is_rejected(void)
{
    pc_config_t cfg = PC_PROFILE_EXAMPLE;
    pc_hardware_t hw = fake_hardware(true);
    cfg.temperature.hard_max = 29.0;   /* inside the target band */
    TEST_ASSERT_EQUAL_INT(PC_CARE_ERR_CONFIG, pc_care_init(&care, &cfg, &hw, msg, sizeof msg));
}

static void test_missing_heater_callback_is_rejected(void)
{
    const pc_config_t cfg = PC_PROFILE_EXAMPLE;
    pc_hardware_t hw = fake_hardware(true);
    hw.heater.set = NULL;
    TEST_ASSERT_EQUAL_INT(PC_CARE_ERR_HARDWARE, pc_care_init(&care, &cfg, &hw, msg, sizeof msg));
}

static void test_tick_heats_feeds_and_reports_status(void)
{
    const pc_config_t cfg = PC_PROFILE_EXAMPLE;
    pc_hardware_t hw = fake_hardware(true);
    TEST_ASSERT_EQUAL_INT(PC_CARE_OK, pc_care_init(&care, &cfg, &hw, msg, sizeof msg));

    /* 08:59:50, cold: heater on, pump on, nothing fed yet */
    TEST_ASSERT_TRUE(pc_care_tick(&care, 0.0, 1, 9 * 3600 - 10, &events));
    TEST_ASSERT_EQUAL_UINT(0, events.count);
    TEST_ASSERT_TRUE(heater.on);
    TEST_ASSERT_TRUE(pump.on);
    TEST_ASSERT_FALSE(mister.on);   /* 70 % is inside the target band */
    TEST_ASSERT_EQUAL_INT(0, feeder.calls);

    /* 09:00:00: one portion */
    temp.timestamp = hum.timestamp = flow.timestamp = 10.0;
    TEST_ASSERT_TRUE(pc_care_tick(&care, 10.0, 1, 9 * 3600, &events));
    TEST_ASSERT_EQUAL_INT(1, feeder.calls);
    TEST_ASSERT_EQUAL_INT(1, feeder.portions);

    TEST_ASSERT_TRUE(care.status.has_temp_c);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 24.0, care.status.temp_c);
    TEST_ASSERT_TRUE(care.status.has_pump_on);
    TEST_ASSERT_TRUE(care.status.pump_on);
    TEST_ASSERT_TRUE(care.status.has_flow_lph);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 400.0, care.status.flow_lph);
    TEST_ASSERT_EQUAL_UINT(0, care.status.n_active_alerts);
}

static void test_dead_sensor_turns_heater_off_and_alerts_once(void)
{
    const pc_config_t cfg = PC_PROFILE_EXAMPLE;
    pc_hardware_t hw = fake_hardware(true);
    TEST_ASSERT_EQUAL_INT(PC_CARE_OK, pc_care_init(&care, &cfg, &hw, msg, sizeof msg));
    pc_care_tick(&care, 0.0, 1, 8 * 3600, &events);
    TEST_ASSERT_TRUE(heater.on);

    temp.ok = false;
    hum.timestamp = flow.timestamp = 10.0;
    pc_care_tick(&care, 10.0, 1, 8 * 3600 + 10, &events);
    TEST_ASSERT_FALSE(heater.on);
    TEST_ASSERT_EQUAL_UINT(1, events.count);
    TEST_ASSERT_EQUAL_STRING("TEMP_SENSOR_FAULT", pc_alert_name(&events.items[0]));
    TEST_ASSERT_FALSE(care.status.has_temp_c);
    TEST_ASSERT_EQUAL_UINT(1, care.status.n_active_alerts);

    hum.timestamp = flow.timestamp = 20.0;
    pc_care_tick(&care, 20.0, 1, 8 * 3600 + 20, &events);
    TEST_ASSERT_EQUAL_UINT(0, events.count);   /* still active, not repeated */
}

void run_care_tests(void)
{
    UnitySetTestFile(__FILE__);
    RUN_TEST(test_filter_enabled_without_pump_is_rejected);
    RUN_TEST(test_invalid_profile_is_rejected);
    RUN_TEST(test_missing_heater_callback_is_rejected);
    RUN_TEST(test_tick_heats_feeds_and_reports_status);
    RUN_TEST(test_dead_sensor_turns_heater_off_and_alerts_once);
}
