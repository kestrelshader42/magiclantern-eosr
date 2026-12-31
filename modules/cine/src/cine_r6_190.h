/* The module Cine on the EOS R6 with firmware 1.9.0: every address and number that differs from camera to camera.
 * Read from the firmware by comparing it with the EOS R5 2.2.1, where the same code was used on a camera. What each name means stands
 * where it is used. cine_camera.h chooses this file. */
#ifndef _cine_r6_190_h_
#define _cine_r6_190_h_

#define CINE_CAMERA             "R6"
#define CINE_FIRMWARE           "1.9.0"
#define CINE_GUI_MODE         0x00008D70  /* what Canon's GUI shows: CURRENT_GUI_MODE */
#define CANON_KEY_SET           0x0A        /* the button SET is pressed */
#define CANON_GUI_FUNCTIONS     0xE0CD1B00  /* Canon's functions for events, the first one for buttons and touch: GMT_FUNCTABLE */

/* The two changes in Canon's program */
#define CINE_HOOK             0xE07FF118  /* the display path is prepared: Canon clears the enable word of the unit */
#define CINE_HOOK_BACK        0xE07FF121  /* 8 bytes behind it, Thumb. A plain number: it goes into assembler text */
#define CINE_LIST_WORD        0xE04A4154  /* address of the lists of memory users, read when the live view opens */
#define CINE_LIST_CRC         0x632173EC

/* Words that are only read */
#define CINE_PARAMETERS       0x0000E988  /* pointer: Canon's parameters of the display path */
#define CINE_PICTURE          0x0000E998  /* pointer: +E0 width, +E4 height of the live picture about to be opened */
#define CINE_PICTURE_NOW      0x0014E78C  /* eight words: size of the live picture in strips */
#define CINE_UNIT_USERS       0x00178CA8  /* one count for each unit of the chip */
#define CINE_PICTURE_WAITS    0x00018294
#define CINE_TRIGGER          0x0000FB50
#define CINE_TRIGGER_GOOD     0xD2403330
#define CINE_INTERRUPTS       0x000FA634  /* handler and argument for each number, behind them the cores */
#define CINE_CLEARED_HANDLER  0xE08D1C3B  /* Canon's handler of interrupt 1C5 */
#define CINE_FINISHED_HANDLER 0xE06F60B9  /* and of 185 */
#define CINE_MAP_RECEIVER     0x0002D140
#define CINE_CLEARED_RECEIVER 0x00037C7C
#define CINE_CLEARED_CANON    0xE0887B2F  /* what Canon leaves in it after the first opening */
#define CINE_PATH             0x0001C978  /* state of the display path */
#define CINE_UNIT             0x0002D988  /* state of the unit */
#define CINE_PHOTO_JOB        0x00009DEC  /* two words: a photo is taken or written */
#define CINE_CLIP             0x0001654C  /* movie recording: 0 idle, 1 button pressed, 3 recording */
#define CINE_RECORDER         0x00009CCC  /* pointer: Canon's recorder for movies */
#define CINE_RECORDER_CLIP    0x28        /* in it, pointer: the recorder of the clip */
#define CINE_CLIP_BUFFER      0x2304      /* and in that one, how full its memory is, in percent; at 100 Canon stops the clip */
#define CINE_MEMORY_SET       0x00004F40  /* 1: the lists for the live view are loaded */
#define CINE_MEMORY_RIGHT     0x00013445  /* byte, 1: the unit may write into memory window 2 */
#define CINE_LIVE_MODE        0x00012A9C  /* number of the live view mode */
#define CINE_HDR_MOVIE        {15, 22}    /* HDR movie: another reader of the chip is at work */
#define CINE_DISPLAY          0x00008D0C  /* 0 rear screen, 1 viewfinder */
#define CINE_OUTPUT           0x0000EA94  /* the same, larger ones on a cable */
#define CINE_OUTPUT_4K        0x0000EAA8  /* bit 2: 4K over HDMI */
#define CINE_HEAT             0x0000484C
#define CINE_ERROR            0x000046F4
#define CINE_MAGNIFY          0x00020724  /* 1: not magnified */
#define CINE_OVER             0x0001625C  /* what stands over the live picture: 3 Quick Control, 61 a message */
#define CINE_MICROSECONDS     0xC021000C  /* counts down */
#define CINE_DISPLAY_RECORD   0x0000EA60  /* pointer: Canon's record of the displays */
#define CINE_RECORD_LIVE      0x1C34      /* in it, the live picture on the rear screen: +0 matrix, +4 range, +C curve, +14 highest code */
#define CINE_RECORD_BYTES     0x24        /* and so much behind it the same for the viewfinder */
#define CINE_CANON_SETTINGS         0x00016954  /* pointer: Canon's copy of the settings for its menus */
#define CINE_CANON_SETTINGS_ZEBRA   0x2168      /* in it four words: on, pattern, level 1, level 2 */
#define CINE_CANON_SETTINGS_HISTOGRAM 0x520     /* and the kind of the histogram, 1: red, green and blue */
#define CINE_CANON_SETTINGS_HISTOGRAM_SIZE 0x524    /* and its size, 1: the small one */
#define CINE_FREE             {4, 888, 52, 552}   /* left, right, top, bottom: here a finger may put a diagram, inside a 16:9 picture */
#define CINE_FINDER_FREE      {80, 1200, 72, 784} /* the same in the viewfinder, there by the dials: also between Canon's two columns of signs */

