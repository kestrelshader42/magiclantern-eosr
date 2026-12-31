/* Only calculation: no hardware, nothing of Canon's is read or called.
 * Numbers that are set digit by digit, for the Canon-style menu (cine_menu_digits.h). */
#include "cine_menu_digits.h"

static const uint16_t worth[CINE_DIGITS] = {1000u, 100u, 10u, 1u};

/* The digit, and the number without those behind it */
static uint32_t split_digit(uint32_t number, uint32_t digit, uint32_t *front)
{
    uint32_t count = 0u, rest = number;
    for (uint32_t i = 0u; i <= digit; ++i)
        for (count = 0u; rest >= worth[i]; ++count)
            rest -= worth[i];
    *front = number - rest;
    return count;
}

/* Gives one digit of a number. digit: counted from the left, 0 is the thousands. */
uint32_t cine_video_number_digit(uint32_t number, uint32_t digit)
{
    uint32_t front;
    return split_digit(number, digit, &front);
}

/* Writes a number in letters, without zeros in front. out: room for CINE_NUMBER_BYTES. Returns how many letters. */
uint32_t cine_video_number_text(uint32_t number, char *out)
{
    uint32_t letters = 0u;
    for (uint32_t i = 0u; i < CINE_DIGITS; ++i) {
        const uint32_t digit = cine_video_number_digit(number, i);
        if (digit || letters || i == CINE_DIGITS - 1u)
            out[letters++] = (char)('0' + digit);
    }
    out[letters] = 0;
    return letters;
}

/* The same for a number that can be below zero, or one with a point: then it counts hundredths, and 1850 becomes "18.50". out: room for
 * CINE_NUMBER_BYTES. Returns how many letters. */
uint32_t cine_video_number_words(int32_t number, uint32_t point, char *out)
{
    uint32_t at = 0u;
    if (number < 0)
        out[at++] = '-';
    const uint32_t size = number < 0 ? 0u - (uint32_t)number : (uint32_t)number;
    if (!point)
        return at + cine_video_number_text(size, out + at);
    if (cine_video_number_digit(size, 0u))
        out[at++] = (char)('0' + cine_video_number_digit(size, 0u));
    out[at++] = (char)('0' + cine_video_number_digit(size, 1u));
    out[at++] = '.';
    out[at++] = (char)('0' + cine_video_number_digit(size, 2u));
    out[at++] = (char)('0' + cine_video_number_digit(size, 3u));
    out[at] = 0;
    return at;
}

/* The number without the digits behind this one: -157 up to the tens is -150 */
static int32_t cut_number(int32_t number, uint32_t digit)
{
    uint32_t front;
    (void)split_digit(number < 0 ? 0u - (uint32_t)number : (uint32_t)number, digit, &front);
    return number < 0 ? -(int32_t)front : (int32_t)front;
}

/* Up works while the number up to this digit is smaller than that of the highest one: with 1079 the hundreds go from 999 to 1079, and stay at 1000. Down
 * is the mirror of it. */
int32_t cine_video_number_step(const struct cine_number *of, int32_t number, uint32_t digit, uint32_t up)
{
    const int32_t step = (int32_t)(digit == CINE_DIGITS - 1u ? of->step : worth[digit]), front = cut_number(number, digit);
    if (up)
        return front >= cut_number(of->highest, digit) ? number : number + step < of->highest ? number + step : of->highest;
    return front <= cut_number(of->lowest, digit) ? number : number - step > of->lowest ? number - step : of->lowest;
}
