/*--------------------------------------------------------------------------------*/
/* tests/test_vmr_osd.c : Automated unit tests for vmr_osd_core                   */
/*--------------------------------------------------------------------------------*/

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../vmr_osd_core.h"

static int g_tests_passed = 0;

#define RUN_TEST(fn) do { \
    fn(); \
    g_tests_passed++; \
    printf("[PASS] %s\n", #fn); \
} while (0)

static void test_config_defaults_and_sanitize(void)
{
    VmrConfig cfg;
    VmrConfig_InitDefaults(&cfg);
    assert(cfg.auto_hide_ms == 5000);
    assert(cfg.size_preset == VMR_SIZE_STANDARD);
    assert(cfg.position_preset == VMR_POS_BOTTOM_RIGHT);
    assert(cfg.opacity_percent == 90);
    assert(cfg.show_db_value == 1);
    assert(cfg.hide_when_vm_foreground == 1);
    for (int i = 0; i < VMR_MAX_STRIP; i++) assert(cfg.strip_osd_enabled[i] == 1);
    for (int i = 0; i < VMR_MAX_BUS; i++) assert(cfg.bus_osd_enabled[i] == 1);

    cfg.auto_hide_ms = 100;
    cfg.size_preset = 99;
    cfg.position_preset = -3;
    cfg.opacity_percent = 10;
    cfg.show_db_value = 42;
    VmrConfig_Sanitize(&cfg);
    assert(cfg.auto_hide_ms == 500);
    assert(cfg.size_preset == VMR_SIZE_STANDARD);
    assert(cfg.position_preset == VMR_POS_BOTTOM_RIGHT);
    assert(cfg.opacity_percent == 40);
    assert(cfg.show_db_value == 1);

    cfg.auto_hide_ms = 0;
    VmrConfig_Sanitize(&cfg);
    assert(cfg.auto_hide_ms == 0);
}

static void test_layout_zero_overlap_all_presets_and_dpis(void)
{
    const int dpis[] = {96, 120, 144, 192, 240};
    const float dbs[] = {-90.0f, -60.0f, -24.5f, -0.0f, 0.0f, 6.0f, 12.0f, 25.0f};

    for (int preset = VMR_SIZE_COMPACT; preset <= VMR_SIZE_LARGE; preset++) {
        for (size_t di = 0; di < sizeof(dpis) / sizeof(dpis[0]); di++) {
            int w = 0, h = 0;
            VmrGetScaledWindowSize(preset, dpis[di], &w, &h);
            assert(w > 0 && h > 0);

            for (int show_db = 0; show_db <= 1; show_db++) {
                for (size_t bi = 0; bi < sizeof(dbs) / sizeof(dbs[0]); bi++) {
                    VmrLayout lay;
                    VmrComputeLayout(w, h, dbs[bi], show_db, &lay);

                    assert(lay.header_rect.top >= 0);
                    assert(lay.header_rect.bottom < lay.track_rect.top);
                    assert(lay.cursor_rect.top >= lay.track_rect.top);
                    assert(lay.cursor_rect.bottom <= lay.track_rect.bottom);
                    assert(lay.zero_db_y >= lay.track_rect.top);
                    assert(lay.zero_db_y <= lay.track_rect.bottom);

                    if (show_db) {
                        assert(lay.track_rect.bottom < lay.db_rect.top);
                        assert(lay.db_rect.bottom < lay.mute_rect.top);
                    } else {
                        assert(lay.track_rect.bottom < lay.mute_rect.top);
                    }
                    assert(lay.mute_rect.bottom <= h);
                }
            }
        }
    }
}

static void test_window_positions(void)
{
    VmrRect wa = {0, 0, 1920, 1040};
    int x = 0, y = 0;

    VmrComputeWindowPos(&wa, 108, 300, 20, VMR_POS_BOTTOM_RIGHT, &x, &y);
    assert(x == 1920 - 108 - 20 && y == 1040 - 300 - 20);

    VmrComputeWindowPos(&wa, 108, 300, 20, VMR_POS_BOTTOM_LEFT, &x, &y);
    assert(x == 20 && y == 1040 - 300 - 20);

    VmrComputeWindowPos(&wa, 108, 300, 20, VMR_POS_TOP_RIGHT, &x, &y);
    assert(x == 1920 - 108 - 20 && y == 20);

    VmrComputeWindowPos(&wa, 108, 300, 20, VMR_POS_TOP_LEFT, &x, &y);
    assert(x == 20 && y == 20);
}