/* For histogram and CIE diagram (cine_drawn.c, cine_canon_histogram.c), only read */
#define CINE_HISTOGRAM_COUNT  0x00011F48  /* pointer: Canon's last count. +4 points, from +8 on four tables: brightness, red, green, blue */
#define CINE_FINDER_READS     0x000134A3  /* byte, 1: the viewfinder may read memory window 2 */
#define CINE_REAR_READS       0x000134A5  /* and the rear screen */
#define CINE_HISTOGRAM_DIALOG 0x000207D8  /* pointer: Canon's dialog with the histogram, 0: none */
#define CINE_DIALOG_TAG       0x00018330  /* the word with which each living dialog begins */
#define CINE_LIVE_SHOWN       0x00016260  /* 1: Canon's dialogs of the live view are on the screen */
#define CANON_GUI_TIMERS        0x00018304  /* handle of the queue with Canon's free timers for the GUI */
#define CINE_POSTURE          0x00020858  /* how the camera is held: 0 level, 1 and 2 upright */

/* For the diagrams in playback (cine_playback.c), only read */
#define CINE_GUI_PLAYBACK     0x2002      /* and this is playback */
#define CINE_PLAYBACK_VIEW    0x00016DE8  /* 1: one picture */
#define CINE_PLAYBACK_PICTURES 0x00008DA8 /* how many are on the display */
#define CINE_PLAYBACK_WAITS   0x000090C4  /* 1: Canon waits for the file */
#define CINE_PLAYBACK_ENLARGED 0x00016DF8
#define CINE_PLAYBACK_PAGE    0x0013A404  /* page of INFO, 2: with Canon's histogram */
#define CINE_PLAYBACK_PLAYER  0x000172E8  /* pointer: Canon's player for clips */
#define CINE_PLAYBACK_CLIP    0x00022BB4  /* 1: a clip is open */
#define CINE_PLAYBACK_DIALOG  0x00016DF4  /* not 0: something stands over the picture */
#define CINE_PLAYBACK_PICTURE 0x0013A414  /* Canon's word for the picture that is there */
#define CINE_PLAYBACK_BLOCK   0x0013B874  /* width and height of the block of memory into which it is drawn */
#define CINE_PLAYBACK_DRAWN   0x0013BA64  /* x, y, width, height of the picture in it */
#define CINE_PICTURE_MEMORIES 0x001239E0  /* pointer for each display: Canon's record of its pictures in memory */
#define CINE_RECORD_STILL     0x1C8       /* in CINE_DISPLAY_RECORD: the picture of playback on the rear screen */
#define CINE_RECORD_STILL_FINDER 0x390    /* and in the viewfinder */
#define CINE_COPY_CHANNELS    0x000072C8

/* For false color (cine_false_color.c) */
#define CINE_LEVEL_HOOK       0xE01F1574  /* Canon switches the ranges of a display on or off, for each picture */
#define CINE_LEVEL_HOOK_BACK  0xE01F157D
#define CINE_LEVEL_PICTURE    0xE01BB685  /* who calls it for a picture: the address behind the call */
#define CINE_HIGHLIGHT_ALERT  0x000185A4  /* 1: the playback lets blown highlights blink */

