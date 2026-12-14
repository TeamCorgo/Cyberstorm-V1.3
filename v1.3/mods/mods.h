#ifndef MODS_H
#define MODS_H

/* A group's children use the IDs right after its master checkbox. */
#define IDD_MODS                1000    /* outer dialog: tab strip, pages, Save/Cancel */
#define IDC_MODS_TABS           1001    /* tab strip on IDD_MODS, one tab per page */
#define IDC_MODS_VIEW           1002    /* hidden frame on IDD_MODS the pages cover */
#define IDD_MODS_BALANCE        1003    /* child pages with the switches, one per tab */
#define IDD_MODS_TWEAKS         1004
#define IDD_MODS_QOL            1005
#define IDD_MODS_TIME           1006
#define IDR_MODS_MANIFEST       2       /* ISOLATIONAWARE_MANIFEST_RESOURCE_ID */
#define IDC_BALANCE             1010
#define IDC_BALANCE_PARTS       1011
#define IDC_BALANCE_WEAPONS     1012
#define IDC_BALANCE_HERCCHASSIS 1013
#define IDC_BALANCE_CYBRIDS     1014
#define IDC_BALANCE_CYBRIDBLDG  1015
#define IDC_BALANCE_BIODERMS    1016
#define IDC_BALANCE_CYBRIDV12   1019    /* outside the group: mods.c handles it */
#define IDC_TWEAK               1020
#define IDC_TWEAK_MISSESHITWHERETHEYLAND 1021
#define IDC_TWEAK_ROTATEUSINGBATTERY 1022
#define IDC_TWEAK_PERSISTENTWRECKS 1023
#define IDC_TWEAK_NORETURNFIREBAIT 1024
#define IDC_TWEAK_STOPWHENSHOT  1025
#define IDC_TWEAK_SHIELDSFORWARDBIAS 1026
#define IDC_TWEAK_SHIELDSBIASONLANDING 1027
#define IDC_TWEAK_SENSORAMPALWAYSPLUSONE 1028
#define IDC_SHIELD_BIAS         1035    /* [TWEAK] ShieldsForwardBias slider and its value */
#define IDC_SHIELD_BIAS_VALUE   1036
#define IDC_QOL                 1040
#define IDC_QOL_ABOUT           1041
#define IDC_QOL_MINIMAPMOVECOST 1042
#define IDC_QOL_SHELL           1043
#define IDC_QOL_MISSIONSEED     1044
#define IDC_QOL_POINTSTONEXTRANK 1045
#define IDC_QOL_SHOWPARTLYSEENBASES 1046
#define IDC_QOL_BIOROOMSINGLEPRESS 1047
#define IDC_QOL_BIODERMCOMMUNITYNAMES 1048
#define IDC_QOL_MUSICFOLDER     1049
#define IDC_TIME                1080    /* Time Savers */
#define IDC_TIME_SIMPLEHERCBAY  1081
#define IDC_TIME_SKIPLOADCONFIRMATION 1082
#define IDC_TIME_SKIPPROMOTIONVIDEOS 1083
#define IDC_TIME_SKIPHERCBASEANIMATIONS 1084
#define IDC_TIME_DIRECTEXIT     1085
#define IDC_TIME_HERCBAYSAVEBUTTON 1086
#define IDC_TIME_HERCBAYCYCLEBUTTONS 1087
#define IDC_TIME_MOUSESIDEBUTTONS 1088
#define IDC_TIME_HERCBAYLOADBUTTON 1089
#define IDC_TIME_HERCBASESAVEBUTTON 1090
#define IDC_TIME_TOPMENULOADCAREER 1091
#define IDC_TIME_HERCSAVEDEFAULTNAME 1092
#define IDC_TIME_CAREERSAVEDEFAULTNAME 1093
#define IDC_TIME_BATTLESAVEDEFAULTNAME 1094
#define IDC_TIME_HERCSAVEADDSTOBUYLIST 1095
#define IDC_TIME_HERCBASEREPAIRBUTTON 1096
#define IDC_TIME_HERCBASELINKBUTTON 1097
#define IDC_TIME_HERCBAYSELLNEXTHERC 1098
#define IDC_MINIMAP_VIEW_LABEL  1060    /* [MINIMAP] DefaultView drop-down and its label */
#define IDC_MINIMAP_VIEW        1061
#define IDC_HELP_MODE_LABEL     1062    /* [HELP] Mode drop-down and its label */
#define IDC_HELP_MODE           1063
#define IDD_CREDITS             1100    /* Help > Credits (mods\Credits.c) */
#define IDC_MANUAL_OFFLINE      1070    /* footer buttons: manual.pdf (page 4) / online manual */
#define IDC_MANUAL_ONLINE       1071
#define IDC_CREDITS_TITLE       1101
#define IDC_CREDITS_LINK1       1103
#define IDC_CREDITS_LINK2       1105

#ifndef RC_INVOKED
#include <windows.h>

/* Shows the modal dialog; Save writes community.ini, Cancel discards.
   Returns IDOK or IDCANCEL. */
INT_PTR ShowModsDialog(HWND owner);

/* Opens community\originals\manual.pdf at `page` (1-based) in the default PDF
   viewer; tells the user (owner may be NULL) when the file is missing. */
void Manual_OpenOffline(HWND owner, int page);

/* Shows the modal Credits dialog (links open in the default browser). */
void ShowCreditsDialog(HWND owner);

/* Adds Help > Mods... to the game's main window once it exists.
   Call from DllMain (main thread, before the window is created). */
void ModsMenu_Install(void);
#endif

#endif