static void test_format_db(void)
{
    char buf[32];
    VmrFormatDb(-0.0f, buf, sizeof(buf));
    assert(strcmp(buf, "0.0 dB") == 0);

    VmrFormatDb(-0.02f, buf, sizeof(buf));
    assert(strcmp(buf, "0.0 dB") == 0);

    VmrFormatDb(3.5f, buf, sizeof(buf));
    assert(strcmp(buf, "+3.5 dB") == 0);

    VmrFormatDb(-12.4f, buf, sizeof(buf));
    assert(strcmp(buf, "-12.4 dB") == 0);

    VmrFormatDb(-60.0f, buf, sizeof(buf));
    assert(strcmp(buf, "-60.0 dB") == 0);
}

static void test_opacity_to_alpha(void)
{
    assert(VmrOpacityToAlpha(100) == 255);
    assert(VmrOpacityToAlpha(90) == 230);
    assert(VmrOpacityToAlpha(80) == 204);
    assert(VmrOpacityToAlpha(65) == 166);
    assert(VmrOpacityToAlpha(10) == 102);
}

static void test_param_change_epsilon_and_priority(void)
{
    VmrConfig cfg;
    VmrConfig_InitDefaults(&cfg);

    VmrChannelState prev = {0}, curr = {0};

    curr.bus_gain[0] = 0.0005f;
    assert(VmrDetectParamChange(&prev, &curr, &cfg, 5, 5) == 0);

    curr.bus_gain[1] = -3.0f;
    assert(VmrDetectParamChange(&prev, &curr, &cfg, 5, 5) == (VMR_FLAG_BUS | 1));

    cfg.bus_osd_enabled[1] = 0;
    assert(VmrDetectParamChange(&prev, &curr, &cfg, 5, 5) == 0);
    cfg.bus_osd_enabled[1] = 1;

    curr.strip_mute[2] = 1.0f;
    assert(VmrDetectParamChange(&prev, &curr, &cfg, 5, 5) == (VMR_FLAG_BUS | 1));

    curr.bus_mute[1] = 1.0f;
    assert(VmrDetectParamChange(&prev, &curr, &cfg, 5, 5) == (VMR_FLAG_MUTE | VMR_FLAG_BUS | 1));

    curr = prev;
    curr.strip_mute[3] = 0.99f;
    assert(VmrDetectParamChange(&prev, &curr, &cfg, 5, 5) == (VMR_FLAG_MUTE | VMR_FLAG_STRIP | 3));
}

static void test_decode_change_bounds(void)
{
    int is_bus = -1, idx = -1;

    assert(VmrDecodeChange(0, 0, 0, &is_bus, &idx) == 0);
    assert(VmrDecodeChange(VMR_FLAG_BUS | 0, 0, 0, &is_bus, &idx) == 0);

    assert(VmrDecodeChange(VMR_FLAG_BUS | 2, 3, 2, &is_bus, &idx) == 0);
    assert(VmrDecodeChange(VMR_FLAG_STRIP | 5, 3, 2, &is_bus, &idx) == 0);

    assert(VmrDecodeChange(VMR_FLAG_BUS | 1, 3, 2, &is_bus, &idx) == 1);
    assert(is_bus == 1 && idx == 1);

    assert(VmrDecodeChange(0, 3, 2, &is_bus, &idx) == 1);
    assert(is_bus == 1 && idx == 0);
}

static void test_auto_hide_wraparound(void)
{
    assert(VmrShouldAutoHide(999999, 0, 0) == 0);
    assert(VmrShouldAutoHide(14999, 10000, 5000) == 0);
    assert(VmrShouldAutoHide(15000, 10000, 5000) == 1);

    uint32_t last = 0xFFFFFF00U;
    uint32_t now_before = 0x00001000U;
    uint32_t now_after  = 0x00001388U;
    assert(VmrShouldAutoHide(now_before, last, 5000) == 0);
    assert(VmrShouldAutoHide(now_after,  last, 5000) == 1);
}

int main(void)
{
    RUN_TEST(test_config_defaults_and_sanitize);
    RUN_TEST(test_layout_zero_overlap_all_presets_and_dpis);
    RUN_TEST(test_window_positions);
    RUN_TEST(test_format_db);
    RUN_TEST(test_opacity_to_alpha);
    RUN_TEST(test_param_change_epsilon_and_priority);
    RUN_TEST(test_decode_change_bounds);
    RUN_TEST(test_auto_hide_wraparound);

    printf("All %d test suites passed.\n", g_tests_passed);
    return 0;
}