/* For the markers (cine_markers.c) */
#define CINE_FRAMES_HOOK      0xE0808B80  /* Canon draws the layer of the focus frames */
#define CINE_FRAMES_HOOK_BACK 0xE0808B89
#define CINE_FRAMES_REQUEST   0x0001E688  /* written: 1 asks for a drawing */
#define CINE_FRAMES_SHOWN     0x0001E68C  /* 1 while the layer is shown */
#define CINE_FRAMES_CANVAS    0x0001E6F0  /* two words: size of the display that it is for */
#define CINE_FRAMES_PALETTES  0x0001E6F8  /* four times 64 colors; the entries 40 and 41 are written */
#define CINE_FRAMES_OBJECTS   0x0017C410  /* ten objects of 12 bytes */
#define CINE_LIVE_PATH        0x00012AAC  /* pointer: Canon's record of the live view, with the place of the picture on the display */
#define CINE_MAGNIFY_1        0x00012C24  /* not 0: magnified. Used for photos */
#define CINE_MAGNIFY_2        0x00012C28

/* Canon's functions, bit 0: Thumb. Those that switch a layer on and off for each display stand in stubs.S: DISP_Layer... */
#define CINE_FN_OTHERS_WAIT   0xE03C466F  /* counts the task-switch lock of the calling task up */
#define CINE_FN_OTHERS_GO     0xE03C469B  /* and down, then lets the tasks run that wait */
#define CINE_FN_TO_CORE       0xE07B9647
#define CINE_FN_ON_DONE       0xE0888411
#define CINE_FN_AREA          0xE082F949
#define CINE_FN_LEVELS        0xE082FB1F
#define CINE_FN_MATRIX        0xE08D1341
#define CINE_FN_SPOT          0xE082FB6D
#define CINE_FN_LINE          0xE082FB71
#define CINE_FN_START         0xE08883AD
#define CINE_FN_COLOUR        0xE07B1F1F
#define CINE_FN_SHOW          0xE07B1F23
#define CINE_FN_OPACITY       0xE07B1F3B
#define CINE_FN_HISTOGRAM     0xE0AEE2E5  /* Canon's histogram on or off, only in Canon's task CtrlSrv */
#define CINE_FN_LEVEL_UNIT    0xE01F1573
#define CINE_FN_RANGE         0xE01F15C3
#define CINE_FN_RANGE_ON      0xE01F165B
#define CINE_FN_RANGE_COLOUR  0xE01F16AB
#define CINE_FN_FRAMES_CLEAR  0xE0813881
#define CINE_FN_COPY          0xE03EF771  /* a copy in memory, and waits for it */
#define CINE_FN_COPY_CHANNEL  0xE0455101
#define CINE_FN_MAP_BUFFER    0xE07B9227
#define CINE_FN_UNMAP_BUFFER  0xE07B92B5

/* Address, bytes, CRC-32: Canon's program has to be the known one before anything of it is changed or called */
#define CINE_REGIONS { \
    {0xE07FEDDA, 874, 0xAB1CE7EB}, /* around the hook */ \
    {0xE04A3F98, 448, 0x2D14BDC4}, /* who reads the lists */ \
    {0xE0CC41D0, 844, 0x632173EC}, /* the lists */ \
    {0xE082F948, 458, 0xE572E7C6}, /* area */ \
    {0xE082FB1E,  18, 0x4BEFA672}, /* levels */ \
    {0xE082FB6C,   8, 0xABC3B74F}, /* spot, line */ \
    {0xE08883AC, 100, 0x019055CC}, /* start */ \
    {0xE0888410,  10, 0x7122E801}, /* on done */ \
    {0xE08D1340,  16, 0xE164C45F}, /* matrix */ \
    {0xE07B1F1E,   8, 0x60290556}, /* colour, show */ \
    {0xE07B1F3A,   4, 0x6B4FD840}, /* opacity */ \
    {0xE07B0A76,  64, 0x77972E69}, /* layer on, rear screen */ \
    {0xE07B0AC8,  64, 0xACFED417}, /* layer on, viewfinder */ \
    {0xE07B0E58,  64, 0xEFD63A6D}, /* layer off, rear screen */ \
    {0xE07B0EAE,  64, 0x6AD263FA}, /* layer off, viewfinder */ \
    {0xE07B9646,  64, 0x0DE8FEF1}, /* to core */ \
    {0xE03C466E, 112, 0x3405E59A}, /* others wait, others go */ \
    {0xE0AEE2E4,  58, 0x9AEFCE09}, /* histogram on or off */ \
    {0xE01F1572, 420, 0xDB92E118}, /* ranges of brightness */ \
    {0xE01BB666,  44, 0x52C635DC}, /* who switches them for a picture */ \
    {0xE0808B6A, 174, 0x7F7CFB28}, /* the loop that draws the focus frames */ \
    {0xE0813880,  64, 0xF75BECD6}, /* and what clears its layer */ \
}

