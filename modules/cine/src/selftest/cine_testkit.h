#ifndef _cine_testkit_h_
#define _cine_testkit_h_

/* Runs in the camera: what "Memory Check" (page Cine) and "Cine self-test" (page Debug) share: large text over the live picture, a log on the card, and the look at the
 * memory of the maps. A build can leave out each of the two (Makefile), and without both of them this too. */

#include <stdint.h>
#include "cine_parts.h"

#if defined CONFIG_CINE_SELFTEST || defined CONFIG_CINE_MEMORY_CHECK
extern int cine_testkit_running;       /* not 0: one of them runs. The page Cine leaves diagram and settings alone meanwhile */
#else
enum { cine_testkit_running };         /* always 0 */
#endif
void cine_page_config_redirect(const int *from, int *to);  /* cine_page.c: for the settings that the test changes for a moment */
void cine_selftest_menu_add(void);           /* its rows on the page Debug */

/* The task for both. It is there from the start with a stack of its own: while the live view is on, Canon has hardly room for a new one. 0: none */
int cine_testkit_task_create(void);
/* For .select of a menu entry: closes Magic Lantern's menu and gives .priv, a function without arguments, to that task */
#if defined CONFIG_CINE_SELFTEST || defined CONFIG_CINE_MEMORY_CHECK
void cine_testkit_request(void *what, int unused);
#else
#define cine_testkit_request 0
#endif
void cine_testkit_tick(void);                     /* what the task does five times in a second */

/* 0: not now, and the user knows why. 1: the page wants nothing any more, and the log has its first line */
int cine_testkit_begin(const char *name, const char *log_file);
/* Everything off, and the page Cine has its tools again. A log that the card has not taken yet follows by itself, after the user's clip */
void cine_testkit_end(void);

void cine_testkit_log_write(const char *fmt, ...);     /* a line of the log */
int cine_testkit_log_save(void);                      /* 0: the card did not take the log. Never during a clip */
/* For begin and end only. is_free: 0 while the last log is not on the card, and the user knows it. begin: 0 without memory. end: a log that the card does
 * not take waits for cine_testkit_log_tick() */
int cine_testkit_log_finish_last(void);
int cine_testkit_log_begin(const char *file);
void cine_testkit_log_end(void);
void cine_testkit_log_free(void);              /* after cine_testkit_log_end(): a log that is on the card needs its memory no longer */
void cine_testkit_log_tick(void);
/* A title and one or two lines of 42 letters, only over the live picture */
void cine_testkit_text_draw(int color, const char *title, const char *text);
void cine_testkit_lines_draw(int color, const char *title, const char *text, const char *last);    /* three lines as they are */
void cine_testkit_small_text_draw(const char *text);        /* while a clip runs: small, in the black line below the picture */
/* Until good() is not 0, at most so long. 0: too long */
int cine_testkit_wait_until(int (*good)(void), int ms, const char *title, const char *text);
int cine_testkit_live_view_stop(void);                 /* the live view goes for a moment. 0: refused */
int cine_testkit_view_is_fine(void);              /* the live picture of a movie, and nothing over it */

/* 0, or why nothing can begin: photo mode, a clip, a card that takes no log */
const char *cine_testkit_check_ready(void);

/* ---- buttons ----
 * The tests press them for the user, as Magic Lantern does it everywhere: a message for Canon's task. The numbers are Canon's, the same on the EOS R6 and
 * the EOS R5. The next number is the release, only the joystick has one for all directions */
enum { CINE_KEY_SET = 0x0A, CINE_KEY_MENU = 0x0C, CINE_KEY_INFO = 0x0E, CINE_KEY_PLAY = 0x12, CINE_KEY_REC = 0x2D, CINE_KEY_STICK_FREE = 0x76, CINE_KEY_STICK_RIGHT = 0x7A };
/* Pressed for so many ms. 0: Canon takes no buttons now */
int cine_testkit_button_press(int code, int ms);
int cine_testkit_button_has_arrived(void);                   /* 1: the last one has come to cine_key(), so it was really pressed */
/* cine.c, for each button. 1: it was for the test, nobody else gets it */
int cine_testkit_key_take(int code);
void cine_testkit_own_key_expect(int code);              /* somebody else of ours presses it now */
/* The last button that the user has pressed since cine_testkit_begin(), 0: none. FREE: it does not count. ASKED: neither, and the text that asks for one
 * is there on Canon's own pages too */
int cine_testkit_user_key_read(void);
/* REC without being asked for it: then the test presses REC no more, for it would start or stop a clip of the user */
int cine_testkit_user_has_pressed_rec(void);
enum { CINE_KEYS_COUNT, CINE_KEYS_FREE, CINE_KEYS_ASKED, CINE_REC_TOO = 4 };    /* the last one only with one of the two before it */
void cine_testkit_key_policy_set(int free);
int cine_testkit_free_key_read(void);                  /* the last one of these */
int cine_testkit_is_asking_for_key(void);
void cine_testkit_buttons_begin(void);            /* nothing pressed so far, once Magic Lantern's menu is closed */
/* What the user's SET is for. IGNORED: nobody gets it. SKIPS: neither, but cine_testkit_set_was_pressed() says it */
enum { CINE_SET_USUAL, CINE_SET_IGNORED, CINE_SET_SKIPS };
void cine_testkit_set_button_define(int what);
int cine_testkit_set_was_pressed(void);
int cine_testkit_stack_left(void);                /* bytes of the stack of the task that nobody has used yet */
/* Does the camera use the memory of the maps? 0: no change was seen, otherwise the reason */
const char *cine_memory_check_run(const char *title);
#ifdef CONFIG_CINE_MEMORY_CHECK
void cine_memory_check_task(void);              /* the Memory Check */
#else
#define cine_memory_check_task 0                /* its row is not there */
#endif

#endif /* _cine_testkit_h_ */
