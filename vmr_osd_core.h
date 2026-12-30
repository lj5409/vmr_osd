/*--------------------------------------------------------------------------------*/
/* vmr_osd_core.h : Pure, OS-independent logic for layout, config & change state  */
/*--------------------------------------------------------------------------------*/

#ifndef VMR_OSD_CORE_H
#define VMR_OSD_CORE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define VMR_MAX_STRIP           8
#define VMR_MAX_BUS             8

#define VMR_FLAG_STRIP          0x00010000L
#define VMR_FLAG_BUS            0x00020000L
#define VMR_FLAG_MUTE           0x00040000L
#define VMR_INDEX_MASK          0x0000FFFFL

#define VMR_GAIN_EPSILON        1e-3f
#define VMR_MUTE_THRESHOLD      0.5f
#define VMR_DB_MIN              (-60.0f)
#define VMR_DB_MAX              (12.0f)

typedef enum {
    VMR_SIZE_COMPACT  = 0,
    VMR_SIZE_STANDARD = 1,
    VMR_SIZE_LARGE    = 2
} VmrSizePreset;

typedef enum {
    VMR_POS_BOTTOM_RIGHT = 0,
    VMR_POS_BOTTOM_LEFT  = 1,
    VMR_POS_TOP_RIGHT    = 2,
    VMR_POS_TOP_LEFT     = 3
} VmrPosPreset;

typedef struct {
    int left;
    int top;
    int right;
    int bottom;
} VmrRect;

typedef struct {
    int strip_osd_enabled[VMR_MAX_STRIP];
    int bus_osd_enabled[VMR_MAX_BUS];
    uint32_t auto_hide_ms;
    int size_preset;
    int position_preset;
    int opacity_percent;
    int show_db_value;
    int hide_when_vm_foreground;
} VmrConfig;

typedef struct {
    VmrRect header_rect;
    VmrRect track_rect;
    VmrRect cursor_rect;
    VmrRect db_rect;
    VmrRect mute_rect;
    int zero_db_y;
    int header_font_px;
    int value_font_px;
    int mute_font_px;
} VmrLayout;

typedef struct {
    float strip_gain[VMR_MAX_STRIP];
    float bus_gain[VMR_MAX_BUS];
    float strip_mute[VMR_MAX_STRIP];
    float bus_mute[VMR_MAX_BUS];
} VmrChannelState;

void VmrConfig_InitDefaults(VmrConfig *cfg);
void VmrConfig_Sanitize(VmrConfig *cfg);
int VmrScaleDpi(int logical_px, int dpi);
void VmrGetLogicalWindowSize(int size_preset, int *out_w, int *out_h);
void VmrGetScaledWindowSize(int size_preset, int dpi, int *out_w, int *out_h);
void VmrComputeWindowPos(const VmrRect *work_area, int win_w, int win_h,
                         int margin_px, int pos_preset,
                         int *out_x, int *out_y);
void VmrComputeLayout(int client_w, int client_h, float db_value,
                      int show_db_value, VmrLayout *out_layout);
void VmrFormatDb(float db_value, char *buf, size_t buf_size);
uint8_t VmrOpacityToAlpha(int opacity_percent);
long VmrDetectParamChange(const VmrChannelState *prev,
                          const VmrChannelState *curr,
                          const VmrConfig *cfg,
                          int nb_strip,
                          int nb_bus);
int VmrDecodeChange(long n_change, int nb_strip, int nb_bus,
                    int *out_is_bus, int *out_index);
int VmrShouldAutoHide(uint32_t now_ms, uint32_t last_activity_ms, uint32_t auto_hide_ms);
int VmrIsMuted(float mute_val);

#ifdef __cplusplus
}
#endif

#endif /* VMR_OSD_CORE_H */