/* The same for the diagrams in playback alone */
#define CINE_PLAYBACK_REGIONS { \
    {0xE03EF522, 728, 0x8A0AB842}, /* the copy */ \
    {0xE03EFBAC, 102, 0x4EFD80C0}, /* its three helpers */ \
    {0xE0455100,  28, 0x830F8435}, /* which channel */ \
    {0xE07B9226, 264, 0x67D2641A}, /* buffers */ \
}

/* Live pictures for which the unit is opened: width, height, width that is counted. With any other width Canon's function for the area stops
 * the camera, so the hook asks before. That function widens 15 points to 16 by a table of its own; no camera has shown this yet, because on
 * the EOS R5 the live picture is 2048 or 4096 wide in every movie mode */
#define CINE_SIZES { \
    {4096, 2160, 4096}, \
    {3840, 2160, 4096}, /* 4K with crop */ \
    {1920, 1080, 2048}, /* Full HD */ \
}

/* The displays in points, and how far from the left and from the right side a diagram stands there. All other places are calculated from
 * this. On the rear screen the left edge comes 4 points behind a multiple of 16: on the EOS R5 other columns had narrow gaps */
#define CINE_REAR_WIDTH       900
#define CINE_REAR_HEIGHT      600
#define CINE_REAR_MARGINS     116, 112
#define CINE_FINDER_WIDTH     1280
#define CINE_FINDER_HEIGHT    960
#define CINE_FINDER_MARGINS   144, 96

/* Four maps, 81920 bytes each with free memory between them, in memory window 2 */
#define CINE_MAPS             0x0006A000
#define CINE_WINDOW_2         0x60000000  /* where the processor sees that window, not cached */
#define CINE_MEMORY           {0x60060000, 0x600E2000}    /* the maps and what is free before them: "Memory Check" looks whether Canon writes there */

/* ---- Canon's menu, dialogs and events, for the pages in its menu and the quick row ---- */

/* The two changes in Canon's program, 8 bytes each, and the way back behind them. Plain numbers: they go into assembler text */
#define CANON_HOOK_MENU_TEXT        0xE0AD8040  /* gives a text of the menu */
#define CANON_HOOK_MENU_TEXT_BACK   0xE0AD8049
#define CANON_HOOK_MENU_START       0xE0A2375C  /* looks up what an entry of the menu starts */
#define CANON_HOOK_MENU_START_BACK  0xE0A23765

/* Data. Only the words DIALOG_TABLE and MENU_COLOURS are written. Five more stand above, because the diagrams read them too:
 * CLIP, OVER, SETTINGS, DIALOG_TAG and GUI_MODE */
#define CANON_DIALOGS               0xE0DAC3A0  /* Canon's own table of dialogs: how many, then the way from the table to each */
#define CANON_DIALOG_TABLE          0x00006810  /* address of the table in which Canon finds its dialogs by number */
#define CANON_DOF_BUTTON            0x00010AB8  /* pointer to the record with the buttons of the camera: byte +0xE3 */
#define CANON_GUI_DISPLAY           0x00008D10  /* the display of the GUI: 0 rear screen, 1 viewfinder, higher ones on a cable */
#define CANON_GUI_QUEUE             0x00005460  /* GUI event queue: +0 and +8 count its clearings, +4 its length */
#define CANON_LIVE_VIEW_DIALOG      0x0001624C  /* Canon's dialog of the live view, 0 while there is none */
#define CANON_MENU_COLOURS          0x00016B50  /* number of the function of the menu whose group of colours the pages take */
#define CANON_MENU_STARTS           0xE1C5CAA8  /* Canon's table of what the entries of its menu start, five words each */
#define CANON_REASON_PAGE           0x00021FC0  /* the page of Canon's screen that says why something cannot be used, odd or 0: it did not open */
#define CANON_INFO_PAGE             0x00020F70  /* which page of displays INFO has chosen in the live view */
#define CANON_INFO_PAGES            0x0016B200  /* the pages of displays: for each one 1 when it is in use, and a word with its displays */
#define CANON_DIALOG_COUNT          592  /* how many dialogs Canon has */
#define CANON_DIALOG_MENU_PAGE      258  /* Canon's page for the zebra: two rows with a list, two without */
#define CANON_DIALOG_NUMBER_PAGE    490  /* with a number of three digits */
#define CANON_DIALOG_LINE_PAGE      565  /* with a line of text above such digits */
#define CANON_PICTURE_HISTOGRAM     0x622  /* pictures: a histogram in its frame */
#define CANON_PICTURE_CLOSE         0x74E  /* and an X */
#define CANON_SETTING_ALWAYS_BASIC  0x1084  /* 1: Canon's basic displays stand on every INFO page */

