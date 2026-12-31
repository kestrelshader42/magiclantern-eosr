#ifndef _cine_menu_digits_h_
#define _cine_menu_digits_h_
#include <stdint.h>
/* Only calculation: numbers that are set digit by digit, for the Canon-style menu (cine_menu_number.h). */

#define CINE_DIGITS 4u /* of a number; digit 0 is the thousands */
struct cine_number { /* which ones can be set */
    int32_t lowest, highest;
    uint32_t step;  /* of the last digit */
    uint32_t point; /* 1: hundredths, 239 is 2.39 */
};
uint32_t cine_video_number_digit(uint32_t number, uint32_t digit);
uint32_t cine_video_number_text(uint32_t number, char *out); /* without zeros before it, and a zero byte at its end. Returns the letters */
#define CINE_NUMBER_BYTES 7u /* of the next one at the most: a sign or a point, the digits, and the zero byte */
uint32_t cine_video_number_words(int32_t number, uint32_t point, char *out); /* the same with a minus sign, or with a point: -120, 0.05 */
/* One step up (1) or down (0) in this digit. It goes on into the digits before, and ends at the lowest and at the highest number. */
int32_t cine_video_number_step(const struct cine_number *of, int32_t number, uint32_t digit, uint32_t up);
#endif /* _cine_menu_digits_h_ */
