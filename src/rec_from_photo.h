#ifndef _rec_from_photo_h_
#define _rec_from_photo_h_

struct event;

/* the option: 0 Canon, 1 movie settings */
extern int rec_from_photo;

/* GUI task: 0 = the REC key is kept from Canon */
int handle_rec_from_photo(struct event * event);

/* every 50 ms, from movtweak_step */
void rec_from_photo_step(void);

#endif