/* A finger on the rear screen comes in steps of this size */
#define CANON_TOUCH_WIDTH           900
#define CANON_TOUCH_HEIGHT          600

/* Functions, bit 0: Thumb. Those that Magic Lantern knows already stand in stubs.S: gui_enqueue_message, msg_queue_count, CtrlSrv_SetTimerAfter,
 * dialog_redraw (shows a dialog) and dialog_refresh (draws what has changed in one) */
#define CANON_DIALOG_CREATE         0xE078DEAD  /* (a real address, not a placeholder) makes a dialog (0, 0, handler, number, context): odd means error */
#define CANON_DIALOG_DELETE         0xE078D14D  /* deletes a dialog */
#define CANON_DIALOG_FOCUS          0xE078EE53  /* the item with the focus (dialog, item) */
#define CANON_DIALOG_GET            0xE078EA0F  /* reads a property of an item (dialog, property, value, bytes, item) */
#define CANON_DIALOG_ITEM_VISIBLE   0xE0799CD3  /* shows or hides an item (dialog, item, 1 or 0) */
#define CANON_DIALOG_LISTS          0xE0799887  /* names the functions that hear when a list opens and closes */
#define CANON_DIALOG_LIST_GREY      0xE04FEF91  /* a row is grey or not, and how many values its list has (dialog, item, values, 1: grey) */
#define CANON_DIALOG_LIST_VALUE     0xE0799C89  /* the value in use of a row with a list (dialog, item, value) */
#define CANON_DIALOG_MOVE           0xE078E6CF  /* moves an item (dialog, x, y, item) */
#define CANON_DIALOG_PASS_KEYS      0xE078F27D  /* with 0: a dialog passes on the keys that its handler does not take (dialog, 0) */
#define CANON_DIALOG_PLACE          0xE0751D91  /* puts a dialog on a display (dialog, display) */
#define CANON_DIALOG_SET            0xE078E9C9  /* sets a property of an item (dialog, property, value, bytes, item) */
#define CANON_DRAWING_HOLD          0xE07B8C85  /* Canon's window system draws nothing from now on */
#define CANON_DRAWING_LOCK          0xE07B8CA7  /* nobody changes DRAWING_HOLD until DRAWING_UNLOCK */
#define CANON_DRAWING_RESUME        0xE07B8C8D  /* draws all that has changed since DRAWING_HOLD */
#define CANON_DRAWING_UNLOCK        0xE07B8C9F  /* ends DRAWING_LOCK */
#define CANON_PAGE_DIALOG           0xE072C81F  /* the dialog of a page, 0: the page is gone (page) */
#define CANON_PAGE_FOCUS            0xE072BA85  /* puts the focus of a page on an item (page, item) */
#define CANON_PAGE_FRAMES           0xE072C14B  /* names the frames that follow the focus of a page (page, records, count) */
#define CANON_PAGE_LIST_CLOSES      0xE072C877  /* the list has closed: shows the field again (page) */
#define CANON_PAGE_LIST_OPENS       0xE072C863  /* a list opens on a page: hides its field "MENU" (page) */
#define CANON_PAGE_MAKE             0xE072BEEF  /* (a real address, not a placeholder) makes a page of the menu (number of its description, event
                                                 * function, end function): odd or 0 means error */
