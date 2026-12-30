/*--------------------------------------------------------------------------------*/
/* VMR-OSD : On Screen Display application for Voicemeeter gain & mute changes    */
/*--------------------------------------------------------------------------------*/
/* Based on VB-Audio VoicemeeterRemote SDK sample by V.Burel (c)2015-2021         */
/* Extended & hardened in v2.0.0 (lj5409/vmr_osd)                                 */
/*                                                                                */
/* LICENSING: VoicemeeterRemote.dll usage is governed by the VB-Audio license     */
/*            agreement in VoicemeeterRemoteAPI.pdf.                              */
/*--------------------------------------------------------------------------------*/

#ifndef __MIN_VMROSD_H__
#define __MIN_VMROSD_H__

/* Version information */
#define SZPUBLICVERSION         "2.0.0"
#define SZPUBLICVERSIONW        L"2.0.0"
#define SZPUBLICNAME            "VMR-OSD"
#define SZPUBLICNAMEW           L"VMR-OSD"

/* Default logical window dimensions (at 96 DPI) */
#define UI_WIN_DX               108
#define UI_WIN_DY               300

/* Resource version metadata */
#define __FILEVERSION__         2,0,0,0
#define __PRODUCTVERSION__      2,0,0,0
#define __SZFILEVERSION__       "2, 0, 0, 0\0"
#define __SZPRODUCTVERSION__    "2, 0, 0, 0\0"

#define __COMMENTS__            "Voicemeeter On-Screen Display (OSD) overlay\0"
#define __COMPANYNAME__         "VMR-OSD Contributors (based on VB-Audio SDK)\0"
#define __FILEDESCRIPTION__     "Voicemeeter Gain & Mute On-Screen Display\0"
#define __INTERNALNAME__        "vmr_osd\0"
#define __LEGALCOPYRIGHT__      "Copyright (c) 2015-2021 V.Burel; 2026 lj5409\0"
#define __ORIGINALFILENAME__    "vmr_osd.exe\0"
#define __PRODUCTNAME__         "VMR-OSD\0"

/* System tray callback & menu command IDs */
#define SYSTRAY_ID              26747

#define IDT_SYSTRAY_CLOSE       70
#define IDT_SYSTRAY_SHOW        71
#define IDT_SYSTRAY_HIDE        72
#define IDT_SYSTRAY_TOGGLE      73

/* Channel enable ranges */
#define MAX_STRIP               8
#define MAX_BUS                 8
#define IDT_STRIP_ENABLE_BASE   100
#define IDT_BUS_ENABLE_BASE     200

/* Auto-hide delay presets */
#define IDT_AUTOHIDE_1500       300
#define IDT_AUTOHIDE_3000       301
#define IDT_AUTOHIDE_5000       302
#define IDT_AUTOHIDE_10000      303
#define IDT_AUTOHIDE_NEVER      304

/* Window size presets */
#define IDT_SIZE_COMPACT        310
#define IDT_SIZE_STANDARD       311
#define IDT_SIZE_LARGE          312

/* Screen position presets */
#define IDT_POS_BOTTOM_RIGHT    320
#define IDT_POS_BOTTOM_LEFT     321
#define IDT_POS_TOP_RIGHT       322
#define IDT_POS_TOP_LEFT        323

/* Opacity presets */
#define IDT_OPACITY_100         330
#define IDT_OPACITY_90          331
#define IDT_OPACITY_80          332
#define IDT_OPACITY_65          333

/* Boolean option toggles */
#define IDT_OPT_SHOW_DB         340
#define IDT_OPT_HIDE_VM_FG      341
#define IDT_OPT_AUTOSTART       342

#endif /* __MIN_VMROSD_H__ */
