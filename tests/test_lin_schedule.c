/**
 * @file test_lin_schedule.c
 * @brief Schedule table timing and the cluster definition.
 */
#include "unity.h"
#include "lin_cluster.h"
#include "lin_schedule.h"

static lin_schedule_t sched;
static const lin_slot_t *slots;
static uint8_t slot_count;

void setUp(void)
{
    slots = lin_cluster_normal_schedule(&slot_count);
}

void tearDown(void) {}

static void first_slot_due_at_start(void)
{
    lin_sched_start(&sched, slots, slot_count, 1000);
    TEST_ASSERT_EQUAL_INT16(0x10, lin_sched_tick(&sched, 1000));
    for (uint32_t t = 1001; t <= 1009; t++) {
        TEST_ASSERT_EQUAL_INT16(-1, lin_sched_tick(&sched, t));
    }
    TEST_ASSERT_EQUAL_INT16(0x11, lin_sched_tick(&sched, 1010));
    TEST_ASSERT_EQUAL_INT16(-1, lin_sched_tick(&sched, 1019));
    TEST_ASSERT_EQUAL_INT16(0x10, lin_sched_tick(&sched, 1020));
}

static void stopped_returns_minus_one(void)
{
    lin_sched_start(&sched, slots, slot_count, 1000);
    lin_sched_stop(&sched);
    TEST_ASSERT_EQUAL_INT16(-1, lin_sched_tick(&sched, 1000));
    TEST_ASSERT_EQUAL_INT16(-1, lin_sched_tick(&sched, 5000));
}

static void late_tick_does_not_burst(void)
{
    lin_sched_start(&sched, slots, slot_count, 1000);
    TEST_ASSERT_EQUAL_INT16(0x10, lin_sched_tick(&sched, 1035));
    TEST_ASSERT_EQUAL_INT16(-1, lin_sched_tick(&sched, 1035));
    TEST_ASSERT_EQUAL_INT16(-1, lin_sched_tick(&sched, 1044));
    TEST_ASSERT_EQUAL_INT16(0x11, lin_sched_tick(&sched, 1045));
}

static void slots_across_u32_wrap(void)
{
    lin_sched_start(&sched, slots, slot_count, 0xFFFFFFF6u);
    TEST_ASSERT_EQUAL_INT16(0x10, lin_sched_tick(&sched, 0xFFFFFFF6u));
    TEST_ASSERT_EQUAL_INT16(-1, lin_sched_tick(&sched, 0xFFFFFFFFu));
    TEST_ASSERT_EQUAL_INT16(0x11, lin_sched_tick(&sched, 0x00000000u));
}

static const lin_frame_def_t *find(const lin_frame_def_t *t, uint8_t n, uint8_t id)
{
    for (uint8_t i = 0; i < n; i++) {
        if (t[i].id == id) {
            return &t[i];
        }
    }
    return NULL;
}

static const lin_slot_t diag_slots[] = { { 0x3C, 10 } };
static const lin_slot_t once_slots[] = { { 0x3C, 10 } };

static void switch_waits_for_slot_boundary(void)
{
    lin_sched_start(&sched, slots, slot_count, 1000);
    TEST_ASSERT_EQUAL_INT16(0x10, lin_sched_tick(&sched, 1000));   /* frame in progress until 1010 */
    lin_sched_switch(&sched, diag_slots, 1, true, 1003);
    TEST_ASSERT_EQUAL_INT16(-1, lin_sched_tick(&sched, 1003));
    TEST_ASSERT_EQUAL_INT16(-1, lin_sched_tick(&sched, 1009));
    TEST_ASSERT_EQUAL_INT16(0x3C, lin_sched_tick(&sched, 1010));
    TEST_ASSERT_EQUAL_INT16(0x3C, lin_sched_tick(&sched, 1020));
}

static void switch_from_stopped_starts_now(void)
{
    lin_sched_start(&sched, slots, slot_count, 1000);
    lin_sched_stop(&sched);
    lin_sched_switch(&sched, diag_slots, 1, true, 5000);
    TEST_ASSERT_EQUAL_INT16(0x3C, lin_sched_tick(&sched, 5000));
}

static void one_shot_stops_after_last_slot(void)
{
    lin_sched_start(&sched, slots, slot_count, 1000);
    TEST_ASSERT_EQUAL_INT16(0x10, lin_sched_tick(&sched, 1000));
    lin_sched_switch(&sched, once_slots, 1, false, 1004);
    TEST_ASSERT_EQUAL_INT16(0x3C, lin_sched_tick(&sched, 1010));
    TEST_ASSERT_EQUAL_INT16(-1, lin_sched_tick(&sched, 1020));     /* no second go-to-sleep header */
    TEST_ASSERT_FALSE(lin_sched_running(&sched));
}

static void check_frame(const lin_frame_def_t *t, uint8_t n, uint8_t id, uint8_t len, lin_dir_t dir)
{
    const lin_frame_def_t *f = find(t, n, id);
    TEST_ASSERT_NOT_NULL(f);
    TEST_ASSERT_EQUAL_UINT8(len, f->len);
    TEST_ASSERT_EQUAL(dir, f->dir);
}

static void cluster_directions(void)
{
    uint8_t n;
    const lin_frame_def_t *cmd = lin_cluster_frames(true, &n);
    TEST_ASSERT_EQUAL_UINT8(4, n);
    check_frame(cmd, n, 0x10, 4, LIN_DIR_SUBSCRIBE);
    check_frame(cmd, n, 0x11, 2, LIN_DIR_PUBLISH);
    check_frame(cmd, n, 0x3C, 8, LIN_DIR_PUBLISH);
    check_frame(cmd, n, 0x3D, 8, LIN_DIR_SUBSCRIBE);
    const lin_frame_def_t *rsp = lin_cluster_frames(false, &n);
    TEST_ASSERT_EQUAL_UINT8(4, n);
    check_frame(rsp, n, 0x10, 4, LIN_DIR_PUBLISH);
    check_frame(rsp, n, 0x11, 2, LIN_DIR_SUBSCRIBE);
    check_frame(rsp, n, 0x3C, 8, LIN_DIR_SUBSCRIBE);
    check_frame(rsp, n, 0x3D, 8, LIN_DIR_PUBLISH);
}

static void diag_schedule_frames(void)
{
    uint8_t n;
    const lin_slot_t *d = lin_cluster_diag_schedule(&n);
    TEST_ASSERT_EQUAL_UINT8(2, n);
    TEST_ASSERT_EQUAL_HEX8(0x3C, d[0].id);
    TEST_ASSERT_EQUAL_HEX8(0x3D, d[1].id);
    TEST_ASSERT_EQUAL_UINT16(LIN_SLOT_MS, d[0].slot_ms);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(first_slot_due_at_start);
    RUN_TEST(stopped_returns_minus_one);
    RUN_TEST(late_tick_does_not_burst);
    RUN_TEST(slots_across_u32_wrap);
    RUN_TEST(cluster_directions);
    RUN_TEST(diag_schedule_frames);
    RUN_TEST(switch_waits_for_slot_boundary);
    RUN_TEST(switch_from_stopped_starts_now);
    RUN_TEST(one_shot_stops_after_last_slot);
    return UNITY_END();
}