#define CANON_PAGE_MENU_FIELD       0xE072C695  /* gives a page the field "MENU" (page, 0) */
#define CANON_PAGE_REMOVE           0xE072BCF1  /* removes a page of the menu (page) */
#define CANON_PAGE_ROWS             0xE072C1D7  /* the rows of a page that the focus goes through (page, items, count, 0) */
#define CANON_PAGE_ROW_EVENT        0xE072CA0F  /* does what an event of a row asks for (page, item, a, b) */
#define CANON_PAGE_SHOW             0xE072C7D1  /* shows a page of the menu (page) */
#define CANON_PAGE_TITLE            0xE072C2EF  /* title and colours of a page (page, number of a text) */
#define CANON_PAGE_TITLE_DIALOG     0xE06985F1  /* the window with the title of a page, 0: the page is gone (page) */
#define CANON_PAGE_TOUCH            0xE072C161  /* gives a page its state for touch and the function that hears a pressed row */
#define CANON_PAGE_TOUCH_FIELDS     0xE072C27B  /* the fields of a page that can be touched (page, fields, count) */
#define CANON_REASON_MAKE           0xE0BB05E5  /* the state for REASON_OPEN (456 bytes of zero, 1, and these two:) */
#define CANON_REASON_OTHER          30  /* another function is in the way, */
#define CANON_REASON_TIMELAPSE      33  /* the time-lapse movie. Canon's own check for it gives these two numbers. The words on the screen are ours */
#define CANON_REASON_OPEN           0xE0B55347  /* opens Canon's screen that says why something cannot be used (number of a text, 0, state) */
#define CANON_TOUCH_FIELDS          0xE07984A9  /* adds fields of a dialog that can be touched to those that it has (dialog, fields, count) */
#define CANON_TOUCH_LOOK            0xE0798865  /* the patch behind an arrow looks pressed (0) or free (1) (dialog, item, look) */
#define CANON_TOUCH_ONLY            0xE07985AF  /* which items are seen only while touch is on (dialog, items, count) */
#define CANON_TOUCH_STATE           0xE07944D5  /* prepares fields of a dialog for a finger that are no rows (dialog, kind, 24 bytes, 24, fields, count) */
#define CANON_TOUCH_IS_ON           0xE07947C9  /* 1: touch is switched on in the camera */

/* Address, bytes, CRC-32: these parts of Canon's program have to be the known ones, or Canon's menu stays as it is */
#define CINE_MENU_REGIONS { \
    {0xE04DE52E,   40, 0xBE3E51EA}, \
    {0xE04FEF90,   40, 0x441ABADC}, \
    {0xE06985F0,   40, 0xED05994F}, \
    {0xE072BA84,   40, 0xB5D37ADC}, \
    {0xE072BCF0,   40, 0xFC521062}, \
    {0xE072BEEE,   40, 0xE63C3BEF}, \
    {0xE072C14A,  460, 0x063B56AA}, \
    {0xE072C694,  930, 0xDE0B40A0}, \
    {0xE0751D90,   40, 0x38A5DC25}, \
    {0xE078C8C4,   40, 0xA999484B}, \
    {0xE078D14C,   40, 0xFA6F64E9}, \
    {0xE078DEAC,   84, 0x2C7B3ADC}, \
    {0xE078E6CE,   40, 0x98B5976B}, \
    {0xE078E9C8,  110, 0xB5EA4F28}, \
    {0xE078EE52,   40, 0xA8426C2C}, \
    {0xE078F27C,   40, 0x25BF8506}, \
    {0xE07944D4,   40, 0x90D1A763}, \
    {0xE07947C8,   40, 0x6E2C7F29}, \
    {0xE07984A8,  302, 0x086BC60A}, \
    {0xE0798864,   40, 0x9CEFEC58}, \
    {0xE0799886,   40, 0x2B916D94}, \
    {0xE0799C88,  114, 0x6128ACFF}, \
    {0xE07B8C84,   74, 0x04530AC7}, \
    {0xE07B91A4,   40, 0xD32B4C52}, \
    {0xE09ABC20,   40, 0x7203435D}, \
    {0xE0A2375C,   40, 0x714BA55C}, \
    {0xE0AD8040,   40, 0xDE98A701}, \
    {0xE0B55346,   40, 0x0C6F726C}, \
    {0xE0BB05E4,   40, 0xFAA29A12}, \
    {0xE0DAC3A0,   40, 0xE8CB9236}, \
    {0xE1C5CAA8,   40, 0xAF849BBF}, \
}

#endif
